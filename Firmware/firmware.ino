/*
 * Bunny / Tamagotchi Pomodoro & Table Clock for ESP32-S3 2.8" TFT (320x240 Landscape)
 * Compatible with ESP32-S3 TFT Simulator & TFT_eSPI Touch
 */

#include <Arduino.h>
#include <WiFi.h>
#include <TFT_eSPI.h>

// ===================== USER CONFIGURATION =====================
const char* WIFI_SSID     = "Salim";
const char* WIFI_PASSWORD = "physics1st2nd";
const char* OPENROUTER_API_KEY = "YOUR_OPENROUTER_API_KEY";
const char* OPENROUTER_MODEL   = "openrouter/free";

#define TFT_BL_PIN 45

TFT_eSPI tft = TFT_eSPI();

// ===================== THEME COLORS (RGB565) =====================
int darkMode = 1;
uint16_t colBg      = 0x10A3;
uint16_t colCard    = 0x18E5;
uint16_t colAccent  = 0xFD79;
uint16_t colAccent2 = 0x867D;
uint16_t colText    = 0xFFFF;
uint16_t colSub     = 0xAD55;
uint16_t colBtn     = 0x2968;
uint16_t colBtnTxt  = 0xFFFF;

// ===================== APP STATE =====================
// Modes: 0 = TAMA (Full Screen), 1 = CLOCK, 2 = POMO, 3 = STOPWATCH, 4 = ASK
int currentMode = 0;
int is24Hour = 0;
int brightnessLevels[4] = {65, 140, 210, 255};
int brightnessIdx = 2;

// Clock state
unsigned long lastSecTick = 0;
int curHour = 13;
int curMin  = 50;
int curSec  = 0;
int curDay  = 4;
int curMonth = 12;
int curWday = 5; // Fri

// Pomodoro state (0 = FOCUS, 1 = SHORT BREAK, 2 = LONG BREAK)
int pomoPhase = 0;
int pomoRunning = 0;
int pomoFocusMin = 25;
int pomoShortMin = 5;
int pomoLongMin  = 15;
int pomoSecondsLeft = 1500;
int pomoCompleted = 0;
unsigned long lastPomoTick = 0;

// Stopwatch / Custom Timer state
int swRunning = 0;
int swCountdown = 0;
int swTargetSec = 60;
unsigned long swElapsedMs = 0;
unsigned long swLastUpdate = 0;
unsigned long lastSwDrawMs = 0;
String swLapStr = "Lap: --:--.-";

// Q&A + Keyboard state
int askKeyboardOpen = 0;
int kbSymMode = 0;
String askInput = "";
String askQuestion = "Tap TYPE to ask!";
String askAnswer = "Ask me anything about study, math, or science!";
int askPending = 0;

// Tamagotchi animation state (0=IDLE, 1=BLINK, 2=HAPPY, 3=FOCUS, 4=SLEEP, 5=THINK, 6=WRITE)
int bunnyMood = 0;
int bunnyFrame = 0;
unsigned long lastBlinkMs = 0;
unsigned long lastFrameMs = 0;
unsigned long happyUntilMs = 0;
unsigned long writeUntilMs = 0;
int showHeart = 0;
int heartYOffset = 0;
String bunnyMessage = "Tap to pet!";
unsigned long msgUntilMs = 0;
int menuOpen = 0;

unsigned long lastTouchMs = 0;
int needFullRedraw = 1;
int prevWifiStatus = -1;

// ===================== TAMAGOTCHI PIXEL PET (22x16, Pastel Rainbow) =====================
// 0=transparent, 1=dark eyes/nose, 2=pastel rainbow body, 3=cheek blush, 4=tail shade
const char* TAMA_ROWS[16] = {
  "0002200000022000000000",
  "0022220000222200000000",
  "0022222222222200000000",
  "0222222222222220000000",
  "0222222222222222000000",
  "2222122222122222000000",
  "2223222122232222000000",
  "2222222222222222200000",
  "2222222222222222200440",
  "2222222222222222224444",
  "2222222222222222224444",
  "0222222222222222224440",
  "0222222222222222244400",
  "0022222222222222440000",
  "0022200022200022200000",
  "0002000002000002000000"
};

const char* HEART_ROWS[6] = {
  "0110110",
  "1111111",
  "1111111",
  "0111110",
  "0011100",
  "0001000"
};

const char* KB_ALPHA[3] = { "QWERTYUIOP", "ASDFGHJKL?", "ZXCVBNM" };
const char* KB_SYM[3]   = { "1234567890", "+-*/=()!:,", "'\"@#$%&" };

// ===================== HELPERS =====================
int idiv(int a, int b) {
  return (a - (a % b)) / b;
}

void setThemeColors() {
  if (darkMode) {
    colBg = 0x10A3; colCard = 0x18E5; colAccent = 0xFD79;
    colAccent2 = 0x867D; colText = 0xFFFF; colSub = 0xAD55;
    colBtn = 0x2968; colBtnTxt = 0xFFFF;
  } else {
    colBg = 0xFFBC; colCard = 0xFFFF; colAccent = 0xF413;
    colAccent2 = 0x5D9B; colText = 0x2945; colSub = 0x7BCF;
    colBtn = 0xF6F8; colBtnTxt = 0x2945;
  }
}

void applyBrightness() {
  analogWrite(TFT_BL_PIN, brightnessLevels[brightnessIdx]);
}

String pad2(int n) {
  if (n < 10) return "0" + String(n);
  return String(n);
}

// ===================== DRAW TAMAGOTCHI PET (320x240 Landscape) =====================
void drawSparkle(int x, int y, uint16_t col) {
  tft.fillRect(x - 3, y, 7, 2, col);
  tft.fillRect(x, y - 3, 2, 7, col);
}

uint16_t tamaGradColor(int r, int c, char ch) {
  if (ch == '1') return 0x1084;
  if (ch == '3') return (bunnyMood == 2) ? 0xFB36 : 0xFCD6;
  if (ch == '4') return 0x6EDF;
  int diag = c * 2 + r;
  if (diag < 11) return 0xAFE5; // Pastel mint green
  if (diag < 18) return 0xFFEC; // Pastel cream yellow
  if (diag < 25) return 0xFDD8; // Pastel peach pink
  return 0x9F7F;                // Pastel baby blue
}

void drawTamaSprite(int bx, int by, int sc, int yBounce) {
  for (int r = 0; r < 16; r++) {
    for (int c = 0; c < 22; c++) {
      char ch = TAMA_ROWS[r][c];
      if (r == 5 && (c == 4 || c == 10)) {
        if (bunnyMood == 1 || bunnyMood == 4) ch = '2';
        else if (bunnyMood == 5) {
          // Looking up while thinking
          if (r == 5) ch = '2';
        }
      }
      if (bunnyMood == 5 && r == 4 && (c == 4 || c == 10)) ch = '1';
      if (bunnyMood == 2 && r == 4 && (c == 4 || c == 10)) ch = '1';
      if (bunnyMood == 2 && r == 5 && (c == 4 || c == 10)) ch = '2';
      if (ch == '0') continue;
      uint16_t col = tamaGradColor(r, c, ch);
      tft.fillRect(bx + c * sc, by + r * sc + yBounce, sc, sc, col);
    }
  }
}

void drawBunny() {
  if (currentMode == 0) {
    // Full-screen Tamagotchi view
    uint16_t skyCol = 0x0842;
    tft.fillRect(12, 38, 296, 166, skyCol);

    uint16_t spCol1 = (bunnyFrame == 0) ? 0xB5DF : 0x5AEB;
    uint16_t spCol2 = (bunnyFrame == 0) ? 0x5AEB : 0xB5DF;
    tft.fillRect(36, 52, 3, 3, spCol1);
    tft.fillRect(272, 58, 3, 3, spCol2);
    tft.fillRect(68, 76, 2, 2, spCol2);
    tft.fillRect(244, 84, 2, 2, spCol1);
    tft.fillRect(48, 154, 2, 2, spCol1);
    tft.fillRect(278, 148, 2, 2, spCol2);

    int sc = 7; // 22 * 7 = 154x112
    int bx = 83;
    int by = 74;
    int yBounce = (bunnyFrame == 1) ? 3 : 0;
    drawTamaSprite(bx, by, sc, yBounce);

    if (showHeart) {
      int hx = 216;
      int hy = 66 - heartYOffset;
      if (hy < 42) hy = 42;
      for (int r = 0; r < 6; r++) {
        for (int c = 0; c < 7; c++) {
          if (HEART_ROWS[r][c] == '1') {
            tft.fillRect(hx + c * 3, hy + r * 3, 3, 3, 0xF98C);
          }
        }
      }
    }

    if (bunnyMood == 4) {
      tft.setTextColor(0xB5DF, skyCol);
      tft.drawString(bunnyFrame == 0 ? "zZ" : "Zz", 220, 56, 2);
    } else if (bunnyMood == 5) {
      tft.fillRoundRect(204, 46, 62, 30, 10, 0xFFFF);
      tft.fillCircle(198, 82, 4, 0xFFFF);
      tft.fillCircle(190, 92, 3, 0xFFFF);
      tft.setTextColor(0x1084, 0xFFFF);
      tft.drawCentreString(bunnyFrame == 0 ? ". ." : "...", 235, 54, 2);
    } else if (bunnyMood == 6) {
      int py = (bunnyFrame == 0) ? 130 : 124;
      tft.fillRect(246, py, 7, 22, 0xFFE0);
      tft.fillRect(246, py - 4, 7, 4, 0xFB36);
      tft.fillRect(248, py + 22, 3, 5, 0x1084);
      tft.drawLine(232, 162, 264, 162, 0x9F7F);
      if (bunnyFrame == 1) tft.drawLine(232, 168, 256, 168, 0xAFE5);
    }
    return;
  }

  uint16_t skyCol = 0x0842;
  tft.fillRect(12, 40, 90, 148, skyCol);

  // Subtle twinkling stars
  uint16_t spCol1 = (bunnyFrame == 0) ? 0xB5DF : 0x5AEB;
  uint16_t spCol2 = (bunnyFrame == 0) ? 0x5AEB : 0xB5DF;
  tft.fillRect(20, 48, 2, 2, spCol1);
  tft.fillRect(88, 54, 2, 2, spCol2);
  tft.fillRect(36, 62, 2, 2, spCol2);
  tft.fillRect(74, 46, 2, 2, spCol1);

  int bx = 14;
  int by = 104;
  int sc = 4; // 22 * 4 = 88x64
  int yBounce = (bunnyFrame == 1) ? 2 : 0;

  drawTamaSprite(bx, by, sc, yBounce);

  if (showHeart) {
    int hx = 74;
    int hy = 72 - heartYOffset;
    if (hy < 44) hy = 44;
    for (int r = 0; r < 6; r++) {
      for (int c = 0; c < 7; c++) {
        if (HEART_ROWS[r][c] == '1') {
          tft.fillRect(hx + c * 2, hy + r * 2, 2, 2, 0xF98C);
        }
      }
    }
  }

  if (bunnyMood == 4) {
    tft.setTextColor(0xB5DF, skyCol);
    tft.setTextSize(1);
    tft.drawString(bunnyFrame == 0 ? "zZ" : "Zz", 76, 80, 1);
  }
  else if (bunnyMood == 5) {
    // THINKING bubble above head
    tft.fillRoundRect(52, 54, 42, 24, 8, 0xFFFF);
    tft.fillCircle(48, 84, 3, 0xFFFF);
    tft.fillCircle(42, 92, 2, 0xFFFF);
    tft.setTextColor(0x1084, 0xFFFF);
    String dots = (bunnyFrame == 0) ? ". ." : "...";
    tft.drawCentreString(dots, 73, 61, 1);
  }
  else if (bunnyMood == 6) {
    // WRITING: animated pencil + lines
    int py = (bunnyFrame == 0) ? 132 : 128;
    tft.fillRect(82, py, 5, 16, 0xFFE0);     // pencil body
    tft.fillRect(82, py - 3, 5, 3, 0xFB36);  // eraser
    tft.fillRect(83, py + 16, 3, 4, 0x1084); // tip
    tft.drawLine(72, 154, 92, 154, 0x9F7F);
    if (bunnyFrame == 1) tft.drawLine(72, 158, 86, 158, 0xAFE5);
  }
}

// ===================== UI DRAWING (320x240 Landscape) =====================
void drawTopBar() {
  tft.fillRect(0, 0, 320, 28, colCard);
  tft.drawLine(0, 28, 320, 28, colBtn);

  // Corner 3-line hamburger menu button (x=4..32, y=3..25)
  uint16_t mBg = menuOpen ? colAccent : colBtn;
  uint16_t mFg = menuOpen ? 0x10A3 : colBtnTxt;
  tft.fillRoundRect(6, 4, 26, 20, 4, mBg);
  tft.fillRect(11, 8, 16, 2, mFg);
  tft.fillRect(11, 13, 16, 2, mFg);
  tft.fillRect(11, 18, 16, 2, mFg);

  tft.setTextColor(colAccent, colCard);
  tft.setTextSize(1);
  const char* modeTitles[5] = {"PET", "CLOCK", "POMO", "TIMER", "ASK AI"};
  tft.drawString("Tama · " + String(modeTitles[currentMode]), 40, 9, 1);

  uint16_t dotCol = (WiFi.status() == WL_CONNECTED) ? 0x2E8B : 0xFBE0;
  tft.fillCircle(146, 14, 4, dotCol);

  tft.fillRoundRect(206, 4, 48, 20, 5, colBtn);
  tft.setTextColor(colBtnTxt, colBtn);
  tft.drawCentreString(darkMode ? "DARK" : "LITE", 230, 9, 1);

  tft.fillRoundRect(260, 4, 52, 20, 5, colBtn);
  tft.drawCentreString("BL:" + String(brightnessIdx + 1), 286, 9, 1);
}

void drawMenuOverlay() {
  if (!menuOpen) return;
  tft.fillRoundRect(6, 32, 136, 192, 8, colCard);
  tft.drawRoundRect(6, 32, 136, 192, 8, colAccent);
  const char* labels[5] = {"TAMA HOME", "CLOCK", "POMO TIMER", "STOPWATCH", "ASK AI"};
  for (int i = 0; i < 5; i++) {
    int y = 38 + i * 36;
    int active = (currentMode == i);
    uint16_t bg = active ? colAccent : colBtn;
    uint16_t fg = active ? 0x10A3 : colBtnTxt;
    tft.fillRoundRect(14, y, 120, 30, 6, bg);
    tft.setTextColor(fg, bg);
    tft.drawCentreString(labels[i], 74, y + 10, 1);
  }
}

void drawBunnyCard() {
  if (currentMode == 0) {
    tft.fillRoundRect(8, 34, 304, 198, 10, colCard);
    drawBunny();
    tft.fillRect(12, 206, 296, 22, colCard);
    tft.setTextColor(colSub, colCard);
    String msg = (millis() < msgUntilMs) ? bunnyMessage : (bunnyMood == 5 ? "Thinking..." : bunnyMood == 6 ? "Writing!" : "Tap to pet!  (Menu in top-left)");
    tft.drawCentreString(msg, 160, 212, 1);
    return;
  }
  tft.fillRoundRect(8, 34, 98, 198, 10, colCard);
  drawBunny();

  tft.fillRect(12, 194, 90, 28, colCard);
  tft.setTextColor(colSub, colCard);
  String msg = (millis() < msgUntilMs) ? bunnyMessage : (bunnyMood == 5 ? "Thinking..." : bunnyMood == 6 ? "Writing!" : "Tap to pet!");
  tft.drawCentreString(msg.slice(0, 14), 57, 204, 1);
}

void drawMainContent() {
  if (currentMode == 0) {
    needFullRedraw = 0;
    return;
  }
  if (needFullRedraw) {
    tft.fillRoundRect(112, 34, 200, 198, 10, colCard);
  }

  const char* wdays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

  if (currentMode == 1) {
    int dispH = curHour;
    const char* ampm = "";
    if (!is24Hour) {
      ampm = (curHour >= 12) ? "PM" : "AM";
      dispH = curHour % 12;
      if (dispH == 0) dispH = 12;
    }

    String tStr = pad2(dispH) + ":" + pad2(curMin) + ":" + pad2(curSec);
    tft.fillRect(120, 48, 184, 34, colCard);
    tft.setTextColor(colText, colCard);
    tft.drawCentreString(tStr, 212, 52, 3);

    String subStr = String(wdays[curWday % 7]) + ", Dec " + pad2(curDay) + "  " + (is24Hour ? "24H" : ampm);
    tft.fillRect(120, 92, 184, 18, colCard);
    tft.setTextColor(colAccent2, colCard);
    tft.drawCentreString(subStr, 212, 94, 1);

    tft.fillRoundRect(120, 134, 56, 34, 6, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString(is24Hour ? "12H" : "24H", 148, 146, 1);

    tft.fillRoundRect(182, 134, 56, 34, 6, colBtn);
    tft.drawCentreString("+1 HR", 210, 146, 1);

    tft.fillRoundRect(244, 134, 58, 34, 6, colBtn);
    tft.drawCentreString("+1 MIN", 273, 146, 1);

    tft.fillRoundRect(120, 176, 56, 34, 6, colBtn);
    tft.drawCentreString("-1 MIN", 148, 188, 1);

    tft.fillRoundRect(182, 176, 56, 34, 6, colBtn);
    tft.drawCentreString("+1 DAY", 210, 188, 1);

    tft.fillRoundRect(244, 176, 58, 34, 6, colBtn);
    tft.drawCentreString("00 SEC", 273, 188, 1);
  }
  else if (currentMode == 2) {
    const char* pName = (pomoPhase == 0) ? "FOCUS TIME" : (pomoPhase == 1) ? "SHORT BREAK" : "LONG BREAK";
    uint16_t pCol = (pomoPhase == 0) ? colAccent : colAccent2;

    tft.fillRoundRect(126, 40, 172, 24, 5, colBtn);
    tft.setTextColor(pCol, colBtn);
    tft.drawCentreString(String(pName) + " >", 212, 47, 1);

    int m = idiv(pomoSecondsLeft, 60);
    int s = pomoSecondsLeft % 60;
    tft.fillRect(120, 72, 184, 34, colCard);
    tft.setTextColor(colText, colCard);
    tft.drawCentreString(pad2(m) + ":" + pad2(s), 212, 76, 3);

    tft.fillRect(120, 112, 184, 14, colCard);
    tft.setTextColor(colSub, colCard);
    tft.drawCentreString("Cycles: " + String(pomoCompleted) + "  (Tap title)", 212, 114, 1);

    tft.fillRoundRect(120, 136, 42, 30, 5, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("-5m", 141, 146, 1);
    tft.fillRoundRect(166, 136, 42, 30, 5, colBtn);
    tft.drawCentreString("-1m", 187, 146, 1);
    tft.fillRoundRect(212, 136, 42, 30, 5, colBtn);
    tft.drawCentreString("+1m", 233, 146, 1);
    tft.fillRoundRect(258, 136, 44, 30, 5, colBtn);
    tft.drawCentreString("+5m", 280, 146, 1);

    uint16_t sBg = pomoRunning ? 0xFBE0 : colAccent;
    tft.fillRoundRect(120, 174, 88, 38, 7, sBg);
    tft.setTextColor(0x10A3, sBg);
    tft.drawCentreString(pomoRunning ? "PAUSE" : "START", 164, 188, 1);

    tft.fillRoundRect(214, 174, 88, 38, 7, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("RESET", 258, 188, 1);
  }
  else if (currentMode == 3) {
    tft.fillRect(120, 42, 184, 22, colCard);
    tft.setTextColor(colAccent2, colCard);
    tft.drawCentreString(swCountdown ? "COUNTDOWN" : "STOPWATCH", 212, 46, 2);

    unsigned long dispMs = swElapsedMs;
    if (swCountdown) {
      unsigned long tgtMs = swTargetSec * 1000;
      dispMs = (swElapsedMs < tgtMs) ? (tgtMs - swElapsedMs) : 0;
    }
    int totalSec = idiv(dispMs, 1000);
    int m = idiv(totalSec, 60) % 100;
    int s = totalSec % 60;
    int d = idiv(dispMs, 100) % 10;

    tft.fillRect(120, 74, 184, 34, colCard);
    tft.setTextColor(colText, colCard);
    tft.drawCentreString(pad2(m) + ":" + pad2(s) + "." + String(d), 212, 76, 3);

    tft.fillRect(120, 114, 184, 14, colCard);
    tft.setTextColor(colSub, colCard);
    String info = swCountdown ? ("Target: " + pad2(idiv(swTargetSec, 60)) + ":" + pad2(swTargetSec % 60)) : swLapStr;
    tft.drawCentreString(info, 212, 115, 1);

    if (swCountdown) {
      tft.fillRoundRect(120, 136, 42, 30, 5, colBtn);
      tft.setTextColor(colBtnTxt, colBtn);
      tft.drawCentreString("-10s", 141, 146, 1);
      tft.fillRoundRect(166, 136, 42, 30, 5, colBtn);
      tft.drawCentreString("+10s", 187, 146, 1);
      tft.fillRoundRect(212, 136, 42, 30, 5, colBtn);
      tft.drawCentreString("+1m", 233, 146, 1);
      tft.fillRoundRect(258, 136, 44, 30, 5, colAccent2);
      tft.setTextColor(0x10A3, colAccent2);
      tft.drawCentreString("UP/DN", 280, 146, 1);
    } else {
      tft.fillRoundRect(120, 136, 88, 30, 5, colBtn);
      tft.setTextColor(colBtnTxt, colBtn);
      tft.drawCentreString("LAP", 164, 146, 1);
      tft.fillRoundRect(214, 136, 88, 30, 5, colAccent2);
      tft.setTextColor(0x10A3, colAccent2);
      tft.drawCentreString("UP/DN", 258, 146, 1);
    }

    uint16_t sBg = swRunning ? 0xFBE0 : colAccent2;
    tft.fillRoundRect(120, 174, 88, 38, 7, sBg);
    tft.setTextColor(0x10A3, sBg);
    tft.drawCentreString(swRunning ? "PAUSE" : "START", 164, 188, 1);

    tft.fillRoundRect(214, 174, 88, 38, 7, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("RESET", 258, 188, 1);
  }
  else if (currentMode == 4) {
    tft.fillRect(118, 40, 188, 126, colCard);
    tft.setTextColor(colAccent, colCard);
    tft.drawString("Q: " + askQuestion.slice(0, 26), 120, 42, 1);
    tft.drawLine(118, 55, 304, 55, colBtn);

    tft.setTextColor(colText, colCard);
    int yPos = 62;
    int startIdx = 0;
    for (int line = 0; line < 7; line++) {
      String chunk = askAnswer.slice(startIdx, startIdx + 29);
      if (chunk == "") break;
      tft.drawString(chunk, 120, yPos, 1);
      yPos += 14;
      startIdx += 29;
    }

    tft.fillRoundRect(120, 174, 122, 38, 7, colAccent);
    tft.setTextColor(0x10A3, colAccent);
    tft.drawCentreString("TYPE QUESTION", 181, 188, 1);

    tft.fillRoundRect(248, 174, 56, 38, 7, colBtn);
    tft.setTextColor(colBtnTxt, colBtn);
    tft.drawCentreString("CLEAR", 276, 188, 1);
  }

  needFullRedraw = 0;
}

void drawKeyboard() {
  tft.fillRect(0, 30, 320, 210, colBg);

  tft.fillRoundRect(6, 34, 250, 32, 6, colCard);
  tft.drawRoundRect(6, 34, 250, 32, 6, colAccent);
  bunnyMood = 5;
  drawTamaSprite(10, 42, 1, bunnyFrame);
  tft.setTextColor(colText, colCard);
  tft.drawString(askInput.slice(-30) + "|", 38, 45, 1);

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
  tft.setTextColor(0x10A3, colAccent);
  tft.drawCentreString("SEND", 281, 207, 1);
}

void redrawScreen() {
  tft.fillScreen(colBg);
  drawTopBar();
  if (askKeyboardOpen) {
    drawKeyboard();
    drawMenuOverlay();
    return;
  }
  needFullRedraw = 1;
  drawBunnyCard();
  drawMainContent();
  drawMenuOverlay();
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
      "X-Title": "Bunny-Pomodoro-Timer"
    },
    body: JSON.stringify({
      model: OPENROUTER_MODEL,
      max_tokens: 120,
      messages: [
        { role: "system", content: "You are a cute study buddy Tamagotchi pet on a tiny desk clock. Reply in plain text without markdown, under 30 words." },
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
    writeUntilMs = millis() + 4500;
    bunnyMood = 6;
    bunnyMessage = "Writing!";
    msgUntilMs = millis() + 4500;
    needFullRedraw = 1;
    if (!askKeyboardOpen) redrawScreen();
  })
  .catch(function(err) {
    askPending = 0;
    askAnswer = "Fetch error: " + String(err.message);
    Serial.println("[ASK] " + askAnswer);
    needFullRedraw = 1;
    if (!askKeyboardOpen) redrawScreen();
  });
}

// ===================== TOUCH HANDLER =====================
void handleKeyboardTouch(int x, int y) {
  if (y >= 34 && y <= 66 && x >= 262) {
    askKeyboardOpen = 0;
    redrawScreen();
    return;
  }

  const char* r0 = kbSymMode ? KB_SYM[0] : KB_ALPHA[0];
  const char* r1 = kbSymMode ? KB_SYM[1] : KB_ALPHA[1];
  const char* r2 = kbSymMode ? KB_SYM[2] : KB_ALPHA[2];

  if (y >= 72 && y <= 108) {
    int col = idiv(x - 4, 31);
    if (col >= 0 && col < 10) {
      askInput += String(r0[col]);
      drawKeyboard();
    }
    return;
  }
  if (y >= 112 && y <= 148) {
    int col = idiv(x - 4, 31);
    if (col >= 0 && col < 10) {
      askInput += String(r1[col]);
      drawKeyboard();
    }
    return;
  }
  if (y >= 152 && y <= 188) {
    if (x < 48) {
      kbSymMode = !kbSymMode;
      drawKeyboard();
    } else if (x >= 268) {
      askInput = askInput.slice(0, -1);
      drawKeyboard();
    } else {
      int col = idiv(x - 51, 31);
      if (col >= 0 && col < 7) {
        askInput += String(r2[col]);
        drawKeyboard();
      }
    }
    return;
  }
  if (y >= 192) {
    if (x < 56) {
      askInput = "";
      drawKeyboard();
    } else if (x >= 60 && x <= 206) {
      askInput += " ";
      drawKeyboard();
    } else if (x >= 210 && x <= 242) {
      askInput += ".";
      drawKeyboard();
    } else if (x >= 246) {
      if (askInput != "") {
        askQuestion = askInput;
        askAnswer = "Tama is thinking...";
        askKeyboardOpen = 0;
        bunnyMessage = "Thinking...";
        msgUntilMs = millis() + 8000;
        redrawScreen();
        askOpenRouter(askQuestion);
      }
    }
  }
}

void handleTouch(int x, int y) {
  if (y < 30) {
    if (x <= 36) {
      menuOpen = !menuOpen;
      redrawScreen();
      return;
    }
    if (x >= 206 && x <= 254) {
      darkMode = !darkMode;
      setThemeColors();
      redrawScreen();
      return;
    }
    if (x >= 260) {
      brightnessIdx = (brightnessIdx + 1) % 4;
      applyBrightness();
      drawTopBar();
      return;
    }
  }

  if (menuOpen) {
    if (x >= 14 && x <= 134 && y >= 38 && y <= 218) {
      int idx = idiv(y - 38, 36);
      if (idx >= 0 && idx < 5) {
        currentMode = idx;
        askKeyboardOpen = 0;
        menuOpen = 0;
        redrawScreen();
        return;
      }
    }
    menuOpen = 0;
    redrawScreen();
    return;
  }

  if (askKeyboardOpen) {
    handleKeyboardTouch(x, y);
    return;
  }

  // Pet the Tamagotchi (full screen in mode 0, or left card in modes 1..4)
  if ((currentMode == 0 && y >= 34 && y <= 232) || (x >= 8 && x <= 106 && y >= 34 && y <= 232)) {
    happyUntilMs = millis() + 2500;
    showHeart = 1;
    heartYOffset = 0;
    const char* quotes[4] = {"You got this!", "Hop! Keep!", "Purr~ Happy!", "Hydrate!"};
    bunnyMessage = quotes[random(0, 4)];
    msgUntilMs = millis() + 2500;
    drawBunnyCard();
    Serial.println("[TAMA] Petted! " + bunnyMessage);
    return;
  }

  // Right card controls (modes 1..4)
  if (x >= 112 && x <= 312 && y >= 34 && y <= 232) {
    if (currentMode == 1) {
      if (y >= 134 && y <= 168) {
        if (x < 178) is24Hour = !is24Hour;
        else if (x < 240) curHour = (curHour + 1) % 24;
        else curMin = (curMin + 1) % 60;
      } else if (y >= 176 && y <= 210) {
        if (x < 178) curMin = (curMin + 59) % 60;
        else if (x < 240) { curDay++; curWday = (curWday + 1) % 7; }
        else curSec = 0;
      }
      needFullRedraw = 1;
      drawMainContent();
    }
    else if (currentMode == 2) {
      if (y >= 40 && y <= 66) {
        pomoRunning = 0;
        pomoPhase = (pomoPhase + 1) % 3;
        pomoSecondsLeft = (pomoPhase == 0 ? pomoFocusMin : pomoPhase == 1 ? pomoShortMin : pomoLongMin) * 60;
      } else if (y >= 136 && y <= 166) {
        int delta = (x < 164) ? -5 : (x < 210) ? -1 : (x < 256) ? 1 : 5;
        if (pomoPhase == 0) {
          pomoFocusMin = constrain(pomoFocusMin + delta, 1, 90);
          if (!pomoRunning) pomoSecondsLeft = pomoFocusMin * 60;
        } else if (pomoPhase == 1) {
          pomoShortMin = constrain(pomoShortMin + delta, 1, 30);
          if (!pomoRunning) pomoSecondsLeft = pomoShortMin * 60;
        } else {
          pomoLongMin = constrain(pomoLongMin + delta, 1, 60);
          if (!pomoRunning) pomoSecondsLeft = pomoLongMin * 60;
        }
      } else if (y >= 174 && y <= 212) {
        if (x < 212) {
          pomoRunning = !pomoRunning;
          lastPomoTick = millis();
        } else {
          pomoRunning = 0;
          pomoSecondsLeft = (pomoPhase == 0 ? pomoFocusMin : pomoPhase == 1 ? pomoShortMin : pomoLongMin) * 60;
        }
      }
      needFullRedraw = 1;
      drawMainContent();
    }
    else if (currentMode == 3) {
      if (y >= 136 && y <= 166) {
        if (swCountdown) {
          if (x < 164) swTargetSec = max(10, swTargetSec - 10);
          else if (x < 210) swTargetSec = min(5999, swTargetSec + 10);
          else if (x < 256) swTargetSec = min(5999, swTargetSec + 60);
          else { swCountdown = 0; swRunning = 0; swElapsedMs = 0; }
        } else {
          if (x < 212) {
            int tot = idiv(swElapsedMs, 1000);
            int lm = idiv(tot, 60) % 100;
            int ls = tot % 60;
            int ld = idiv(swElapsedMs, 100) % 10;
            swLapStr = "Lap: " + pad2(lm) + ":" + pad2(ls) + "." + String(ld);
          } else {
            swCountdown = 1; swRunning = 0; swElapsedMs = 0;
          }
        }
      } else if (y >= 174 && y <= 212) {
        if (x < 212) {
          swRunning = !swRunning;
          swLastUpdate = millis();
        } else {
          swRunning = 0;
          swElapsedMs = 0;
          swLapStr = "Lap: --:--.-";
        }
      }
      needFullRedraw = 1;
      drawMainContent();
    }
    else if (currentMode == 4 && y >= 174) {
      if (x < 244) {
        askKeyboardOpen = 1;
        redrawScreen();
      } else {
        askInput = "";
        askQuestion = "Tap TYPE to ask!";
        askAnswer = "Ask me anything about study, math, or science!";
        needFullRedraw = 1;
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
  setThemeColors();

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastSecTick = millis();
  redrawScreen();
  Serial.println("TamaClock (320x240 Landscape) ready!");
}

void loop() {
  unsigned long now = millis();

  // Refresh top bar when WiFi status changes
  int curWifi = WiFi.status();
  if (curWifi != prevWifiStatus) {
    prevWifiStatus = curWifi;
    drawTopBar();
  }

  // 1. Update Clock
  int prevSec = curSec;
  if (now - lastSecTick >= 1000) {
    lastSecTick = now;
    curSec++;
    if (curSec >= 60) { curSec = 0; curMin++; }
    if (curMin >= 60) { curMin = 0; curHour++; }
    if (curHour >= 24) { curHour = 0; curDay++; curWday = (curWday + 1) % 7; }
  }

  // 2. Update Pomodoro
  if (pomoRunning && now - lastPomoTick >= 1000) {
    lastPomoTick = now;
    if (pomoSecondsLeft > 0) {
      pomoSecondsLeft--;
    } else {
      if (pomoPhase == 0) {
        pomoCompleted++;
        pomoPhase = (pomoCompleted % 4 == 0) ? 2 : 1;
        pomoSecondsLeft = (pomoPhase == 2 ? pomoLongMin : pomoShortMin) * 60;
        happyUntilMs = now + 4000;
        bunnyMessage = "Break time!!";
        msgUntilMs = now + 4000;
      } else {
        pomoPhase = 0;
        pomoSecondsLeft = pomoFocusMin * 60;
        bunnyMessage = "Back to work!";
        msgUntilMs = now + 3000;
      }
      needFullRedraw = 1;
    }
    if (currentMode == 2 && !askKeyboardOpen && !menuOpen) drawMainContent();
  }

  // 3. Update Stopwatch / Countdown
  if (swRunning) {
    swElapsedMs += (now - swLastUpdate);
    swLastUpdate = now;
    if (swCountdown && swElapsedMs >= swTargetSec * 1000) {
      swRunning = 0;
      swElapsedMs = swTargetSec * 1000;
      happyUntilMs = now + 4000;
      bunnyMessage = "Time is up!";
      msgUntilMs = now + 4000;
      if (!askKeyboardOpen && !menuOpen) drawBunnyCard();
    }
    if (currentMode == 3 && !askKeyboardOpen && !menuOpen && now - lastSwDrawMs >= 100) {
      lastSwDrawMs = now;
      drawMainContent();
    }
  }

  if (currentMode == 1 && !askKeyboardOpen && !menuOpen && curSec != prevSec) {
    drawMainContent();
  }

  // 4. Tamagotchi Animation
  if (askPending || askKeyboardOpen) {
    bunnyMood = 5; // THINKING
  } else if (now < writeUntilMs) {
    bunnyMood = 6; // WRITING
  } else if (now < happyUntilMs) {
    bunnyMood = 2; // HAPPY
  } else if (pomoRunning && pomoPhase == 0) {
    bunnyMood = 3; // FOCUS
  } else if (now - lastBlinkMs > 3800) {
    bunnyMood = 1; // BLINK
    if (now - lastBlinkMs > 4000) lastBlinkMs = now;
  } else {
    bunnyMood = (curHour >= 23 || curHour < 6) ? 4 : 0;
  }

  if (now - lastFrameMs >= 350) {
    lastFrameMs = now;
    bunnyFrame = (bunnyFrame + 1) % 2;
    if (showHeart) {
      heartYOffset += 3;
      if (heartYOffset > 12) showHeart = 0;
    }
    if (!askKeyboardOpen && !menuOpen) drawBunny();
    else if (askKeyboardOpen && !menuOpen) {
      tft.fillRect(8, 38, 28, 22, colCard);
      drawTamaSprite(10, 42, 1, bunnyFrame);
    }
  }

  if (msgUntilMs > 0 && now >= msgUntilMs) {
    msgUntilMs = 0;
    if (!askKeyboardOpen && !menuOpen) drawBunnyCard();
  }

  // 5. Poll Touch
  int tx = 0;
  int ty = 0;
  if (now - lastTouchMs > 220 && tft.getTouch(&tx, &ty)) {
    lastTouchMs = now;
    handleTouch(tx, ty);
  }
}
