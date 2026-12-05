/*
 * Tama Desk Clock OS for ESP32-S3 2.8" TFT (320x240 Landscape)
 * Procedural 64x64 Pixel Pet + Full-Width Clock/Alarm + Timer + Stopwatch + Ask AI + BT Music
 */

#include <Arduino.h>
#include <WiFi.h>
#include <TFT_eSPI.h>

// ===================== USER CONFIGURATION =====================
const char* WIFI_SSID     = "Salim";
const char* WIFI_PASSWORD = "physics1st2nd";
const char* OPENROUTER_API_KEY = "my_api_key";
const char* OPENROUTER_MODEL   = "openrouter/free";

#define TFT_BL_PIN 45

TFT_eSPI tft = TFT_eSPI();

// ===================== THEME & PET PALETTE (RGB565) =====================
int darkMode = 1;
uint16_t colBg      = 0x0842;
uint16_t colCard    = 0x10C5;
uint16_t colAccent  = 0xF518; // Pink
uint16_t colAccent2 = 0x9F1E; // Cyan
uint16_t colText    = 0xF79F;
uint16_t colSub     = 0x8C95;
uint16_t colBtn     = 0x1928;
uint16_t colBtnTxt  = 0xE75F;

const uint16_t PC_OUT    = 0x28E7; // #2b1f3d
const uint16_t PC_BASE   = 0xF518; // #f2a3c0
const uint16_t PC_SHADE  = 0xDC15; // #d983a8
const uint16_t PC_LIGHT  = 0xFE5B; // #ffc9dc
const uint16_t PC_BELLY  = 0xA75E; // #a6e8f2
const uint16_t PC_BELLYS = 0x7E5B; // #7fc9da
const uint16_t PC_INNER  = 0xFEBC; // #ffd6e4
const uint16_t PC_LIME   = 0xBF69; // #b8ee4a
const uint16_t PC_YELLOW = 0xF72D; // #f5e66a
const uint16_t PC_CYAN   = 0x9F1E; // #9fe3f0
const uint16_t PC_BLUSH  = 0xF393; // #f0709a
const uint16_t PC_WHITE  = 0xFFFF;
const uint16_t PC_RED    = 0xFA6D; // #ff4d6d
const uint16_t PC_TONGUE = 0xFBD3; // #ff7b9c
const uint16_t PC_BG     = 0x0021; // #05070d
const uint16_t PC_SHADOW = 0x10C5; // #141a2e
const uint16_t PC_ORANGE = 0xFD49; // #ffa94d
const uint16_t PC_STAR1  = 0x8C99; // #8a93c8
const uint16_t PC_STAR2  = 0x298B; // #2c3358

// ===================== APP STATE =====================
// Modes: 0 = TAMA HOME, 1 = CLOCK, 2 = TIMER, 3 = STOPWATCH, 4 = ASK AI, 5 = BT MUSIC
int currentMode = 0;
int is24Hour = 0;
int brightnessLevels[4] = {65, 140, 210, 255};
int brightnessIdx = 2;
int menuOpen = 0;

// Clock & Alarm state
unsigned long lastSecTick = 0;
int curHour = 1;
int curMin  = 22;
int curSec  = 0;
int curDay  = 5;
int curMonth = 12;
int curWday = 6; // Sat
int alarmOn = 0;
int alarmHour = 7;
int alarmMin = 30;
int alarmFiredMin = -1;

// Timer (Focus / Break)
int tmMode = 0; // 0 = Focus, 1 = Break
int tmRunning = 0;
int tmTotalSec = 1500;
int tmRemainSec = 1500;
int tmCycles = 0;
unsigned long lastTmTick = 0;

// Stopwatch + Laps
int swRunning = 0;
unsigned long swElapsedMs = 0;
unsigned long swLastUpdate = 0;
unsigned long lastSwDrawMs = 0;
String swLaps[4] = {"", "", "", ""};
int swLapCount = 0;
unsigned long swLastLapMs = 0;

// Ask AI + Keyboard
int askKeyboardOpen = 0;
int kbSymMode = 0;
String askInput = "";
String askQuestion = "Hi! Ask Tama anything!";
String askAnswer = "Ask me the time, a joke, or say timer 10!";
int askPending = 0;

// Bluetooth Music
int btConnected = 0;
int btPlaying = 0;
int btSongIdx = 0;
int btSongPosSec = 0;
unsigned long lastBtTickMs = 0;
unsigned long lastNoteMs = 0;
const char* BT_SONGS[4]   = { "Midnight Coffee", "Pixel Rain", "Desk Lamp", "Tiny Spaceship" };
const char* BT_ARTISTS[4] = { "Phone · SynthLo", "Phone · Chip Tides", "Phone · Quiet Hours", "Phone · Nova Kid" };
int BT_DUR[4] = { 218, 187, 245, 162 };

// ===================== 64x64 PROCEDURAL PET STATE =====================
const int PW = 64;
const int PG = 54;
int buf[4096];
int srcBuf[4096];

float petHappy = 72;
float petEnergy = 82;
float petHunger = 28; // 0 = full, 100 = hungry
int petSleeping = 0;

float petJy = 0;
float petVy = 0;
float petSq = 0;
float petLx = 0;
float petLy = 0;
float petTx = 0;
float petTy = 0;
unsigned long lookUntilMs = 0;

unsigned long blinkAtMs = 2000;
unsigned long blinkUntilMs = 0;
unsigned long earAtMs = 5000;
float earTwitch = 0;

int petMood = 0; // 0=none, 1=love, 2=excited, 3=eat
unsigned long moodUntilMs = 0;

int ballActive = 0;
float ballX = 8;
float ballY = 20;
float ballVx = 26;
float ballVy = 0;
unsigned long ballUntilMs = 0;

int foodActive = 0;
float foodX = 29;
float foodY = 2;

// Particles: 0=off, 1=heart, 2=smallheart, 3=z, 4=spark, 5=crumb, 6=note
int pType[14];
float pX[14];
float pY[14];
float pVx[14];
float pVy[14];
float pLife[14];
float pAge[14];

unsigned long lastPhysMs = 0;
unsigned long lastDrawMs = 0;
unsigned long lastStatMs = 0;
unsigned long lastTouchMs = 0;
int needFullRedraw = 1;
int prevWifiStatus = -1;

const char* PAT_HEART[5]  = { "01010", "11111", "11111", "01110", "00100" };
const char* PAT_SMALLH[3] = { "101", "111", "010" };
const char* PAT_ZZ[5]     = { "111", "001", "010", "100", "111" };
const char* PAT_SPARK[3]  = { "010", "111", "010" };
const char* PAT_NOTE[5]   = { "0111", "0101", "0100", "1100", "1100" };
const char* PAT_FISH[3]   = { "0011000", "1111101", "0011010" };

const char* KB_ALPHA[3] = { "QWERTYUIOP", "ASDFGHJKL?", "ZXCVBNM" };
const char* KB_SYM[3]   = { "1234567890", "+-*/=()!:,", "'\"@#$%&" };

// ===================== HELPERS =====================
int idiv(int a, int b) {
  return (a - (a % b)) / b;
}

float clampf(float v, float a, float b) {
  if (v < a) return a;
  if (v > b) return b;
  return v;
}

String pad2(int n) {
  if (n < 10) return "0" + String(n);
  return String(n);
}

void setThemeColors() {
  if (darkMode) {
    colBg = 0x0842; colCard = 0x10C5; colAccent = 0xF518;
    colAccent2 = 0x9F1E; colText = 0xF79F; colSub = 0x8C95;
    colBtn = 0x1928; colBtnTxt = 0xE75F;
  } else {
    colBg = 0xFFBC; colCard = 0xFFFF; colAccent = 0xF413;
    colAccent2 = 0x5D9B; colText = 0x2945; colSub = 0x7BCF;
    colBtn = 0xF6F8; colBtnTxt = 0x2945;
  }
}

void applyBrightness() {
  analogWrite(TFT_BL_PIN, brightnessLevels[brightnessIdx]);
}

// ===================== 64x64 PIXEL BUFFER HELPERS =====================
void pSet(float fx, float fy, uint16_t c) {
  int x = Math.round(fx);
  int y = Math.round(fy);
  if (x >= 0 && y >= 0 && x < PW && y < PW) buf[y * PW + x] = c;
}

void pRect(int x, int y, int w, int h, uint16_t c) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) pSet(x + i, y + j, c);
}

void pPat(const char* rows[], int nRows, int x, int y, uint16_t c) {
  for (int j = 0; j < nRows; j++) {
    String r = String(rows[j]);
    for (int i = 0; i < 7; i++) {
      if (r[i] == '1') pSet(x + i, y + j, c);
      if (r[i] == undefined) break;
    }
  }
}

void pEll(float cx, float cy, float rx, float ry, int mode, uint16_t flatCol) {
  int y0 = Math.floor(cy - ry), y1 = Math.ceil(cy + ry);
  int x0 = Math.floor(cx - rx), x1 = Math.ceil(cx + rx);
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      float dx = (x - cx) / rx, dy = (y - cy) / ry;
      if (dx * dx + dy * dy <= 1.0) {
        uint16_t c = flatCol;
        if (mode == 1) c = (dy > 0.62 || dx > 0.82) ? PC_SHADE : ((-dx * 0.55 - dy * 0.85) > 0.62 ? PC_LIGHT : PC_BASE);
        else if (mode == 2) c = (dy > 0.4) ? PC_BELLYS : PC_BELLY;
        else if (mode == 3) c = (dy > 0.2) ? PC_SHADE : PC_BASE;
        else if (mode == 4) c = (dx + dy > 0.4) ? PC_ORANGE : PC_YELLOW;
        pSet(x, y, c);
      }
    }
  }
}

void spawnPart(int type, float x, float y, float vx, float vy, float life) {
  for (int i = 0; i < 14; i++) {
    if (pType[i] == 0) {
      pType[i] = type; pX[i] = x; pY[i] = y;
      pVx[i] = vx; pVy[i] = vy; pLife[i] = life; pAge[i] = 0;
      return;
    }
  }
}

// ===================== PROCEDURAL PET RENDER =====================
void buildPetFrame(float t) {
  for (int i = 0; i < 4096; i++) buf[i] = -1;

  int sl = petSleeping;
  float breathe = sin(t * (sl ? 1.4 : 2.6)) * (sl ? 0.9 : 0.6);
  float sx = 1.0 + petSq, sy = 1.0 - petSq;
  float rx = 19.0 * sx, ry = 15.5 * sy + breathe;
  float cx = 32.0, cy = PG - ry - petJy;

  float sw = sl ? 0.4 : (btPlaying ? 1.8 : 1.0);
  for (int i = 0; i <= 18; i++) {
    float u = i / 18.0;
    float tx = cx + rx - 3 + sin(u * 2.1) * 9 + sin(t * 2.8 * sw - u * 3) * 3 * u * sw;
    float ty = cy + ry * 0.5 - u * 19;
    uint16_t col = (u < 0.45) ? PC_SHADE : (u < 0.75 ? PC_YELLOW : PC_LIME);
    pRect(Math.round(tx) - 1, Math.round(ty) - 1, 3, 3, col);
  }

  int hungry = (petHunger > 75);
  float droop = sl ? 3.0 : (hungry ? 2.0 : 0.0);
  float tw = (earTwitch > 0) ? sin(earTwitch * 40) * 1.6 : 0.0;
  for (int s = -1; s <= 1; s += 2) {
    float xc = cx + s * rx * 0.62;
    float top = cy - ry - 8 + droop + (s == 1 ? tw : 0);
    float base = cy - ry + 7;
    for (int y = Math.round(top); y <= Math.round(base); y++) {
      float p = (y - top) / (base - top), hw = p * 7.5, ec = xc + s * (1 - p) * 3;
      for (int x = Math.round(ec - hw); x <= Math.round(ec + hw); x++) {
        pSet(x, y, (s * (x - ec) > hw * 0.45) ? PC_SHADE : PC_BASE);
      }
    }
  }

  pEll(cx, cy, rx, ry, 1, PC_BASE);
  pEll(cx, cy + ry * 0.52, rx * 0.46, ry * 0.3, 2, PC_BELLY);
  pRect(Math.round(cx - 6), Math.round(cy - ry + 3.5), 2, 4, PC_LIME);
  pRect(Math.round(cx - 1), Math.round(cy - ry + 3.5), 2, 4, PC_YELLOW);
  pRect(Math.round(cx + 4), Math.round(cy - ry + 3.5), 2, 4, PC_CYAN);

  for (int s = -1; s <= 1; s += 2) {
    float xc = cx + s * rx * 0.62;
    float top = cy - ry - 4 + droop + (s == 1 ? tw : 0);
    float base = cy - ry + 3;
    for (int y = Math.round(top); y <= Math.round(base); y++) {
      float p = (y - top) / (base - top), hw = p * 3.6, ec = xc + s * (1 - p) * 1.5;
      for (int x = Math.round(ec - hw); x <= Math.round(ec + hw); x++) pSet(x, y, PC_INNER);
    }
  }

  pEll(cx - 9 * sx, cy + ry - 2, 5.5, 3.2, 3, PC_BASE);
  pEll(cx + 9 * sx, cy + ry - 2, 5.5, 3.2, 3, PC_BASE);

  for (int i = 0; i < 4096; i++) srcBuf[i] = buf[i];
  for (int y = 0; y < PW; y++) {
    for (int x = 0; x < PW; x++) {
      int i = y * PW + x;
      if (srcBuf[i] >= 0) continue;
      if ((x > 0 && srcBuf[i - 1] >= 0) || (x < PW - 1 && srcBuf[i + 1] >= 0) ||
          (y > 0 && srcBuf[i - PW] >= 0) || (y < PW - 1 && srcBuf[i + PW] >= 0)) {
        buf[i] = PC_OUT;
      }
    }
  }

  int m = (millis() < moodUntilMs) ? petMood : 0;
  int blinking = (millis() < blinkUntilMs);
  int tired = (petEnergy < 20 && !sl);
  int ek = 0;
  if (sl) ek = 2;
  else if (m == 1) ek = 4;
  else if (m == 2 || m == 3 || btPlaying) ek = 3;
  else if (blinking) ek = 1;
  else if (tired) ek = 5;

  int lx = Math.round(petLx), ly = Math.round(petLy);
  int ey = Math.round(cy - 2) + ly, exL = Math.round(cx - 10) + lx, exR = Math.round(cx + 7) + lx;

  for (int side = 0; side < 2; side++) {
    int ex = (side == 0) ? exL : exR;
    if (ek == 0) {
      pRect(ex + 1, ey - 2, 2, 1, PC_OUT); pRect(ex, ey - 1, 4, 3, PC_OUT); pRect(ex + 1, ey + 2, 2, 1, PC_OUT);
      pSet(ex + 1, ey - 1, PC_WHITE); pSet(ex + 1, ey, PC_WHITE); pSet(ex + 2, ey + 1, PC_CYAN);
    } else if (ek == 1) pRect(ex, ey + 1, 4, 1, PC_OUT);
    else if (ek == 2) { pSet(ex, ey, PC_OUT); pSet(ex + 1, ey + 1, PC_OUT); pSet(ex + 2, ey + 1, PC_OUT); pSet(ex + 3, ey, PC_OUT); }
    else if (ek == 3) { pSet(ex, ey + 1, PC_OUT); pSet(ex + 1, ey, PC_OUT); pSet(ex + 2, ey, PC_OUT); pSet(ex + 3, ey + 1, PC_OUT); }
    else if (ek == 4) { pPat(PAT_HEART, 5, ex - 1, ey - 2, PC_RED); pSet(ex, ey - 1, PC_WHITE); }
    else if (ek == 5) { pRect(ex, ey - 1, 4, 1, PC_OUT); pRect(ex, ey, 4, 2, PC_OUT); pSet(ex + 1, ey, PC_WHITE); }
  }

  float bl = (m == 1 || m == 2 || btPlaying) ? 1.4 : 1.0;
  pEll(cx - 14 * sx, cy + 3, 3 * bl, 1.7 * bl, 0, PC_BLUSH);
  pEll(cx + 14 * sx, cy + 3, 3 * bl, 1.7 * bl, 0, PC_BLUSH);

  int my = Math.round(cy + 3), mcx = Math.round(cx);
  if (sl) pRect(mcx - 1, my, 3, 1, PC_OUT);
  else if (m == 2 || (btPlaying && (Math.floor(t * 6) % 2 == 0))) { pRect(mcx - 2, my, 5, 3, PC_OUT); pRect(mcx - 1, my + 2, 3, 1, PC_TONGUE); }
  else if (m == 3) { int o = Math.floor(t * 8) % 2; pRect(mcx - 1, my, 3, o ? 3 : 2, PC_OUT); if (o) pSet(mcx, my + 2, PC_TONGUE); }
  else if (m == 1) { pSet(mcx - 2, my, PC_OUT); pSet(mcx - 1, my + 1, PC_OUT); pSet(mcx, my, PC_OUT); pSet(mcx + 1, my + 1, PC_OUT); pSet(mcx + 2, my, PC_OUT); pRect(mcx, my + 2, 1, 1, PC_TONGUE); }
  else if (hungry) { pSet(mcx - 2, my + 1, PC_OUT); pSet(mcx - 1, my, PC_OUT); pSet(mcx, my, PC_OUT); pSet(mcx + 1, my, PC_OUT); pSet(mcx + 2, my + 1, PC_OUT); }
  else { pSet(mcx - 2, my, PC_OUT); pSet(mcx - 1, my + 1, PC_OUT); pSet(mcx, my, PC_OUT); pSet(mcx + 1, my + 1, PC_OUT); pSet(mcx + 2, my, PC_OUT); }

  if (ballActive) { pEll(ballX, ballY, 4, 4, 0, PC_OUT); pEll(ballX, ballY, 3, 3, 4, PC_YELLOW); pSet(ballX - 1, ballY - 1, PC_WHITE); }
  if (foodActive) pPat(PAT_FISH, 3, Math.round(foodX), Math.round(foodY), PC_CYAN);
  for (int i = 0; i < 14; i++) {
    if (pType[i] == 0) continue;
    int px = Math.round(pX[i]), py = Math.round(pY[i]);
    if (pType[i] == 1) pPat(PAT_HEART, 5, px, py, PC_RED);
    else if (pType[i] == 2) pPat(PAT_SMALLH, 3, px, py, PC_TONGUE);
    else if (pType[i] == 3) pPat(PAT_ZZ, 5, px, py, PC_CYAN);
    else if (pType[i] == 4) pPat(PAT_SPARK, 3, px, py, PC_YELLOW);
    else if (pType[i] == 5) pSet(px, py, PC_CYAN);
    else if (pType[i] == 6) pPat(PAT_NOTE, 5, px, py, (Math.floor(pAge[i] * 6) % 2) ? PC_CYAN : PC_BASE);
  }

  float sr = 17.0 - petJy * 0.5;
  for (int y = 0; y < PW; y++) {
    for (int x = 0; x < PW; x++) {
      int i = y * PW + x;
      if (buf[i] < 0) {
        float dx = (x - 32.0) / sr, dy = (y - (PG + 1.5)) / 2.6;
        buf[i] = (dx * dx + dy * dy <= 1.0) ? PC_SHADOW : PC_BG;
      }
    }
  }
  for (int k = 0; k < 14; k++) {
    int sx0 = (k * 37 + 11) % 64, sy0 = (k * 23 + 5) % 34;
    if (srcBuf[sy0 * PW + sx0] < 0 && buf[sy0 * PW + sx0] == PC_BG) {
      buf[sy0 * PW + sx0] = (sin(t * 2 + k * 1.7) > 0.2) ? PC_STAR1 : PC_STAR2;
    }
  }
}

void blitPet(int ox, int oy, int sc) {
  for (int y = 0; y < PW; y++) {
    int row = y * PW, x = 0;
    while (x < PW) {
      int c = buf[row + x], x2 = x + 1;
      while (x2 < PW && buf[row + x2] == c) x2++;
      tft.fillRect(ox + x * sc, oy + y * sc, (x2 - x) * sc, sc, c);
      x = x2;
    }
  }
}

// Only TAMA HOME (0) and BT MUSIC (5) draw Tama!
void drawTama() {
  if (currentMode != 0 && currentMode != 5) return;
  float t = millis() / 1000.0;
  buildPetFrame(t);

  if (currentMode == 0) {
    blitPet(20, 44, 2);
    return;
  }
  if (currentMode == 5) {
    blitPet(96, 29, 2);
  }
}

// ===================== UI DRAWING (320x240 Landscape) =====================
void drawTopBar() {
  tft.fillRect(0, 0, 320, 28, colCard);
  tft.drawLine(0, 28, 320, 28, colBtn);

  uint16_t mBg = menuOpen ? colAccent : colBtn;
  uint16_t mFg = menuOpen ? 0x10A3 : colBtnTxt;
  tft.fillRoundRect(6, 4, 26, 20, 4, mBg);
  tft.fillRect(11, 8, 16, 2, mFg);
  tft.fillRect(11, 13, 16, 2, mFg);
  tft.fillRect(11, 18, 16, 2, mFg);

  tft.setTextColor(colAccent, colCard);
  const char* modeTitles[6] = {"PET", "CLOCK", "TIMER", "STOPWATCH", "ASK AI", "MUSIC"};
  tft.drawString("Tama · " + String(modeTitles[currentMode]), 40, 9, 1);

  uint16_t dotCol = (WiFi.status() == WL_CONNECTED) ? 0x2E8B : 0xFBE0;
  tft.fillCircle(154, 14, 4, dotCol);
  uint16_t btCol = btConnected ? 0x7DDF : 0x5AEB;
  tft.drawString("BT", 164, 9, 1);
  tft.fillCircle(184, 14, 3, btCol);

  tft.fillRoundRect(206, 4, 48, 20, 5, colBtn);
  tft.setTextColor(colBtnTxt, colBtn);
  tft.drawCentreString(darkMode ? "DARK" : "LITE", 230, 9, 1);

  tft.fillRoundRect(260, 4, 52, 20, 5, colBtn);
  tft.drawCentreString("BL:" + String(brightnessIdx + 1), 286, 9, 1);
}

void drawMenuOverlay() {
  if (!menuOpen) return;
  tft.fillRoundRect(6, 32, 136, 200, 8, colCard);
  tft.drawRoundRect(6, 32, 136, 200, 8, colAccent);
  const char* labels[6] = {"TAMA HOME", "CLOCK", "TIMER", "STOPWATCH", "ASK AI", "BT MUSIC"};
  for (int i = 0; i < 6; i++) {
    int y = 38 + i * 32;
    int active = (currentMode == i);
    uint16_t bg = active ? colAccent : colBtn;
    uint16_t fg = active ? 0x10A3 : colBtnTxt;
    tft.fillRoundRect(14, y, 120, 27, 5, bg);
    tft.setTextColor(fg, bg);
    tft.drawCentreString(labels[i], 74, y + 9, 1);
  }
}

void drawStatBar(int x, int y, int w, float val, uint16_t col, const char* lbl) {
  tft.setTextColor(colSub, colCard);
  tft.drawString(lbl, x, y, 1);
  tft.fillRoundRect(x + 30, y + 1, w, 7, 2, colBtn);
  int fillW = idiv(Math.round(val) * w, 100);
  if (fillW > 0) tft.fillRoundRect(x + 30, y + 1, fillW, 7, 2, col);
}

String getMoodLabel() {
  if (btPlaying) return "vibing ♪";
  if (petSleeping) return "sleeping zZz";
  int m = (millis() < moodUntilMs) ? petMood : 0;
  if (m == 1) return "loving it";
  if (m == 3) return "nom nom";
  if (m == 2) return "excited!";
  if (petHunger > 75) return "hungry";
  if (petEnergy < 20) return "sleepy";
  if (petHappy > 70) return "happy";
  if (petHappy < 30) return "bored";
  return "chilling";
}

// TAMA HOME: NO CLOCKS SHOWN! Just Tama, mood, and stats.
void drawHomeRightPanel() {
  tft.fillRoundRect(160, 34, 152, 156, 10, colCard);
  tft.setTextColor(colAccent, colCard);
  tft.drawCentreString("T A M A", 236, 46, 2);

  tft.fillRoundRect(178, 74, 116, 22, 10, colBtn);
  tft.setTextColor(PC_YELLOW, colBtn);
  tft.drawCentreString(getMoodLabel(), 236, 80, 1);

  drawStatBar(170, 114, 96, petHappy, PC_BASE, "HAP");
  drawStatBar(170, 136, 96, petEnergy, PC_CYAN, "ENG");
  drawStatBar(170, 158, 96, petHunger, PC_YELLOW, "HGR");
}

void drawHomeButtons() {
  tft.fillRoundRect(8, 198, 58, 34, 7, PC_BASE);
  tft.setTextColor(PC_OUT, PC_BASE);
  tft.drawCentreString("PET", 37, 210, 1);

  tft.fillRoundRect(70, 198, 58, 34, 7, colBtn);
  tft.setTextColor(colBtnTxt, colBtn);
  tft.drawCentreString("FEED", 99, 210, 1);

  tft.fillRoundRect(132, 198, 58, 34, 7, colBtn);
  tft.drawCentreString("PLAY", 161, 210, 1);

  tft.fillRoundRect(194, 198, 62, 34, 7, petSleeping ? PC_YELLOW : colBtn);
  tft.setTextColor(petSleeping ? PC_OUT : colBtnTxt, petSleeping ? PC_YELLOW : colBtn);
  tft.drawCentreString(petSleeping ? "WAKE" : "SLEEP", 225, 210, 1);

  tft.fillRoundRect(260, 198, 52, 34, 7, colBtn);
  tft.setTextColor(colBtnTxt, colBtn);
  tft.drawCentreString("HOP", 286, 210, 1);
}

void drawMusicViz() {
  if (currentMode != 5) return;
  float t = millis() / 1000.0;
  tft.fillRect(20, 158, 280, 16, colBg);
  for (int i = 0; i < 16; i++) {
    int bh = btPlaying ? (3 + Math.round(11 * abs(sin(t * 7 + i * 0.9) * cos(t * 3.5 + i * 0.4)))) : 2;
    uint16_t vc = (i % 3 == 0) ? PC_BASE : (i % 3 == 1 ? PC_CYAN : PC_LIME);
    tft.fillRect(24 + i * 17, 174 - bh, 12, bh, vc);
  }
}

void drawMainContent() {
  if (currentMode == 0) {
    drawHomeRightPanel();
    needFullRedraw = 0;
    return;
  }

  if (currentMode == 5) {
    // BT MUSIC: Tama on top, borderless pairing / player underneath
    tft.fillRect(6, 33, 86, 14, PC_BG);
    tft.setTextColor(btConnected ? 0x2E8B : 0x7DDF, PC_BG);
    tft.drawString(btConnected ? "BT: Linked" : "BT: Ready", 10, 35, 1);

    tft.fillRoundRect(252, 33, 60, 18, 5, btConnected ? colBtn : 0x7DDF);
    tft.setTextColor(btConnected ? colBtnTxt : 0x10A3, btConnected ? colBtn : 0x7DDF);
    tft.drawCentreString(btConnected ? "UNPAIR" : "PAIR", 282, 38, 1);

    tft.fillRect(0, 157, 320, 83, colBg);

    if (!btConnected) {
      tft.setTextColor(colText, colBg);
      tft.drawCentreString("Bluetooth Music", 160, 164, 1);
      tft.setTextColor(colSub, colBg);
      tft.drawCentreString("Pair your phone to play & make Tama dance!", 160, 178, 1);
      tft.fillRoundRect(70, 198, 180, 34, 8, 0x7DDF);
      tft.setTextColor(0x10A3, 0x7DDF);
      tft.drawCentreString("PAIR PHONE", 160, 210, 1);
      needFullRedraw = 0;
      return;
    }

    drawMusicViz();

    tft.setTextColor(colText, colBg);
    tft.drawCentreString(String(BT_SONGS[btSongIdx]) + " · " + String(BT_ARTISTS[btSongIdx]), 160, 177, 1);

    int dur = BT_DUR[btSongIdx];
    int barW = 240;
    int fillW = idiv(btSongPosSec * barW, dur);
    tft.fillRoundRect(40, 191, barW, 6, 3, colBtn);
    if (fillW > 0) tft.fillRoundRect(40, 191, fillW, 6, 3, colAccent);

    String posStr = pad2(idiv(btSongPosSec, 60)) + ":" + pad2(btSongPosSec % 60);
    String durStr = pad2(idiv(dur, 60)) + ":" + pad2(dur % 60);
    tft.setTextColor(colSub, colBg);
    tft.drawString(posStr, 6, 189, 1);
    tft.drawRightString(durStr, 314, 189, 1);

    tft.fillRoundRect(24, 203, 76, 32, 7, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("<<", 62, 214, 1);

    uint16_t pBg = btPlaying ? 0xFBE0 : colAccent;
    tft.fillRoundRect(108, 203, 104, 32, 7, pBg);
    tft.setTextColor(0x10A3, pBg);
    tft.drawCentreString(btPlaying ? "PAUSE" : "PLAY", 160, 214, 1);

    tft.fillRoundRect(220, 203, 76, 32, 7, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString(">>", 258, 214, 1);

    needFullRedraw = 0;
    return;
  }

  // Modes 1..4 are FULL-WIDTH (no Tama shown!)
  if (needFullRedraw) {
    tft.fillRoundRect(8, 34, 304, 198, 10, colCard);
  }

  const char* wdays[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

  if (currentMode == 1) {
    // CLOCK + ALARM
    int dispH = curHour;
    const char* ampm = "";
    if (!is24Hour) {
      ampm = (curHour >= 12) ? "PM" : "AM";
      dispH = curHour % 12;
      if (dispH == 0) dispH = 12;
    }
    tft.fillRect(20, 44, 280, 40, colCard);
    tft.setTextColor(colText, colCard);
    tft.drawCentreString(pad2(dispH) + ":" + pad2(curMin) + ":" + pad2(curSec), 160, 48, 3);

    tft.fillRect(20, 90, 280, 18, colCard);
    tft.setTextColor(colAccent2, colCard);
    tft.drawCentreString(String(wdays[curWday % 7]) + ", Dec " + pad2(curDay) + "   " + (is24Hour ? "24H" : ampm), 160, 92, 1);

    // Alarm row
    tft.fillRoundRect(18, 114, 284, 30, 6, colBtn);
    tft.setTextColor(colSub, colBtn);
    tft.drawString("ALARM  " + pad2(alarmHour) + ":" + pad2(alarmMin), 28, 124, 1);
    tft.fillRoundRect(154, 118, 36, 22, 4, colCard);
    tft.setTextColor(colBtnTxt, colCard);
    tft.drawCentreString("-5m", 172, 124, 1);
    tft.fillRoundRect(194, 118, 36, 22, 4, colCard);
    tft.drawCentreString("+5m", 212, 124, 1);
    tft.fillRoundRect(236, 118, 58, 22, 4, alarmOn ? colAccent : colCard);
    tft.setTextColor(alarmOn ? PC_OUT : colBtnTxt, alarmOn ? colAccent : colCard);
    tft.drawCentreString(alarmOn ? "ON" : "OFF", 265, 124, 1);

    // Time adjust buttons
    tft.fillRoundRect(18, 154, 90, 30, 6, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString(is24Hour ? "12H" : "24H", 63, 164, 1);
    tft.fillRoundRect(115, 154, 90, 30, 6, colBtn);
    tft.drawCentreString("+1 HR", 160, 164, 1);
    tft.fillRoundRect(212, 154, 90, 30, 6, colBtn);
    tft.drawCentreString("+1 MIN", 257, 164, 1);

    tft.fillRoundRect(18, 190, 90, 30, 6, colBtn);
    tft.drawCentreString("-1 MIN", 63, 200, 1);
    tft.fillRoundRect(115, 190, 90, 30, 6, colBtn);
    tft.drawCentreString("+1 DAY", 160, 200, 1);
    tft.fillRoundRect(212, 190, 90, 30, 6, colBtn);
    tft.drawCentreString("ZERO S", 257, 200, 1);
  }
  else if (currentMode == 2) {
    // TIMER (Focus / Break + Progress Bar + Presets)
    tft.fillRoundRect(74, 42, 82, 24, 6, tmMode == 0 ? colAccent : colBtn);
    tft.setTextColor(tmMode == 0 ? PC_OUT : colBtnTxt, tmMode == 0 ? colAccent : colBtn);
    tft.drawCentreString("FOCUS", 115, 49, 1);

    tft.fillRoundRect(164, 42, 82, 24, 6, tmMode == 1 ? colAccent2 : colBtn);
    tft.setTextColor(tmMode == 1 ? PC_OUT : colBtnTxt, tmMode == 1 ? colAccent2 : colBtn);
    tft.drawCentreString("BREAK", 205, 49, 1);

    int m = idiv(tmRemainSec, 60), s = tmRemainSec % 60;
    tft.fillRect(20, 74, 280, 38, colCard);
    tft.setTextColor(colText, colCard);
    tft.drawCentreString(pad2(m) + ":" + pad2(s), 160, 78, 3);

    int fillW = tmTotalSec > 0 ? idiv(tmRemainSec * 240, tmTotalSec) : 0;
    tft.fillRoundRect(40, 118, 240, 7, 3, colBtn);
    if (fillW > 0) tft.fillRoundRect(40, 118, fillW, 7, 3, tmMode == 0 ? colAccent : colAccent2);

    tft.fillRect(40, 129, 240, 14, colCard);
    tft.setTextColor(colSub, colCard);
    tft.drawCentreString("Cycles: " + String(tmCycles), 160, 130, 1);

    tft.fillRoundRect(20, 148, 64, 28, 5, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("-5m", 52, 157, 1);
    tft.fillRoundRect(90, 148, 64, 28, 5, colBtn);
    tft.drawCentreString("-1m", 122, 157, 1);
    tft.fillRoundRect(166, 148, 64, 28, 5, colBtn);
    tft.drawCentreString("+1m", 198, 157, 1);
    tft.fillRoundRect(236, 148, 64, 28, 5, colBtn);
    tft.drawCentreString("+5m", 268, 157, 1);

    uint16_t sBg = tmRunning ? 0xFBE0 : colAccent;
    tft.fillRoundRect(20, 184, 134, 38, 7, sBg);
    tft.setTextColor(PC_OUT, sBg);
    tft.drawCentreString(tmRunning ? "PAUSE" : "START", 87, 198, 1);

    tft.fillRoundRect(166, 184, 134, 38, 7, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("RESET", 233, 198, 1);
  }
  else if (currentMode == 3) {
    // STOPWATCH + LAPS
    int totalSec = idiv(swElapsedMs, 1000);
    int m = idiv(totalSec, 60) % 100;
    int s = totalSec % 60;
    int c = idiv(swElapsedMs, 10) % 100;

    tft.fillRect(20, 44, 280, 38, colCard);
    tft.setTextColor(colText, colCard);
    tft.drawCentreString(pad2(m) + ":" + pad2(s) + "." + pad2(c), 160, 48, 3);

    tft.fillRoundRect(20, 92, 280, 82, 6, colBtn);
    tft.setTextColor(colSub, colBtn);
    if (swLapCount == 0) {
      tft.drawCentreString("No laps yet", 160, 128, 1);
    } else {
      for (int i = 0; i < 4; i++) {
        if (swLaps[i] != "") {
          tft.setTextColor(i == 0 ? PC_LIME : colText, colBtn);
          tft.drawString(swLaps[i], 32, 100 + i * 18, 1);
        }
      }
    }

    uint16_t sBg = swRunning ? 0xFBE0 : colAccent2;
    tft.fillRoundRect(20, 184, 88, 38, 7, sBg);
    tft.setTextColor(PC_OUT, sBg);
    tft.drawCentreString(swRunning ? "PAUSE" : "START", 64, 198, 1);

    tft.fillRoundRect(116, 184, 88, 38, 7, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("LAP", 160, 198, 1);

    tft.fillRoundRect(212, 184, 88, 38, 7, colBtn);
    tft.drawCentreString("RESET", 256, 198, 1);
  }
  else if (currentMode == 4) {
    // ASK AI (Full Width + Quick Chips)
    tft.fillRect(16, 42, 288, 114, colCard);
    tft.setTextColor(colAccent, colCard);
    tft.drawString("Q: " + askQuestion.slice(0, 42), 20, 44, 1);
    tft.drawLine(18, 58, 302, 58, colBtn);

    tft.setTextColor(colText, colCard);
    int yPos = 66;
    int startIdx = 0;
    for (int line = 0; line < 6; line++) {
      String chunk = askAnswer.slice(startIdx, startIdx + 44);
      if (chunk == "") break;
      tft.drawString(chunk, 20, yPos, 1);
      yPos += 14;
      startIdx += 44;
    }

    // Quick chips
    tft.fillRoundRect(18, 156, 88, 22, 5, colBtn);
    tft.setTextColor(colAccent2, colBtn);
    tft.drawCentreString("Time?", 62, 162, 1);
    tft.fillRoundRect(114, 156, 92, 22, 5, colBtn);
    tft.drawCentreString("Timer 10", 160, 162, 1);
    tft.fillRoundRect(214, 156, 88, 22, 5, colBtn);
    tft.drawCentreString("Play Music", 258, 162, 1);

    tft.fillRoundRect(18, 186, 200, 36, 7, colAccent);
    tft.setTextColor(PC_OUT, colAccent);
    tft.drawCentreString("TYPE QUESTION", 118, 199, 1);

    tft.fillRoundRect(226, 186, 76, 36, 7, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("CLEAR", 264, 199, 1);
  }

  needFullRedraw = 0;
}

void drawKeyboard() {
  tft.fillRect(0, 30, 320, 210, colBg);

  tft.fillRoundRect(6, 34, 250, 32, 6, colCard);
  tft.drawRoundRect(6, 34, 250, 32, 6, colAccent);
  tft.setTextColor(colText, colCard);
  tft.drawString(askInput.slice(-36) + "|", 12, 45, 1);

  tft.fillRoundRect(262, 34, 52, 32, 6, colBtn);
  tft.setTextColor(colBtnTxt, colBtn);
  tft.drawCentreString("X", 288, 42, 2);

  const char* r0 = kbSymMode ? KB_SYM[0] : KB_ALPHA[0];
  const char* r1 = kbSymMode ? KB_SYM[1] : KB_ALPHA[1];
  const char* r2 = kbSymMode ? KB_SYM[2] : KB_ALPHA[2];

  for (int c = 0; c < 10; c++) {
    int x = 4 + c * 31;
    tft.fillRoundRect(x, 72, 29, 36, 5, colCard);
    tft.setTextColor(colText, colCard);
    tft.drawCentreString(String(r0[c]), x + 14, 83, 1);

    tft.fillRoundRect(x, 112, 29, 36, 5, colCard);
    tft.drawCentreString(String(r1[c]), x + 14, 123, 1);
  }

  tft.fillRoundRect(4, 152, 44, 36, 5, colBtn);
  tft.setTextColor(colBtnTxt, colBtn);
  tft.drawCentreString(kbSymMode ? "ABC" : "123", 26, 165, 1);

  for (int c = 0; c < 7; c++) {
    int x = 51 + c * 31;
    tft.fillRoundRect(x, 152, 29, 36, 5, colCard);
    tft.setTextColor(colText, colCard);
    tft.drawCentreString(String(r2[c]), x + 14, 163, 1);
  }

  tft.fillRoundRect(268, 152, 48, 36, 5, colBtn);
  tft.setTextColor(colBtnTxt, colBtn);
  tft.drawCentreString("DEL", 292, 165, 1);

  tft.fillRoundRect(4, 192, 52, 40, 5, colBtn);
  tft.setTextColor(colBtnTxt, colBtn);
  tft.drawCentreString("CLR", 30, 207, 1);

  tft.fillRoundRect(60, 192, 146, 40, 5, colCard);
  tft.setTextColor(colSub, colCard);
  tft.drawCentreString("SPACE", 133, 207, 1);

  tft.fillRoundRect(210, 192, 32, 40, 5, colCard);
  tft.setTextColor(colText, colCard);
  tft.drawCentreString(".", 226, 205, 1);

  tft.fillRoundRect(246, 192, 70, 40, 5, colAccent);
  tft.setTextColor(PC_OUT, colAccent);
  tft.drawCentreString("SEND", 281, 207, 1);
}

void redrawScreen() {
  tft.fillScreen(colBg);
  drawTopBar();
  if (askKeyboardOpen) { drawKeyboard(); return; }
  needFullRedraw = 1;
  if (currentMode == 0) {
    tft.fillRoundRect(8, 34, 146, 156, 10, PC_BG);
    drawTama();
    drawHomeRightPanel();
    drawHomeButtons();
  } else if (currentMode == 5) {
    tft.fillRect(0, 29, 320, 128, PC_BG);
    drawTama();
    drawMainContent();
  } else {
    drawMainContent();
  }
  drawMenuOverlay();
}

// ===================== PET ACTIONS =====================
void wakePet() { if (petSleeping) petSleeping = 0; }
void hopPet(float v) { if (petJy == 0 && !petSleeping) petVy = v; }

void doPet() {
  wakePet();
  petHappy = clampf(petHappy + 8, 0, 100);
  petMood = 1; moodUntilMs = millis() + 1800;
  hopPet(38);
  for (int i = 0; i < 3; i++) spawnPart(1, 32 + (random(0, 26) - 13), 18, (random(0, 10) - 5) * 1.5, -14 - random(0, 6), 1.4);
}

void doFeed() { wakePet(); foodActive = 1; foodX = 29; foodY = 2; }

void doPlay() {
  wakePet();
  ballActive = 1; ballX = 8; ballY = 20; ballVx = 26; ballVy = 0;
  ballUntilMs = millis() + 7000;
  petMood = 2; moodUntilMs = millis() + 7000;
}

void doToggleSleep() {
  petSleeping = !petSleeping;
  if (!petSleeping) { petMood = 2; moodUntilMs = millis() + 1200; }
}

// ===================== OPENROUTER AI Q&A =====================
void askOpenRouter(String question) {
  if (WiFi.status() != WL_CONNECTED) {
    askAnswer = "WiFi not connected! Check Salim.";
    needFullRedraw = 1;
    if (!askKeyboardOpen) drawMainContent();
    return;
  }
  askPending = 1;
  Serial.println("[ASK] Sending to OpenRouter: " + question);

  fetch("https://openrouter.ai/api/v1/chat/completions", {
    method: "POST",
    headers: {
      "Content-Type": "application/json",
      "Authorization": "Bearer " + String(OPENROUTER_API_KEY),
      "HTTP-Referer": "https://github.com/wafee7/Bunny-Pomodoro-Timer",
      "X-Title": "Tama-Desk-Clock-OS"
    },
    body: JSON.stringify({
      model: OPENROUTER_MODEL,
      max_tokens: 140,
      messages: [
        { role: "system", content: "You are Tama, a cute study buddy desk pet. Reply in plain text without markdown, under 35 words." },
        { role: "user", content: question }
      ]
    })
  })
  .then(function(r) { return r.json(); })
  .then(function(data) {
    askPending = 0;
    if (data && data.choices && data.choices[0] && data.choices[0].message) {
      askAnswer = String(data.choices[0].message.content).trim();
    } else {
      askAnswer = "API error: " + JSON.stringify(data).slice(0, 60);
    }
    Serial.println("[ASK] Tama: " + askAnswer);
    petMood = 2; moodUntilMs = millis() + 2000;
    needFullRedraw = 1;
    if (!askKeyboardOpen && currentMode == 4) redrawScreen();
  })
  .catch(function(err) {
    askPending = 0;
    askAnswer = "Fetch error: " + String(err.message);
    Serial.println("[ASK] " + askAnswer);
    needFullRedraw = 1;
    if (!askKeyboardOpen && currentMode == 4) redrawScreen();
  });
}

// ===================== TOUCH HANDLER =====================
void handleKeyboardTouch(int x, int y) {
  if (y >= 34 && y <= 66 && x >= 262) { askKeyboardOpen = 0; redrawScreen(); return; }
  const char* r0 = kbSymMode ? KB_SYM[0] : KB_ALPHA[0];
  const char* r1 = kbSymMode ? KB_SYM[1] : KB_ALPHA[1];
  const char* r2 = kbSymMode ? KB_SYM[2] : KB_ALPHA[2];

  if (y >= 72 && y <= 108) { int col = idiv(x - 4, 31); if (col >= 0 && col < 10) { askInput += String(r0[col]); drawKeyboard(); } return; }
  if (y >= 112 && y <= 148) { int col = idiv(x - 4, 31); if (col >= 0 && col < 10) { askInput += String(r1[col]); drawKeyboard(); } return; }
  if (y >= 152 && y <= 188) {
    if (x < 48) { kbSymMode = !kbSymMode; drawKeyboard(); }
    else if (x >= 268) { askInput = askInput.slice(0, -1); drawKeyboard(); }
    else { int col = idiv(x - 51, 31); if (col >= 0 && col < 7) { askInput += String(r2[col]); drawKeyboard(); } }
    return;
  }
  if (y >= 192) {
    if (x < 56) { askInput = ""; drawKeyboard(); }
    else if (x >= 60 && x <= 206) { askInput += " "; drawKeyboard(); }
    else if (x >= 210 && x <= 242) { askInput += "."; drawKeyboard(); }
    else if (x >= 246 && askInput != "") {
      askQuestion = askInput; askAnswer = "Tama is thinking..."; askKeyboardOpen = 0;
      redrawScreen(); askOpenRouter(askQuestion);
    }
  }
}

void handleTouch(int x, int y) {
  if (y < 30) {
    if (x <= 36) { menuOpen = !menuOpen; redrawScreen(); return; }
    if (x >= 206 && x <= 254) { darkMode = !darkMode; setThemeColors(); redrawScreen(); return; }
    if (x >= 260) { brightnessIdx = (brightnessIdx + 1) % 4; applyBrightness(); drawTopBar(); return; }
  }

  if (menuOpen) {
    if (x >= 14 && x <= 134 && y >= 38 && y <= 228) {
      int idx = idiv(y - 38, 32);
      if (idx >= 0 && idx < 6) { currentMode = idx; askKeyboardOpen = 0; menuOpen = 0; redrawScreen(); return; }
    }
    menuOpen = 0; redrawScreen(); return;
  }

  if (askKeyboardOpen) { handleKeyboardTouch(x, y); return; }

  // TAMA HOME (0)
  if (currentMode == 0) {
    if (y >= 196) {
      if (x < 68) doPet();
      else if (x < 130) doFeed();
      else if (x < 192) doPlay();
      else if (x < 258) doToggleSleep();
      else { wakePet(); hopPet(72); petMood = 2; moodUntilMs = millis() + 1400; }
      drawHomeRightPanel();
      drawHomeButtons();
      return;
    }
    if (x <= 156 && y >= 34 && y <= 190) {
      doPet();
      drawHomeRightPanel();
      return;
    }
    return;
  }

  // BT MUSIC (5)
  if (currentMode == 5) {
    if (y >= 30 && y <= 58 && x >= 246) {
      if (btConnected) { btConnected = 0; btPlaying = 0; btSongPosSec = 0; BLE.disconnect(); }
      else { btConnected = 1; BLE.connectPhone(); }
      drawTopBar(); needFullRedraw = 1; drawMainContent(); return;
    }
    if (!btConnected && y >= 194) {
      btConnected = 1; BLE.connectPhone();
      drawTopBar(); needFullRedraw = 1; drawMainContent(); return;
    }
    if (y >= 200) {
      if (!btConnected) { btConnected = 1; BLE.connectPhone(); drawTopBar(); }
      if (x < 104) { btSongIdx = (btSongIdx + 3) % 4; btSongPosSec = 0; btPlaying = 1; lastBtTickMs = millis(); }
      else if (x <= 216) { btPlaying = !btPlaying; lastBtTickMs = millis(); }
      else { btSongIdx = (btSongIdx + 1) % 4; btSongPosSec = 0; btPlaying = 1; lastBtTickMs = millis(); }
      wakePet(); needFullRedraw = 1; drawMainContent(); return;
    }
    return;
  }

  // CLOCK (1) - Full Width
  if (currentMode == 1) {
    if (y >= 114 && y <= 144) {
      if (x >= 152 && x <= 190) { alarmMin -= 5; if (alarmMin < 0) { alarmMin += 60; alarmHour = (alarmHour + 23) % 24; } }
      else if (x >= 192 && x <= 232) { alarmMin += 5; if (alarmMin >= 60) { alarmMin -= 60; alarmHour = (alarmHour + 1) % 24; } }
      else if (x >= 234) { alarmOn = !alarmOn; alarmFiredMin = -1; }
    } else if (y >= 152 && y <= 184) {
      if (x < 112) is24Hour = !is24Hour;
      else if (x < 208) curHour = (curHour + 1) % 24;
      else curMin = (curMin + 1) % 60;
    } else if (y >= 188 && y <= 222) {
      if (x < 112) curMin = (curMin + 59) % 60;
      else if (x < 208) { curDay++; curWday = (curWday + 1) % 7; }
      else curSec = 0;
    }
    needFullRedraw = 1; drawMainContent(); return;
  }

  // TIMER (2) - Full Width
  if (currentMode == 2) {
    if (y >= 40 && y <= 68 && !tmRunning) {
      if (x < 160) { tmMode = 0; tmTotalSec = 1500; tmRemainSec = 1500; }
      else { tmMode = 1; tmTotalSec = 300; tmRemainSec = 300; }
    } else if (y >= 146 && y <= 176) {
      int d = (x < 86) ? -300 : (x < 160) ? -60 : (x < 232) ? 60 : 300;
      tmTotalSec = constrain(tmTotalSec + d, 60, 5940);
      tmRemainSec = constrain(tmRemainSec + d, 1, tmTotalSec);
      if (!tmRunning) tmRemainSec = tmTotalSec;
    } else if (y >= 184) {
      if (x < 160) { tmRunning = !tmRunning; lastTmTick = millis(); }
      else { tmRunning = 0; tmRemainSec = tmTotalSec; }
    }
    needFullRedraw = 1; drawMainContent(); return;
  }

  // STOPWATCH (3) - Full Width
  if (currentMode == 3 && y >= 184) {
    if (x < 112) { swRunning = !swRunning; swLastUpdate = millis(); }
    else if (x < 208) {
      if (swRunning) {
        int tot = idiv(swElapsedMs, 1000);
        int lapMs = swElapsedMs - swLastLapMs;
        swLastLapMs = swElapsedMs;
        int lSec = idiv(lapMs, 1000);
        swLapCount++;
        String entry = pad2(swLapCount) + "   +" + pad2(idiv(lSec, 60)) + ":" + pad2(lSec % 60) + "." + pad2(idiv(lapMs, 10) % 100) +
                       "   " + pad2(idiv(tot, 60)) + ":" + pad2(tot % 60);
        swLaps[3] = swLaps[2]; swLaps[2] = swLaps[1]; swLaps[1] = swLaps[0]; swLaps[0] = entry;
      }
    } else {
      swRunning = 0; swElapsedMs = 0; swLastLapMs = 0; swLapCount = 0;
      swLaps[0] = ""; swLaps[1] = ""; swLaps[2] = ""; swLaps[3] = "";
    }
    needFullRedraw = 1; drawMainContent(); return;
  }

  // ASK AI (4) - Full Width
  if (currentMode == 4) {
    if (y >= 154 && y <= 180) {
      if (x < 110) {
        askQuestion = "What time is it?";
        askAnswer = "It's " + pad2(curHour) + ":" + pad2(curMin) + ":" + pad2(curSec) + "!";
      } else if (x < 210) {
        askQuestion = "Timer 10";
        tmMode = 0; tmTotalSec = 600; tmRemainSec = 600; tmRunning = 0;
        askAnswer = "Timer set to 10 minutes! Open TIMER to start.";
      } else {
        btConnected = 1; btPlaying = 1; lastBtTickMs = millis(); BLE.connectPhone();
        currentMode = 5; redrawScreen(); return;
      }
      needFullRedraw = 1; drawMainContent(); return;
    }
    if (y >= 184) {
      if (x < 222) { askKeyboardOpen = 1; redrawScreen(); }
      else { askInput = ""; askQuestion = "Hi! Ask Tama anything!"; askAnswer = "Ask me the time, a joke, or say timer 10!"; needFullRedraw = 1; drawMainContent(); }
    }
  }
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);
  pinMode(TFT_BL_PIN, OUTPUT);
  applyBrightness();

  tft.init();
  tft.setRotation(1);
  setThemeColors();

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  BLE.begin("TamaClock-BT");
  lastSecTick = millis();
  lastPhysMs = millis();
  lastStatMs = millis();
  redrawScreen();
  Serial.println("Tama Desk Clock OS ready!");
}

void loop() {
  unsigned long now = millis();
  float dt = clampf((now - lastPhysMs) / 1000.0, 0.001, 0.05);
  lastPhysMs = now;

  int curWifi = WiFi.status();
  if (curWifi != prevWifiStatus) { prevWifiStatus = curWifi; drawTopBar(); }

  // 0. Update Bluetooth Music + dancing note particles
  if (btPlaying) {
    if (now - lastBtTickMs >= 1000) {
      lastBtTickMs = now;
      btSongPosSec++;
      if (btSongPosSec >= BT_DUR[btSongIdx]) { btSongIdx = (btSongIdx + 1) % 4; btSongPosSec = 0; }
      if (currentMode == 5 && !askKeyboardOpen && !menuOpen) drawMainContent();
    }
    if (now - lastNoteMs >= 700) {
      lastNoteMs = now;
      hopPet(24);
      spawnPart(6, (random(0, 2) == 0 ? 12 : 48), 22, (random(0, 10) - 5) * 0.8, -12, 1.3);
    }
  }

  // 1. Update Clock & Alarm
  int prevSec = curSec;
  if (now - lastSecTick >= 1000) {
    lastSecTick = now;
    curSec++;
    if (curSec >= 60) { curSec = 0; curMin++; }
    if (curMin >= 60) { curMin = 0; curHour++; }
    if (curHour >= 24) { curHour = 0; curDay++; curWday = (curWday + 1) % 7; }

    int minKey = curHour * 60 + curMin;
    if (alarmOn && curHour == alarmHour && curMin == alarmMin && alarmFiredMin != minKey) {
      alarmFiredMin = minKey;
      wakePet(); petMood = 2; moodUntilMs = now + 4000; hopPet(80);
    }
  }

  // 2. Update Timer
  if (tmRunning && now - lastTmTick >= 1000) {
    lastTmTick = now;
    if (tmRemainSec > 0) tmRemainSec--;
    else {
      tmRunning = 0;
      if (tmMode == 0) { tmCycles++; tmMode = 1; tmTotalSec = 300; }
      else { tmMode = 0; tmTotalSec = 1500; }
      tmRemainSec = tmTotalSec;
      petHappy = clampf(petHappy + 15, 0, 100);
      petMood = 1; moodUntilMs = now + 3500; hopPet(70);
      needFullRedraw = 1;
    }
    if (currentMode == 2 && !askKeyboardOpen && !menuOpen) drawMainContent();
  }

  // 3. Update Stopwatch
  if (swRunning) {
    swElapsedMs += (now - swLastUpdate);
    swLastUpdate = now;
    if (currentMode == 3 && !askKeyboardOpen && !menuOpen && now - lastSwDrawMs >= 80) {
      lastSwDrawMs = now; drawMainContent();
    }
  }

  if (currentMode == 1 && !askKeyboardOpen && !menuOpen && curSec != prevSec) {
    drawMainContent();
  }

  // 4. Procedural Pet Physics (runs continuously so stats/moods stay live)
  if (petJy > 0 || petVy > 0) {
    petVy -= 200.0 * dt; petJy += petVy * dt; petSq = -0.07;
    if (petJy <= 0) { petJy = 0; petVy = 0; petSq = 0.22; }
  } else petSq *= pow(0.02, dt);

  if (now > blinkAtMs) { blinkUntilMs = now + 140; blinkAtMs = now + 2500 + random(0, 3000); }
  if (now > earAtMs) { earTwitch = 0.35; earAtMs = now + 6000 + random(0, 5000); }
  if (earTwitch > 0) earTwitch -= dt;
  if (!petSleeping && petHappy > 80 && random(0, 1000) < 3) hopPet(46);

  if (ballActive) {
    ballVy += 170.0 * dt; ballX += ballVx * dt; ballY += ballVy * dt;
    if (ballY > PG - 3) { ballY = PG - 3; ballVy = -ballVy * 0.82 - 4; if (random(0, 10) < 5) hopPet(52); }
    if (ballX < 7 || ballX > 57) { ballVx = -ballVx; ballX = clampf(ballX, 7, 57); }
    petTx = clampf((ballX - 32.0) / 12.0, -1, 1); petTy = clampf((ballY - 38.0) / 12.0, -1, 1);
    if (now > ballUntilMs) { ballActive = 0; petHappy = clampf(petHappy + 12, 0, 100); petEnergy = clampf(petEnergy - 10, 0, 100); }
  } else if (petSleeping) { petTx = 0; petTy = 0; }
  else if (now > lookUntilMs) { petTx = 0; petTy = 0; }
  petLx += (petTx - petLx) * min(1.0, dt * 10.0);
  petLy += (petTy - petLy) * min(1.0, dt * 10.0);

  if (foodActive) {
    foodY += 28.0 * dt;
    if (foodY >= 36) {
      foodActive = 0; petHunger = clampf(petHunger - 32, 0, 100); petHappy = clampf(petHappy + 3, 0, 100);
      petMood = 3; moodUntilMs = now + 2200;
      for (int i = 0; i < 4; i++) spawnPart(5, 32, 42, (random(0, 26) - 13), -14 - random(0, 10), 0.7);
    }
  }
  if (petSleeping && random(0, 100) < 4) spawnPart(3, 42, 22, 5, -7, 2.2);

  for (int i = 0; i < 14; i++) {
    if (pType[i] == 0) continue;
    pAge[i] += dt; pX[i] += pVx[i] * dt; pY[i] += pVy[i] * dt;
    if (pType[i] == 5) pVy[i] += 60.0 * dt;
    if (pAge[i] >= pLife[i]) pType[i] = 0;
  }

  if (now - lastStatMs >= 1000) {
    lastStatMs = now;
    if (petSleeping) { petEnergy += 1.2; petHunger += 0.15; petHappy -= 0.05; }
    else { petEnergy -= 0.15; petHunger += 0.35; petHappy -= 0.2 + (petHunger > 70 ? 0.3 : 0); }
    petEnergy = clampf(petEnergy, 0, 100); petHunger = clampf(petHunger, 0, 100); petHappy = clampf(petHappy, 0, 100);
    if (currentMode == 0 && !askKeyboardOpen && !menuOpen) drawHomeRightPanel();
  }

  if (now - lastDrawMs >= 55) {
    lastDrawMs = now;
    if (!askKeyboardOpen && !menuOpen) {
      drawTama();
      if (currentMode == 5) drawMusicViz();
    }
  }

  // 5. Poll Touch
  int tx = 0, ty = 0;
  if (now - lastTouchMs > 200 && tft.getTouch(&tx, &ty)) {
    lastTouchMs = now;
    handleTouch(tx, ty);
  }
}
