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

// --- R-19 (FIN-45): 2WD1M SW overlays --------------------------------------
// draw2wd1mOverlays: trip/max-steer readout (SW short press) and the trim
// editor (SW hold). Returns true when an overlay drew — callers then skip the
// normal body render but keep the top line + bottom status. Runs INSIDE an
// active clearBuffer..sendBuffer cycle (after drawTopLine).
bool draw2wd1mOverlays() {
  const int bodyY = TOP_BAR_HEIGHT;
  const int bodyH = u8g2.getDisplayHeight() - TOP_BAR_HEIGHT - BOTTOM_STATUS_HEIGHT;

  if (trimEditorActive) {
    // R-20: two-field editor — Trim and Max steer, both editable, both sent
    // on Select (TRIM<n> + STEER<n>; the car persists + echoes via STATE).
    const bool trimSel = (trimEditorField == 0);
    u8g2.setFont(FONT_SMALL);
    char l1[24];
    snprintf(l1, sizeof(l1), "%s Trim: %+d", trimSel ? ">" : " ", trimValue);
    u8g2.drawStr(4, bodyY + 14, l1);
    char l2[24];
    snprintf(l2, sizeof(l2), "%s Steer: %d", trimSel ? " " : ">", steerValue);
    u8g2.drawStr(4, bodyY + 28, l2);
    u8g2.setFont(FONT_TINY);
    u8g2.drawStr(4, bodyY + 42, "L/R field  U/D edit");
    u8g2.drawStr(4, bodyY + 52, "SEL=send  BACK=exit");
    u8g2.sendBuffer();
    return true;
  }

  if (tripOverlayActive) {
    u8g2.setFont(FONT_SMALL);
    char l1[28];
    snprintf(l1, sizeof(l1), "Trip: %u", (unsigned)tripAvgValue);
    u8g2.drawStr(4, bodyY + 12, l1);
    char l2[28];
    snprintf(l2, sizeof(l2), "Max steer: %d", maxSteerValue);
    u8g2.drawStr(4, bodyY + 24, l2);
    u8g2.setFont(FONT_TINY);
    u8g2.drawStr(4, bodyY + 36, "BACK: close  SEL: reset");
    u8g2.sendBuffer();
    return true;
  }

  return false;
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

// R-38 (round-13): ONE standard telemetry row for BOTH web frames — FONT_TINY
// at a fixed 9 px rhythm. Replaces the R-23 per-line 6x10→5x8 auto-switch, so
// the webserver-mode (ESP_SER) SSID/AP/IP rows render in the same single size +
// rhythm as the ESP_CLI client frame. maxW is the fit guarantee inside the body;
// clipToWidth() stays as a last-resort safety net, never the font-switcher.
static void drawWebDataRow(int x, int ty, const char *label, const char *value, int maxW) {
  char line[64];
  snprintf(line, sizeof(line), "%s: %s", label, value);
  u8g2.setFont(FONT_TINY);
  clipToWidth(line, maxW, FONT_TINY);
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

  // R-38 (round-13): BOTH web frames render the telemetry rows through the one
  // standard helper (FONT_TINY, 9 px rhythm) — server = 3 rows, client = role
  // header + the same 3 rows. One size everywhere, all rows fit y=14..54.
  const int dataX = bodyX + 6;
  const int maxW = bodyW - 12;
  const int rowGap = 9;

  char line[64];
  if (isClient) {
    u8g2.setFont(FONT_TINY);
    snprintf(line, sizeof(line), "WiFi client - browser is server");
    clipToWidth(line, maxW, FONT_TINY);
    u8g2.drawStr(dataX, bodyY + 10, line);
  }

  int ty = bodyY + (isClient ? 19 : 12);
  drawWebDataRow(dataX, ty, "SSID", carWifiSsid[0] ? carWifiSsid : "(connecting...)", maxW);
  ty += rowGap;
  drawWebDataRow(dataX, ty, "AP", carWifiAp[0] ? carWifiAp : "(none)", maxW);
  ty += rowGap;
  if (carWifiIp[0]) drawWebDataRow(dataX, ty, "IP", carWifiIp, maxW);
  else drawWebDataRow(dataX, ty, "State", carWifiSsid[0] ? "joined router" : "starting...", maxW);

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

  // R-19 (FIN-45): 2WD1M SW overlays replace the body (top line stays).
  if ((trimEditorActive || tripOverlayActive) && modeIndex == MODE_2WD1M) {
    if (draw2wd1mOverlays()) return;
  }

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
