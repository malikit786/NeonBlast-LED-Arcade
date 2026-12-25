/*
 * ============================================================================
 *  LED SNAKE ROPE — Real-Time Hardware Arcade Game for ESP32-C3 & ESP8266 D1 Mini
 *  With Dynamic GPIO, Color (3/4/5), & WS2812B Web Configuration
 * ============================================================================
 *
 *  Boards (Arduino IDE):
 *    - ESP32-C3       : "ESP32C3 Dev Module" (Partition: "Minimal SPIFFS (1.9MB APP)",
 *                       Enable "USB CDC On Boot" for SuperMini)
 *    - ESP8266 D1 Mini: "LOLIN(WEMOS) D1 R2 & mini" (Flash Size: "4MB (FS:1MB OTA:~1019KB)")
 *  Required Libraries  : 1) "Adafruit NeoPixel"
 *                        2) "SmartIoT-WiFiManager" (https://github.com/malikit786/SmartIoT-WiFiManager)
 *                        3) "ArduinoJson" (required by SmartIoT-WiFiManager)
 *                        (WiFi, WebServer, DNSServer, mDNS, LittleFS, Preferences/Update are built-in!)
 *
 *  HOW TO CONFIGURE (SmartIoT-WiFiManager + WEB PORTAL):
 *    1. Power on ESP -> Connect phone/PC to SmartIoT Hotspot: "LEDSnake-XXXXXX"
 *    2. Captive portal opens automatically -> Select Home WiFi (Primary + optional Backup / Static IP)
 *    3. Once connected, open http://ledsnake.local (or the IP shown on screen)
 *    4. Go to "Buttons/LED" tab:
 *         - Choose Number of Colors: 3, 4, or 5
 *         - Pick exact RGB color & GPIO pin for each button
 *         - Choose WS2812B Data GPIO, Total LED Count (10..300), Brightness & Direction
 *         - Click "Save & Apply" -> applies LIVE immediately without re-flashing!
 *    5. Tip: Hold Color Button 1 for 5 seconds anytime to re-open SmartIoT WiFi Setup Portal.
 * ============================================================================
 */

#define DEVICE_NAME "LEDSnake"
#if defined(ESP32)
  #define ENABLE_BLE  1   // Set 0 to disable BLE if using tiny 1.2MB APP partition; use "Minimal SPIFFS (1.9MB APP)" for WiFi+BLE!
#else
  #define ENABLE_BLE  0   // ESP8266 has no Bluetooth/BLE hardware (uses WiFi + Web Portal + Android WiFi)
#endif

#include <Arduino.h>
#include <SmartWiFiManager.h>
#if defined(ESP32)
  #include <Preferences.h>
  #include <Update.h>
#elif defined(ESP8266)
  #include <LittleFS.h>
#endif
#include <Adafruit_NeoPixel.h>
#if ENABLE_BLE
  #if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 4
    #include <BLE.h>
  #else
    #include <BLEDevice.h>
    #include <BLEServer.h>
    #include <BLEUtils.h>
    #include <BLE2902.h>
  #endif
#endif
#include "WebPortal.h"

// --------------------- Limits & Constants ---------------------
constexpr int MAX_COLORS     = 5;
constexpr int MAX_STRIP_LEDS = 300;
constexpr int MAX_SNAKE_LEN  = 120;
constexpr int MAX_SHOTS      = 16;
constexpr uint32_t DEBOUNCE_MS = 28;
constexpr uint32_t HOLD_AP_MS  = 5000;

enum GameState : uint8_t {
  STATE_IDLE = 0,
  STATE_COUNTDOWN,
  STATE_PLAYING,
  STATE_WAVECLEAR,
  STATE_GAMEOVER,
  STATE_TEST_STRIP
};

enum SegPower : uint8_t {
  PWR_NONE = 0,
  PWR_BOMB = 1,
  PWR_WILD = 2
};

struct ColorSlot {
  char     name[12];
  uint32_t rgb;      // 0xRRGGBB
  int8_t   pin;
};

struct DeviceConfig {
  uint8_t   numColors;     // 3, 4, or 5
  uint8_t   btnActiveLow;  // Fixed 1 = INPUT_PULLUP (Button->GND, Active-LOW)
  int8_t    ledPin;        // Default GPIO 4
  uint16_t  ledCount;      // 10..300 (Default 60)
  uint8_t   colorOrder;    // 0 = GRB, 1 = RGB, 2 = BRG
  uint8_t   reverseStrip;  // 0 = LED 0 at Console/Home, 1 = LED N-1 at Console/Home
  uint8_t   brightness;    // 15..255
  int8_t    buzzerPin;     // -1 = Disabled, or GPIO pin
  uint8_t   endlessMode;   // 0 = Wave Mode, 1 = Endless
  uint8_t   startLen;      // Initial snake LEDs
  uint16_t  stepMs;        // Milliseconds per 1-LED forward move
  uint8_t   missPenalty;   // 0 = None, 1 = Jump +2 LEDs, 2 = Grow +1 LED
  uint8_t   powerUps;      // 1 = Bomb & Wildcard enabled, 0 = Pure classic
  ColorSlot colors[MAX_COLORS];
};

struct SnakeSeg {
  uint8_t  colorIdx;
  SegPower power;
};

struct Shot {
  int      pos;
  uint8_t  colorIdx;
  uint32_t lastMoveMs;
};

// --------------------- Globals ---------------------
#if defined(ESP32)
Preferences prefs;
#endif
SmartWebServer server(80);
#if defined(ESP8266)
Adafruit_NeoPixel strip(60, 2, NEO_GRB + NEO_KHZ800);  // D4 (GPIO 2) default on Wemos D1 Mini
#else
Adafruit_NeoPixel strip(60, 4, NEO_GRB + NEO_KHZ800);  // GPIO 4 default on ESP32-C3
#endif

DeviceConfig cfg;
bool appServerRunning = false;

// Button runtime debounce state
struct BtnRuntime {
  bool     rawLast;
  bool     stablePressed;
  uint32_t lastEdgeMs;
  uint32_t pressStartMs;
  bool     apHoldTriggered;
} btnState[MAX_COLORS];

// Game runtime state
GameState gameState   = STATE_IDLE;
uint16_t  waveNum     = 1;
uint32_t  score       = 0;
uint32_t  bestScore   = 0;
uint16_t  combo       = 0;
SnakeSeg  snake[MAX_SNAKE_LEN];
int       snakeLen    = 0;
int       headPos     = 0;   // Logical LED index of frontmost segment (moves down toward 1)
Shot      shots[MAX_SHOTS];
int       shotCount   = 0;
uint32_t  lastStepMs  = 0;
uint16_t  curStepMs   = 240;
uint32_t  stateTs     = 0;
uint8_t   countdownStep = 0;

// Visual flash overlay effect
uint32_t  flashColor  = 0;
int       flashPos    = -1;
uint32_t  flashUntil  = 0;
uint32_t  testUntil   = 0;
uint32_t  customFlashRgb = 0;
uint32_t  customFlashUntil = 0;

// Live event counter for Android App animations (HIT / MISS / BOMB / WAVE / OVER)
uint32_t  lastEventSeq = 0;
const char* lastEventType = "NONE";
inline void emitGameEvent(const char* ev) {
  lastEventType = ev;
  lastEventSeq++;
}

// Logical RGB frame buffer (0xRRGGBB) so Web UI & Android App can preview the live strip!
uint32_t  frameBuf[MAX_STRIP_LEDS];

#if ENABLE_BLE
// --------------------- Built-In BLE GATT Server (For Android App) ---------------------
#define BLE_SVC_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_RX_UUID  "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_TX_UUID  "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

volatile bool      bleConnected = false;
bool               bleOldConnected = false;
String             blePendingCmd = "";
portMUX_TYPE       bleMux = portMUX_INITIALIZER_UNLOCKED;
uint32_t           lastBleNotifyMs = 0;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 4
BLEServer          bleServer;
BLECharacteristic  bleTxChar;
#else
BLEServer*         pBleServer = nullptr;
BLECharacteristic* pBleTxChar = nullptr;

class SnakeBleServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* s) override { bleConnected = true; }
  void onDisconnect(BLEServer* s) override { bleConnected = false; }
};

class SnakeBleRxCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* pChar) override {
    String val = String(pChar->getValue().c_str());
    val.trim();
    if (val.length() > 0) {
      portENTER_CRITICAL(&bleMux);
      blePendingCmd = val;
      portEXIT_CRITICAL(&bleMux);
    }
  }
};
#endif
#endif

// --------------------- Non-Blocking Buzzer Melody Engine ---------------------
struct ToneNote { uint16_t freq; uint16_t durMs; };
ToneNote toneQueue[8];
uint8_t  toneHead = 0, toneTail = 0;
uint32_t toneEndMs = 0;
bool     buzzerAttached = false;
int8_t   attachedBuzzerPin = -1;

void detachBuzzer() {
  if (buzzerAttached && attachedBuzzerPin >= 0) {
#if defined(ESP8266)
    noTone(attachedBuzzerPin);
#elif ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWriteTone(attachedBuzzerPin, 0);
    ledcDetach(attachedBuzzerPin);
#else
    ledcWriteTone(0, 0);
    ledcDetachPin(attachedBuzzerPin);
#endif
  }
  buzzerAttached = false;
  attachedBuzzerPin = -1;
}

void attachBuzzerIfNeeded() {
  if (cfg.buzzerPin < 0) {
    detachBuzzer();
    return;
  }
  if (buzzerAttached && attachedBuzzerPin == cfg.buzzerPin) return;
  detachBuzzer();
#if defined(ESP8266)
  pinMode(cfg.buzzerPin, OUTPUT);
  noTone(cfg.buzzerPin);
#elif ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(cfg.buzzerPin, 2000, 8);
#else
  ledcSetup(0, 2000, 8);
  ledcAttachPin(cfg.buzzerPin, 0);
#endif
  buzzerAttached = true;
  attachedBuzzerPin = cfg.buzzerPin;
}

void buzzerSetFreq(uint16_t freq) {
  if (!buzzerAttached || attachedBuzzerPin < 0) return;
#if defined(ESP8266)
  if (freq == 0) noTone(attachedBuzzerPin);
  else tone(attachedBuzzerPin, freq);
#elif ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(attachedBuzzerPin, freq);
#else
  ledcWriteTone(0, freq);
#endif
}

void enqueueTone(uint16_t freq, uint16_t durMs) {
  if (cfg.buzzerPin < 0) return;
  uint8_t next = (toneTail + 1) % 8;
  if (next == toneHead) return;
  toneQueue[toneTail] = {freq, durMs};
  toneTail = next;
}

void updateBuzzer() {
  if (cfg.buzzerPin < 0) return;
  uint32_t now = millis();
  if (toneEndMs > 0 && now >= toneEndMs) {
    buzzerSetFreq(0);
    toneEndMs = 0;
  }
  if (toneEndMs == 0 && toneHead != toneTail) {
    ToneNote n = toneQueue[toneHead];
    toneHead = (toneHead + 1) % 8;
    buzzerSetFreq(n.freq);
    toneEndMs = now + n.durMs;
  }
}

void playColorHitSound(uint8_t cIdx) {
  static const uint16_t baseNotes[5] = {523, 659, 784, 880, 988};
  uint16_t f = baseNotes[cIdx % 5] + min<uint16_t>(combo * 12, 240);
  enqueueTone(f, 55);
  enqueueTone((f * 5) / 4, 45);
}

void playMissSound() {
  enqueueTone(155, 90);
  enqueueTone(110, 110);
}

void playWaveClearSound() {
  enqueueTone(523, 70);
  enqueueTone(659, 70);
  enqueueTone(784, 70);
  enqueueTone(1047, 160);
}

void playGameOverSound() {
  enqueueTone(330, 110);
  enqueueTone(262, 110);
  enqueueTone(196, 120);
  enqueueTone(131, 220);
}

// --------------------- Color & Pin Helpers ---------------------
bool isValidPin(int p) {
#if defined(ESP8266)
  // Safe Wemos D1 Mini GPIOs: D3(0), D4(2), D2(4), D1(5), D6(12), D7(13), D5(14), D8(15)
  switch (p) {
    case 0: case 2: case 4: case 5:
    case 12: case 13: case 14: case 15:
      return true;
    default:
      return false;
  }
#else
  // Safe ESP32-C3 GPIOs (GPIOs 11-17 excluded — reserved for internal SPI Flash!)
  if (p >= 0 && p <= 10) return true;
  if (p >= 18 && p <= 21) return true;
  return false;
#endif
}

bool isValidButtonPin(int p) {
#if defined(ESP8266)
  // Exclude D8 (GPIO 15) for INPUT_PULLUP buttons — D1 Mini has an external 10k pull-down on D8!
  if (p == 15) return false;
#endif
  return isValidPin(p);
}

uint32_t parseHexColor(const String& hexStr) {
  String s = hexStr;
  if (s.startsWith("#")) s.remove(0, 1);
  return (uint32_t)strtoul(s.c_str(), nullptr, 16) & 0xFFFFFF;
}

String hexColorString(uint32_t rgb) {
  char buf[8];
  snprintf(buf, sizeof(buf), "#%06X", (unsigned)(rgb & 0xFFFFFF));
  return String(buf);
}

uint32_t hsvToRgb24(uint16_t hue, uint8_t sat, uint8_t val) {
  uint32_t packed = Adafruit_NeoPixel::ColorHSV(hue, sat, val);
  return packed & 0xFFFFFF;
}

uint32_t scaleRgb(uint32_t rgb, uint8_t scale255) {
  uint8_t r = ((rgb >> 16) & 0xFF) * scale255 / 255;
  uint8_t g = ((rgb >> 8) & 0xFF) * scale255 / 255;
  uint8_t b = (rgb & 0xFF) * scale255 / 255;
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

// --------------------- Default & Persistent Config ---------------------
#if defined(ESP8266)
static const char* CFG_FILE_PATH  = "/ledsnake_cfg.bin";
static const char* BEST_FILE_PATH = "/ledsnake_best.bin";
static const uint32_t CFG_MAGIC   = 0x534E4B32UL; // "SNK2"
#endif

void setFactoryDefaults() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.numColors    = 3;
  cfg.btnActiveLow = 1;   // Fixed INPUT_PULLUP (Button -> GND)
#if defined(ESP8266)
  // Wemos D1 Mini boot-safe defaults:
  //   LED Data = D4 (GPIO 2), Buzzer = D8 (GPIO 15, external pull-down keeps it silent on boot!)
  //   Buttons  = D1 (5), D2 (4), D5 (14), D6 (12), D7 (13) — zero strapping conflicts!
  cfg.ledPin       = 2;   // D4
  cfg.buzzerPin    = 15;  // D8
  const int8_t defPins[5]  = {5, 4, 14, 12, 13};
#else
  cfg.ledPin       = 4;
  cfg.buzzerPin    = 5;
  const int8_t defPins[5]  = {0, 1, 3, 6, 7};
#endif
  cfg.ledCount     = 60;
  cfg.colorOrder   = 0;   // GRB (WS2812B)
  cfg.reverseStrip = 0;   // LED 0 near Console/Buttons
  cfg.brightness   = 150;
  cfg.endlessMode  = 0;
  cfg.startLen     = 12;
  cfg.stepMs       = 240;
  cfg.missPenalty  = 1;
  cfg.powerUps     = 1;

  const char* defNames[5] = {"Blue", "Green", "Red", "Yellow", "Purple"};
  const uint32_t defRgb[5] = {0x0066FF, 0x00E64D, 0xFF1A3C, 0xFFCC00, 0xB800FF};

  for (int i = 0; i < MAX_COLORS; i++) {
    strncpy(cfg.colors[i].name, defNames[i], sizeof(cfg.colors[i].name) - 1);
    cfg.colors[i].rgb = defRgb[i];
    cfg.colors[i].pin = defPins[i];
  }
}

void loadConfigFromNVS() {
  setFactoryDefaults();
#if defined(ESP8266)
  if (LittleFS.begin()) {
    if (LittleFS.exists(CFG_FILE_PATH)) {
      File f = LittleFS.open(CFG_FILE_PATH, "r");
      if (f && f.size() == (sizeof(uint32_t) + sizeof(DeviceConfig))) {
        uint32_t magic = 0;
        f.read((uint8_t*)&magic, sizeof(magic));
        if (magic == CFG_MAGIC) {
          f.read((uint8_t*)&cfg, sizeof(DeviceConfig));
        }
      }
      if (f) f.close();
    }
    if (LittleFS.exists(BEST_FILE_PATH)) {
      File f = LittleFS.open(BEST_FILE_PATH, "r");
      if (f && f.size() == sizeof(bestScore)) {
        f.read((uint8_t*)&bestScore, sizeof(bestScore));
      }
      if (f) f.close();
    }
  }
#else
  prefs.begin("ledsnake", true);
  if (prefs.getBytesLength("cfg") == sizeof(DeviceConfig)) {
    prefs.getBytes("cfg", &cfg, sizeof(DeviceConfig));
  }
  bestScore = prefs.getUInt("best", 0);
  prefs.end();
#endif

  // Safety clamp after persistent read
  if (cfg.numColors < 3 || cfg.numColors > 5) cfg.numColors = 3;
  cfg.btnActiveLow = 1;   // Always locked to INPUT_PULLUP (Button -> GND)
#if defined(ESP8266)
  if (!isValidPin(cfg.ledPin)) cfg.ledPin = 2;
  const int8_t fallbackBtnPins[5] = {5, 4, 14, 12, 13};
#else
  if (!isValidPin(cfg.ledPin)) cfg.ledPin = 4;
  const int8_t fallbackBtnPins[5] = {0, 1, 3, 6, 7};
#endif
  if (cfg.ledCount < 10 || cfg.ledCount > MAX_STRIP_LEDS) cfg.ledCount = 60;
  if (cfg.stepMs < 50 || cfg.stepMs > 5000) cfg.stepMs = 240;
  if (cfg.buzzerPin != -1 && !isValidPin(cfg.buzzerPin)) cfg.buzzerPin = -1;
  for (int i = 0; i < MAX_COLORS; i++) {
    if (!isValidButtonPin(cfg.colors[i].pin)) cfg.colors[i].pin = fallbackBtnPins[i];
  }
}

void saveConfigToNVS() {
#if defined(ESP8266)
  if (LittleFS.begin()) {
    File f = LittleFS.open(CFG_FILE_PATH, "w");
    if (f) {
      f.write((const uint8_t*)&CFG_MAGIC, sizeof(CFG_MAGIC));
      f.write((const uint8_t*)&cfg, sizeof(DeviceConfig));
      f.close();
    }
  }
#else
  prefs.begin("ledsnake", false);
  prefs.putBytes("cfg", &cfg, sizeof(DeviceConfig));
  prefs.end();
#endif
}

void saveBestScore() {
#if defined(ESP8266)
  if (LittleFS.begin()) {
    File f = LittleFS.open(BEST_FILE_PATH, "w");
    if (f) {
      f.write((const uint8_t*)&bestScore, sizeof(bestScore));
      f.close();
    }
  }
#else
  prefs.begin("ledsnake", false);
  prefs.putUInt("best", bestScore);
  prefs.end();
#endif
}

// --------------------- Apply Hardware Pins Dynamically (Zero Reboot!) ---------------------
void applyHardwareConfig() {
  // 1. Reconfigure NeoPixel strip
  strip.clear();
  strip.show();

  neoPixelType orderFlag = NEO_GRB;
  if (cfg.colorOrder == 1) orderFlag = NEO_RGB;
  else if (cfg.colorOrder == 2) orderFlag = NEO_BRG;

  strip.updateType(orderFlag + NEO_KHZ800);
  strip.updateLength(cfg.ledCount);
  strip.setPin(cfg.ledPin);
  strip.setBrightness(cfg.brightness);
  strip.begin();

  // 2. Reconfigure Physical Button GPIOs (Fixed INPUT_PULLUP: Button -> GND)
  for (int i = 0; i < cfg.numColors; i++) {
    int8_t p = cfg.colors[i].pin;
    if (isValidButtonPin(p)) {
      pinMode(p, INPUT_PULLUP);
    }
    btnState[i] = {false, false, 0, 0, false};
  }

  // 3. Reconfigure Piezo Buzzer
  attachBuzzerIfNeeded();
}

// --------------------- Core Snake Gameplay Engine ---------------------
uint8_t pickNextColor(int prevColor) {
  if (prevColor >= 0 && prevColor < cfg.numColors && random(100) < 33) {
    return (uint8_t)prevColor;
  }
  return (uint8_t)random(cfg.numColors);
}

SnakeSeg makeSegment(int prevColor, int indexInSnake) {
  SnakeSeg s;
  s.colorIdx = pickNextColor(prevColor);
  s.power = PWR_NONE;
  if (cfg.powerUps && indexInSnake > 2) {
    long r = random(100);
    if (r < 5) s.power = PWR_BOMB;
    else if (r < 9) s.power = PWR_WILD;
  }
  return s;
}

void recalcLiveStepMs() {
  // Speed ramps faster each wave in Wave Mode
  float speedScale = cfg.endlessMode ? 1.0f : powf(0.91f, (float)(waveNum > 0 ? waveNum - 1 : 0));
  curStepMs = max<uint16_t>(55, (uint16_t)(cfg.stepMs * speedScale));
}

void spawnWave(uint16_t wNum) {
  waveNum = wNum;
  int targetLen = cfg.endlessMode ? max<int>(cfg.startLen, 16)
                                  : min<int>(MAX_SNAKE_LEN - 4, cfg.startLen + (wNum - 1) * 3);
  snakeLen = targetLen;
  int prev = -1;
  for (int i = 0; i < snakeLen; i++) {
    snake[i] = makeSegment(prev, i);
    prev = snake[i].colorIdx;
  }

  // Start head 3 pixels in from the far spawn tip of the rope
  headPos = cfg.ledCount - 3;
  shotCount = 0;

  recalcLiveStepMs();
  lastStepMs = millis();
  gameState = STATE_PLAYING;
}

void startNewGame() {
  score = 0;
  combo = 0;
  waveNum = 1;
  shotCount = 0;
  countdownStep = 3;
  stateTs = millis();
  gameState = STATE_COUNTDOWN;
  enqueueTone(523, 80);
  Serial.println("[Game] Starting new game -> COUNTDOWN");
}

void resolveShotCollision(uint8_t shotColorIdx) {
  if (gameState != STATE_PLAYING || snakeLen <= 0) return;

  SnakeSeg front = snake[0];
  bool matched = (front.power == PWR_WILD) || (front.colorIdx == shotColorIdx);

  if (matched) {
    int cleared = 1;
    // Remove front segment (1 pixel kam ho jata hai!)
    for (int i = 0; i < snakeLen - 1; i++) snake[i] = snake[i + 1];
    snakeLen--;

    if (front.power == PWR_BOMB) {
      int extra = min(3, snakeLen);
      for (int i = 0; i < snakeLen - extra; i++) snake[i] = snake[i + extra];
      snakeLen -= extra;
      cleared += extra;
      enqueueTone(880, 50);
      enqueueTone(440, 90);
      emitGameEvent("BOMB");
    } else if (front.power == PWR_WILD) {
      while (snakeLen > 0 && snake[0].colorIdx == shotColorIdx) {
        for (int i = 0; i < snakeLen - 1; i++) snake[i] = snake[i + 1];
        snakeLen--;
        cleared++;
      }
      emitGameEvent("HIT");
    } else {
      emitGameEvent("HIT");
    }

    // Pop spark flash at collision point, then push snake back by `cleared` pixels
    flashPos = headPos;
    flashColor = 0xFFFFFF;
    flashUntil = millis() + 95;
    headPos = min<int>(cfg.ledCount - 2, headPos + cleared);

    combo++;
    uint16_t mult = min<uint16_t>(5, 1 + combo / 5);
    score += 10UL * cleared * mult;
    if (score > bestScore) {
      bestScore = score;
      saveBestScore();
    }

    playColorHitSound(shotColorIdx);

    if (cfg.endlessMode) {
      while (snakeLen < max<int>(cfg.startLen, 16)) {
        int prev = snakeLen > 0 ? snake[snakeLen - 1].colorIdx : -1;
        snake[snakeLen++] = makeSegment(prev, score);
      }
      if (curStepMs > 60 && (combo % 6 == 0)) curStepMs -= 3;
    } else if (snakeLen <= 0) {
      shotCount = 0;
      score += waveNum * 50UL;
      if (score > bestScore) {
        bestScore = score;
        saveBestScore();
      }
      gameState = STATE_WAVECLEAR;
      stateTs = millis();
      playWaveClearSound();
      emitGameEvent("WAVE");
    }
  } else {
    // MISMATCH! Shot sticks to the front of the snake (+1 extra pixel of shot's color!)
    combo = 0;
    flashPos = max(0, headPos - 1);
    flashColor = 0xFF0022;
    flashUntil = millis() + 140;
    playMissSound();
    emitGameEvent("MISS");

    if (cfg.missPenalty >= 1 && snakeLen < MAX_SNAKE_LEN - 1) {
      for (int i = snakeLen; i > 0; i--) snake[i] = snake[i - 1];
      snake[0] = {shotColorIdx, PWR_NONE};
      snakeLen++;
      headPos -= (cfg.missPenalty == 2) ? 2 : 1;
    }

    if (headPos <= 1) {
      shotCount = 0;
      gameState = STATE_GAMEOVER;
      stateTs = millis();
      playGameOverSound();
      emitGameEvent("OVER");
    }
  }
}

void handleColorButtonPress(uint8_t btnColorIdx) {
  if (btnColorIdx >= cfg.numColors) return;

  // Pressing any button in IDLE, GAMEOVER, or TEST starts a fresh game!
  if (gameState == STATE_IDLE || gameState == STATE_GAMEOVER || gameState == STATE_TEST_STRIP) {
    startNewGame();
    return;
  }

  if (gameState != STATE_PLAYING || snakeLen <= 0) return;

  // Launch a glowing colored LED shot from ESP Start Point (pixel 0) moving forward 1-by-1!
  enqueueTone(420 + btnColorIdx * 70, 22);
  if (headPos <= 2) {
    resolveShotCollision(btnColorIdx);
    return;
  }
  if (shotCount < MAX_SHOTS) {
    shots[shotCount++] = {0, btnColorIdx, millis()};
  }
}

void pollPhysicalButtons() {
  uint32_t now = millis();
  for (int i = 0; i < cfg.numColors; i++) {
    int8_t p = cfg.colors[i].pin;
    if (!isValidButtonPin(p)) continue;

    bool rawVal = digitalRead(p);
    bool isDown = (rawVal == LOW); // Fixed INPUT_PULLUP (Button -> GND)

    if (isDown != btnState[i].rawLast) {
      btnState[i].rawLast = isDown;
      btnState[i].lastEdgeMs = now;
    }

    if ((now - btnState[i].lastEdgeMs) >= DEBOUNCE_MS) {
      if (isDown != btnState[i].stablePressed) {
        btnState[i].stablePressed = isDown;
        if (isDown) {
          btnState[i].pressStartMs = now;
          btnState[i].apHoldTriggered = false;
          handleColorButtonPress(i);
        }
      }

      // Holding Button 1 for 5 seconds opens SmartIoT-WiFiManager Captive Portal!
      if (i == 0 && isDown && !btnState[i].apHoldTriggered && (now - btnState[i].pressStartMs >= HOLD_AP_MS)) {
        btnState[i].apHoldTriggered = true;
        enqueueTone(1047, 100);
        enqueueTone(1319, 150);
        delay(280);
        SmartWiFi.openPortal();
      }
    }
  }
}

void updateGameTick() {
  uint32_t now = millis();

  if (gameState == STATE_COUNTDOWN) {
    if (now - stateTs >= 550) {
      stateTs = now;
      if (countdownStep > 1) {
        countdownStep--;
        enqueueTone(523, 80);
      } else {
        enqueueTone(1047, 160);
        spawnWave(1);
      }
    }
    return;
  }

  if (gameState == STATE_PLAYING) {
    // 1. Advance all travelling LED shots pixel-by-pixel from Start Point (0) toward Snake
    uint16_t shotStepMs = max<uint16_t>(8, min<uint16_t>(25, 1100 / max<uint16_t>(10, cfg.ledCount)));
    for (int s = 0; s < shotCount; ) {
      if (now - shots[s].lastMoveMs >= shotStepMs) {
        shots[s].lastMoveMs = now;
        shots[s].pos++;
      }
      if (shots[s].pos >= headPos - 1) {
        uint8_t c = shots[s].colorIdx;
        for (int k = s; k < shotCount - 1; k++) shots[k] = shots[k + 1];
        shotCount--;
        resolveShotCollision(c);
        if (gameState != STATE_PLAYING) return;
      } else {
        s++;
      }
    }

    // 2. Advance Snake 1 pixel closer to Start Point (0)
    if (now - lastStepMs >= curStepMs) {
      lastStepMs = now;
      headPos--;
      if (headPos <= 1) {
        shotCount = 0;
        gameState = STATE_GAMEOVER;
        stateTs = now;
        playGameOverSound();
        emitGameEvent("OVER");
      }
    }
    return;
  }

  if (gameState == STATE_WAVECLEAR) {
    if (now - stateTs >= 1500) {
      spawnWave(waveNum + 1);
    }
    return;
  }

  if (gameState == STATE_GAMEOVER) {
    if (now - stateTs >= 3400) {
      gameState = STATE_IDLE;
    }
    return;
  }

  if (gameState == STATE_TEST_STRIP && now >= testUntil) {
    gameState = STATE_IDLE;
  }
}

// --------------------- 120 FPS LED Strip Renderer ---------------------
void renderStripFrame() {
  uint32_t now = millis();
  int N = cfg.ledCount;
  for (int i = 0; i < N; i++) frameBuf[i] = 0;

  if (now < customFlashUntil) {
    for (int i = 0; i < N; i++) frameBuf[i] = customFlashRgb;
  } else if (gameState == STATE_TEST_STRIP) {
    for (int i = 0; i < N; i++) {
      uint16_t hue = (uint16_t)((i * 65535UL / N) + (now * 35));
      frameBuf[i] = hsvToRgb24(hue, 255, 255);
    }
  } else if (gameState == STATE_IDLE) {
    // Cozy Igloo Home beacon at index 0..1 + active palette preview comet
    frameBuf[0] = 0x44CCFF;
    frameBuf[1] = 0xFFD166;
    int cometHead = (N - 1) - ((now / 75) % (N - 4));
    for (int k = 0; k < cfg.numColors * 2; k++) {
      int p = cometHead + k;
      if (p >= 2 && p < N) {
        uint32_t col = cfg.colors[(k / 2) % cfg.numColors].rgb;
        frameBuf[p] = scaleRgb(col, 220 - k * 18);
      }
    }
  } else if (gameState == STATE_COUNTDOWN) {
    uint32_t cCol = (countdownStep == 3) ? 0xFF1A3C : ((countdownStep == 2) ? 0xFFCC00 : 0x00E64D);
    int lit = (N * countdownStep) / 3;
    for (int i = 0; i < lit && i < N; i++) frameBuf[i] = cCol;
  } else if (gameState == STATE_PLAYING) {
    // 1. Igloo Home Zone at index 0..1 (pulses red danger when snake is close!)
    bool danger = (headPos <= max(6, N / 5));
    if (danger) {
      bool blink = ((now / 90) % 2) == 0;
      frameBuf[0] = blink ? 0xFF0022 : 0x550010;
      frameBuf[1] = blink ? 0xFF3300 : 0x330000;
    } else {
      frameBuf[0] = 0x55DDFF;
      frameBuf[1] = 0xFFD166;
    }

    // 2. Snake Segments from headPos backward toward far tip
    for (int i = 0; i < snakeLen; i++) {
      int pos = headPos + i;
      if (pos < 0 || pos >= N) continue;

      uint32_t segRgb = cfg.colors[snake[i].colorIdx % cfg.numColors].rgb;
      if (snake[i].power == PWR_WILD) {
        segRgb = hsvToRgb24((uint16_t)(now * 55 + i * 5000), 255, 255);
      } else if (snake[i].power == PWR_BOMB) {
        segRgb = (((now / 70) % 2) == 0) ? 0xFF8800 : segRgb;
      }

      // Frontmost Target LED pulses in its OWN true color (never washes toward white,
      // so even if the user configures a WHITE hardware button, colors stay 100% distinct!)
      if (i == 0 && ((now / 110) % 4 == 0)) {
        segRgb = scaleRgb(segRgb, 45);
      }
      frameBuf[pos] = segRgb;
    }

    // 3. Active travelling LED Shots moving pixel-by-pixel from Start Point (0) toward Snake
    for (int s = 0; s < shotCount; s++) {
      int p = shots[s].pos;
      uint32_t sCol = cfg.colors[shots[s].colorIdx % cfg.numColors].rgb;
      if (p >= 0 && p < N) {
        frameBuf[p] = sCol;
        if (p - 1 >= 0 && p - 1 < headPos && frameBuf[p - 1] == 0) {
          frameBuf[p - 1] = scaleRgb(sCol, 55);
        }
      }
    }

    // 4. Hit / Miss pop flash
    if (now < flashUntil && flashPos >= 0 && flashPos < N) {
      frameBuf[flashPos] = flashColor;
      if (flashPos - 1 >= 0) frameBuf[flashPos - 1] = scaleRgb(flashColor, 150);
      if (flashPos + 1 < N)  frameBuf[flashPos + 1] = scaleRgb(flashColor, 150);
    }
  } else if (gameState == STATE_WAVECLEAR) {
    // Emerald & gold celebration wave
    int sweep = ((now - stateTs) * N) / 900;
    for (int i = 0; i < N; i++) {
      if (i <= sweep) frameBuf[i] = ((i + now / 60) % 3 == 0) ? 0xFFD166 : 0x00E64D;
    }
  } else if (gameState == STATE_GAMEOVER) {
    uint32_t elapsed = now - stateTs;
    if (elapsed < 1200) {
      // Red breach shockwave from Igloo outward
      int blast = (elapsed * N) / 800;
      for (int i = 0; i < min(N, blast); i++) {
        frameBuf[i] = ((elapsed / 90) % 2 == 0) ? 0xFF0022 : 0x550008;
      }
    } else {
      // Show waves cleared as lit golden tally LEDs
      int bars = min<int>(N, waveNum * 2);
      for (int i = 0; i < bars; i++) frameBuf[i] = (i % 2 == 0) ? 0xFFD166 : 0x111111;
    }
  }

  // Push logical frameBuf to physical WS2812B LEDs (honoring reverseStrip!)
  for (int i = 0; i < N; i++) {
    int physIdx = cfg.reverseStrip ? (N - 1 - i) : i;
    uint32_t c = frameBuf[i];
    strip.setPixelColor(physIdx, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
  }
  strip.show();
}

// --------------------- Lightweight JSON Extraction Helpers ---------------------
int extractJsonInt(const String& json, const char* key, int fallback) {
  String pat = String("\"") + key + "\":";
  int idx = json.indexOf(pat);
  if (idx < 0) return fallback;
  idx += pat.length();
  while (idx < (int)json.length() && json[idx] == ' ') idx++;
  return json.substring(idx).toInt();
}

String extractJsonStr(const String& json, const char* key, const char* fallback) {
  String pat = String("\"") + key + "\":\"";
  int idx = json.indexOf(pat);
  if (idx < 0) return String(fallback);
  idx += pat.length();
  int end = json.indexOf('"', idx);
  if (end < 0) return String(fallback);
  return json.substring(idx, end);
}

// --------------------- Web Portal HTTP API Handlers ---------------------
void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", PORTAL_HTML);
}

void handleGetConfig() {
  String j = "{";
#if defined(ESP8266)
  j += "\"board\":\"esp8266\",";
#else
  j += "\"board\":\"esp32c3\",";
#endif
  j += "\"numColors\":" + String(cfg.numColors) + ",";
  j += "\"btnActiveLow\":" + String(cfg.btnActiveLow) + ",";
  j += "\"ledPin\":" + String(cfg.ledPin) + ",";
  j += "\"ledCount\":" + String(cfg.ledCount) + ",";
  j += "\"colorOrder\":" + String(cfg.colorOrder) + ",";
  j += "\"reverseStrip\":" + String(cfg.reverseStrip) + ",";
  j += "\"brightness\":" + String(cfg.brightness) + ",";
  j += "\"buzzerPin\":" + String(cfg.buzzerPin) + ",";
  j += "\"endlessMode\":" + String(cfg.endlessMode) + ",";
  j += "\"startLen\":" + String(cfg.startLen) + ",";
  j += "\"stepMs\":" + String(cfg.stepMs) + ",";
  j += "\"missPenalty\":" + String(cfg.missPenalty) + ",";
  j += "\"powerUps\":" + String(cfg.powerUps) + ",";
  j += "\"colors\":[";
  for (int i = 0; i < MAX_COLORS; i++) {
    if (i > 0) j += ",";
    j += "{\"name\":\"" + String(cfg.colors[i].name) + "\",";
    j += "\"hex\":\"" + hexColorString(cfg.colors[i].rgb) + "\",";
    j += "\"pin\":" + String(cfg.colors[i].pin) + "}";
  }
  j += "]}";
  server.send(200, "application/json", j);
}

void handlePostConfig() {
  String body = server.arg("plain");
  if (body.length() < 10) {
    server.send(400, "application/json", "{\"ok\":false,\"err\":\"Empty body\"}");
    return;
  }

  DeviceConfig next = cfg;
  next.numColors    = constrain(extractJsonInt(body, "numColors", cfg.numColors), 3, 5);
  next.btnActiveLow = 1;  // Locked to INPUT_PULLUP (not user-editable)
  next.ledPin       = extractJsonInt(body, "ledPin", cfg.ledPin);
  next.ledCount     = constrain(extractJsonInt(body, "ledCount", cfg.ledCount), 10, MAX_STRIP_LEDS);
  next.colorOrder   = constrain(extractJsonInt(body, "colorOrder", cfg.colorOrder), 0, 2);
  next.reverseStrip = extractJsonInt(body, "reverseStrip", cfg.reverseStrip) ? 1 : 0;
  next.brightness   = constrain(extractJsonInt(body, "brightness", cfg.brightness), 15, 255);
  next.buzzerPin    = extractJsonInt(body, "buzzerPin", cfg.buzzerPin);
  next.endlessMode  = extractJsonInt(body, "endlessMode", cfg.endlessMode) ? 1 : 0;
  next.startLen     = constrain(extractJsonInt(body, "startLen", cfg.startLen), 4, 60);
  next.stepMs       = constrain(extractJsonInt(body, "stepMs", cfg.stepMs), 50, 5000);
  next.missPenalty  = constrain(extractJsonInt(body, "missPenalty", cfg.missPenalty), 0, 2);
  next.powerUps     = extractJsonInt(body, "powerUps", cfg.powerUps) ? 1 : 0;

  if (!isValidPin(next.ledPin)) {
    server.send(400, "application/json", "{\"ok\":false,\"err\":\"Invalid LED GPIO for this board\"}");
    return;
  }
  if (next.buzzerPin != -1 && (!isValidPin(next.buzzerPin) || next.buzzerPin == next.ledPin)) {
    server.send(400, "application/json", "{\"ok\":false,\"err\":\"Buzzer GPIO conflict\"}");
    return;
  }

  // Parse colors array objects
  int cArrIdx = body.indexOf("\"colors\":[");
  if (cArrIdx >= 0) {
    int pos = cArrIdx;
    for (int i = 0; i < MAX_COLORS; i++) {
      int objStart = body.indexOf('{', pos);
      int objEnd   = body.indexOf('}', objStart);
      if (objStart < 0 || objEnd < 0) break;
      String sub = body.substring(objStart, objEnd + 1);
      String nm  = extractJsonStr(sub, "name", next.colors[i].name);
      String hx  = extractJsonStr(sub, "hex", "#0066FF");
      int pn     = extractJsonInt(sub, "pin", next.colors[i].pin);
      strncpy(next.colors[i].name, nm.c_str(), sizeof(next.colors[i].name) - 1);
      next.colors[i].name[sizeof(next.colors[i].name) - 1] = '\0';
      next.colors[i].rgb = parseHexColor(hx);
      next.colors[i].pin = (int8_t)pn;
      pos = objEnd + 1;
    }
  }

  // Validate zero GPIO conflicts across active buttons, LED strip, and buzzer
  for (int i = 0; i < next.numColors; i++) {
    int p = next.colors[i].pin;
    if (!isValidButtonPin(p) || p == next.ledPin || (next.buzzerPin >= 0 && p == next.buzzerPin)) {
      server.send(400, "application/json", "{\"ok\":false,\"err\":\"Invalid button GPIO or conflict with LED/Buzzer\"}");
      return;
    }
    for (int j = 0; j < i; j++) {
      if (next.colors[j].pin == p) {
        server.send(400, "application/json", "{\"ok\":false,\"err\":\"Duplicate Button GPIO selected\"}");
        return;
      }
    }
  }

  cfg = next;
  saveConfigToNVS();
  applyHardwareConfig();
  recalcLiveStepMs();
  // Ensure any active snake segments strictly use the user's active 0..(numColors-1) button colors
  for (int i = 0; i < snakeLen; i++) {
    if (snake[i].colorIdx >= cfg.numColors) {
      snake[i].colorIdx = snake[i].colorIdx % cfg.numColors;
    }
  }
  if (gameState == STATE_PLAYING && headPos >= cfg.ledCount) {
    headPos = cfg.ledCount - 3;
  }
  enqueueTone(784, 60);
  enqueueTone(1047, 90);
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleGetStatus() {
  static const char* stNames[] = {"IDLE", "READY...", "PLAYING", "WAVE CLEAR!", "GAME OVER", "LED TEST"};
  String ipStr = SmartWiFi.isWiFiConnected() ? SmartWiFi.getIP() : String("Offline");

  String j = "{";
  j += "\"state\":\"" + String(stNames[gameState]) + "\",";
  j += "\"wave\":" + String(waveNum) + ",";
  j += "\"endless\":" + String(cfg.endlessMode) + ",";
  j += "\"score\":" + String(score) + ",";
  j += "\"best\":" + String(bestScore) + ",";
  j += "\"left\":" + String(snakeLen) + ",";
  j += "\"ev\":\"" + String(lastEventType) + "\",";
  j += "\"es\":" + String(lastEventSeq) + ",";
  j += "\"ip\":\"" + ipStr + "\",";
  j += "\"ssid\":\"" + SmartWiFi.getSSID() + "\",";
  j += "\"rssi\":" + String(SmartWiFi.getRSSI()) + ",";
  j += "\"wifiState\":\"" + SmartWiFi.getStateString() + "\",";
  j += "\"uptime\":\"" + SmartWiFi.getUptime() + "\",";
  j += "\"hostname\":\"" + SmartWiFi.getHostname() + "\",";
  j += "\"mac\":\"" + SmartWiFi.getMAC() + "\",";
  j += "\"reconnects\":" + String(SmartWiFi.getReconnectCount()) + ",";

  j += "\"btns\":[";
  for (int i = 0; i < cfg.numColors; i++) {
    if (i > 0) j += ",";
    j += btnState[i].stablePressed ? "1" : "0";
  }
  j += "],\"strip\":[";
  int dispCount = min<int>(cfg.ledCount, 48);
  for (int i = 0; i < dispCount; i++) {
    if (i > 0) j += ",";
    int srcIdx = (i * cfg.ledCount) / dispCount;
    int physIdx = cfg.reverseStrip ? (cfg.ledCount - 1 - srcIdx) : srcIdx;
    uint32_t c = frameBuf[physIdx];
    j += "\"" + (c ? hexColorString(c) : String("#181e2e")) + "\"";
  }
  j += "]}";
  server.send(200, "application/json", j);
}

void handleCmd() {
  String act = server.arg("a");
  Serial.printf("[WebCmd] a=%s c=%s state=%d\n", act.c_str(), server.arg("c").c_str(), (int)gameState);
  if (act == "start") {
    startNewGame();
  } else if (act == "test") {
    shotCount = 0;
    gameState = STATE_TEST_STRIP;
    testUntil = millis() + 4500;
  } else if (act == "press") {
    int c = server.arg("c").toInt();
    handleColorButtonPress((uint8_t)constrain(c, 0, cfg.numColors - 1));
  } else if (act == "flash") {
    customFlashRgb = parseHexColor(server.arg("hex"));
    customFlashUntil = millis() + 800;
  } else if (act == "factory") {
    setFactoryDefaults();
    saveConfigToNVS();
    applyHardwareConfig();
    gameState = STATE_IDLE;
  } else if (act == "wifiportal") {
    server.send(200, "application/json", "{\"ok\":true}");
    delay(250);
    SmartWiFi.openPortal();
    return;
  } else if (act == "factoryall") {
    setFactoryDefaults();
    saveConfigToNVS();
    server.send(200, "application/json", "{\"ok\":true}");
    delay(250);
    SmartWiFi.factoryReset();
    return;
  } else if (act == "reboot") {
    server.send(200, "application/json", "{\"ok\":true}");
    delay(200);
    ESP.restart();
    return;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

// --------------------- SmartIoT-WiFiManager + Game WebServer Setup ---------------------
void setupAppRoutes() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/config", HTTP_GET, handleGetConfig);
  server.on("/api/config", HTTP_POST, handlePostConfig);
  server.on("/api/status", HTTP_GET, handleGetStatus);
  server.on("/api/cmd",    HTTP_ANY, handleCmd);

  // Browser OTA Firmware Upgrade
  server.on("/api/ota", HTTP_POST, []() {
    server.sendHeader("Connection", "close");
    server.send(200, "text/plain", Update.hasError() ? "OTA FAILED" : "OTA OK! Rebooting...");
    delay(300);
    ESP.restart();
  }, []() {
    HTTPUpload& up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
#if defined(ESP8266)
      uint32_t maxSketchSpace = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
      Update.begin(maxSketchSpace);
#else
      Update.begin(UPDATE_SIZE_UNKNOWN);
#endif
    } else if (up.status == UPLOAD_FILE_WRITE) {
      Update.write(up.buf, up.currentSize);
    } else if (up.status == UPLOAD_FILE_END) {
      Update.end(true);
    }
  });

  server.onNotFound([]() {
    server.sendHeader("Location", "/", true);
    server.send(302, "text/plain", "");
  });
}

void setupWiFiAndPortal() {
  setupAppRoutes();

  // Configure SmartIoT-WiFiManager (non-blocking dual-WiFi + Static IP + Captive Portal + mDNS)
  SmartWiFi.setHostname("ledsnake");
  SmartWiFi.enableMDNS(true);

  // Coordinate Port 80 cleanly between SmartIoT-WiFiManager Portal and Game WebServer
  SmartWiFi.onConnect([]() {
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    // Ensure ESP32-C3 RF power & Sleep OFF are active, then restart mDNS so
    // multicast UDP 5353 packets are never missed by modem sleep!
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    WiFi.setSleep(false);
    MDNS.end();
    if (MDNS.begin(SmartWiFi.getHostname().c_str())) {
      MDNS.addService("http", "tcp", 80);
    }
#endif
    Serial.print("[App] WiFi Connected! Open http://");
    Serial.print(SmartWiFi.getIP());
    Serial.print(" or http://");
    Serial.print(SmartWiFi.getHostname());
    Serial.println(".local");
    server.begin();
    appServerRunning = true;
  });

  SmartWiFi.onDisconnect([]() {
    Serial.println("[App] WiFi disconnected — stopping Game WebServer");
    server.stop();
    appServerRunning = false;
  });

  SmartWiFi.onPortalStart([]() {
    Serial.println("[App] SmartIoT WiFi Portal active — releasing Port 80");
    server.stop();
    appServerRunning = false;
  });

  SmartWiFi.onPortalStop([]() {
    if (SmartWiFi.isWiFiConnected()) {
      Serial.println("[App] SmartIoT WiFi Portal stopped — reclaiming Port 80");
      server.begin();
      appServerRunning = true;
    }
  });

  SmartWiFi.begin();
}

void updateWiFiService() {
  SmartWiFi.loop();

#if defined(CONFIG_IDF_TARGET_ESP32C3)
  // ESP32-C3 SuperMini RF Fix:
  // SuperMini's tiny ceramic antenna + power rail drops out at default 19.5 dBm,
  // making the SoftAP hotspot invisible on phones/PCs. Setting 8.5 dBm right after
  // SmartWiFi starts SoftAP or STA fixes visibility & stability immediately!
  static SmartWiFiState lastWifiState = WIFI_UNINITIALISED;
  SmartWiFiState curWifiState = SmartWiFi.getState();
  if (curWifiState != lastWifiState) {
    lastWifiState = curWifiState;
    if (curWifiState == WIFI_PORTAL ||
        curWifiState == WIFI_CONNECT_LAST ||
        curWifiState == WIFI_CONNECT_PRIMARY ||
        curWifiState == WIFI_CONNECT_BACKUP ||
        curWifiState == WIFI_CONNECTED) {
      WiFi.setTxPower(WIFI_POWER_8_5dBm);
      WiFi.setSleep(false);
      Serial.println("[ESP32-C3] WiFi TX Power set to 8.5 dBm (SuperMini RF fix)");
    }
  }
#endif

  if (appServerRunning && SmartWiFi.isWiFiConnected() && !SmartWiFi.isPortalActive()) {
    server.handleClient();
  }
}

#if ENABLE_BLE
void setupBLE() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 4
  BTStatus st = BLE.begin("LEDSnake-BLE");
  if (!st) {
    Serial.printf("[BLE] Init failed: %s\n", st.toString());
    return;
  }
  BLE.setMTU(256);

  bleServer = BLE.createServer();
  bleServer.onConnect([](BLEServer &s, const BLEConnInfo &conn) {
    bleConnected = true;
  });
  bleServer.onDisconnect([](BLEServer &s, const BLEConnInfo &conn, uint8_t reason) {
    bleConnected = false;
  });

  BLEService svc = bleServer.createService(BLEUUID(BLE_SVC_UUID));
  bleTxChar = svc.createCharacteristic(
    BLEUUID(BLE_TX_UUID),
    BLEProperty::Notify,
    BLEPermission::None
  );

  BLECharacteristic rxChar = svc.createCharacteristic(
    BLEUUID(BLE_RX_UUID),
    BLEProperty::Write | BLEProperty::WriteNR,
    BLEPermission::WriteOpen
  );
  rxChar.onWrite([](BLECharacteristic &c, const BLEConnInfo &conn) {
    String val = c.getStringValue();
    val.trim();
    if (val.length() > 0) {
      portENTER_CRITICAL(&bleMux);
      blePendingCmd = val;
      portEXIT_CRITICAL(&bleMux);
    }
  });

  bleServer.start();
  BLEAdvertising adv = BLE.getAdvertising();
  adv.addServiceUUID(BLEUUID(BLE_SVC_UUID));
  adv.setScanResponse(true);
  adv.start();
  Serial.println("[BLE] Advertising as LEDSnake-BLE");
#else
  BLEDevice::init("LEDSnake-BLE");
  BLEDevice::setMTU(256);
  pBleServer = BLEDevice::createServer();
  pBleServer->setCallbacks(new SnakeBleServerCallbacks());

  BLEService* pSvc = pBleServer->createService(BLE_SVC_UUID);
  pBleTxChar = pSvc->createCharacteristic(BLE_TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  pBleTxChar->addDescriptor(new BLE2902());

  BLECharacteristic* pRxChar = pSvc->createCharacteristic(
    BLE_RX_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
  );
  pRxChar->setCallbacks(new SnakeBleRxCallbacks());

  pSvc->start();
  BLEAdvertising* pAdv = BLEDevice::getAdvertising();
  pAdv->addServiceUUID(BLE_SVC_UUID);
  pAdv->setScanResponse(true);
  pAdv->setMinPreferred(0x06);
  BLEDevice::startAdvertising();
  Serial.println("[BLE] Advertising as LEDSnake-BLE");
#endif
}

void bleSendText(const String& payload) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 4
  if (!bleConnected || !bleTxChar) return;
  bleTxChar.setValue(payload);
  bleTxChar.notify();
#else
  if (!bleConnected || !pBleTxChar) return;
  pBleTxChar->setValue(payload.c_str());
  pBleTxChar->notify();
#endif
}

void bleSendConfig() {
  String j = "CFG:{\"n\":" + String(cfg.numColors) +
             ",\"lc\":" + String(cfg.ledCount) +
             ",\"br\":" + String(cfg.brightness) +
             ",\"rv\":" + String(cfg.reverseStrip) +
             ",\"em\":" + String(cfg.endlessMode) +
             ",\"sl\":" + String(cfg.startLen) +
             ",\"sm\":" + String(cfg.stepMs) +
             ",\"mp\":" + String(cfg.missPenalty) +
             ",\"pu\":" + String(cfg.powerUps) +
             ",\"c\":[";
  for (int i = 0; i < MAX_COLORS; i++) {
    if (i > 0) j += ",";
    j += "{\"n\":\"" + String(cfg.colors[i].name) + "\",\"h\":\"" + hexColorString(cfg.colors[i].rgb) + "\"}";
  }
  j += "]}";
  bleSendText(j);
}

void updateBLEService() {
  if (bleConnected && !bleOldConnected) {
    bleOldConnected = true;
    Serial.println("[BLE] Android App connected!");
    bleSendConfig();
  }
  if (!bleConnected && bleOldConnected) {
    bleOldConnected = false;
    Serial.println("[BLE] Disconnected — restarting advertising");
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 4
    BLE.startAdvertising();
#else
    BLEDevice::startAdvertising();
#endif
  }

  String cmd = "";
  portENTER_CRITICAL(&bleMux);
  if (blePendingCmd.length() > 0) {
    cmd = blePendingCmd;
    blePendingCmd = "";
  }
  portEXIT_CRITICAL(&bleMux);

  if (cmd.length() > 0) {
    Serial.printf("[BLE] Cmd: %s\n", cmd.c_str());
    if (cmd.startsWith("P:")) {
      int c = cmd.substring(2).toInt();
      handleColorButtonPress((uint8_t)constrain(c, 0, cfg.numColors - 1));
    } else if (cmd == "START") {
      startNewGame();
    } else if (cmd == "TEST") {
      shotCount = 0;
      gameState = STATE_TEST_STRIP;
      testUntil = millis() + 4500;
    } else if (cmd.startsWith("FLASH:")) {
      customFlashRgb = parseHexColor(cmd.substring(6));
      customFlashUntil = millis() + 800;
    } else if (cmd == "CFG") {
      bleSendConfig();
    } else if (cmd.startsWith("SET:")) {
      String body = cmd.substring(4);
      cfg.numColors    = constrain(extractJsonInt(body, "n", cfg.numColors), 3, 5);
      cfg.ledCount     = constrain(extractJsonInt(body, "lc", cfg.ledCount), 10, MAX_STRIP_LEDS);
      cfg.brightness   = constrain(extractJsonInt(body, "br", cfg.brightness), 15, 255);
      cfg.reverseStrip = extractJsonInt(body, "rv", cfg.reverseStrip) ? 1 : 0;
      cfg.endlessMode  = extractJsonInt(body, "em", cfg.endlessMode) ? 1 : 0;
      cfg.startLen     = constrain(extractJsonInt(body, "sl", cfg.startLen), 4, 60);
      cfg.stepMs       = constrain(extractJsonInt(body, "sm", cfg.stepMs), 50, 5000);
      cfg.missPenalty  = constrain(extractJsonInt(body, "mp", cfg.missPenalty), 0, 2);
      cfg.powerUps     = extractJsonInt(body, "pu", cfg.powerUps) ? 1 : 0;
      int cArr = body.indexOf("\"c\":[");
      if (cArr >= 0) {
        int pos = cArr;
        for (int i = 0; i < MAX_COLORS; i++) {
          int s = body.indexOf('{', pos), e = body.indexOf('}', s);
          if (s < 0 || e < 0) break;
          String sub = body.substring(s, e + 1);
          String nm = extractJsonStr(sub, "n", cfg.colors[i].name);
          String hx = extractJsonStr(sub, "h", hexColorString(cfg.colors[i].rgb).c_str());
          strncpy(cfg.colors[i].name, nm.c_str(), sizeof(cfg.colors[i].name) - 1);
          cfg.colors[i].name[sizeof(cfg.colors[i].name) - 1] = '\0';
          cfg.colors[i].rgb = parseHexColor(hx);
          pos = e + 1;
        }
      }
      saveConfigToNVS();
      applyHardwareConfig();
      recalcLiveStepMs();
      for (int i = 0; i < snakeLen; i++) {
        if (snake[i].colorIdx >= cfg.numColors) snake[i].colorIdx %= cfg.numColors;
      }
      enqueueTone(784, 60);
      enqueueTone(1047, 80);
      bleSendConfig();
    }
  }

  uint32_t now = millis();
  if (bleConnected && (now - lastBleNotifyMs >= 160)) {
    lastBleNotifyMs = now;
    static const char* stNames[] = {"IDLE", "READY", "PLAYING", "CLEAR", "OVER", "TEST"};
    String st = "ST:{\"s\":\"" + String(stNames[gameState]) +
                "\",\"w\":" + String(waveNum) +
                ",\"sc\":" + String(score) +
                ",\"bs\":" + String(bestScore) +
                ",\"lf\":" + String(snakeLen) +
                ",\"em\":" + String(cfg.endlessMode) +
                ",\"ev\":\"" + String(lastEventType) +
                "\",\"es\":" + String(lastEventSeq) +
                ",\"st\":\"";
    int disp = min<int>(cfg.ledCount, 24);
    for (int i = 0; i < disp; i++) {
      int srcIdx = (i * cfg.ledCount) / disp;
      int physIdx = cfg.reverseStrip ? (cfg.ledCount - 1 - srcIdx) : srcIdx;
      uint32_t c = frameBuf[physIdx];
      char hx[7];
      snprintf(hx, sizeof(hx), "%06X", (unsigned)(c & 0xFFFFFF));
      st += hx;
    }
    st += "\"}";
    bleSendText(st);
  }
}
#endif

// --------------------- Arduino Entry Points ---------------------
void setup() {
  Serial.begin(115200);
#if defined(ESP8266)
  randomSeed(ESP.random());
#else
  randomSeed(esp_random());
#endif

  loadConfigFromNVS();
  applyHardwareConfig();
  setupWiFiAndPortal();
#if ENABLE_BLE
  setupBLE();
#endif

  Serial.println("==============================================");
#if defined(ESP8266)
  Serial.println(" LED Snake Rope — ESP8266 D1 Mini Ready!");
#else
  Serial.println(" LED Snake Rope — ESP32-C3 Controller Ready!");
#endif
  Serial.println(" WiFi Manager : SmartIoT-WiFiManager");
  Serial.println(" mDNS URL     : http://ledsnake.local");
#if ENABLE_BLE
  Serial.println(" BLE Name     : LEDSnake-BLE");
#endif
  Serial.println("==============================================");
}

uint32_t lastRenderMs = 0;

void loop() {
  pollPhysicalButtons();
  updateGameTick();
  updateBuzzer();
  updateWiFiService();
#if ENABLE_BLE
  updateBLEService();
#endif

  // Smooth physical WS2812B LED strip refresh (~50 FPS on ESP8266 for WiFi headroom, ~100 FPS on ESP32)
#if defined(ESP8266)
  constexpr uint32_t RENDER_INTERVAL_MS = 20;
#else
  constexpr uint32_t RENDER_INTERVAL_MS = 10;
#endif
  uint32_t now = millis();
  if (now - lastRenderMs >= RENDER_INTERVAL_MS) {
    lastRenderMs = now;
    renderStripFrame();
  }
}
