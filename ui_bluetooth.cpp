#include "ui.h"
#include "state.h"
#include <cstring>

// Draw Bluetooth-specific dashboard into the measured body area only.
// Must NOT clear the global buffer or draw top/bottom bars; caller handles that.
void drawBluetoothDashboard() {
  // Measure body area (exact)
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

  // If preview active and preview is Bluetooth (4WD4M), show the mode name
  // centered (consistent with other modes). Legacy "BT" token also matched.
  if (previewModeIndex != -1 && previewModeIndex >= 0 && previewModeIndex < MODE_COUNT) {
    const char *cmd = MODE_CMDS[previewModeIndex];
    if (cmd && (strcmp(cmd, "4WD4M") == 0 || strcmp(cmd, "BT") == 0)) {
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

  // Determine main center string: always use currentDir (so speed changes won't hide it)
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

  // No RSSI, no bars, no residues. Do not call drawBottomStatus() or u8g2.sendBuffer() here.
}
