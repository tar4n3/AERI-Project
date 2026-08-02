**README.md**

---

# AERI

*A physical ambient device that visualizes indoor and outdoor weather and air quality through motion.*

## Overview

AERI is a physical interface that translates environmental data into a moving paper sculpture, offering an ambient, non-screen way to understand air quality and weather conditions. A servo motor drives the paper's movement, changing shape or position based on real-time sensor readings and weather data, so the device becomes a tangible, glanceable indicator rather than a dashboard you have to read.

The device compares two environments:
- **Indoors**: measured directly via onboard sensors (CO2, temperature, humidity)
- **Outdoors**: pulled from a live weather API via a connected ProtoPie prototype

A companion mobile app, built in ProtoPie, lets the user switch AERI between displaying indoor and outdoor conditions, creating a physical comparison between the space you're in and the world outside.

Built as the final project for *Hardware & Software Technologies for Design*, first year of the MSc in Digital and Interaction Design, Politecnico di Milano.

## How it works

1. Onboard sensors continuously measure indoor CO2, temperature, humidity, and light levels.
2. A ProtoPie mobile app pulls live outdoor weather data via API and communicates with the device.
3. The user toggles between indoor and outdoor mode in the app.
4. Based on the active mode's data, a servo motor moves a physical paper element to reflect the current conditions, creating a tactile, ambient signal instead of a numeric readout.

## Hardware

- **M5Stack Core2** (ESP32-based) — main controller
- **DHT sensor** — temperature and humidity
- **BMP280** — barometric pressure / additional environmental sensing (I2C)
- **Light sensor module** — ambient light level (analog)
- **Servo motor** — drives the physical paper mechanism
- **3.7V battery** — portable power supply

### Wiring summary

| Component | Connection |
|---|---|
| Battery | JST/BAT + GND |
| Servo Motor | GPIO G27 (signal), 5V, GND |
| DHT & Light Module | GPIO G19 (DHT data), GPIO G35/G36 (light, ADC), 3.3V/5V, GND |
| BMP280 | I2C — GPIO G32 (SDA), GPIO G33 (SCL), 3.3V, GND |

*(Full pin-level wiring map available on request.)*


## Companion app

Built in [ProtoPie](https://www.protopie.io/), the mobile app fetches outdoor weather via API and sends mode-switch commands to the device over [confirm: Bluetooth/Wi-Fi/serial].

## Course context

Final project — Hardware & Software Technologies for Design, MSc Digital and Interaction Design, Politecnico di Milano, Year 1.

Project preview: https://youtu.be/t8hp3jWnfJ8
