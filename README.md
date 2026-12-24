# ESP32-C3 LED Snake Rope — Hardware Arcade Game

Real-time physical hardware LED light-chase arcade game built for **ESP32-C3** (SuperMini / DevKitM-1), **WS2812B / SK6812 Addressable RGB LED Strip**, and **3, 4, or 5 Physical Push Buttons**.

## Features
- **Dynamic 3 / 4 / 5 Button Support & Exact Color Matching:** Choose 3, 4, or 5 physical buttons with market presets or custom RGB shades — only your configured button colors run on the LED Snake Rope.
- **Live Zero-Reboot Web Configuration Portal:** Configure button colors, ESP32-C3 GPIO pins (with SPI Flash pin protection & duplicate conflict check), WS2812B LED count (`10–300`), color order (`GRB/RGB/BRG`), direction, brightness + 5V current estimator, and optional passive piezo buzzer.
- **Fixed `INPUT_PULLUP` (`GPIO ↔ GND`) Button Wiring:** No external pull-up resistors needed; locked in firmware to prevent accidental misconfiguration.
- **SmartIoT-WiFiManager Integration:** Non-blocking dual-WiFi failover, Static IP, LittleFS persistence, Captive Portal (`LEDSnake-XXXXXX`), mDNS (`http://ledsnake.local`), and ESP32-C3 SuperMini RF fix (`WIFI_POWER_8_5dBm` + `WiFi.setSleep(false)`).
- **Gameplay Modes & OTA:** Toddler/Kid Mode, Normal Arcade, Pro Reflex Rush, Endless Stream, Bomb & Rainbow Wildcard power-ups, live strip mirror & GPIO button tester, and browser `.bin` OTA firmware upgrades.

## Required Libraries (Arduino IDE)
1. **Adafruit NeoPixel**
2. **[SmartIoT-WiFiManager](https://github.com/malikit786/SmartIoT-WiFiManager)**
3. **ArduinoJson**

## Project Files
- `esp32_c3_led_snake_rope/esp32_c3_led_snake_rope.ino` — Main ESP32-C3 firmware sketch
- `esp32_c3_led_snake_rope/WebPortal.h` — Embedded PROGMEM web configuration portal
- `platformio.ini` — PlatformIO configuration for ESP32-C3
- `HARDWARE_WIRING_GUIDE.md` — Complete BOM, wiring diagram, and setup instructions
- `portal_preview.html` & `make_preview.py` — Interactive browser simulator of the web portal
