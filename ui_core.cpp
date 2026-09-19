#include "ui.h"
#include <U8g2lib.h>
#include "hardware.h"
#include "comms.h"
#include "state.h"
#include "config.h"
#include <ctype.h>
#include <cstring>
#include <cmath>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

enum UiState { UI_GREETING, UI_DISCOVERY, UI_CONNECTING, UI_CONN_SUCCESS,
               UI_CONN_FAILED, UI_DASHBOARD, UI_RECONNECT_PROMPT, UI_WORKINPROG };
static UiState uiState = UI_GREETING;

static TopField topFieldSelected = TOP_NONE;

static bool confirmActive = false;
static int confirmChoice = 0;
static bool confirmConsumed = false;

static bool calibUiActive = false;

static char cachedTopMode[32] = "";
static char cachedCenter[64] = "";
static char cachedBottomLeft[48] = "";
static unsigned long cachedDrawTime = 0;

void drawBorder() {
  u8g2.drawFrame(0, 0, u8g2.getDisplayWidth(), u8g2.getDisplayHeight());
}

void clipToWidth(char *s, int maxW, const uint8_t *font) {
  if (!s) return;
  u8g2.setFont(font);
  while (u8g2.getStrWidth(s) > maxW && strlen(s) > 1) s[strlen(s)-1] = '\0';
}

void drawHomeIcon(int x, int y) {
  u8g2.drawTriangle(x, y+2, x+6, y-2, x+12, y+2);
  u8g2.drawBox(x+2, y+2, 8, 6);
  u8g2.setFont(FONT_TINY);
  u8g2.drawStr(x+2, y+10, "H");
}

void normalizeNameForDisplay(char *out, int outLen, const char *in, const uint8_t addr[6]) {
  if (!out || outLen <= 0) return;
  if (!in || in[0] == '\0') {
    if (addr) {
      snprintf(out, outLen, "%02X%02X%02X", addr[3], addr[4], addr[5]);
    } else {
      out[0] = '\0';
    }
    return;
  }

  int i = 0, j = 0;
  while (in[i] && isspace((unsigned char)in[i])) i++;
  for (; in[i] && j < outLen - 1; ++i) {
    char c = in[i];
    if (c >= 32 && c < 127) out[j++] = c;
  }
  while (j > 0 && isspace((unsigned char)out[j-1])) j--;
  if (j == 0) {
    if (addr) snprintf(out, outLen, "%02X%02X%02X", addr[3], addr[4], addr[5]);
    else out[0] = '\0';
  } else {
    out[j] = '\0';
  }
}

// Updated drawTopLine:
// - Right field shows the local speed value in EVERY mode (R-19 owner: the
//   top-right slot stays SPEED in 2WD1M too — steering trim/limit get their own
//   SW overlay instead of the top bar).
// - Shows speedValue directly so adjustments appear immediately (100..255, 5-unit steps).
void drawTopLine(const char *modeName, int /*speed*/) {
  const int margin = 4;
  const int padding = 4;
  int displayW = u8g2.getDisplayWidth();

  // Determine which mode the top line is currently showing (preview wins).
  int shownModeIdx = modeIndex;
  if (previewModeIndex != -1 && previewModeIndex >= 0 && previewModeIndex < MODE_COUNT) {
    shownModeIdx = previewModeIndex;
  }
  const bool modeIs2wd1m = false; // R-19: right slot is SPEED in all modes (was: steer limit in 2WD1M)

  // Right-side value: speed (all modes).
  char rightStr[8];
  if (modeIs2wd1m) {
    snprintf(rightStr, sizeof(rightStr), "%d", steerValue);
  } else {
    int shownSpeed = speedValue;
    snprintf(rightStr, sizeof(rightStr), "%d", shownSpeed);
  }

  const char *displayModeName = modeName;
  if (previewModeIndex != -1 && previewModeIndex >= 0 && previewModeIndex < MODE_COUNT) {
    displayModeName = MODE_NAMES[previewModeIndex];
  }

  char modeBuf[64];
  safeCopyStr(modeBuf, displayModeName ? displayModeName : "", sizeof(modeBuf));
  u8g2.setFont(FONT_SMALL);

  int rightW = u8g2.getStrWidth(rightStr);
  int maxModeArea = displayW - margin*2 - rightW - padding*2 - 4;
  if (maxModeArea < 20) maxModeArea = 20;
  clipToWidth(modeBuf, maxModeArea, FONT_SMALL);
  int modeW = u8g2.getStrWidth(modeBuf);

  if (topFieldSelected == TOP_MODE) {
    int w = modeW + padding*2;
    int h = 12;
    u8g2.drawBox(margin - 2, 4, w, h);
    u8g2.setDrawColor(0);
    u8g2.setFont(FONT_SMALL);
    u8g2.drawStr(margin + padding, TOP_BAR_HEIGHT - 2, modeBuf);
    u8g2.setDrawColor(1);
  } else {
    u8g2.setFont(FONT_SMALL);
    u8g2.drawStr(margin, TOP_BAR_HEIGHT - 2, modeBuf);
  }

  int rightX = displayW - margin - rightW;
  bool highlightRight = (topFieldSelected == TOP_SPEED || topFieldSelected == TOP_STEER);
  if (highlightRight) {
    int w = rightW + padding*2;
    int h = 12;
    u8g2.drawBox(rightX - padding - 2, 4, w, h);
    u8g2.setDrawColor(0);
    u8g2.setFont(FONT_SMALL);
    u8g2.drawStr(rightX, TOP_BAR_HEIGHT - 2, rightStr);
    u8g2.setDrawColor(1);
  } else {
    u8g2.setFont(FONT_SMALL);
    u8g2.drawStr(rightX, TOP_BAR_HEIGHT - 2, rightStr);
  }
}

// Greeting screen
static void drawGreetingScreen() {
  u8g2.clearBuffer();
  drawBorder();
  int margin = 6;
  int boxW = u8g2.getDisplayWidth() - margin * 2;
  int boxH = 36;
  int boxX = margin;
  int boxY = 12;
  u8g2.drawBox(boxX, boxY, boxW, boxH);
  u8g2.setDrawColor(0);

  // R-30 (round-5): title autofit — largest font that fits the box (was a
  // hard FONT_BIG + clipToWidth, which truncated "Esp32 Remote" to "Esp
  // Remote"), with both lines vertically centered inside the box.
  const char *title = FW_NAME;
  char titleBuf[32]; safeCopyStr(titleBuf, title, sizeof(titleBuf));
  const uint8_t* tFonts[3] = { FONT_BIG, FONT_SMALL, FONT_TINY };
  const uint8_t* titleFont = tFonts[0];
  u8g2.setFont(titleFont);
  if (u8g2.getStrWidth(titleBuf) > boxW - 12) {
    titleFont = tFonts[1];
    u8g2.setFont(titleFont);
    if (u8g2.getStrWidth(titleBuf) > boxW - 12) {
      titleFont = tFonts[2];
      u8g2.setFont(titleFont);
      clipToWidth(titleBuf, boxW - 12, titleFont);
    } else {
      clipToWidth(titleBuf, boxW - 12, titleFont);
    }
  }
  const char *subtitle = "-Press Select-";
  char subBuf[40]; safeCopyStr(subBuf, subtitle, sizeof(subBuf));

  // Active font here is the fitted title font — measure it before switching.
  int tAsc = u8g2.getAscent(), tDsc = u8g2.getDescent();
  u8g2.setFont(FONT_SMALL);
  clipToWidth(subBuf, boxW - 12, FONT_SMALL);
  int sAsc = u8g2.getAscent(), sDsc = u8g2.getDescent();
  const int lineGap = 4;
  int contentH = (tAsc + tDsc) + lineGap + (sAsc + sDsc);
  int yTop = boxY + (boxH - contentH) / 2;
  if (yTop < boxY) yTop = boxY;

  u8g2.setFont(titleFont);
  int tw = u8g2.getStrWidth(titleBuf);
  u8g2.drawStr(boxX + (boxW - tw) / 2, yTop + tAsc, titleBuf);
  u8g2.setFont(FONT_SMALL);
  int sw = u8g2.getStrWidth(subBuf);
  u8g2.drawStr(boxX + (boxW - sw) / 2, yTop + tAsc + lineGap + sAsc, subBuf);
  u8g2.setDrawColor(1);
  u8g2.sendBuffer();
}

void initUI() {
  u8g2.begin();
  u8g2.setFont(FONT_SMALL);
  // R-14 boot splash: project identity from config.h (name + version + vendor).
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x13B_tr);
  int w = u8g2.getDisplayWidth();
  const char *l1 = FW_NAME;
  const char *l3 = FW_VENDOR;
  u8g2.drawStr((w - u8g2.getStrWidth(l1)) / 2, 24, l1);
  u8g2.setFont(u8g2_font_6x10_tf);
  char vline[24];
  snprintf(vline, sizeof(vline), "v%s", FW_VERSION);
  u8g2.drawStr((w - u8g2.getStrWidth(vline)) / 2, 40, vline);
  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr((w - u8g2.getStrWidth(l3)) / 2, 56, l3);
  u8g2.sendBuffer();
  delay(1200);
  uiState = UI_GREETING;
  topFieldSelected = TOP_NONE;
  confirmActive = false; confirmChoice = 0; confirmConsumed = false;
  calibUiActive = false;
  cachedTopMode[0] = '\0'; cachedCenter[0] = '\0'; cachedBottomLeft[0] = '\0';
  cachedDrawTime = millis();

  // NOTE: do NOT reset modeIndex here. loadPersistentState() (called before
  // initUI in setup()) restores the last mode; resetting it to BT would break
  // boot-time mode persistence. Defaults already initialize it to BT (index 0).

  drawGreetingScreen();
  displayNeedsUpdate = true;
}

void uiSetTopField(TopField f) {
  topFieldSelected = f;
  displayNeedsUpdate = true;
}

void uiNotifyAnyInput() {
  if (uiState != UI_GREETING) return;
  uiState = UI_DISCOVERY;
  startDiscovery();
  drawDiscoveryScreen();
  displayNeedsUpdate = true;
}

void uiRequestReturnConfirmation() {
  confirmActive = true;
  confirmChoice = 0;
  confirmConsumed = false;
  displayNeedsUpdate = true;
}

bool uiConsumeReturnConfirmed() {
  if (!confirmActive) return false;
  bool res = (confirmChoice == 1);
  confirmActive = false;
  confirmConsumed = true;
  displayNeedsUpdate = true;
  return res;
}

bool uiIsReturnConfirmationActive() {
  return confirmActive;
}

void uiToggleConfirmChoice(int dir) {
  if (!confirmActive) return;
  if (dir < 0) confirmChoice = 0;
  else if (dir > 0) confirmChoice = 1;
  displayNeedsUpdate = true;
}

void uiCancelReturnConfirmation() {
  confirmActive = false;
  confirmConsumed = false;
  displayNeedsUpdate = true;
}

void uiHandleBackPressed() {
  if (uiState == UI_WORKINPROG) {
    uiState = UI_DISCOVERY;
    drawDiscoveryScreen();
    displayNeedsUpdate = true;
    return;
  }

  if (uiState == UI_DISCOVERY) {
    uiState = UI_GREETING;
    drawGreetingScreen();
    displayNeedsUpdate = true;
    return;
  }
  if (uiState == UI_CONNECTING || uiState == UI_CONN_FAILED) {
    uiState = UI_DISCOVERY;
    drawDiscoveryScreen();
    displayNeedsUpdate = true;
    return;
  }
  if (uiState == UI_DASHBOARD) {
    uiRequestReturnConfirmation();
    displayNeedsUpdate = true;
    return;
  }
  uiState = UI_GREETING;
  drawGreetingScreen();
  displayNeedsUpdate = true;
}

void uiEnterDiscovery() {
  uiState = UI_DISCOVERY;
  drawDiscoveryScreen();
  displayNeedsUpdate = true;
}

void uiEnterConnecting() {
  uiState = UI_CONNECTING;
  drawConnectingScreen_public();
  displayNeedsUpdate = true;
}

void uiEnterConnFailed() {
  uiState = UI_CONN_FAILED;
  drawConnFailedScreen_public();
  displayNeedsUpdate = true;
}

void uiEnterConnSuccess() {
  uiState = UI_CONN_SUCCESS;
  connSuccessStart = millis();
  drawConnSuccessScreen_public();
  displayNeedsUpdate = true;
}

void uiEnterDashboard() {
  uiState = UI_DASHBOARD;
  previewModeIndex = -1;
  drawDashboard();
  displayNeedsUpdate = true;
}

void uiShowReconnectPrompt() {
  uiState = UI_RECONNECT_PROMPT;
  confirmChoice = 0;
  confirmActive = true;
  drawReconnectPrompt_public();
  displayNeedsUpdate = true;
}

bool uiIsDiscovery() { return uiState == UI_DISCOVERY; }
bool uiIsDashboard() { return uiState == UI_DASHBOARD; }
bool uiIsGreeting() { return uiState == UI_GREETING; }
bool uiIsConnecting() { return uiState == UI_CONNECTING; }
bool uiIsConnFailed() { return uiState == UI_CONN_FAILED; }

int uiGetConfirmChoice() {
  return confirmChoice;
}

bool uiIsReconnectPromptActive() {
  return (uiState == UI_RECONNECT_PROMPT) && confirmActive;
}

void uiReconnectChoice(bool retry) {
  confirmActive = false;
  if (retry) {
    uiRetryConnect(); // shows connecting screen, runs the timeout, retries
  } else {
    uiEnterDiscovery();
  }
  displayNeedsUpdate = true;
}

void uiEnterCalibration() {
  calibUiActive = true;
  uiSetCalibSelection(0);
  displayNeedsUpdate = true;
}

void uiExitCalibration() {
  calibUiActive = false;
  displayNeedsUpdate = true;
}

bool uiIsCalibrating() {
  return calibUiActive;
}

void uiSetCalibSelection(int sel) {
  if (sel < 0) sel = 0;
  if (sel > 4) sel = 4;
  calibSelection = sel;
  displayNeedsUpdate = true;
}

int uiGetCalibSelection() {
  return calibSelection;
}

void sendModeByIndex(int idx) {
  if (idx < 0 || idx >= MODE_COUNT) return;
  modeIndex = idx;
  previewModeIndex = -1;
  const char *cmd = MODE_CMDS[idx];
  if (cmd && cmd[0] != '\0') {
    enqueueBTCommandSafe(cmd, true, false);
    char buf[64];
    snprintf(buf, sizeof(buf), "Mode:%s", MODE_NAMES[idx]);
    setStatus(buf);
  }
  displayNeedsUpdate = true;
}

bool isModeAvailable(int idx) {
  // 2026-09-15 (owner decision): ALL modes stay selectable — NAV walks all 9
  // and Select always confirms. Availability only drives the COMING SOON /
  // IN PROGRESS mark (drawAvailMarkBody), so "available" here means "not
  // pure COMING SOON" per the car's CAPS truth (legacy fallback otherwise).
  if (idx < 0 || idx >= MODE_COUNT) return false;
  return carAvailStatus(idx) != AVAIL_CS;
}

int clampInt(int v, int lo, int hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

void uiSaveCalibrationAndSend() {
  if (calibOut < 0.0f) calibOut = 0.0f;
  if (calibOut > 100.0f) calibOut = 100.0f;
  if (calibOff < -90.0f) calibOff = -90.0f;
  if (calibOff > 90.0f) calibOff = 90.0f;

  pidKp = calibKp;
  pidKi = calibKi;
  pidKd = calibKd;
  lastOut = calibOut;
  lastOff = calibOff;

  savePersistentState();

  char line[128];
  snprintf(line, sizeof(line), "CFG;Kp:%.2f;Ki:%.3f;Kd:%.3f;OUT:%d;OFF:%+.2f\n",
           pidKp, pidKi, pidKd, (int)roundf(lastOut), lastOff);
#if defined(ARDUINO_ARCH_ESP32)
  if (btAvailable && SerialBT.connected()) {
    sendBTLineImmediate(line);
  } else {
    enqueueBTCommand(line, false, true);
  }
#else
  enqueueBTCommand(line, false, true);
#endif

  setStatus("Calibration saved");
  uiExitCalibration();
  topFieldSelected = TOP_NONE;
  displayNeedsUpdate = true;
}

void drawConnectionScreen(bool searching) {
  switch (uiState) {
    case UI_GREETING: drawGreetingScreen(); break;
    case UI_DISCOVERY: drawDiscoveryScreen(); break;
    case UI_CONNECTING: drawConnectingScreen_public(); break;
    case UI_CONN_FAILED: drawConnFailedScreen_public(); break;
    case UI_CONN_SUCCESS: drawConnSuccessScreen_public(); break;
    case UI_RECONNECT_PROMPT: drawReconnectPrompt_public(); break;
    case UI_DASHBOARD: drawDashboard(); break;
    case UI_WORKINPROG: drawWorkInProgressScreen(); break;
    default: drawConnectingScreen_public(); break;
  }
}

