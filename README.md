# ⚡ NeonBlast — DIY 1D LED Strip Arcade Game (ESP32-C3 & ESP8266 D1 Mini)

> **Shoot glowing light pulses down a real WS2812B LED strip!** Build the viral physical neon arcade toy with an **ESP32-C3** (SuperMini / DevKitM-1) or **ESP8266 Wemos D1 Mini**, a **WS2812B / SK6812 Addressable RGB LED Strip**, and **3, 4, or 5 Arcade Push Buttons** — complete with a **free Android Companion App (BLE + WiFi)** and **Live Zero-Reboot Web Portal**.

---

## 📦 Ready-to-Use Downloads (`v1.2.0` — No Coding Required!)

| File | Target | How to Use |
|---|---|---|
| **[NeonBlast_v1.2.0.apk](./releases/NeonBlast_v1.2.0.apk)** | **Android 7.0+** | Install on phone — play & configure live via **BLE** (`NeonBlast-BLE` on ESP32-C3) or **WiFi** (ESP32-C3 & ESP8266) |
| **[NeonBlast_ESP32-C3_v1.2.0_FULL_0x0.bin](./releases/NeonBlast_ESP32-C3_v1.2.0_FULL_0x0.bin)** | **ESP32-C3** (USB Flash) | 1-file full flash at address `0x0` using [ESP Web Tool](https://esp.huhn.me/) or `esptool` |
| **[NeonBlast_ESP32-C3_v1.2.0_OTA.bin](./releases/NeonBlast_ESP32-C3_v1.2.0_OTA.bin)** | **ESP32-C3** (Web OTA) | Upload wirelessly in Web Portal → **WiFi/OTA** tab |
| **[NeonBlast_ESP8266-D1Mini_v1.2.0.bin](./releases/NeonBlast_ESP8266-D1Mini_v1.2.0.bin)** | **ESP8266 Wemos D1 Mini** | Flash at address `0x0` (USB) or upload wirelessly in Web Portal → **WiFi/OTA** tab |

### ⚡ 1-Minute Flash via `esptool` (or Browser ESP Web Tool)
```bash
# ESP32-C3 (SuperMini / DevKitM-1)
esptool.py --chip esp32c3 write_flash 0x0 releases/NeonBlast_ESP32-C3_v1.2.0_FULL_0x0.bin

# ESP8266 (Wemos D1 Mini)
esptool.py --chip esp8266 write_flash 0x0 releases/NeonBlast_ESP8266-D1Mini_v1.2.0.bin
```

---

## ✨ Key Features
- **Dual-Board Firmware (ESP32-C3 + ESP8266 D1 Mini):** One unified sketch automatically adapts GPIO labels, storage (NVS / LittleFS), buzzer (`ledc` / `tone`), OTA, and BLE (ESP32-C3).
- **Dynamic 3 / 4 / 5 Physical Buttons & Exact Color Matching:** Pick 3, 4, or 5 button colors (market presets or custom RGB picker) — only your physical button colors appear on the NeonBlast LED strip!
- **Wide Live Speed Control (`50–5000 ms/LED`):** Slow down for toddlers/kids (`1000–3000 ms`) or ramp up for Pro Reflex Rush (`140 ms`) — saves and applies **live mid-game** with zero reboot!
- **Live Zero-Reboot Web Configuration Portal (`http://neonblast.local`):** Remap GPIOs (with SPI Flash & D1 Mini `D8` boot-strap protection), LED count (`10–300`), color order (`GRB/RGB/BRG`), direction, brightness + 5V current estimator, and optional passive piezo buzzer.
- **NeonBlast Android Companion App (BLE + WiFi):** Full live LED strip mirror, arcade touch buttons with haptic feedback & SFX, live speed/brightness/color settings, and 1-tap BLE (`NeonBlast-BLE`) or WiFi Auto-Find (`neonblast.local`).
- **SmartIoT-WiFiManager Integration:** Non-blocking dual-WiFi failover, Static IP, Captive Portal (`NeonBlast-XXXXXX`), mDNS (`http://neonblast.local`), and ESP32-C3 SuperMini RF stability fix.
- **Arcade Gameplay Modes:** Toddler/Kid Mode, Normal Wave Campaign, Pro Reflex Rush, Endless Stream, plus Bomb & Rainbow Wildcard power-ups.

---

## 🔌 Quick Default Wiring (All Buttons Wired `GPIO ↔ GND` — No Pull-Up Resistors!)

| Function | ESP32-C3 Default | ESP8266 Wemos D1 Mini Default |
|---|---|---|
| **WS2812B LED Data (`DIN`)** | `GPIO 4` (via 330Ω) | `D4` (`GPIO 2`, via 330Ω) |
| **Button 1 (Blue)** | `GPIO 0` | `D1` (`GPIO 5`) |
| **Button 2 (Green)** | `GPIO 1` | `D2` (`GPIO 4`) |
| **Button 3 (Red)** | `GPIO 3` | `D5` (`GPIO 14`) |
| **Button 4 (Yellow, optional)** | `GPIO 6` | `D6` (`GPIO 12`) |
| **Button 5 (Purple, optional)** | `GPIO 7` | `D7` (`GPIO 13`) |
| **Passive Buzzer (optional)** | `GPIO 5` | `D8` (`GPIO 15`) |

See **[HARDWARE_WIRING_GUIDE.md](./HARDWARE_WIRING_GUIDE.md)** for full wiring diagrams, BOM, and power supply notes.

---

## 🛠️ Building from Source

### Arduino IDE 2.x
1. Install required libraries:
   - **Adafruit NeoPixel**
   - **[SmartIoT-WiFiManager](https://github.com/malikit786/SmartIoT-WiFiManager)**
   - **ArduinoJson**
2. Open [`esp32_c3_led_snake_rope/esp32_c3_led_snake_rope.ino`](./esp32_c3_led_snake_rope/esp32_c3_led_snake_rope.ino).
3. Board settings:
   - **ESP32-C3:** Board = `ESP32C3 Dev Module` · Partition Scheme = `Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)` · USB CDC On Boot = `Enabled` *(supports ESP32 Core 2.x, 3.x & 4.x!)*
   - **ESP8266 D1 Mini:** Board = `LOLIN(WEMOS) D1 R2 & mini` · Flash Size = `4MB (FS:1MB OTA:~1019KB)`

### PlatformIO
Use [`platformio.ini`](./platformio.ini) with either `-e esp32-c3-supermini` or `-e esp8266-d1-mini`.

---

## 📁 Project Structure
- [`releases/`](./releases) — Ready-to-install **NeonBlast** Android `.apk` and ready-to-flash `.bin` firmware files
- [`esp32_c3_led_snake_rope/`](./esp32_c3_led_snake_rope) — Unified ESP32-C3 & ESP8266 firmware sketch + embedded `WebPortal.h`
- [`android-app/`](./android-app) — Kotlin Android companion app source (BLE + WiFi)
- [`platformio.ini`](./platformio.ini) — PlatformIO environments for ESP32-C3 and ESP8266 D1 Mini
- [`HARDWARE_WIRING_GUIDE.md`](./HARDWARE_WIRING_GUIDE.md) — Complete BOM, wiring diagrams, and setup instructions
- [`portal_preview.html`](./portal_preview.html) & [`make_preview.py`](./make_preview.py) — Interactive browser simulator of the Web Portal

---
*Keywords: NeonBlast, DIY LED Strip Game, 1D LED Arcade, ESP32 WS2812B Game, ESP8266 D1 Mini LED Game, Color Match Neon Arcade, Addressable RGB Toy, Arduino NeoPixel Game.*
