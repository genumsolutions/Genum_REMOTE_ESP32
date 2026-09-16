#include "ui.h"
#include "state.h"
#include "hardware.h"
#include "comms.h"
#include "config.h"
#include <U8g2lib.h>
#include <cstring>
#include <cmath>

// Bottom status: dynamic font scaling, inverted (highlighted) background
void drawBottomStatus(const char *bottomText) {
  int displayW = u8g2.getDisplayWidth();
  int displayH = u8g2.getDisplayHeight();
  const int margin = 2;
  const int y = displayH - BOTTOM_STATUS_HEIGHT;

  // Draw inverted background for status area
  u8g2.setDrawColor(1);
  u8g2.drawBox(0, y - 2, displayW, BOTTOM_STATUS_HEIGHT + 4);

  // Prepare text
  char buf[64];
  if (bottomText && bottomText[0] != '\0') {
    safeCopyStr(buf, bottomText, sizeof(buf));
  } else {
    buf[0] = '\0';
  }

  // Choose font that fits
  u8g2.setFont(FONT_SMALL);
  if (u8g2.getStrWidth(buf) > displayW - margin * 2) {
    u8g2.setFont(FONT_TINY);
    clipToWidth(buf, displayW - margin * 2, FONT_TINY);
  } else {
    clipToWidth(buf, displayW - margin * 2, FONT_SMALL);
  }

  // Draw inverted text: set draw color 0 to render text as "white on black" inverted
  u8g2.setDrawColor(0);
  u8g2.drawStr(margin, y + (BOTTOM_STATUS_HEIGHT - 2), buf);
  u8g2.setDrawColor(1);
}

// helper: quantize to nearest step (5 units) within SPEED_MIN..SPEED_MAX
int quantizeSpeedToStep(int v, int step) {
  if (v <= SPEED_MIN) return SPEED_MIN;
  if (v >= SPEED_MAX) return SPEED_MAX;
  int offset = v - SPEED_MIN;
  int q = ((offset + step/2) / step) * step;
  int res = SPEED_MIN + q;
  if (res < SPEED_MIN) res = SPEED_MIN;
  if (res > SPEED_MAX) res = SPEED_MAX;
  return res;
}

// --- 2WD1M dashboard -------------------------------------------------------
void draw2WD1MDashboard() {
  const int displayW = u8g2.getDisplayWidth();
  const int displayH = u8g2.getDisplayHeight();
  const int bodyX = 0;
  const int bodyY = TOP_BAR_HEIGHT;
  const int bodyW = displayW - bodyX * 2;
  const int bodyH = displayH - TOP_BAR_HEIGHT - BOTTOM_STATUS_HEIGHT;

  // Defensive clear of body area to remove residues
  u8g2.setDrawColor(0);
  u8g2.drawBox(bodyX, bodyY, bodyW, bodyH);
  u8g2.setDrawColor(1);

  // If preview active and preview is 2WD1M, show the mode name centered (consistent with other modes)
  if (previewModeIndex != -1 && previewModeIndex >= 0 && previewModeIndex < MODE_COUNT) {
    const char *cmd = MODE_CMDS[previewModeIndex];
    if (cmd && strcmp(cmd, "2WD1M") == 0) {
      char title[64];
      safeCopyStr(title, MODE_NAMES[previewModeIndex], sizeof(title));
      u8g2.setFont(FONT_BIG);
      if (u8g2.getStrWidth(title) > bodyW - 8) {
        u8g2.setFont(FONT_SMALL);
        if (u8g2.getStrWidth(title) > bodyW - 8) {
          u8g2.setFont(FONT_TINY);
          clipToWidth(title, bodyW - 8, FONT_TINY);
        } else {
          clipToWidth(title, bodyW - 8, FONT_SMALL);
        }
      }
      int tw = u8g2.getStrWidth(title);
      int tx = bodyX + (bodyW - tw) / 2;
      int ty = bodyY + BODY_TOP_PADDING + (bodyH - BODY_TOP_PADDING) / 2 + 2;
      u8g2.drawStr(tx, ty, title);
      return;
    }
  }

  // Determine main center string using shared currentDir (same approach as Bluetooth dashboard)
  char centerStr[64] = "";
  switch (currentDir) {
    case DIR_FORWARD:  safeCopyStr(centerStr, "Forward", sizeof(centerStr)); break;
    case DIR_BACKWARD: safeCopyStr(centerStr, "Backward", sizeof(centerStr)); break;
    case DIR_LEFT:     safeCopyStr(centerStr, "Left", sizeof(centerStr)); break;
    case DIR_RIGHT:    safeCopyStr(centerStr, "Right", sizeof(centerStr)); break;
    default:           safeCopyStr(centerStr, "Stop", sizeof(centerStr)); break;
  }

  // Choose font to fit width: try big, then small, then tiny
  u8g2.setFont(FONT_BIG);
  if (u8g2.getStrWidth(centerStr) > bodyW - 8) {
    u8g2.setFont(FONT_SMALL);
    if (u8g2.getStrWidth(centerStr) > bodyW - 8) {
      u8g2.setFont(FONT_TINY);
      clipToWidth(centerStr, bodyW - 8, FONT_TINY);
    } else {
      clipToWidth(centerStr, bodyW - 8, FONT_SMALL);
    }
  }

  // Compute exact centered coordinates for main label
  int textW = u8g2.getStrWidth(centerStr);
  int textX = bodyX + (bodyW - textW) / 2;

  // Vertical centering: compute baseline in the middle of the body area,
  // offset slightly downward for better visual balance.
  int centerBaseline = bodyY + BODY_TOP_PADDING + (bodyH - BODY_TOP_PADDING) / 2 + 2;

  u8g2.drawStr(textX, centerBaseline, centerStr);

  // Do not call drawBottomStatus() here; caller will draw bottom status.
}

// 2026-09-15: COMING SOON / IN PROGRESS mark from the car's CAPS truth
// (modeAvailLabel in state.cpp). Draws a centered mark over the body area —
// the caller has already drawn the top line. Returns true when a mark was
// drawn (and the buffer was sent, so callers must return immediately).
// R-18 (device-round-2): text is now truly vertically centered in the body
// (was ~6px low): baseline = bodyTop + (bodyH - (ascent+descent))/2 + ascent.
static int centeredBodyBaseline() {
  const int bodyY = TOP_BAR_HEIGHT;
  const int bodyH = u8g2.getDisplayHeight() - TOP_BAR_HEIGHT - BOTTOM_STATUS_HEIGHT;
  int asc = u8g2.getAscent();
  int dsc = u8g2.getDescent();
  return bodyY + (bodyH - (asc + dsc)) / 2 + asc;
}

static bool drawAvailMarkBody(int idx) {
  const char *label = modeAvailLabel(idx);
  if (!label || !label[0]) return false;

  // R-18: parked marks are drawn dead-center (ascent/descent math).
  // R-22 (round-3): marks render BOLD like the cars (9x18B → 6x13B → 5x8),
  // single-line largest-fit — "WORK IN PROGRESS" / "COMING SOON" (no dots).
  const int bodyX = 0;
  const int bodyY = TOP_BAR_HEIGHT;
  const int bodyW = u8g2.getDisplayWidth();
  const int bodyH = u8g2.getDisplayHeight() - TOP_BAR_HEIGHT - BOTTOM_STATUS_HEIGHT;

  u8g2.setDrawColor(0);
  u8g2.drawBox(bodyX, bodyY, bodyW, bodyH);
  u8g2.setDrawColor(1);

  char buf[64];
  safeCopyStr(buf, label, sizeof(buf));
  const uint8_t* fonts[3] = { FONT_MARK_BIG, FONT_MARK_SMALL, FONT_MARK_TINY };
  u8g2.setFont(fonts[0]);
  if (u8g2.getStrWidth(buf) > bodyW - 8) {
    u8g2.setFont(fonts[1]);
    if (u8g2.getStrWidth(buf) > bodyW - 8) {
      u8g2.setFont(fonts[2]);
      clipToWidth(buf, bodyW - 8, fonts[2]);
    }
  }
  int tw = u8g2.getStrWidth(buf);
  int tx = bodyX + (bodyW - tw) / 2;
  int ty = centeredBodyBaseline();
  u8g2.drawStr(tx, ty, buf);

  drawBottomStatus(statusMessage);
  u8g2.sendBuffer();
  return true;
}

// R-23 (round-3): draw one body data line at (x, baseline) in the largest
// font that fits — FONT_SMALL, or FONT_TINY when a long SSID/AP/IP would
// exceed maxW (it is still clipped as a safety net). Keeps every web-mode
// line inside the body without silently cutting long network names.
static void drawBodyDataLine(int x, int ty, char *line, int maxW) {
  const uint8_t *f = FONT_SMALL;
  if (u8g2.getStrWidth(line) > maxW) f = FONT_TINY;
  u8g2.setFont(f);
  clipToWidth(line, maxW, f);
  u8g2.drawStr(x, ty, line);
}

// R-17 / R-19 (device-round-2, owner report): web-mode (ESP_SER server /
// ESP_CLI client) body frame. No gate on `carWifi*` state — the frame ALWAYS
// renders on mode entry (kills the slow/never ESP_CLI + gate-dependent ESP_SER
// display). Data lines are drawn inside body y = TOP_BAR_HEIGHT..below-status
// (14..54) under a clip window so nothing can draw under the bottom status bar
// (was: 3rd line overflowing past it and hiding network name / broadcast IP).
static void drawWebModeDashboard(bool isClient) {
  const int bodyX = 0;
  const int bodyY = TOP_BAR_HEIGHT;
  const int bodyW = u8g2.getDisplayWidth();
  const int bodyH = u8g2.getDisplayHeight() - TOP_BAR_HEIGHT - BOTTOM_STATUS_HEIGHT;
  const int bodyBottomExcl = u8g2.getDisplayHeight() - BOTTOM_STATUS_HEIGHT;

  u8g2.setDrawColor(0);
  u8g2.drawBox(bodyX, bodyY, bodyW, bodyH);
  u8g2.setDrawColor(1);

  // Clip guard: nothing may draw into the bottom status bar band.
  u8g2.setClipWindow(bodyX, bodyY, u8g2.getDisplayWidth() - 1, bodyBottomExcl - 1);

  char line[64];
  if (isClient) {
    // R-17: client mode runs 4 compact lines in FONT_TINY: header + SSID/AP/IP.
    u8g2.setFont(FONT_TINY);
    int ty = bodyY + 10;
    snprintf(line, sizeof(line), "WiFi client - browser is server");
    clipToWidth(line, bodyW - 12, FONT_TINY);
    u8g2.drawStr(bodyX + 6, ty, line);
    ty += 9;
    snprintf(line, sizeof(line), "SSID: %s", carWifiSsid[0] ? carWifiSsid : "(connecting...)");
    clipToWidth(line, bodyW - 12, FONT_TINY);
    u8g2.drawStr(bodyX + 6, ty, line);
    ty += 9;
    snprintf(line, sizeof(line), "AP: %s", carWifiAp[0] ? carWifiAp : "(none)");
    clipToWidth(line, bodyW - 12, FONT_TINY);
    u8g2.drawStr(bodyX + 6, ty, line);
    ty += 9;
    if (carWifiIp[0]) snprintf(line, sizeof(line), "IP: %s", carWifiIp);
    else snprintf(line, sizeof(line), carWifiSsid[0] ? "State: joined router" : "State: starting...");
    clipToWidth(line, bodyW - 12, FONT_TINY);
    u8g2.drawStr(bodyX + 6, ty, line);
  } else {
    // R-19: server mode stays 3 readable lines within y=14..54.
    // R-23 (round-3): each line auto-fonts (FONT_SMALL → FONT_TINY) so a long
    // SSID/AP stays fully readable and IP keeps its own clipped line.
    int ty = bodyY + 13;
    snprintf(line, sizeof(line), "SSID: %s", carWifiSsid[0] ? carWifiSsid : "(connecting...)");
    drawBodyDataLine(bodyX + 6, ty, line, bodyW - 12);
    ty += 12;
    snprintf(line, sizeof(line), "AP: %s", carWifiAp[0] ? carWifiAp : "(none)");
    drawBodyDataLine(bodyX + 6, ty, line, bodyW - 12);
    ty += 12;
    if (carWifiIp[0]) snprintf(line, sizeof(line), "IP: %s", carWifiIp);
    else snprintf(line, sizeof(line), carWifiSsid[0] ? "State: joined router" : "State: starting...");
    drawBodyDataLine(bodyX + 6, ty, line, bodyW - 12);
  }

  // Restore the full clip window: the bottom status bar + later frames must
  // not inherit the body-only clip guard.
  u8g2.setClipWindow(0, 0, u8g2.getDisplayWidth() - 1, u8g2.getDisplayHeight() - 1);
}

// Show only the mode name centered in the body area (used while browsing modes).
void drawModePreview(int previewIdx) {
  if (previewIdx < 0 || previewIdx >= MODE_COUNT) return;

  const int bodyX = 0;
  const int bodyY = TOP_BAR_HEIGHT;
  const int bodyW = u8g2.getDisplayWidth();
  const int bodyH = u8g2.getDisplayHeight() - TOP_BAR_HEIGHT - BOTTOM_STATUS_HEIGHT;

  u8g2.setDrawColor(0);
  u8g2.drawBox(bodyX, bodyY, bodyW, bodyH);
  u8g2.setDrawColor(1);

  const char *cmd = (previewIdx >= 0 && previewIdx < MODE_COUNT) ? MODE_CMDS[previewIdx] : nullptr;
  // R-17/R-19: web modes render their real frame in preview (appears instantly)
  // and skip the parked mark — the frame is their status.
  const bool isWebMode = cmd && (strcmp(cmd, "ESP_SER") == 0 || strcmp(cmd, "ESP_CLI") == 0);

  // 2026-09-15: mark COMING SOON / IN PROGRESS from car CAPS truth; also
  // draws bottom status + sends buffer (mirrors the centered-title path).
  // R-22 (round-3): marks for all modes; ESP_CLI WIP = bold WORK IN PROGRESS.
  // R-29 (round-5): full re-enable — CAPS truth is authoritative for ALL modes
  // (incl. ESP_CLI), and setCarStub() now guards against single-frame binary
  // CAP=STUB downgrading an AVAIL_WIP token. Frame routing (drawWebModeDashboard)
  // stays gated on isWebMode — the mark is always drawn when availability says so.
  if (drawAvailMarkBody(previewIdx)) return;

  // For preview: show dashboard for BT/AUTO/2WD1M/web modes, otherwise centered title.
  if (isWebMode) {
    drawWebModeDashboard(strcmp(cmd, "ESP_CLI") == 0);
  } else if (cmd && strcmp(cmd, "4WD4M") == 0) {
    drawBluetoothDashboard();
  } else if (cmd && strcmp(cmd, "AUTO") == 0) {
    drawAutoDashboard(telemetryAngle, pidKp, pidKi, pidKd, lastOut, lastOff);
  } else if (cmd && strcmp(cmd, "2WD1M") == 0) {
    draw2WD1MDashboard();
  } else {
    char title[64];
    safeCopyStr(title, MODE_NAMES[previewIdx], sizeof(title));
    u8g2.setFont(FONT_BIG);
    if (u8g2.getStrWidth(title) > bodyW - 8) {
      u8g2.setFont(FONT_SMALL);
      if (u8g2.getStrWidth(title) > bodyW - 8) {
        u8g2.setFont(FONT_TINY);
        clipToWidth(title, bodyW - 8, FONT_TINY);
      } else {
        clipToWidth(title, bodyW - 8, FONT_SMALL);
      }
    }
    int tw = u8g2.getStrWidth(title);
    int tx = bodyX + (bodyW - tw) / 2;
    int ty = centeredBodyBaseline();
    u8g2.drawStr(tx, ty, title);
  }

  drawBottomStatus(statusMessage);
  u8g2.sendBuffer();
}

// drawDashboard: top bar + dispatch to mode-specific drawers (non-invasive; no extra debug text).
void drawDashboard() {
  u8g2.clearBuffer();

  const char *modeName = (modeIndex >= 0 && modeIndex < MODE_COUNT) ? MODE_NAMES[modeIndex] : "Unknown";
  drawTopLine(modeName, speedValue);

  const int bodyX = 0;
  const int bodyY = TOP_BAR_HEIGHT;
  const int bodyW = u8g2.getDisplayWidth();
  const int bodyH = u8g2.getDisplayHeight() - TOP_BAR_HEIGHT - BOTTOM_STATUS_HEIGHT;

  u8g2.setDrawColor(0);
  u8g2.drawBox(bodyX, bodyY, bodyW, bodyH);
  u8g2.setDrawColor(1);

  // --- Prevent preview from "sticking" ---
  if (previewModeIndex == modeIndex) {
    previewModeIndex = -1;
  }

  // If preview active, show preview (this also sends buffer)
  if (previewModeIndex != -1) {
    drawModePreview(previewModeIndex);
    return;
  }

  const char *cmd = (modeIndex >= 0 && modeIndex < MODE_COUNT) ? MODE_CMDS[modeIndex] : nullptr;

  // R-17/R-19: web modes (ESP_SER server / ESP_CLI client) always render
  // their frame on the ACTIVE dashboard — no availability gate at all (was:
  // ESP_SER only showed the dashboard once SSID/AP arrived). R-29 (round-5):
  // the availability MARK is re-enabled for ALL modes too — ESP_CLI shows its
  // bold WORK IN PROGRESS (car CAPS WIP), and the WIP-guard in setCarStub()
  // keeps a binary CAP=STUB from downgrading it in a single frame.
  const bool isWebMode = cmd && (strcmp(cmd, "ESP_SER") == 0 || strcmp(cmd, "ESP_CLI") == 0);

  // Mark the ACTIVE mode when the car reports it COMING SOON / IN PROGRESS
  // (CAPS per-car truth) — all modes, incl. ESP_CLI (WORK IN PROGRESS).
  if (drawAvailMarkBody(modeIndex)) return;

  // For active dashboard: BT, AUTO, 2WD1M and the web modes have dedicated frames.
  if (isWebMode) {
    drawWebModeDashboard(strcmp(cmd, "ESP_CLI") == 0);
  } else if (cmd && strcmp(cmd, "4WD4M") == 0) {
    drawBluetoothDashboard();
  } else if (cmd && strcmp(cmd, "AUTO") == 0) {
    drawAutoDashboard(telemetryAngle, pidKp, pidKi, pidKd, lastOut, lastOff);
  } else if (cmd && strcmp(cmd, "2WD1M") == 0) {
    draw2WD1MDashboard();
  } else {
    // Render centered title for other non-dashboard modes
    char title[64];
    safeCopyStr(title, (modeIndex >= 0 && modeIndex < MODE_COUNT) ? MODE_NAMES[modeIndex] : "Unknown", sizeof(title));

    u8g2.setFont(FONT_BIG);
    if (u8g2.getStrWidth(title) > bodyW - 8) {
      u8g2.setFont(FONT_SMALL);
      if (u8g2.getStrWidth(title) > bodyW - 8) {
        u8g2.setFont(FONT_TINY);
        clipToWidth(title, bodyW - 8, FONT_TINY);
      } else {
        clipToWidth(title, bodyW - 8, FONT_SMALL);
      }
    }

    int tw = u8g2.getStrWidth(title);
    int tx = bodyX + (bodyW - tw) / 2;
    int ty = centeredBodyBaseline();
    u8g2.drawStr(tx, ty, title);
  }

  drawBottomStatus(statusMessage);

  u8g2.sendBuffer();
}

// Work In Progress screen (defined to satisfy ui_core linker)
void drawWorkInProgressScreen() {
  u8g2.clearBuffer();
  drawBorder();

  int displayW = u8g2.getDisplayWidth();
  int displayH = u8g2.getDisplayHeight();

  int margin = 6;
  int boxW = displayW - margin * 2;
  int boxH = 36;
  int boxX = margin;
  int boxY = 12;
  u8g2.drawBox(boxX, boxY, boxW, boxH);
  u8g2.setDrawColor(0);
  u8g2.setFont(FONT_BIG);
  const char *title = "Work In Progress";
  char titleBuf[40]; safeCopyStr(titleBuf, title, sizeof(titleBuf));
  clipToWidth(titleBuf, boxW - 12, FONT_BIG);
  int tw = u8g2.getStrWidth(titleBuf);
  int tx = boxX + (boxW - tw) / 2;
  int ty = boxY + 18;
  u8g2.drawStr(tx, ty, titleBuf);
  u8g2.setDrawColor(1);

  u8g2.setFont(FONT_SMALL);
  const char *msg = "This feature is under development.";
  char msgBuf[64]; safeCopyStr(msgBuf, msg, sizeof(msgBuf));
  clipToWidth(msgBuf, boxW - 12, FONT_SMALL);
  int mx = boxX + 8;
  int my = boxY + boxH + 8;
  u8g2.drawStr(mx, my, msgBuf);

  u8g2.setFont(FONT_SMALL);
  int optY = displayH - 12;
  int wB = u8g2.getStrWidth("Back") + 8;
  int backX = 8;
  u8g2.drawBox(backX - 4, optY - 10, wB, 12);
  u8g2.setDrawColor(0);
  u8g2.drawStr(backX, optY, "Back");
  u8g2.setDrawColor(1);

  drawBottomStatus(statusMessage);

  u8g2.sendBuffer();
}
