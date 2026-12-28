# ESPHome Watchman Sonic to Zigbee2MQTT Bridge

A low-interference **433.92 MHz FSK-to-Zigbee bridge** built on a **Seeed Studio XIAO ESP32-C6** and a **CC1101** transceiver. It receives wireless broadcasts from a **Watchman Sonic** (Kingspan / Sensor Systems / Apollo) ultrasonic heating oil tank level transmitter and exposes the readings directly to **Home Assistant** via **Zigbee2MQTT**—with Wi-Fi and Bluetooth completely disabled to avoid 2.4 GHz RF noise.

---

## Features

* **Zero Wi-Fi / BLE Interference:** Uses native ESPHome Zigbee (`esp-idf` framework) with Wi-Fi and Bluetooth omitted.
* **Hardware FSK Reception:** Uses a 433.92 MHz CC1101 transceiver in 2-FSK mode (`1000 sym/s`, `25 kHz` deviation) with an edge-triggered `GDO0` Manchester + CRC-8 (`0x31`) decoder.
* **Home Assistant UI Configuration:**
  * **Tank Height (`cm`)**, **Tank Capacity (`L`)**, and **Sensor Offset / Turret Height (`cm`)** editable directly from the Home Assistant device page and persisted in flash.
  * **Bind Transmitter** switch to pair with your specific tank sensor ID and ignore neighboring tanks.
* **Temperature Compensation:** Normalizes ultrasonic air-gap speed-of-sound and kerosene thermal expansion to a **15 °C** baseline.
* **Sensors Exposed to Zigbee2MQTT:**
  * Oil Air Gap (`cm`)
  * Tank Temperature (`°C`)
  * Oil Remaining (`%`)
  * Oil Volume (`L`)
  * Leak or Theft Alarm (`binary_sensor`)
  * Diagnostic: Transmitter Bound, Minutes Since Last Packet, Valid Packets Received, and Bridge Uptime.

---

## Hardware Required

* **Seeed Studio XIAO ESP32-C6** (powered via USB-C 5 V supply)
* **CC1101 433 MHz RF Transceiver Module** (3.3 V logic/supply, e.g. standard blue 8-pin `2×4` header module with 433 MHz antenna)
* *(Optional)* **10 µF electrolytic capacitor** across `3V3` and `GND` near the CC1101 to filter supply ripple

---

## Wiring (XIAO ESP32-C6 to Blue 2×4 CC1101)

| CC1101 Pin (2×4 Header) | Signal | XIAO ESP32-C6 Pin | ESP32-C6 GPIO |
| :--- | :--- | :--- | :--- |
| **Pin 1** *(square pad)* | `GND` | `GND` | Ground |
| **Pin 2** | `VCC` (3.3 V) | `3V3` | 3.3 V Out |
| **Pin 3** | `GDO0` (Data IRQ) | `D1` | `GPIO1` |
| **Pin 4** | `CSN` (SPI CS) | `D0` | `GPIO0` |
| **Pin 5** | `SCK` (SPI CLK) | `D8` | `GPIO19` |
| **Pin 6** | `MOSI` | `D10` | `GPIO18` |
| **Pin 7** | `MISO` | `D9` | `GPIO20` |
| **Pin 8** | `GDO2` | *Not connected* | — |

> **Warning:** Connect the CC1101 strictly to the **`3V3`** pin—never `5V`. Keep the 433 MHz antenna routed away from the XIAO's ceramic 2.4 GHz Zigbee antenna.

---

## Installation & Flashing

1. Install **ESPHome 2026.11+** (requires **Zigbee2MQTT v2.8.0+** for multi-endpoint ESPHome Zigbee discovery).
2. Copy `watchman-sonic.yaml` and `watchman_decoder.h` into your ESPHome configuration directory.
3. Connect the XIAO ESP32-C6 via USB-C and flash the firmware (`esphome run watchman-sonic.yaml`).
4. Enable **Permit Join** in **Zigbee2MQTT** and power on the bridge.
   * *To reset Zigbee credentials and re-pair at any time, hold the tiny **`B` (`GPIO9`)** button next to the USB-C port for **5 seconds**.*

---

## Binding Your Oil Tank Transmitter

By default, the bridge ignores incoming packets until bound to a transmitter:

1. In Home Assistant, open the **Watchman Sonic Bridge** device page and turn **Bind Transmitter** **ON** (this clears any previously saved ID and resets readings to `0`).
2. Hold a magnet against the alignment mark on the side of your Watchman Sonic tank transmitter for **10–12 seconds** until the binding countdown completes (`0x51` → `0x5a`) and generates a new unit ID.
3. Remove the magnet. When the transmitter sends its first post-binding measurement packet, the bridge locks onto the new ID, updates **Transmitter Bound** to `Connected`, and automatically turns **Bind Transmitter** **OFF**.

---

## Setting Units in Zigbee2MQTT / Home Assistant

Generic Zigbee `AnalogInput` endpoints do not transmit unit strings over the air. To display `L`, `cm`, and `%` in Home Assistant, either:
* Set the unit overrides under your device's **Settings (specific) → Home Assistant** section in Zigbee2MQTT, **or**
* Add a `homeassistant: customize:` block in Home Assistant's `configuration.yaml`.

---

## License & Attribution

* The Watchman Sonic FSK protocol decoder (`watchman_decoder.h`) is adapted from `rtl_433` (`src/devices/oil_watchman.c`, Copyright © 2015 David Woodhouse).
* This project is licensed under the **GNU General Public License v2.0 or later (GPL-2.0-or-later)**—see the `LICENSE` file for full terms.
