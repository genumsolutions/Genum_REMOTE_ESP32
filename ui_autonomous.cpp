#include "ui.h"
#include "state.h"
#include "hardware.h"
#include <cmath>
#include <cstring>

// Draw Auto dashboard and show PID / telemetry values.
void drawAutoDashboard(int angleDeg, float kp, float ki, float kd, float outVal, float offVal) {
  const int displayW = u8g2.getDisplayWidth();
  const int displayH = u8g2.getDisplayHeight();
  const int bodyX = 0;
  const int bodyY = TOP_BAR_HEIGHT;
  const int bodyW = displayW - bodyX * 2;
  const int bodyH = displayH - TOP_BAR_HEIGHT - BOTTOM_STATUS_HEIGHT;

  u8g2.setDrawColor(0);
  u8g2.drawBox(bodyX, bodyY, bodyW, bodyH);
  u8g2.setDrawColor(1);

  // If preview active, show preview title centered
  if (previewModeIndex != -1 && previewModeIndex >= 0 && previewModeIndex < MODE_COUNT) {
    char title[64];
    safeCopyStr(title, MODE_NAMES[previewModeIndex], sizeof(title));
    u8g2.setFont(FONT_BIG);
    if (u8g2.getStrWidth(title) > bodyW - 8) {
      u8g2.setFont(FONT_SMALL);
      if (u8g2.getStrWidth(title) > bodyW - 8) {
        u8g2.setFont(FONT_TINY);
        while (u8g2.getStrWidth(title) > bodyW - 8 && strlen(title) > 1) title[strlen(title)-1] = '\0';
      } else {
        while (u8g2.getStrWidth(title) > bodyW - 8 && strlen(title) > 1) title[strlen(title)-1] = '\0';
      }
    }
    int tw = u8g2.getStrWidth(title);
    int tx = bodyX + (bodyW - tw) / 2;
    int ty = bodyY + BODY_TOP_PADDING + (bodyH - BODY_TOP_PADDING) / 2 + 2;
    u8g2.drawStr(tx, ty, title);
    return;
  }

  // When calibrating, show the working (editing) values stored in calib* variables.
  if (uiIsCalibrating()) {
    kp = calibKp;
    ki = calibKi;
    kd = calibKd;
    outVal = calibOut;
    offVal = calibOff;
  }

  // Normalize and clamp telemetry values for display
  float angleF = -(float)angleDeg;
  if (angleF < -180.0f) angleF = -180.0f;
  if (angleF > 180.0f) angleF = 180.0f;

  if (kp < 0.0f) kp = 0.0f;
  if (kp > 10000.0f) kp = 10000.0f;
  if (ki < 0.0f) ki = 0.0f;
  if (ki > 10000.0f) ki = 10000.0f;
  if (kd < 0.0f) kd = 0.0f;
  if (kd > 10000.0f) kd = 10000.0f;

  if (outVal < -10000.0f) outVal = -10000.0f;
  if (outVal > 10000.0f) outVal = 10000.0f;
  if (offVal < -10000.0f) offVal = -10000.0f;
  if (offVal > 10000.0f) offVal = 10000.0f;

  char angleBuf[48];
  snprintf(angleBuf, sizeof(angleBuf), "Angle:%d\xB0", (int)roundf(angleF));

  char pBuf[32], dBuf[32], iBuf[32];
  snprintf(pBuf, sizeof(pBuf), "P:%.2f", kp);
  snprintf(dBuf, sizeof(dBuf), "D:%.3f", kd);
  snprintf(iBuf, sizeof(iBuf), "I:%.3f", ki);

  char outBuf[32];
  int outInt = (int)roundf(outVal);
  if (outInt < -999) outInt = -999;
  if (outInt > 999) outInt = 999;
  snprintf(outBuf, sizeof(outBuf), "OUT:%d", outInt);

  char offBuf[32];
  snprintf(offBuf, sizeof(offBuf), "OFF:%.2f\xB0", offVal);

  // Layout: three bands (angle, P/D row, OUT/I/OFF row)
  const int reservedBottom = BOTTOM_STATUS_HEIGHT + 4;
  const int usableTop = bodyY + BODY_TOP_PADDING;
  const int usableBottom = bodyY + bodyH - reservedBottom;
  int usableH = usableBottom - usableTop;
  if (usableH < 36) usableH = 36;

  const int bands = 3;
  int bandH = usableH / bands;
  if (bandH < 12) bandH = 12;

  int row1Y = usableTop + bandH / 2;
  int row2Y = usableTop + bandH + bandH / 2;
  int row3Y = usableTop + bandH * 2 + bandH / 2;

  int extra = usableH - bandH * bands;
  int nudgeUp = extra / 2;
  row1Y -= nudgeUp;
  row2Y -= nudgeUp;
  row3Y -= nudgeUp;

  // Angle (big)
  u8g2.setFont(FONT_BIG);
  if (u8g2.getStrWidth(angleBuf) > bodyW - 8) u8g2.setFont(FONT_SMALL);
  int angleW = u8g2.getStrWidth(angleBuf);
  int angleX = bodyX + (bodyW - angleW) / 2;
  u8g2.setDrawColor(1);
  u8g2.drawStr(angleX, row1Y, angleBuf);

  // P and D row
  u8g2.setFont(FONT_TINY);
  int hB = u8g2.getMaxCharHeight();
  int wP = u8g2.getStrWidth(pBuf);
  int wD = u8g2.getStrWidth(dBuf);

  int margin = 6;
  int availableW = bodyW - margin * 2;

  int colP_center = bodyX + margin + availableW / 4;
  int colD_center = bodyX + margin + (availableW * 3) / 4;

  int pX = colP_center - wP / 2;
  int dX = colD_center - wD / 2;

  // Highlight selection if calibrating and selection corresponds
  if (uiIsCalibrating() && calibSelection == 0) {
    u8g2.setDrawColor(1);
    u8g2.drawBox(pX - 2, row2Y - hB - 2, wP + 4, hB + 4);
    u8g2.setDrawColor(0);
    u8g2.setFont(FONT_TINY);
    u8g2.drawStr(pX, row2Y, pBuf);
    u8g2.setDrawColor(1);
    u8g2.drawStr(dX, row2Y, dBuf);
  } else if (uiIsCalibrating() && calibSelection == 1) {
    u8g2.setDrawColor(1);
    u8g2.drawBox(dX - 2, row2Y - hB - 2, wD + 4, hB + 4);
    u8g2.setDrawColor(0);
    u8g2.setFont(FONT_TINY);
    u8g2.drawStr(dX, row2Y, dBuf);
    u8g2.setDrawColor(1);
    u8g2.drawStr(pX, row2Y, pBuf);
  } else {
    u8g2.drawStr(pX, row2Y, pBuf);
    u8g2.drawStr(dX, row2Y, dBuf);
  }

  // OUT / I / OFF row
  u8g2.setFont(FONT_TINY);
  int hC = u8g2.getMaxCharHeight();
  int wOut = u8g2.getStrWidth(outBuf);
  int wI = u8g2.getStrWidth(iBuf);
  int wOff = u8g2.getStrWidth(offBuf);

  int leftStart = bodyX + margin;
  int rightEdge = bodyX + margin + availableW;

  int offX_final = rightEdge - wOff;
  if (offX_final < leftStart + 8) {
    int spaceForOff = rightEdge - (leftStart + 8);
    if (spaceForOff < 8) spaceForOff = 8;
    while (u8g2.getStrWidth(offBuf) > spaceForOff && strlen(offBuf) > 1) offBuf[strlen(offBuf)-1] = '\0';
    wOff = u8g2.getStrWidth(offBuf);
    offX_final = rightEdge - wOff;
  }

  int desiredGap = 10;
  int iX_final = offX_final - desiredGap - wI;
  int outX_final = leftStart;

  const int minInterFieldGap = 6;
  if (outX_final + wOut + minInterFieldGap > iX_final) {
    int availableBetween = offX_final - (outX_final + wOut);
    if (availableBetween >= (minInterFieldGap + wI)) {
      int space = availableBetween;
      int leftPos = outX_final + wOut + minInterFieldGap;
      int iCenter = leftPos + (space - wI) / 2;
      iX_final = iCenter;
    } else {
      int spaceForOut = offX_final - wI - minInterFieldGap - leftStart;
      if (spaceForOut < 8) spaceForOut = 8;
      while (u8g2.getStrWidth(outBuf) > spaceForOut && strlen(outBuf) > 1) outBuf[strlen(outBuf)-1] = '\0';
      wOut = u8g2.getStrWidth(outBuf);
      iX_final = offX_final - desiredGap - wI;
      if (outX_final + wOut + minInterFieldGap > iX_final) {
        int shift = (outX_final + wOut + minInterFieldGap) - iX_final;
        iX_final += shift;
        if (iX_final + wI + minInterFieldGap > offX_final) {
          int spaceForOff = rightEdge - (iX_final + wI + minInterFieldGap);
          if (spaceForOff < 8) spaceForOff = 8;
          while (u8g2.getStrWidth(offBuf) > spaceForOff && strlen(offBuf) > 1) offBuf[strlen(offBuf)-1] = '\0';
          wOff = u8g2.getStrWidth(offBuf);
          offX_final = rightEdge - wOff;
          iX_final = offX_final - desiredGap - wI;
        }
      }
    }
  }

  if (outX_final < bodyX + 2) outX_final = bodyX + 2;
  if (iX_final < outX_final + wOut + minInterFieldGap) iX_final = outX_final + wOut + minInterFieldGap;
  if (iX_final + wI + minInterFieldGap > offX_final) {
    int newGap = (offX_final - (iX_final + wI));
    if (newGap < minInterFieldGap) {
      int shiftLeft = minInterFieldGap - newGap;
      if (iX_final - shiftLeft >= outX_final + wOut + minInterFieldGap) {
        iX_final -= shiftLeft;
      } else {
        int spaceForOff = rightEdge - (iX_final + wI + minInterFieldGap);
        if (spaceForOff < 8) spaceForOff = 8;
        while (u8g2.getStrWidth(offBuf) > spaceForOff && strlen(offBuf) > 1) offBuf[strlen(offBuf)-1] = '\0';
        wOff = u8g2.getStrWidth(offBuf);
        offX_final = rightEdge - wOff;
      }
    }
  }

  u8g2.setFont(FONT_TINY);
  u8g2.setDrawColor(1);

  if (uiIsCalibrating()) {
    if (calibSelection == 2) {
      u8g2.drawBox(outX_final - 2, row3Y - hC - 2, wOut + 4, hC + 4);
      u8g2.setDrawColor(0);
      u8g2.setFont(FONT_TINY);
      u8g2.drawStr(outX_final, row3Y, outBuf);
      u8g2.setDrawColor(1);
      u8g2.drawStr(iX_final, row3Y, iBuf);
      u8g2.drawStr(offX_final, row3Y, offBuf);
    } else if (calibSelection == 3) {
      u8g2.drawBox(iX_final - 2, row3Y - hC - 2, wI + 4, hC + 4);
      u8g2.setDrawColor(0);
      u8g2.setFont(FONT_TINY);
      u8g2.drawStr(iX_final, row3Y, iBuf);
      u8g2.setDrawColor(1);
      u8g2.drawStr(outX_final, row3Y, outBuf);
      u8g2.drawStr(offX_final, row3Y, offBuf);
    } else if (calibSelection == 4) {
      u8g2.drawBox(offX_final - 2, row3Y - hC - 2, wOff + 4, hC + 4);
      u8g2.setDrawColor(0);
      u8g2.setFont(FONT_TINY);
      u8g2.drawStr(offX_final, row3Y, offBuf);
      u8g2.setDrawColor(1);
      u8g2.drawStr(outX_final, row3Y, outBuf);
      u8g2.drawStr(iX_final, row3Y, iBuf);
    } else {
      u8g2.drawStr(outX_final, row3Y, outBuf);
      u8g2.drawStr(iX_final, row3Y, iBuf);
      u8g2.drawStr(offX_final, row3Y, offBuf);
    }
  } else {
    // R-18: draw all three live PID values — I was previously omitted in the
    // normal view and only appeared when the PID editor opened.
    u8g2.drawStr(outX_final, row3Y, outBuf);
    u8g2.drawStr(iX_final, row3Y, iBuf);
    u8g2.drawStr(offX_final, row3Y, offBuf);
  }
}
