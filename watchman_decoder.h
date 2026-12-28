/**
 * @file watchman_decoder.h
 * Watchman Sonic / Kingspan / Apollo ultrasonic oil tank monitor decoder
 * for ESPHome + CC1101 (433.92 MHz 2-FSK).
 *
 * Adapted from rtl_433 (src/devices/oil_watchman.c)
 * Copyright (C) 2015 David Woodhouse
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */


#pragma once
#include "esphome.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include <cstdio>

namespace watchman {

// Protocol timing & framing constants (Watchman Sonic FSK_PULSE_PCM)
static constexpr size_t MAX_BITS = 512;
static constexpr size_t MIN_FRAME_BITS = 142;      // 6 preamble + 128 Manchester + 2 postamble + margin
static constexpr int64_t BIT_PERIOD_US = 1000;
static constexpr int64_t MIN_PULSE_US = 450;
static constexpr int64_t FRAME_GAP_US = 3500;
static constexpr int64_t TRAILING_GAP_US = 4000;
static constexpr int MAX_CONSECUTIVE_BITS = 4;

// Status flag masks (byte 4 of decoded payload)
static constexpr uint8_t FLAG_BINDING = 0x01;      // Magnet held to sensor for rebinding
static constexpr uint8_t FLAG_LEAK_ALARM = 0x08;   // Sudden drop / leak / theft warning

// Byte 5 bit masks & shifts
static constexpr uint8_t TEMP_SHIFT = 2;
static constexpr uint8_t DEPTH_HIGH_MASK = 0x03;

// CRC-8 parameters
static constexpr uint8_t CRC8_POLY = 0x31;
static constexpr uint8_t CRC8_INIT = 0x00;

// Rolling bit buffer for incoming FSK_PULSE_PCM stream
static volatile uint8_t bit_ring[MAX_BITS];
static volatile size_t bit_count = 0;
static volatile int64_t last_edge_us = 0;
static volatile int last_level = 0;
static volatile bool frame_ready = false;

static inline void push_bits(uint8_t val, int count) {
  for (int i = 0; i < count && bit_count < MAX_BITS; i++) {
    bit_ring[bit_count++] = val;
  }
}

// ISR triggered on any edge of CC1101 GDO0
static void IRAM_ATTR gdo0_isr_handler(void *arg) {
  gpio_num_t pin = (gpio_num_t)(intptr_t)arg;
  int64_t now = esp_timer_get_time();
  int level = gpio_get_level(pin);

  if (last_edge_us != 0) {
    int64_t dt = now - last_edge_us;

    if (dt > FRAME_GAP_US) {
      if (bit_count >= MIN_FRAME_BITS) {
        push_bits(last_level, MAX_CONSECUTIVE_BITS);
        frame_ready = true;
      } else {
        bit_count = 0;
      }
    } else if (dt >= MIN_PULSE_US) {
      int n_bits = (int)((dt + (BIT_PERIOD_US / 2)) / BIT_PERIOD_US);
      if (n_bits > MAX_CONSECUTIVE_BITS) n_bits = MAX_CONSECUTIVE_BITS;
      push_bits(last_level, n_bits);
    }
  }

  last_edge_us = now;
  last_level = level;
}

// Reflected CRC-8 matching rtl_433 crc8le(data, 7, 0x31, 0x00)
static uint8_t crc8le(const uint8_t *data, size_t len, uint8_t poly, uint8_t init) {
  uint8_t crc = init;
  uint8_t rpoly = 0;
  for (int i = 0; i < 8; i++) {
    if (poly & (1 << i)) rpoly |= (1 << (7 - i));
  }
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++) {
      if (crc & 1) {
        crc = (crc >> 1) ^ rpoly;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}

static void setup(int gpio_pin) {
  gpio_num_t pin = (gpio_num_t)gpio_pin;
  gpio_config_t io_conf = {};
  io_conf.intr_type = GPIO_INTR_ANYEDGE;
  io_conf.mode = GPIO_MODE_INPUT;
  io_conf.pin_bit_mask = (1ULL << pin);
  io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
  io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
  gpio_config(&io_conf);

  gpio_install_isr_service(0);
  gpio_isr_handler_add(pin, gdo0_isr_handler, (void *)(intptr_t)pin);
  ESP_LOGI("watchman", "Watchman Sonic GDO0 decoder initialized on GPIO%d", gpio_pin);
}

static void loop(esphome::sensor::Sensor *depth_sensor,
                 esphome::sensor::Sensor *temp_sensor,
                 esphome::binary_sensor::BinarySensor *alarm_sensor = nullptr,
                 esphome::text_sensor::TextSensor *last_id_sensor = nullptr,
                 uint32_t filter_unit_id = 0) {
  if (!frame_ready && bit_count >= MIN_FRAME_BITS && last_edge_us != 0) {
    if ((esp_timer_get_time() - last_edge_us) > TRAILING_GAP_US) {
      push_bits(last_level, MAX_CONSECUTIVE_BITS);
      frame_ready = true;
    }
  }

  if (!frame_ready) return;

  uint8_t bits[MAX_BITS];
  size_t len = bit_count;
  if (len > MAX_BITS) len = MAX_BITS;
  for (size_t i = 0; i < len; i++) {
    bits[i] = bit_ring[i];
  }
  bit_count = 0;
  frame_ready = false;

  // Search for 6-bit preamble: 1 1 1 0 0 0
  for (size_t pos = 0; pos + MIN_FRAME_BITS <= len; pos++) {
    if (bits[pos] == 1 && bits[pos + 1] == 1 && bits[pos + 2] == 1 &&
        bits[pos + 3] == 0 && bits[pos + 4] == 0 && bits[pos + 5] == 0) {

      size_t dpos = pos + 6;
      uint8_t b[8] = {0};
      bool manchester_ok = true;

      for (int bit_idx = 0; bit_idx < 64; bit_idx++) {
        uint8_t c0 = bits[dpos + bit_idx * 2];
        uint8_t c1 = bits[dpos + bit_idx * 2 + 1];
        if (c0 == c1) {
          manchester_ok = false;
          break;
        }
        // Standard IEEE 802.3 Manchester: 0->1 is 1, 1->0 is 0
        // (If inverted on your CC1101 GDO0, flip to: uint8_t decoded = (c0 == 1) ? 1 : 0;)
        uint8_t decoded = (c0 == 0 && c1 == 1) ? 1 : 0;
        if (decoded) {
          b[bit_idx / 8] |= (1 << (7 - (bit_idx % 8)));
        }
      }

      if (!manchester_ok) continue;

      uint8_t last_bit = b[7] & 1;
      size_t post_pos = dpos + 128;
      if (bits[post_pos] != last_bit || bits[post_pos + 1] != last_bit) {
        continue;
      }

      uint8_t calc_crc = crc8le(b, 7, CRC8_POLY, CRC8_INIT);
      if (calc_crc != b[7]) {
        ESP_LOGD("watchman", "CRC mismatch: got 0x%02X, expected 0x%02X", b[7], calc_crc);
        continue;
      }

      uint32_t unit_id = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
                         ((uint32_t)b[2] << 8) | b[3];
      uint8_t flags = b[4];

      char id_hex[12];
      snprintf(id_hex, sizeof(id_hex), "%08X", unit_id);

      // Only expose ID to Home Assistant when transmitter is actively in binding mode
      if (flags & FLAG_BINDING) {
        ESP_LOGI("watchman", "Binding packet! Unit ID=%s countdown=0x%02X", id_hex, b[6]);
        if (last_id_sensor != nullptr) {
          last_id_sensor->publish_state(id_hex);
        }
        return;
      }

      if (unit_id != filter_unit_id) {
        ESP_LOGI("watchman", "Ignored foreign unit ID: %s", id_hex);
        continue;
      }

      uint8_t maybetemp = b[5] >> TEMP_SHIFT;
      float temperature = (145.0f - 5.0f * (float)maybetemp) / 3.0f;
      uint16_t depth = ((uint16_t)(b[5] & DEPTH_HIGH_MASK) << 8) | b[6];
      bool alarm = (flags & FLAG_LEAK_ALARM) != 0;

      ESP_LOGI("watchman", "Valid packet! ID=%s Flags=0x%02X Depth=%d cm Temp=%.1f C Alarm=%s",
               id_hex, flags, depth, temperature, alarm ? "ON" : "OFF");

      if (depth_sensor != nullptr) depth_sensor->publish_state(depth);
      if (temp_sensor != nullptr) temp_sensor->publish_state(temperature);
      if (alarm_sensor != nullptr) alarm_sensor->publish_state(alarm);
      return;
    }
  }
}

}  // namespace watchman
