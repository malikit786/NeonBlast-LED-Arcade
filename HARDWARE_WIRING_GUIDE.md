# ESP32-C3 Real-Time LED Snake Rope — Hardware & Web Setup Guide

Build the **real physical toy** from the viral Reel using an **ESP32-C3 (SuperMini or DevKitM-1)**, an **Addressable RGB LED Strip / Silicone Neon Rope (WS2812B / SK6812)**, and **3, 4, or 5 Glowing Arcade Push Buttons**!

---

## 1. Parts List (BOM)

| Component | Recommended Spec | Notes |
|---|---|---|
| **Microcontroller** | **ESP32-C3 SuperMini** (or ESP32-C3 DevKitM-1) | Tiny, cheap (~$2), built-in WiFi + USB-C |
| **Addressable LED Rope** | **WS2812B 5V** (`60 LEDs/m`, 1m or 2m inside frosted silicone tube) | Use IP67 silicone neon diffuser tube for exact toy look! |
| **Arcade Push Buttons** | **3, 4, or 5** x `30mm / 60mm` Illuminated Arcade Buttons | Standard microswitch buttons (Blue, Green, Red, + optional Yellow & Purple) |
| **Sound (Optional)** | Passive Piezo Buzzer (or mini 8Ω speaker + transistor) | Plays arcade chimes, combos, wave fanfare & buzzes |
| **Resistor & Capacitor** | `330 Ω` resistor (on LED `DIN` line) + `470–1000 µF 10V` capacitor (across LED `5V` & `GND`) | Protects first WS2812B pixel & smooths power spikes |
| **5V Power Supply** | `5V 2A–3A` USB-C / DC adapter | Powers both WS2812B strip (`5V` pin) and ESP32-C3 (`5V` pin) |

---

## 2. Default ESP32-C3 Wiring (Changeable Anytime in Web UI!)

> **Zero External Pull-Up Resistors Needed for Buttons!**
> By default (`Active-LOW`), wire one pin of each button to its **ESP32-C3 GPIO** and the other pin to **`GND`**. You can remap ANY pin later from the Web Portal (`http://ledsnake.local`) without re-uploading code!

```text
                    +------------------------+
                    |   ESP32-C3 SuperMini   |
  5V Power (+) ---->| 5V               GPIO4 |---[ 330Ω ]---> WS2812B DIN (Data In)
  Common GND   ---->| GND              GPIO5 |--------------> Passive Buzzer (+) [(-) to GND]
                    | 3V3                    |
  Blue Button  <--->| GPIO0 (Btn 1)          |   (Other leg of all buttons -> Common GND)
  Green Button <--->| GPIO1 (Btn 2)          |
  Red Button   <--->| GPIO3 (Btn 3)          |
  Yellow Btn*  <--->| GPIO6 (Btn 4 - if 4/5) |
  Purple Btn*  <--->| GPIO7 (Btn 5 - if 5)   |
                    +------------------------+

  WS2812B LED Strip:
    +5V  ---> 5V Power Supply (+)   [Place 1000µF capacitor across +5V and GND]
    GND  ---> Common GND (shared between 5V Supply, LED Strip, Buttons, and ESP32-C3!)
    DIN  ---> 330Ω Resistor ---> ESP32-C3 GPIO 4
```

*(Note: If you use illuminated 5V/3.3V LED arcade buttons, connect each button's internal lamp LED `+` through its built-in resistor to `5V` and `-` to `GND` so the physical buttons glow continuously!)*

### ESP32-C3 GPIO Safety Notes
* **Safe General GPIOs:** `GPIO 0, 1, 3, 4, 5, 6, 7, 10` (Best choices!).
* **Strapping Pins (Usable with care):** `GPIO 2`, `GPIO 8` (SuperMini onboard LED — do not pull LOW during power-on), `GPIO 9` (BOOT button — safe as an Active-LOW button as long as not held down while plugging in power).
* **USB Native Pins:** `GPIO 18 (USB D-)`, `GPIO 19 (USB D+)` — leave free if you use USB-C Serial/CDC debugging.
* **SPI Flash Pins (`GPIO 11–17`):** Automatically blocked in the Web UI so you can never accidentally brick/crash the board!

---

## 3. Flashing the Firmware (Arduino IDE or PlatformIO)

### Option A: Arduino IDE 2.x
1. Install **ESP32 Board Package** (`Tools -> Board -> Boards Manager -> "esp32" by Espressif`).
2. Install **Required Libraries** via `Sketch -> Include Library -> Manage Libraries`:
   * **`Adafruit NeoPixel`**
   * **`SmartIoT-WiFiManager`** (from Library Manager or [GitHub](https://github.com/malikit786/SmartIoT-WiFiManager))
   * **`ArduinoJson`** (required by `SmartIoT-WiFiManager`)
3. Open [`esp32_c3_led_snake_rope.ino`](./esp32_c3_led_snake_rope/esp32_c3_led_snake_rope.ino).
4. Select Board: **`ESP32C3 Dev Module`** (set **`USB CDC On Boot: Enabled`** for SuperMini).
5. Click **Upload**!

### Option B: PlatformIO
Open [`esp32-c3-firmware`](./) in VS Code / PlatformIO and run **`PlatformIO: Upload`** — [`platformio.ini`](./platformio.ini) automatically installs `Adafruit NeoPixel`, `SmartIoT-WiFiManager`, and `ArduinoJson` and sets ESP32-C3 flags.

---

## 4. Using SmartIoT-WiFiManager & Embedded Web Portal

1. **First-Time WiFi Setup (SmartIoT-WiFiManager):** Power on the ESP32-C3. On your phone or laptop, connect to the SmartIoT Hotspot **`LEDSnake-XXXXXX`** (no password). Captive portal opens automatically — select your **Primary WiFi** (plus optional **Backup WiFi2** & **Static IP**).
2. **Open Game Config Portal:** Once connected, SmartIoT displays the assigned IP — open **`http://ledsnake.local`** (or the IP address) in Chrome/Safari.
3. **Tab 1 — `Live`:**
   * Watch a **real-time color mirror of the physical LED strip**!
   * Press your physical arcade buttons to verify each `GPIO` lights up live on screen (**Live GPIO Button Tester**).
4. **Tab 2 — `Buttons/LED` (Live Pin Remapping):**
   * Select **Number of Color Buttons (`3`, `4`, or `5`)**.
   * Customize each button's **RGB Color Picker**, **Name**, and **ESP32-C3 GPIO pin** (with instant ⚡ Strip Flash test & duplicate-pin conflict protection!).
   * Set **WS2812B Data GPIO**, **Total LED Count (`10–300`)**, **GRB/RGB order**, **Console End (`LED 0` vs `Reversed`)**, **Brightness**, and **Buzzer GPIO**.
   * Click **Save & Apply** -> takes effect **instantly in 50ms without rebooting**!
5. **Tab 3 — `Game`:**
   * Pick **`👶 Toddler / Kid Mode`** (slower speed, zero wrong-button penalty — perfect for kids!) or **`🕹️ Normal Arcade`** / **`⚡ Pro Reflex Rush`** / **`Endless Stream`**.
6. **Tab 4 — `WiFi/OTA`:**
   * View live **SmartIoT-WiFiManager** diagnostics (State, SSID, IP/mDNS, RSSI, Uptime, Reconnects, MAC), re-open the WiFi Setup Portal, download JSON Config Backups, Reset Game/GPIO or Full Factory Reset, or upload `.bin` **OTA Firmware Upgrades** wirelessly!
   * *Recovery Shortcut:* Hold **Button 1 for 5 seconds** anytime to re-open the **SmartIoT-WiFiManager** WiFi Setup Portal (`LEDSnake-XXXXXX`)!
