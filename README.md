# ESPHome Watchman Sonic to Zigbee2MQTT Bridge

A **433.92 MHz FSK-to-Zigbee bridge** built on a **Seeed Studio XIAO ESP32-C6** and a **CC1101** transceiver. It receives radio broadcasts from a **Watchman Sonic** (Kingspan / Sensor Systems / Apollo) ultrasonic heating oil tank level transmitter and exposes the readings directly to **Home Assistant** via **Zigbee2MQTT**—with Wi-Fi and Bluetooth disabled to avoid 2.4 GHz RF noise.

---

## Features

* **Zero Wi-Fi / BLE Interference:** Uses native ESPHome Zigbee (`esp-idf` framework) with Wi-Fi and Bluetooth omitted.
* **Hardware FSK Reception:** Uses a 433.92 MHz CC1101 transceiver in 2-FSK mode (`1000 sym/s`, `25 kHz` deviation) with an edge-triggered `GDO0` Manchester + CRC-8 (`0x31`) decoder.
* **Home Assistant UI Configuration:**
  * **Tank Height (`cm`)**, **Tank Width (`cm`)**, **Tank Length (`cm`)**, and **Sensor Offset / Turret Height (`cm`)** editable directly from the Home Assistant device page and persisted in flash. Allows calculation of remaining volume.
  * **Bind Transmitter** switch to pair with your specific tank sensor ID and ignore neighboring tanks.
* **Sensors Exposed to Zigbee2MQTT:**
  * Oil Air Gap (`cm`)
  * Tank Temperature (`°C`)
  * Oil Remaining (`%`)
  * Oil Volume (`L`)
  * Leak or Theft Alarm (`binary_sensor`)
  * Diagnostic: Transmitter Bound, Minutes Since Last Packet, and Valid Packets Received. Because the 433MHz radio packets are only received roughly every 15-120 minutes, and Home Assistant only logs events when values change (it can take a long time for an oil level to drop!), it's nice to be able to verify that the radio signal is still being received. The Minutes Since Last Packet can be used to display a warning on a dashboard (>24hrs for example).

---

## Future Improvements

* **Temperature Compensation:** Normalize ultrasonic air-gap speed-of-sound and kerosene thermal expansion to a **15 °C** baseline.
* **Low battery alarm:** The plug-in receiver from Watchman has an alarm when the sender battery is low, so it would be nice to be able to reverse-engineer this and include it.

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

## Binding Your Oil Tank Transmitter

By default, the bridge ignores incoming packets until bound to a transmitter:

1. In Home Assistant, open the **Watchman Sonic Bridge** device page and turn **Bind Transmitter** **ON** (this clears any previously saved ID).
2. Hold a magnet against the alignment mark on the side of your Watchman Sonic tank transmitter for **10–12 seconds** until the binding countdown completes and generates a new unit ID.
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
