#include "ui.h"
#include "comms.h"
#include "state.h"
#include "config.h"
#include <cstring>

// Discovery cache (use DiscoveredDevice from comms.h)
static DiscoveredDevice discovered[MAX_DISC_DEV];
static int discoveredCount = 0;
static int discoveryCursor = 0;
static int discoveryScroll = 0;

// Scrolling
static unsigned long lastScrollTime = 0;
static int scrollOffset = 0;

// Connecting
static unsigned long connectingStart = 0;
static const unsigned long CONNECT_TIMEOUT = CONNECTING_TIMEOUT_MS;
unsigned long connSuccessStart = 0;
static const unsigned long CONN_SUCCESS_MS_LOCAL = CONN_SUCCESS_MS;
static uint8_t pendingTargetAddr[6] = {0};
static char pendingTargetName[32] = "";

// --------------------------- Discovery Screen ---------------------------

void uiAddDiscoveredDevice(const char *name, const uint8_t addr[6]) {
  char norm[DISC_NAME_LEN];
  normalizeNameForDisplay(norm, sizeof(norm), name, addr);

  for (int i = 0; i < discoveredCount; ++i) {
    if (memcmp(discovered[i].mac, addr, 6) == 0) {
      if (strncmp(discovered[i].name, norm, sizeof(discovered[i].name)) != 0) {
        safeCopyStr(discovered[i].name, norm, sizeof(discovered[i].name));
        displayNeedsUpdate = true;
      }
      return;
    }
  }
  if (discoveredCount < (int)(sizeof(discovered)/sizeof(discovered[0]))) {
    safeCopyStr(discovered[discoveredCount].name, norm, sizeof(discovered[discoveredCount].name));
    memcpy(discovered[discoveredCount].mac, addr, 6);
    discoveredCount++;
    displayNeedsUpdate = true;
  }
}

void drawDiscoveryScreen() {
  int n = discoveredCount;

  char headerBuf[32]; snprintf(headerBuf, sizeof(headerBuf), "Select device (%d)", n);

  u8g2.clearBuffer();
  drawBorder();

  int margin = 4; int headerH = 12;
  u8g2.drawBox(margin, 6, u8g2.getDisplayWidth() - margin * 2, headerH);
  u8g2.setDrawColor(0);
  u8g2.setFont(FONT_SMALL);
  char headerClip[40]; safeCopyStr(headerClip, headerBuf, sizeof(headerClip));
  clipToWidth(headerClip, u8g2.getDisplayWidth() - margin * 2 - 8, FONT_SMALL);
  u8g2.drawStr(margin + 4, 6 + 9, headerClip);
  u8g2.setDrawColor(1);

  drawHomeIcon(u8g2.getDisplayWidth() - 18, 8);

  if (n == 0) {
    int boxW = u8g2.getDisplayWidth() - 12; int boxX = 6; int boxY = 28;
    u8g2.drawFrame(boxX, boxY, boxW, 16);
    u8g2.setFont(FONT_SMALL);
    const char *searching = "Searching devices ...";
    char sBuf[64]; safeCopyStr(sBuf, searching, sizeof(sBuf));
    clipToWidth(sBuf, boxW - 8, FONT_SMALL);
    u8g2.drawStr(boxX + 6, boxY + 11, sBuf);
    u8g2.sendBuffer();
    return;
  }

  int y = 26; int rowH = 12; int maxW = u8g2.getDisplayWidth() - 28;
  int windowStart = discoveryScroll;
  if (windowStart < 0) windowStart = 0;
  if (windowStart > n - 4) windowStart = max(0, n - 4);

  for (int i = windowStart; i < n && y <= 56; ++i) {
    char nameBuf[64]; safeCopyStr(nameBuf, discovered[i].name, sizeof(nameBuf));
    // Ensure the list font is active BEFORE measuring (drawHomeIcon above leaves
    // FONT_TINY active; measuring with the wrong font made names overflow).
    u8g2.setFont(FONT_SMALL);
    if (i == discoveryCursor) {
      int w = u8g2.getStrWidth(nameBuf);
      if (w > maxW) {
        if (millis() - lastScrollTime > UI_SCROLL_INTERVAL_MS) { scrollOffset++; lastScrollTime = millis(); }
        int len = strlen(nameBuf);
        char disp[64]; int pos = 0;
        for (int k = 0; k < len && pos < (int)sizeof(disp)-1; ++k) {
          int idx2 = (scrollOffset + k) % len; disp[pos++] = nameBuf[idx2];
        }
        disp[pos] = '\0';
        clipToWidth(disp, maxW, FONT_SMALL);
        int dispW = u8g2.getStrWidth(disp);
        u8g2.drawBox(6, y - 10, dispW + 8, 12);
        u8g2.setDrawColor(0);
        u8g2.setFont(FONT_SMALL);
        u8g2.drawStr(10, y, disp);
        u8g2.setDrawColor(1);
      } else {
        // Short enough: clip defensively, then draw highlighted (always fits).
        clipToWidth(nameBuf, maxW, FONT_SMALL);
        int wf = u8g2.getStrWidth(nameBuf);
        u8g2.drawBox(6, y - 10, wf + 8, 12);
        u8g2.setDrawColor(0);
        u8g2.setFont(FONT_SMALL);
        u8g2.drawStr(10, y, nameBuf);
        u8g2.setDrawColor(1);
      }
    } else {
      char disp[64]; safeCopyStr(disp, nameBuf, sizeof(disp)); clipToWidth(disp, maxW, FONT_SMALL);
      u8g2.setFont(FONT_SMALL);
      u8g2.drawStr(10, y, disp);
    }
    y += rowH;
  }

  u8g2.sendBuffer();
}

// Navigation
void uiDiscoveryNavigate(int dir) {
  if (discoveredCount == 0) return;
  discoveryCursor += dir;
  if (discoveryCursor < 0) discoveryCursor = 0;
  if (discoveryCursor >= discoveredCount) discoveryCursor = discoveredCount - 1;
  scrollOffset = 0;
  if (discoveryCursor < discoveryScroll) discoveryScroll = discoveryCursor;
  if (discoveryCursor >= discoveryScroll + 4) discoveryScroll = discoveryCursor - 3;
  displayNeedsUpdate = true;
}

void uiDiscoverySelect() {
  if (discoveredCount == 0) { discoveredCount = 0; discoveryCursor = 0; startDiscovery(); displayNeedsUpdate = true; return; }
  uiStopAutoReconnect(); // user picked a device manually -> take over
  memcpy(pendingTargetAddr, discovered[discoveryCursor].mac, 6);
  safeCopyStr(pendingTargetName, discovered[discoveryCursor].name, sizeof(pendingTargetName));
  connectingStart = millis();
  uiEnterConnecting();
  bool ok = tryConnectAddr(pendingTargetAddr);
  if (ok) {
    discoveredCount = 0;
    setStatus("Connecting...");
  } else {
    // remain in connecting; uiTick will handle timeout -> conn failed
  }
}

// --------------------------- Connecting / Connect Failed / Success / Reconnect ---------------------------

// Fit a device name inside maxW: try FONT_BIG first (shows the most text),
// fall back to FONT_SMALL if it overflows, and only clip as a last resort.
// Returns the font actually used (the caller draws with it).
static const uint8_t *fitNameToWidth(char *name, int maxW) {
  u8g2.setFont(FONT_BIG);
  if (u8g2.getStrWidth(name) <= maxW) return FONT_BIG;
  u8g2.setFont(FONT_SMALL);
  clipToWidth(name, maxW, FONT_SMALL);
  return FONT_SMALL;
}

void drawConnectingScreen_public() {
  u8g2.clearBuffer(); drawBorder();
  int margin = 6; int boxW = u8g2.getDisplayWidth() - margin * 2; int boxH = 36; int boxX = margin; int boxY = 18;
  u8g2.drawBox(boxX, boxY, boxW, boxH); u8g2.setDrawColor(0); u8g2.setFont(FONT_SMALL);
  const char *label = "Connecting to:"; u8g2.drawStr(boxX + 6, boxY + 10, label);
  char nameBuf[40];
  normalizeNameForDisplay(nameBuf, sizeof(nameBuf), pendingTargetName, pendingTargetAddr);
  // Fit the name inside the box: big font if it fits, small font otherwise,
  // clipped as a last resort - the name always stays inside the screen.
  fitNameToWidth(nameBuf, boxW - 12);
  int tw = u8g2.getStrWidth(nameBuf); int tx = boxX + (boxW - tw) / 2; u8g2.drawStr(tx, boxY + 28, nameBuf);
  u8g2.setDrawColor(1); u8g2.sendBuffer();
}

void drawConnFailedScreen_public() {
  u8g2.clearBuffer(); drawBorder();
  int margin = 8; int boxW = u8g2.getDisplayWidth() - margin * 2; int boxH = 36; int boxX = margin; int boxY = 12;
  u8g2.drawBox(boxX, boxY, boxW, boxH); u8g2.setDrawColor(0); u8g2.setFont(FONT_SMALL);
  const char *label = "Connect failed"; u8g2.drawStr(boxX + 8, boxY + 10, label);

  char nameBuf[40];
  normalizeNameForDisplay(nameBuf, sizeof(nameBuf), pendingTargetName, pendingTargetAddr);
  // Same fit rule as the connecting screen: the name always stays inside.
  fitNameToWidth(nameBuf, boxW - 12);
  int tw = u8g2.getStrWidth(nameBuf); int tx = boxX + (boxW - tw) / 2; u8g2.drawStr(tx, boxY + 28, nameBuf);

  u8g2.setDrawColor(1);
  u8g2.setFont(FONT_SMALL);
  const char *optRetry = "Retry";
  const char *optBack = "Back";
  int optY = u8g2.getDisplayHeight() - 10;
  int gap = 48;
  int retryX = (u8g2.getDisplayWidth() / 2) - gap;
  int backX = (u8g2.getDisplayWidth() / 2) + 8;
  int wR = u8g2.getStrWidth(optRetry) + 8;
  u8g2.drawBox(retryX - 4, optY - 10, wR, 12);
  u8g2.setDrawColor(0);
  u8g2.drawStr(retryX, optY, optRetry);
  u8g2.setDrawColor(1);
  u8g2.drawStr(backX, optY, optBack);

  u8g2.sendBuffer();
}

void drawConnSuccessScreen_public() {
  u8g2.clearBuffer(); drawBorder();
  int margin = 8; int boxW = u8g2.getDisplayWidth() - margin * 2; int boxH = 36; int boxX = margin; int boxY = 18;
  u8g2.drawBox(boxX, boxY, boxW, boxH); u8g2.setDrawColor(0); u8g2.setFont(FONT_BIG);
  const char *msg = "Connected!"; char msgBuf[32]; safeCopyStr(msgBuf, msg, sizeof(msgBuf));
  clipToWidth(msgBuf, boxW - 12, FONT_BIG); int w = u8g2.getStrWidth(msgBuf); int x = boxX + (boxW - w) / 2; int y = boxY + 22; u8g2.drawStr(x, y, msgBuf);
  u8g2.setDrawColor(1); u8g2.sendBuffer();
}

void drawReconnectPrompt_public() {
  u8g2.clearBuffer(); drawBorder();
  u8g2.setFont(FONT_SMALL);
  const char *msg = "Disconnected. Retry?";
  int w = u8g2.getStrWidth(msg);
  int x = (u8g2.getDisplayWidth() - w) / 2;
  u8g2.drawStr(x, 20, msg);

  const char *optRetry = "Retry";
  const char *optCancel = "Cancel";
  int optY = 42;
  u8g2.drawStr(20, optY, optRetry);
  u8g2.drawStr(80, optY, optCancel);

  if (uiGetConfirmChoice() == 0) {
    int wR = u8g2.getStrWidth(optRetry) + 8;
    u8g2.drawBox(16, optY - 10, wR, 12);
    u8g2.setDrawColor(0);
    u8g2.drawStr(20, optY, optRetry);
    u8g2.setDrawColor(1);
  } else {
    int wC = u8g2.getStrWidth(optCancel) + 8;
    u8g2.drawBox(76, optY - 10, wC, 12);
    u8g2.setDrawColor(0);
    u8g2.drawStr(80, optY, optCancel);
    u8g2.setDrawColor(1);
  }

  u8g2.sendBuffer();
}

// Expose retry connect for main (uses pendingTargetAddr)
void uiRetryConnect() {
  bool hasAddr = false;
  for (int i = 0; i < 6; ++i) if (pendingTargetAddr[i]) { hasAddr = true; break; }
  if (hasAddr) {
    connectingStart = millis();
    tryConnectAddr(pendingTargetAddr);
    uiEnterConnecting();
    discoveredCount = 0;
    setStatus("Connecting...");
  } else {
    uiEnterDiscovery();
  }
  displayNeedsUpdate = true;
}

// --------------------------- Auto-reconnect ---------------------------
// On unexpected disconnect, silently retry the last known device a few times
// (fast, no user interaction) before giving up and showing the retry prompt.

// Returns pointer to the last known target address, or NULL if none.
const uint8_t *uiGetLastTarget() {
  for (int i = 0; i < 6; ++i) if (pendingTargetAddr[i]) return pendingTargetAddr;
  return NULL;
}

static bool autoReconnectActive = false;
static int autoReconnectAttempts = 0;
static unsigned long autoReconnectNext = 0;

void uiStartAutoReconnect() {
  autoReconnectActive = true;
  autoReconnectAttempts = 0;
  autoReconnectNext = 0; // first attempt runs immediately
  uiRetryConnect();
}

void uiStopAutoReconnect() {
  autoReconnectActive = false;
}

// Small helper to clear the connecting timer from other modules (main loop)
void uiClearConnectingTimer() {
  connectingStart = 0;
}

// uiTick: handle timeouts and transitions for connection flow
void uiTick() {
  unsigned long now = millis();

  // Connecting timeout -> failed (shorter timeout while auto-reconnecting)
  unsigned long timeoutMs = (autoReconnectActive && uiIsConnecting())
                              ? AUTO_RECONNECT_TIMEOUT_MS : CONNECT_TIMEOUT;
  if (connectingStart != 0 && (now - connectingStart >= timeoutMs)) {
    uiEnterConnFailed();
    connectingStart = 0;
    displayNeedsUpdate = true;
  }

  // Auto-reconnect: keep retrying the last known device, then give up -> prompt
  if (autoReconnectActive && uiIsConnFailed()) {
    if (autoReconnectAttempts < AUTO_RECONNECT_MAX_ATTEMPTS && (now >= autoReconnectNext)) {
      autoReconnectAttempts++;
      autoReconnectNext = now + AUTO_RECONNECT_INTERVAL_MS;
      uiRetryConnect();
    } else {
      autoReconnectActive = false;
      uiShowReconnectPrompt();
      displayNeedsUpdate = true;
    }
  }

  // Conn success short delay -> dashboard
  if (connSuccessStart != 0 && (now - connSuccessStart >= CONN_SUCCESS_MS_LOCAL)) {
    connSuccessStart = 0;
    uiEnterDashboard();
    displayNeedsUpdate = true;
  }
}

// --------------------------- R-32: Saved-networks SW menu ---------------------------
// Names-only list from the car's NETW; packets (see state.cpp setSavedNetworks).
// Select emits ROUTERS;USE;<ssid> — a system token that switches the car's
// Wi-Fi router; it can never move the car (FAILSAFE R-10). Passwords never
// reach the remote.
static bool netMenuActive = false;
static int netMenuCursor = 0;
static int netMenuScroll = 0;

bool uiIsNetworkMenu() { return netMenuActive; }

void uiEnterNetworkMenu() {
  netMenuActive = true;
  netMenuCursor = 0;
  netMenuScroll = 0;
  displayNeedsUpdate = true;
}

void uiExitNetworkMenu() {
  netMenuActive = false;
  netMenuCursor = 0;
  netMenuScroll = 0;
  displayNeedsUpdate = true;
}

void drawNetworkMenu() {
  int n = savedNetworksCount;

  u8g2.clearBuffer();
  drawBorder();

  int margin = 4; int headerH = 12;
  char headerBuf[40]; snprintf(headerBuf, sizeof(headerBuf), "Saved networks (%d)", n);
  u8g2.drawBox(margin, 6, u8g2.getDisplayWidth() - margin * 2, headerH);
  u8g2.setDrawColor(0);
  u8g2.setFont(FONT_SMALL);
  char headerClip[48]; safeCopyStr(headerClip, headerBuf, sizeof(headerClip));
  clipToWidth(headerClip, u8g2.getDisplayWidth() - margin * 2 - 8, FONT_SMALL);
  u8g2.drawStr(margin + 4, 6 + 9, headerClip);
  u8g2.setDrawColor(1);

  drawHomeIcon(u8g2.getDisplayWidth() - 18, 8);

  if (n == 0) {
    int boxW = u8g2.getDisplayWidth() - 12; int boxX = 6; int boxY = 28;
    u8g2.drawFrame(boxX, boxY, boxW, 16);
    u8g2.setFont(FONT_SMALL);
    const char *msg = "No saved networks";
    char mBuf[40]; safeCopyStr(mBuf, msg, sizeof(mBuf));
    clipToWidth(mBuf, boxW - 8, FONT_SMALL);
    u8g2.drawStr(boxX + 6, boxY + 11, mBuf);
    u8g2.sendBuffer();
    return;
  }

  // Scrollable list (Discovery template: 3 rows, rowH 12, max visible width).
  int y = 26; int rowH = 12; int maxW = u8g2.getDisplayWidth() - 28;
  int windowStart = netMenuScroll;
  if (windowStart < 0) windowStart = 0;
  if (windowStart > n - 3) windowStart = max(0, n - 3);

  for (int i = windowStart; i < n && y <= 50; ++i) {
    u8g2.setFont(FONT_SMALL);
    if (i == netMenuCursor) {
      char disp[NETW_NAME_LEN]; safeCopyStr(disp, savedNetworks[i], sizeof(disp));
      clipToWidth(disp, maxW, FONT_SMALL);
      int wf = u8g2.getStrWidth(disp);
      u8g2.drawBox(6, y - 10, wf + 8, 12);
      u8g2.setDrawColor(0);
      u8g2.setFont(FONT_SMALL);
      u8g2.drawStr(10, y, disp);
      u8g2.setDrawColor(1);
    } else {
      char disp[NETW_NAME_LEN]; safeCopyStr(disp, savedNetworks[i], sizeof(disp));
      clipToWidth(disp, maxW, FONT_SMALL);
      u8g2.setFont(FONT_SMALL);
      u8g2.drawStr(10, y, disp);
    }
    y += rowH;
  }

  u8g2.sendBuffer();
}

void uiNetMenuNavigate(int dir) {
  if (savedNetworksCount == 0) return;
  netMenuCursor += dir;
  if (netMenuCursor < 0) netMenuCursor = 0;
  if (netMenuCursor >= savedNetworksCount) netMenuCursor = savedNetworksCount - 1;
  if (netMenuCursor < netMenuScroll) netMenuScroll = netMenuCursor;
  if (netMenuCursor >= netMenuScroll + 3) netMenuScroll = netMenuCursor - 2;
  displayNeedsUpdate = true;
}

void uiNetMenuSelect() {
  if (savedNetworksCount == 0 || netMenuCursor < 0 || netMenuCursor >= savedNetworksCount) {
    uiExitNetworkMenu();
    return;
  }
  // R-32/FAILSAFE R-10: a system token only — switches the car's saved router
  // (the car holds the matching password in its NVS registry).
  char cmd[64];
  snprintf(cmd, sizeof(cmd), "ROUTERS;USE;%s", savedNetworks[netMenuCursor]);
  sendBTLineImmediate(cmd);
  char buf[64]; snprintf(buf, sizeof(buf), "Switching to %s", savedNetworks[netMenuCursor]);
  setStatus(buf);
  uiExitNetworkMenu();
}
