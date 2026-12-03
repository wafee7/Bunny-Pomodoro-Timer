/*
 * Bunny Pomodoro & Table Clock for ES3C28P (ESP32-S3 2.8" IPS Touch)
 * ------------------------------------------------------------------
 * Hardware: ES3C28P (ESP32-S3, ILI9341 320x240 SPI TFT, FT6336 I2C Touch)
 *
 * Features:
 *  1. Table Clock (12h/24h, Date, WiFi NTP sync + offline millis fallback)
 *  2. Pomodoro Timer (25m Focus / 5m Break / 15m Long Break + cycle count)
 *  3. Stopwatch (Start / Pause / Reset)
 *  4. AI Q&A ("ASK" tab) with OpenRouter free model + On-Screen Touch Keyboard
 *  5. Interactive Cute Pixel Bunny (blinks, twitches ears, focus/sleep/happy
 *     moods, tap the bunny to pet it for hearts & reactions!)
 *  6. Cozy Dark / Pastel Light theme toggle + Backlight brightness control
 *
 * Required Library:
 *  - TFT_eSPI (ILI9341: MOSI=11, SCLK=12, MISO=13, CS=10, DC=46, RST=-1, BL=45)
 */

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include <TFT_eSPI.h>

// ===================== USER CONFIGURATION =====================
const char* WIFI_SSID     = "Salim";
const char* WIFI_PASSWORD = "physics1st2nd";

// OpenRouter AI Q&A (Free model router)
const char* OPENROUTER_API_KEY = "my api key";
const char* OPENROUTER_MODEL   = "openrouter/free";

// Timezone offset in seconds (e.g. UTC+6 = 6 * 3600 = 21600)
const long  GMT_OFFSET_SEC      = 6 * 3600;
const int   DAYLIGHT_OFFSET_SEC = 0;

// Fallback initial time if WiFi is not connected (24h format)
const int INIT_HOUR = 21;
const int INIT_MIN  = 30;
const int INIT_SEC  = 0;

// ===================== ES3C28P HARDWARE PINS =====================
#define TFT_BL_PIN   45
#define TOUCH_SDA    16
#define TOUCH_SCL    15
#define TOUCH_INT    17
#define TOUCH_RST    18
#define FT6336_ADDR  0x38

// ===================== DISPLAY & SPRITE =====================
TFT_eSPI tft = TFT_eSPI();
TFT_eSprite bunnySpr = TFT_eSprite(&tft);

// ===================== COLOR THEMES =====================
struct Theme {
  uint16_t bg;
  uint16_t card;
  uint16_t accent;
  uint16_t accent2;
  uint16_t text;
  uint16_t subtext;
  uint16_t btnBg;
  uint16_t btnText;
};

const Theme THEME_DARK = {
  0x10A3, // Deep cozy navy-charcoal
  0x18E5, // Card surface
  0xFD79, // Soft pastel pink
  0x867D, // Soft sky blue
  0xFFFF, // White text
  0xAD55, // Muted lavender-gray
  0x2968, // Button bg
  0xFFFF  // Button text
};

const Theme THEME_LIGHT = {
  0xFFBC, // Warm cream
  0xFFFF, // White card
  0xF413, // Strawberry pink
  0x5D9B, // Mint-sky blue
  0x2945, // Dark cocoa text
  0x7BCF, // Soft gray-brown
  0xF6F8, // Soft blush button
  0x2945  // Dark cocoa button text
};

bool darkMode = true;
Theme curTheme = THEME_DARK;

// ===================== APP STATE =====================
enum AppMode { MODE_CLOCK = 0, MODE_POMO = 1, MODE_STOPWATCH = 2, MODE_ASK = 3 };
AppMode currentMode = MODE_CLOCK;

// Q&A + On-Screen Keyboard state
bool askKeyboardOpen = false;
bool kbSymMode = false;
String askInput = "";
String askQuestion = "Tap TYPE to ask!";
String askAnswer = "Ask me anything about study, math, or science!";
int askScrollLine = 0;

bool is24Hour = false;
uint8_t brightnessLevels[] = {60, 140, 220, 255};
uint8_t brightnessIdx = 2;

// Time tracking
bool wifiSynced = false;
unsigned long lastSecTick = 0;
int curHour = INIT_HOUR, curMin = INIT_MIN, curSec = INIT_SEC;
int curDay = 3, curMonth = 12, curYear = 2026, curWday = 4; // Thu Dec 3, 2026

// Pomodoro state
enum PomoPhase { POMO_FOCUS, POMO_SHORT_BREAK, POMO_LONG_BREAK };
PomoPhase pomoPhase = POMO_FOCUS;
bool pomoRunning = false;
int pomoSecondsLeft = 25 * 60;
int pomoCompleted = 0;
unsigned long lastPomoTick = 0;

// Stopwatch state
bool swRunning = false;
unsigned long swElapsedMs = 0;
unsigned long swLastUpdate = 0;

// Bunny animation & interaction state
enum BunnyMood { BUNNY_IDLE, BUNNY_BLINK, BUNNY_HAPPY, BUNNY_FOCUS, BUNNY_SLEEP };
BunnyMood bunnyMood = BUNNY_IDLE;
unsigned long lastBlinkMs = 0;
unsigned long lastFrameMs = 0;
unsigned long happyUntilMs = 0;
int bunnyFrame = 0;
int heartYOffset = 0;
bool showHeart = false;
String bunnyMessage = "Hi! Tap me!";
unsigned long msgUntilMs = 0;

// Touch debounce
unsigned long lastTouchMs = 0;
bool needFullRedraw = true;

// ===================== PIXEL ART BUNNY (16x16) =====================
// Palette codes:
// 0 = transparent, 1 = outline (dark brown), 2 = fur (white),
// 3 = inner ear / blush (pink), 4 = eyes (dark), 5 = nose/mouth (coral)
const uint8_t BUNNY_BASE[16][16] = {
  {0,0,0,1,1,0,0,0,0,0,0,1,1,0,0,0},
  {0,0,1,2,2,1,0,0,0,0,1,2,2,1,0,0},
  {0,0,1,2,3,1,0,0,0,0,1,3,2,1,0,0},
  {0,0,1,2,3,1,0,0,0,0,1,3,2,1,0,0},
  {0,0,1,2,2,1,1,1,1,1,1,2,2,1,0,0},
  {0,1,2,2,2,2,2,2,2,2,2,2,2,2,1,0},
  {1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1},
  {1,2,2,4,4,2,2,2,2,2,2,4,4,2,2,1},
  {1,2,2,4,4,2,2,5,5,2,2,4,4,2,2,1},
  {1,2,3,3,2,2,2,2,2,2,2,2,3,3,2,1},
  {0,1,2,2,2,2,2,2,2,2,2,2,2,2,1,0},
  {0,0,1,1,2,2,2,2,2,2,2,2,1,1,0,0},
  {0,0,1,2,2,2,2,3,3,2,2,2,2,1,0,0},
  {0,0,1,2,2,2,2,2,2,2,2,2,2,1,0,0},
  {0,0,0,1,2,2,1,1,1,1,2,2,1,0,0,0},
  {0,0,0,0,1,1,0,0,0,0,1,1,0,0,0,0}
};

// Pixel Heart (7x6)
const uint8_t PIXEL_HEART[6][7] = {
  {0,1,1,0,1,1,0},
  {1,1,1,1,1,1,1},
  {1,1,1,1,1,1,1},
  {0,1,1,1,1,1,0},
  {0,0,1,1,1,0,0},
  {0,0,0,1,0,0,0}
};

// ===================== FT6336 CAPACITIVE TOUCH =====================
void initTouch() {
  pinMode(TOUCH_RST, OUTPUT);
  digitalWrite(TOUCH_RST, LOW);
  delay(15);
  digitalWrite(TOUCH_RST, HIGH);
  delay(300);
  Wire.begin(TOUCH_SDA, TOUCH_SCL);
}

bool readTouch(int16_t &x, int16_t &y) {
  Wire.beginTransmission(FT6336_ADDR);
  Wire.write(0x02); // TD_STATUS
  if (Wire.endTransmission() != 0) return false;

  Wire.requestFrom(FT6336_ADDR, 5);
  if (Wire.available() < 5) return false;

  uint8_t touches = Wire.read() & 0x0F;
  uint8_t xh = Wire.read();
  uint8_t xl = Wire.read();
  uint8_t yh = Wire.read();
  uint8_t yl = Wire.read();

  if (touches == 0 || touches > 2) return false;

  int16_t rawX = ((xh & 0x0F) << 8) | xl;
  int16_t rawY = ((yh & 0x0F) << 8) | yl;

  // Map portrait FT6336 (240x320) to landscape TFT rotation(1) (320x240)
  x = rawY;
  y = 240 - rawX;

  x = constrain(x, 0, 319);
  y = constrain(y, 0, 239);
  return true;
}

// ===================== BACKLIGHT HELPER =====================
void applyBrightness() {
  analogWrite(TFT_BL_PIN, brightnessLevels[brightnessIdx]);
}

// ===================== TIME & NTP =====================
void initTimeSync() {
  if (String(WIFI_SSID) == "YOUR_WIFI_SSID") {
    wifiSynced = false;
    return;
  }
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 4000) {
    delay(100);
  }
  if (WiFi.status() == WL_CONNECTED) {
    configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, "pool.ntp.org", "time.nist.gov");
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 3000)) {
      wifiSynced = true;
    }
  }
}

void updateClock() {
  if (wifiSynced) {
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 10)) {
      curHour  = timeinfo.tm_hour;
      curMin   = timeinfo.tm_min;
      curSec   = timeinfo.tm_sec;
      curDay   = timeinfo.tm_mday;
      curMonth = timeinfo.tm_mon + 1;
      curYear  = timeinfo.tm_year + 1900;
      curWday  = timeinfo.tm_wday;
      return;
    }
  }
  // Offline fallback using millis()
  if (millis() - lastSecTick >= 1000) {
    lastSecTick += 1000;
    curSec++;
    if (curSec >= 60) { curSec = 0; curMin++; }
    if (curMin >= 60) { curMin = 0; curHour++; }
    if (curHour >= 24) { curHour = 0; curDay++; curWday = (curWday + 1) % 7; }
  }
}

// ===================== DRAW PIXEL BUNNY =====================
void drawBunny() {
  const int scale = 5; // 16 * 5 = 80x80 px
  bunnySpr.fillSprite(curTheme.card);

  // Subtle bounce offset on frame
  int yBounce = (bunnyFrame % 2 == 1) ? 1 : 0;

  uint16_t outlineCol = 0x4182; // Warm dark brown
  uint16_t furCol     = 0xFFFF; // Pure white
  uint16_t pinkCol    = 0xFC98; // Cute pastel pink
  uint16_t eyeCol     = 0x2104; // Dark charcoal
  uint16_t noseCol    = 0xFBAE; // Coral pink

  for (int row = 0; row < 16; row++) {
    for (int col = 0; col < 16; col++) {
      uint8_t px = BUNNY_BASE[row][col];

      // Ear twitch on frame 1 (shift top of right ear slightly)
      if (bunnyFrame == 1 && row < 4 && col >= 10 && col <= 13) {
        if (col < 13) px = BUNNY_BASE[row][col + 1];
        else px = 0;
      }

      // Eye expressions at rows 7..8
      if ((row == 7 || row == 8) && ((col >= 3 && col <= 4) || (col >= 11 && col <= 12))) {
        if (bunnyMood == BUNNY_BLINK || bunnyMood == BUNNY_SLEEP) {
          px = (row == 8) ? 4 : 2; // Closed line
        } else if (bunnyMood == BUNNY_HAPPY) {
          // Happy ^ ^ eyes
          if (row == 7 && (col == 3 || col == 11)) px = 4;
          else if (row == 8 && (col == 4 || col == 12)) px = 4;
          else px = 2;
        }
      }

      // Extra blush when happy
      if (bunnyMood == BUNNY_HAPPY && row == 9 && (col == 2 || col == 3 || col == 12 || col == 13)) {
        px = 3;
      }

      if (px == 0) continue;
      uint16_t c = furCol;
      if (px == 1) c = outlineCol;
      else if (px == 3) c = pinkCol;
      else if (px == 4) c = eyeCol;
      else if (px == 5) c = noseCol;

      bunnySpr.fillRect(col * scale, row * scale + yBounce * 2, scale, scale, c);
    }
  }

  // Draw floating pixel heart if petted
  if (showHeart) {
    int hx = 56;
    int hy = 6 - heartYOffset;
    if (hy < 0) hy = 0;
    for (int r = 0; r < 6; r++) {
      for (int c = 0; c < 7; c++) {
        if (PIXEL_HEART[r][c]) {
          bunnySpr.fillRect(hx + c * 3, hy + r * 3, 3, 3, 0xF98C);
        }
      }
    }
  }

  // Sleepy Zzz
  if (bunnyMood == BUNNY_SLEEP) {
    bunnySpr.setTextColor(curTheme.accent2, curTheme.card);
    bunnySpr.setTextSize(1);
    bunnySpr.drawString(bunnyFrame % 2 == 0 ? "zZ" : "Zz", 64, 2);
  }

  bunnySpr.pushSprite(18, 56);
}

// ===================== UI DRAWING =====================
void drawTopBar() {
  tft.fillRect(0, 0, 320, 32, curTheme.card);
  tft.drawFastHLine(0, 32, 320, curTheme.btnBg);

  // Title + WiFi indicator
  tft.setTextColor(curTheme.accent, curTheme.card);
  tft.setTextSize(2);
  tft.setCursor(10, 8);
  tft.print("BunnyClock");

  // WiFi dot
  uint16_t dotCol = wifiSynced ? 0x2E8B : 0xFBE0;
  tft.fillCircle(142, 16, 4, dotCol);

  // Theme toggle button (x: 200..255)
  tft.fillRoundRect(202, 4, 52, 24, 6, curTheme.btnBg);
  tft.setTextColor(curTheme.btnText, curTheme.btnBg);
  tft.setTextSize(1);
  tft.setCursor(212, 12);
  tft.print(darkMode ? "DARK" : "LITE");

  // Brightness button (x: 260..312)
  tft.fillRoundRect(260, 4, 52, 24, 6, curTheme.btnBg);
  tft.setCursor(268, 12);
  tft.printf("BL:%d", brightnessIdx + 1);
}

void drawBottomTabs() {
  const char* labels[4] = {"CLOCK", "POMO", "TIMER", "ASK"};
  int tabW = 73;
  for (int i = 0; i < 4; i++) {
    int x = 6 + i * 78;
    bool active = ((int)currentMode == i);
    uint16_t bg = active ? curTheme.accent : curTheme.btnBg;
    uint16_t fg = active ? 0x10A3 : curTheme.btnText;
    tft.fillRoundRect(x, 202, tabW, 32, 8, bg);
    tft.setTextColor(fg, bg);
    tft.setTextSize(2);
    int tx = x + (tabW - strlen(labels[i]) * 12) / 2;
    tft.setCursor(tx, 210);
    tft.print(labels[i]);
  }
}

// ===================== OPENROUTER Q&A + KEYBOARD =====================
String jsonEscape(const String &s) {
  String out = "";
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"') out += "\\\"";
    else if (c == '\\') out += "\\\\";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') continue;
    else out += c;
  }
  return out;
}

String extractOpenRouterContent(const String &json) {
  int msgIdx = json.indexOf("\"message\"");
  if (msgIdx < 0) msgIdx = 0;
  int keyIdx = json.indexOf("\"content\"", msgIdx);
  if (keyIdx < 0) return "No answer in response.";
  int colonIdx = json.indexOf(':', keyIdx + 9);
  int startQuote = json.indexOf('"', colonIdx + 1);
  if (startQuote < 0) return "Parse error.";

  String out = "";
  bool escaped = false;
  for (size_t i = startQuote + 1; i < json.length(); i++) {
    char c = json[i];
    if (escaped) {
      if (c == 'n') out += ' ';
      else if (c == 't') out += ' ';
      else if (c == '"' || c == '\\' || c == '/') out += c;
      escaped = false;
    } else {
      if (c == '\\') escaped = true;
      else if (c == '"') break;
      else out += c;
    }
  }
  out.trim();
  return out.length() ? out : "Empty response.";
}

void askOpenRouter(const String &question) {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 4000) delay(100);
  }
  if (WiFi.status() != WL_CONNECTED) {
    askAnswer = "WiFi not connected! Check SSID/password.";
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  if (!http.begin(client, "https://openrouter.ai/api/v1/chat/completions")) {
    askAnswer = "HTTPS init failed.";
    return;
  }
  http.setTimeout(15000);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", String("Bearer ") + OPENROUTER_API_KEY);
  http.addHeader("HTTP-Referer", "https://github.com/wafee7/Bunny-Pomodoro-Timer");
  http.addHeader("X-Title", "Bunny-Pomodoro-Timer");

  String payload = "{\"model\":\"";
  payload += OPENROUTER_MODEL;
  payload += "\",\"max_tokens\":160,\"messages\":[{\"role\":\"system\",\"content\":\"You are a cute study buddy bunny on a 2.8 inch desk clock. Reply in plain text without markdown, under 40 words.\"},{\"role\":\"user\",\"content\":\"";
  payload += jsonEscape(question);
  payload += "\"}]}";

  int code = http.POST(payload);
  if (code == 200) {
    String resp = http.getString();
    askAnswer = extractOpenRouterContent(resp);
  } else {
    askAnswer = "API error HTTP " + String(code);
  }
  http.end();
}

const char* KB_ROWS_ALPHA[3] = { "QWERTYUIOP", "ASDFGHJKL?", "ZXCVBNM" };
const char* KB_ROWS_SYM[3]   = { "1234567890", "+-*/=()!:,", "'\"@#$%&" };

void drawKeyboard() {
  tft.fillRect(0, 34, 320, 206, curTheme.bg);

  // Input box (y: 38..72)
  tft.fillRoundRect(6, 38, 250, 32, 6, curTheme.card);
  tft.drawRoundRect(6, 38, 250, 32, 6, curTheme.accent);
  tft.setTextColor(curTheme.text, curTheme.card);
  tft.setTextSize(1);
  String disp = askInput;
  if (disp.length() > 36) disp = disp.substring(disp.length() - 36);
  tft.setCursor(12, 50);
  tft.print(disp + "|");

  // Close [X] button (x: 262..314, y: 38..70)
  tft.fillRoundRect(262, 38, 52, 32, 6, curTheme.btnBg);
  tft.setTextColor(curTheme.btnText, curTheme.btnBg);
  tft.setTextSize(2);
  tft.setCursor(281, 46);
  tft.print("X");

  const char** rows = kbSymMode ? KB_ROWS_SYM : KB_ROWS_ALPHA;

  // Row 1 & Row 2: 10 keys each
  for (int r = 0; r < 2; r++) {
    int y = 76 + r * 40;
    for (int c = 0; c < 10; c++) {
      int x = 4 + c * 31;
      tft.fillRoundRect(x, y, 29, 36, 5, curTheme.card);
      tft.setTextColor(curTheme.text, curTheme.card);
      tft.setTextSize(2);
      tft.setCursor(x + 9, y + 10);
      tft.print(rows[r][c]);
    }
  }

  // Row 3: [123/ABC] + 7 chars + [DEL]
  int y3 = 156;
  tft.fillRoundRect(4, y3, 44, 36, 5, curTheme.btnBg);
  tft.setTextColor(curTheme.btnText, curTheme.btnBg);
  tft.setTextSize(1);
  tft.setCursor(14, y3 + 14);
  tft.print(kbSymMode ? "ABC" : "123");

  for (int c = 0; c < 7; c++) {
    int x = 51 + c * 31;
    tft.fillRoundRect(x, y3, 29, 36, 5, curTheme.card);
    tft.setTextColor(curTheme.text, curTheme.card);
    tft.setTextSize(2);
    tft.setCursor(x + 9, y3 + 10);
    tft.print(rows[2][c]);
  }

  tft.fillRoundRect(268, y3, 48, 36, 5, curTheme.btnBg);
  tft.setTextColor(curTheme.btnText, curTheme.btnBg);
  tft.setTextSize(1);
  tft.setCursor(282, y3 + 14);
  tft.print("DEL");

  // Row 4: [CLR] [SPACE] [.] [SEND]
  int y4 = 196;
  tft.fillRoundRect(4, y4, 52, 38, 5, curTheme.btnBg);
  tft.setTextColor(curTheme.btnText, curTheme.btnBg);
  tft.setTextSize(1);
  tft.setCursor(19, y4 + 15);
  tft.print("CLR");

  tft.fillRoundRect(60, y4, 146, 38, 5, curTheme.card);
  tft.setTextColor(curTheme.subtext, curTheme.card);
  tft.setCursor(116, y4 + 15);
  tft.print("SPACE");

  tft.fillRoundRect(210, y4, 32, 38, 5, curTheme.card);
  tft.setTextColor(curTheme.text, curTheme.card);
  tft.setTextSize(2);
  tft.setCursor(220, y4 + 11);
  tft.print(".");

  tft.fillRoundRect(246, y4, 70, 38, 5, curTheme.accent);
  tft.setTextColor(0x10A3, curTheme.accent);
  tft.setTextSize(2);
  tft.setCursor(257, y4 + 11);
  tft.print("SEND");
}

void drawBunnyCard() {
  tft.fillRoundRect(10, 42, 98, 150, 12, curTheme.card);
  drawBunny();

  // Speech / mood bubble
  tft.fillRect(14, 152, 90, 34, curTheme.card);
  tft.setTextColor(curTheme.subtext, curTheme.card);
  tft.setTextSize(1);
  tft.setCursor(16, 158);
  String msg = (millis() < msgUntilMs) ? bunnyMessage : "Tap to pet!";
  tft.print(msg.substring(0, 14));
  if (msg.length() > 14) {
    tft.setCursor(16, 170);
    tft.print(msg.substring(14, 28));
  }
}

void drawMainContent() {
  // Right panel card (x: 116..310, y: 42..192)
  if (needFullRedraw) {
    tft.fillRoundRect(116, 42, 196, 150, 12, curTheme.card);
  }

  const char* wdays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  const char* months[] = {"", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

  if (currentMode == MODE_CLOCK) {
    int dispH = curHour;
    const char* ampm = "";
    if (!is24Hour) {
      ampm = (curHour >= 12) ? "PM" : "AM";
      dispH = curHour % 12;
      if (dispH == 0) dispH = 12;
    }

    // Big time HH:MM
    char timeBuf[10];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", dispH, curMin);
    tft.setTextColor(curTheme.text, curTheme.card);
    tft.setTextSize(4);
    tft.setCursor(128, 62);
    tft.print(timeBuf);

    // Seconds + AM/PM
    tft.setTextColor(curTheme.accent, curTheme.card);
    tft.setTextSize(2);
    tft.setCursor(256, 62);
    tft.printf(":%02d", curSec);
    tft.setTextColor(curTheme.accent2, curTheme.card);
    tft.setCursor(256, 82);
    tft.print(is24Hour ? "24H" : ampm);

    // Date line
    tft.setTextColor(curTheme.subtext, curTheme.card);
    tft.setTextSize(2);
    tft.setCursor(128, 114);
    tft.printf("%s, %s %02d", wdays[curWday % 7], months[curMonth], curDay);

    // 12H/24H toggle button
    tft.fillRoundRect(128, 150, 170, 30, 8, curTheme.btnBg);
    tft.setTextColor(curTheme.btnText, curTheme.btnBg);
    tft.setTextSize(1);
    tft.setCursor(150, 161);
    tft.print(is24Hour ? "Switch to 12-Hour" : "Switch to 24-Hour");
  }
  else if (currentMode == MODE_POMO) {
    const char* phaseName = (pomoPhase == POMO_FOCUS) ? "FOCUS TIME" :
                            (pomoPhase == POMO_SHORT_BREAK) ? "SHORT BREAK" : "LONG BREAK";
    uint16_t phaseCol = (pomoPhase == POMO_FOCUS) ? curTheme.accent : curTheme.accent2;

    tft.fillRect(124, 50, 180, 20, curTheme.card);
    tft.setTextColor(phaseCol, curTheme.card);
    tft.setTextSize(2);
    tft.setCursor(132, 52);
    tft.print(phaseName);

    int m = pomoSecondsLeft / 60;
    int s = pomoSecondsLeft % 60;
    tft.setTextColor(curTheme.text, curTheme.card);
    tft.setTextSize(4);
    tft.setCursor(148, 80);
    tft.printf("%02d:%02d", m, s);

    tft.setTextColor(curTheme.subtext, curTheme.card);
    tft.setTextSize(1);
    tft.setCursor(132, 122);
    tft.printf("Completed Cycles: %d", pomoCompleted);

    // Start/Pause & Reset buttons
    tft.fillRoundRect(128, 146, 82, 34, 8, pomoRunning ? 0xFBE0 : curTheme.accent);
    tft.setTextColor(0x10A3, pomoRunning ? 0xFBE0 : curTheme.accent);
    tft.setTextSize(2);
    tft.setCursor(138, 155);
    tft.print(pomoRunning ? "PAUSE" : "START");

    tft.fillRoundRect(218, 146, 82, 34, 8, curTheme.btnBg);
    tft.setTextColor(curTheme.btnText, curTheme.btnBg);
    tft.setCursor(228, 155);
    tft.print("RESET");
  }
  else if (currentMode == MODE_STOPWATCH) {
    tft.setTextColor(curTheme.accent2, curTheme.card);
    tft.setTextSize(2);
    tft.setCursor(132, 52);
    tft.print("STOPWATCH");

    unsigned long totalSec = swElapsedMs / 1000;
    int m = (totalSec / 60) % 100;
    int s = totalSec % 60;
    int d = (swElapsedMs % 1000) / 100;

    tft.setTextColor(curTheme.text, curTheme.card);
    tft.setTextSize(4);
    tft.setCursor(132, 84);
    tft.printf("%02d:%02d.%d", m, s, d);

    tft.fillRoundRect(128, 146, 82, 34, 8, swRunning ? 0xFBE0 : curTheme.accent2);
    tft.setTextColor(0x10A3, swRunning ? 0xFBE0 : curTheme.accent2);
    tft.setTextSize(2);
    tft.setCursor(138, 155);
    tft.print(swRunning ? "PAUSE" : "START");

    tft.fillRoundRect(218, 146, 82, 34, 8, curTheme.btnBg);
    tft.setTextColor(curTheme.btnText, curTheme.btnBg);
    tft.setCursor(228, 155);
    tft.print("RESET");
  }
  else if (currentMode == MODE_ASK) {
    // Question header
    tft.setTextColor(curTheme.accent, curTheme.card);
    tft.setTextSize(1);
    tft.setCursor(124, 48);
    String qDisp = "Q: " + askQuestion;
    if (qDisp.length() > 30) qDisp = qDisp.substring(0, 27) + "...";
    tft.print(qDisp);
    tft.drawFastHLine(122, 60, 182, curTheme.btnBg);

    // Word-wrap answer into lines of ~29 chars
    String lines[24];
    int lineCount = 0;
    String rem = askAnswer;
    while (rem.length() > 0 && lineCount < 24) {
      if (rem.length() <= 29) {
        lines[lineCount++] = rem;
        break;
      }
      int splitAt = rem.lastIndexOf(' ', 29);
      if (splitAt <= 0) splitAt = 29;
      lines[lineCount++] = rem.substring(0, splitAt);
      rem = rem.substring(splitAt);
      rem.trim();
    }

    int maxVisible = 7;
    if (askScrollLine > lineCount - maxVisible) askScrollLine = max(0, lineCount - maxVisible);
    tft.setTextColor(curTheme.text, curTheme.card);
    tft.setTextSize(1);
    for (int i = 0; i < maxVisible && (i + askScrollLine) < lineCount; i++) {
      tft.setCursor(124, 66 + i * 11);
      tft.print(lines[i + askScrollLine]);
    }

    // Bottom buttons: [TYPE] [UP] [DN]
    tft.fillRoundRect(122, 152, 110, 32, 8, curTheme.accent);
    tft.setTextColor(0x10A3, curTheme.accent);
    tft.setTextSize(2);
    tft.setCursor(152, 160);
    tft.print("TYPE");

    tft.fillRoundRect(238, 152, 32, 32, 6, curTheme.btnBg);
    tft.setTextColor(curTheme.btnText, curTheme.btnBg);
    tft.setTextSize(1);
    tft.setCursor(248, 164);
    tft.print("^");

    tft.fillRoundRect(274, 152, 32, 32, 6, curTheme.btnBg);
    tft.setCursor(284, 164);
    tft.print("v");
  }

  needFullRedraw = false;
}

void redrawScreen() {
  tft.fillScreen(curTheme.bg);
  drawTopBar();
  if (askKeyboardOpen) {
    drawKeyboard();
    return;
  }
  needFullRedraw = true;
  drawBunnyCard();
  drawMainContent();
  drawBottomTabs();
}

// ===================== TOUCH HANDLER =====================
void handleKeyboardTouch(int16_t x, int16_t y) {
  // Close [X]
  if (y >= 38 && y <= 70 && x >= 262) {
    askKeyboardOpen = false;
    redrawScreen();
    return;
  }

  const char** rows = kbSymMode ? KB_ROWS_SYM : KB_ROWS_ALPHA;

  // Row 1 & Row 2
  for (int r = 0; r < 2; r++) {
    int ry = 76 + r * 40;
    if (y >= ry && y <= ry + 36) {
      int col = (x - 4) / 31;
      if (col >= 0 && col < 10 && askInput.length() < 120) {
        askInput += rows[r][col];
        drawKeyboard();
      }
      return;
    }
  }

  // Row 3
  if (y >= 156 && y <= 192) {
    if (x < 48) {
      kbSymMode = !kbSymMode;
      drawKeyboard();
    } else if (x >= 268) {
      if (askInput.length() > 0) {
        askInput.remove(askInput.length() - 1);
        drawKeyboard();
      }
    } else {
      int col = (x - 51) / 31;
      if (col >= 0 && col < 7 && askInput.length() < 120) {
        askInput += rows[2][col];
        drawKeyboard();
      }
    }
    return;
  }

  // Row 4
  if (y >= 196) {
    if (x < 56) {
      askInput = "";
      drawKeyboard();
    } else if (x >= 60 && x <= 206) {
      if (askInput.length() < 120) {
        askInput += ' ';
        drawKeyboard();
      }
    } else if (x >= 210 && x <= 242) {
      if (askInput.length() < 120) {
        askInput += '.';
        drawKeyboard();
      }
    } else if (x >= 246) {
      if (askInput.length() > 0) {
        askQuestion = askInput;
        askAnswer = "Bunny is thinking...";
        askScrollLine = 0;
        askKeyboardOpen = false;
        bunnyMessage = "Thinking...";
        msgUntilMs = millis() + 10000;
        redrawScreen();
        askOpenRouter(askQuestion);
        happyUntilMs = millis() + 2500;
        bunnyMessage = "Here you go!";
        msgUntilMs = millis() + 2500;
        redrawScreen();
      }
    }
  }
}

void handleTouch(int16_t x, int16_t y) {
  // 1. Top bar buttons
  if (y < 36) {
    if (x >= 202 && x <= 254) {
      darkMode = !darkMode;
      curTheme = darkMode ? THEME_DARK : THEME_LIGHT;
      redrawScreen();
      return;
    }
    if (x >= 260 && x <= 312) {
      brightnessIdx = (brightnessIdx + 1) % 4;
      applyBrightness();
      drawTopBar();
      return;
    }
  }

  if (askKeyboardOpen) {
    handleKeyboardTouch(x, y);
    return;
  }

  // 2. Bottom navigation tabs (4 tabs)
  if (y >= 198) {
    for (int i = 0; i < 4; i++) {
      int tx = 6 + i * 78;
      if (x >= tx && x <= tx + 73) {
        if ((int)currentMode != i) {
          currentMode = (AppMode)i;
          needFullRedraw = true;
          drawMainContent();
          drawBottomTabs();
        }
        return;
      }
    }
  }

  // 3. Pet the Bunny! (x: 10..108, y: 42..192)
  if (x >= 10 && x <= 108 && y >= 42 && y <= 192) {
    happyUntilMs = millis() + 2500;
    showHeart = true;
    heartYOffset = 0;
    const char* quotes[] = {"You got this!", "Hop! Keep going!", "Purr~ Happy!", "Stay hydrated!"};
    bunnyMessage = quotes[random(0, 4)];
    msgUntilMs = millis() + 2500;
    drawBunnyCard();
    return;
  }

  // 4. Right panel controls
  if (x >= 116 && x <= 312 && y >= 42 && y <= 192) {
    if (currentMode == MODE_CLOCK && y >= 145) {
      is24Hour = !is24Hour;
      needFullRedraw = true;
      drawMainContent();
    }
    else if (currentMode == MODE_POMO && y >= 142) {
      if (x >= 128 && x <= 210) {
        pomoRunning = !pomoRunning;
        lastPomoTick = millis();
        needFullRedraw = true;
        drawMainContent();
      } else if (x >= 218 && x <= 300) {
        pomoRunning = false;
        pomoPhase = POMO_FOCUS;
        pomoSecondsLeft = 25 * 60;
        needFullRedraw = true;
        drawMainContent();
      }
    }
    else if (currentMode == MODE_STOPWATCH && y >= 142) {
      if (x >= 128 && x <= 210) {
        swRunning = !swRunning;
        swLastUpdate = millis();
        needFullRedraw = true;
        drawMainContent();
      } else if (x >= 218 && x <= 300) {
        swRunning = false;
        swElapsedMs = 0;
        needFullRedraw = true;
        drawMainContent();
      }
    }
    else if (currentMode == MODE_ASK && y >= 148) {
      if (x >= 122 && x <= 232) {
        askKeyboardOpen = true;
        redrawScreen();
      } else if (x >= 238 && x <= 270) {
        if (askScrollLine > 0) {
          askScrollLine--;
          needFullRedraw = true;
          drawMainContent();
        }
      } else if (x >= 274 && x <= 306) {
        askScrollLine++;
        needFullRedraw = true;
        drawMainContent();
      }
    }
  }
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);

  pinMode(TFT_BL_PIN, OUTPUT);
  applyBrightness();

  tft.init();
  tft.setRotation(1); // Landscape 320x240
  bunnySpr.createSprite(80, 80);

  initTouch();
  initTimeSync();

  lastSecTick = millis();
  redrawScreen();
}

void loop() {
  unsigned long now = millis();

  // 1. Update Clock
  int prevSec = curSec;
  updateClock();

  // 2. Update Pomodoro
  if (pomoRunning && now - lastPomoTick >= 1000) {
    lastPomoTick += 1000;
    if (pomoSecondsLeft > 0) {
      pomoSecondsLeft--;
    } else {
      if (pomoPhase == POMO_FOCUS) {
        pomoCompleted++;
        pomoPhase = (pomoCompleted % 4 == 0) ? POMO_LONG_BREAK : POMO_SHORT_BREAK;
        pomoSecondsLeft = (pomoPhase == POMO_LONG_BREAK) ? 15 * 60 : 5 * 60;
        happyUntilMs = now + 4000;
        bunnyMessage = "Break time!!";
        msgUntilMs = now + 4000;
      } else {
        pomoPhase = POMO_FOCUS;
        pomoSecondsLeft = 25 * 60;
        bunnyMessage = "Back to work!";
        msgUntilMs = now + 3000;
      }
      needFullRedraw = true;
    }
    if (currentMode == MODE_POMO && !askKeyboardOpen) drawMainContent();
  }

  // 3. Update Stopwatch
  if (swRunning) {
    swElapsedMs += (now - swLastUpdate);
    swLastUpdate = now;
    if (currentMode == MODE_STOPWATCH && !askKeyboardOpen && now - lastFrameMs >= 100) {
      drawMainContent();
    }
  }

  // Refresh clock every second
  if (currentMode == MODE_CLOCK && !askKeyboardOpen && curSec != prevSec) {
    drawMainContent();
  }

  // 4. Bunny Mood & Animation
  if (now < happyUntilMs) {
    bunnyMood = BUNNY_HAPPY;
  } else if (pomoRunning && pomoPhase == POMO_FOCUS) {
    bunnyMood = BUNNY_FOCUS;
  } else if (!darkMode && (curHour >= 23 || curHour < 6)) {
    bunnyMood = BUNNY_SLEEP;
  } else if (now - lastBlinkMs > 3800) {
    bunnyMood = BUNNY_BLINK;
    if (now - lastBlinkMs > 4000) lastBlinkMs = now;
  } else {
    bunnyMood = (curHour >= 23 || curHour < 6) ? BUNNY_SLEEP : BUNNY_IDLE;
  }

  if (now - lastFrameMs >= 350) {
    lastFrameMs = now;
    bunnyFrame = (bunnyFrame + 1) % 2;
    if (showHeart) {
      heartYOffset += 3;
      if (heartYOffset > 12) showHeart = false;
    }
    if (!askKeyboardOpen) drawBunny();
  }

  if (msgUntilMs > 0 && now >= msgUntilMs) {
    msgUntilMs = 0;
    if (!askKeyboardOpen) drawBunnyCard();
  }

  // 5. Poll Capacitive Touch
  int16_t tx, ty;
  if (now - lastTouchMs > 220 && readTouch(tx, ty)) {
    lastTouchMs = now;
    handleTouch(tx, ty);
  }
}
