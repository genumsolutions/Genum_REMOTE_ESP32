// Genum_REMOTE_ESP32.ino
// (renamed 2026-09-14 from the legacy sketch name — see README changelog v1.1.3)
// ESP32 remote (Bluetooth SPP master) for the 2WD1M car (one BO motor + servo steering).
//
// Requirements / feature list:
//  - 2 analog joysticks: left = drive; right = steering (X) in non-2WD1M modes
//    and steering-limit / nav input in 2WD1M; 2 buttons (Select, Back) plus
//    joystick click (calibration of the auto modes).
//  - 1.3" OLED SH1106 128x64 I2C (U8g2): greeting, device discovery, connecting,
//    dashboard with mode preview, reconnect prompt, auto-mode tuning screens.
//  - Speed: 100..255 in 5-unit steps, sent as "SPD<n>" (no-colon format).
//    Speed is NEVER changed live while driving: it is only adjusted in NAV mode
//    while the Speed top-bar field is highlighted (Select enters NAV, right-stick
//    up/down steps 5 units, Select confirms and sends SPD<n>). The same rule
//    applies to the 2WD1M steering limit (Steer field).
//  - 2WD1M mode: left stick = BO motor (F/B), right stick X = servo steering,
//    clamped to the configured limit. The limit (0..180 in 5-unit steps) is
//    adjusted only while the top-bar field is highlighted (NAV mode) - exactly
//    like the speed/steer fields in the other modes - and Select confirms it;
//    setting it never moves the servo and it is never changed while driving.
//  - Safe stop on disconnect / stale telemetry; fast auto-reconnect to the last
//    known device (silent retries) before showing the retry prompt.
//  - Persistent EEPROM state (speed, steering limit, mode, joystick calibration),
//    pair PIN "1234".

#include <Arduino.h>
#include "config.h"
#include "state.h"
#include "hardware.h"
#include "comms.h"
#include "ui.h"
#include <math.h>

#if defined(ARDUINO_ARCH_ESP32)
#include <WiFi.h>
#include <ArduinoOTA.h>
#endif

static TopField currentTopField = TOP_NONE;
static inline void setTopFieldLocal(TopField f) { currentTopField = f; uiSetTopField(f); }

static inline bool isConnected() {
#if defined(ARDUINO_ARCH_ESP32)
  return SerialBT.connected();
#else
  return false;
#endif
}

// 2026-09-15 (owner decision: "show all modes and allow toggling, mark the non
// functional ones"): NAV preview now walks ALL modes (+/-1, bounded). There is
// no skipping — COMING SOON / IN PROGRESS marks come from the car's CAPS map
// (or the legacy fallback) and are rendered by drawModePreview()/drawDashboard().
static int previewStep(int fromIdx, int dir) {
  if (MODE_COUNT <= 0) return fromIdx;
  int idx = (fromIdx + dir + MODE_COUNT) % MODE_COUNT;
  if (idx < 0) idx = 0;
  return idx;
}

static void sendDirectionImmediate(Direction d) {
  char cmd[8] = {0};
  switch (d) {
    case DIR_FORWARD: cmd[0] = 'F'; break;
    case DIR_BACKWARD: cmd[0] = 'B'; break;
    case DIR_LEFT: cmd[0] = 'L'; break;
    case DIR_RIGHT: cmd[0] = 'R'; break;
    default: cmd[0] = 'S'; break;
  }

  if (isConnected()) {
    sendBTLineImmediate(cmd);
    lastCmdSendTime = millis();
  }
}

// ---- R-37 OTA support (round-10, v1.6.0): always-on softAP + ArduinoOTA ----
// Starts a small open Wi-Fi AP (OTA_AP_SSID). While it is up the remote keeps
// its normal Bluetooth master behaviour (BT + Wi-Fi coexist on the ESP32), so
// the flash can be done from any UI state without disturbing car control.
// On an update start the standard safe-stop is issued (FAILSAFE R-1: SPD0 +
// SERVO90 + queue clear) so wheels can't move mid-flash.
static void initOta() {
#if defined(ARDUINO_ARCH_ESP32)
  WiFi.mode(WIFI_AP);
  WiFi.softAP(OTA_AP_SSID, OTA_AP_PASS);

  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPort(OTA_PORT);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    FW_LOG("[OTA] Update beginning - issuing safe stop...\n");
    safeStopAndClearQueue();
  });
  ArduinoOTA.onEnd([]() { FW_LOG("[OTA] Complete\n"); });
  ArduinoOTA.onError([](ota_error_t err) {
    FW_LOG("[OTA] Error code %u\n", (unsigned)err);
  });
  ArduinoOTA.begin();
  FW_LOG("[OTA] %s up on %s:%u\n", OTA_AP_SSID, OTA_HOSTNAME, OTA_PORT);
#else
  FW_LOG("[OTA] disabled (non-ESP32 build)\n");
#endif
}

void setup() {
  Serial.begin(115200);
  delay(100);
  FW_LOG_VERBOSE("\n--- Remote (Master) boot ---\n");

  loadPersistentState();
  initUI();
  initHardware();
  initComms();
  initOta();

  displayNeedsUpdate = true;
}

void loop() {
  unsigned long loopStart = millis();

#if defined(ARDUINO_ARCH_ESP32)
  ArduinoOTA.handle();
#endif

  processIncomingBT();
  uiTick();

  if (connectRequested) {
    uint8_t addr[6];
    char nameBuf[32];
    noInterrupts();
    for (int i = 0; i < 6; ++i) addr[i] = pendingAddr[i];
    int ni = 0;
    for (; ni < (int)sizeof(nameBuf) - 1 && pendingName[ni] != '\0'; ++ni) nameBuf[ni] = pendingName[ni];
    nameBuf[ni] = '\0';
    connectRequested = false;
    interrupts();
    uiAddDiscoveredDevice(nameBuf, addr);
  }

  static bool connectedPrevLocal = false;
  bool connectedNow = isConnected();
  if (connectedNow && !connectedPrevLocal) {
    connectedPrevLocal = true;
    uiStopAutoReconnect();
    clearStickyStatus(); // R-5 follow-up: release telem-warning lock on (re)connect
    setStatus("Connected");
    setComingSoon(false);
    setTopFieldLocal(TOP_MODE);
    uiEnterConnSuccess();
    uiClearConnectingTimer();
    displayNeedsUpdate = true;
  } else if (!connectedNow && connectedPrevLocal) {
    connectedPrevLocal = false;
    setComingSoon(false);
    displayNeedsUpdate = true;
    clearStickyStatus(); // R-5 follow-up: release telem-warning lock on disconnect
    safeStopAndClearQueue();
    if (uiGetLastTarget() != NULL) {
      // Fast silent reconnection to the last known device (no prompt yet).
      uiStartAutoReconnect();
      setStatus("Reconnecting...");
    } else {
      uiShowReconnectPrompt();
      setStatus("Disconnected");
    }
  }

  int rawX = readRawADC(JOY_X_PIN);
  int rawY = readRawADC(JOY_Y_PIN);
  updateSmoothing(rawX, rawY);

  Direction newDir = getSmoothedDirection();

  int cx = getSmoothedX() - joyCenterX;
  int cy = getSmoothedY() - joyCenterY;
  bool joy1NavLeft = (abs(cx) > DEADZONE && cx > 0 && abs(cx) > abs(cy));
  bool joy1NavRight = (abs(cx) > DEADZONE && cx < 0 && abs(cx) > abs(cy));
  bool joy1NavUp = (abs(cy) > DEADZONE && cy < 0 && abs(cy) > abs(cx));
  bool joy1NavDown = (abs(cy) > DEADZONE && cy > 0 && abs(cy) > abs(cx));

  bool navLeft = joy1NavLeft;
  bool navRight = joy1NavRight;

  bool navUp = false;
  bool navDown = false;

#ifdef JOY2_X_PIN
  int rawX2 = readRawADC(JOY2_X_PIN);
  int rawY2 = readRawADC(JOY2_Y_PIN);
  updateSmoothing2(rawX2, rawY2);

  int smX2 = getSmoothedX2();
  int smY2 = getSmoothedY2();
  int joy2CenterX_local = getJoy2CenterX();
  int joy2CenterY_local = getJoy2CenterY();

  int dy2 = smY2 - joy2CenterY_local;
  navUp = (abs(dy2) > DEADZONE2 && dy2 < 0 && abs(dy2) > abs(smX2 - joy2CenterX_local));
  navDown = (abs(dy2) > DEADZONE2 && dy2 > 0 && abs(dy2) > abs(smX2 - joy2CenterX_local));
#else
  navUp = joy1NavUp;
  navDown = joy1NavDown;
#endif

#ifdef JOY2_X_PIN
  if (modeIndex == MODE_2WD1M) {
    if (joy1NavUp) {
      newDir = DIR_FORWARD;
    } else if (joy1NavDown) {
      newDir = DIR_BACKWARD;
    } else {
      int smX2_local = getSmoothedX2();
      int rightCx = smX2_local - getJoy2CenterX();
      if (abs(rightCx) > DEADZONE2) {
        if (rightCx < 0) newDir = DIR_RIGHT;
        else newDir = DIR_LEFT;
      } else {
        newDir = DIR_STOP;
      }
    }
  }
#else
  if (modeIndex == MODE_2WD1M) {
    if (joy1NavUp) newDir = DIR_FORWARD;
    else if (joy1NavDown) newDir = DIR_BACKWARD;
    else newDir = DIR_STOP;
  }
#endif

  static bool joySwPrev = false;
  static unsigned long joySwDownStart = 0;
  static bool joySwHoldFired = false;
  bool joySwNow = readButton(JOY_SW_PIN);
  bool joySwPressedEdge = false;
  bool joySwHeldEdge = false;  // R-19 (FIN-45): held >= TRIM_EDITOR_HOLD_MS
  if (joySwNow && !joySwPrev && (millis() - lastJoySwTime > DEBOUNCE_MS)) {
    lastJoySwTime = millis();
    joySwPressedEdge = true;
    joySwDownStart = millis();
    joySwHoldFired = false;
  }
  if (joySwNow && joySwPrev && !joySwHoldFired && joySwDownStart != 0 &&
      (millis() - joySwDownStart >= TRIM_EDITOR_HOLD_MS)) {
    joySwHoldFired = true;
    joySwHeldEdge = true;
  }
  joySwPrev = joySwNow;

  bool backPressed = false;
  if (readButton(BTN_BACK_PIN)) {
    if (millis() - lastBtnBackTime > DEBOUNCE_MS) {
      lastBtnBackTime = millis();
      backPressed = true;
    }
  }

  static bool selectWasDown = false;
  static unsigned long selectDownStart = 0;
  static bool selectLongTriggered = false;
  bool selectEdgePressed = false;
  bool selectNow = readButton(BTN_SELECT_PIN);
  if (selectNow) {
    if (!selectWasDown) {
      selectWasDown = true;
      selectDownStart = millis();
      selectLongTriggered = false;
    } else {
      if (!selectLongTriggered && (millis() - selectDownStart >= SELECT_LONG_MS)) {
        if (!uiIsCalibrating()) {
          calibrateJoystick();
          saveCalibration();
          setStatus("Calibrated");
          setComingSoon(false);
        }
        selectLongTriggered = true;
      }
    }
  } else {
    if (selectWasDown) {
      if (!selectLongTriggered && (millis() - lastBtnSelectTime > DEBOUNCE_MS)) {
        lastBtnSelectTime = millis();
        selectEdgePressed = true;
      }
    }
    selectWasDown = false;
    selectDownStart = 0;
    selectLongTriggered = false;
  }

  int autoIdx = -1;
  for (int i = 0; i < MODE_COUNT; ++i) if (strcmp(MODE_CMDS[i], "AUTO") == 0) { autoIdx = i; break; }

  if (uiIsReconnectPromptActive()) {
    if (navLeft) uiToggleConfirmChoice(-1);
    else if (navRight) uiToggleConfirmChoice(+1);

    if (selectEdgePressed) {
      int choice = uiGetConfirmChoice();
      if (choice == 0) uiReconnectChoice(true);
      else uiReconnectChoice(false);
      displayNeedsUpdate = true;
    }

    if (backPressed) {
      uiReconnectChoice(false);
      displayNeedsUpdate = true;
    }

  } else {
    // R-32: saved-networks SW menu intercepts all input while active.
    if (uiIsNetworkMenu()) {
      if (navLeft || navUp) uiNetMenuNavigate(-1);
      else if (navRight || navDown) uiNetMenuNavigate(+1);
      if (selectEdgePressed) uiNetMenuSelect();
      if (backPressed) { uiExitNetworkMenu(); displayNeedsUpdate = true; }
    }

    if (!uiIsNetworkMenu() && selectEdgePressed && uiIsGreeting()) {
      uiNotifyAnyInput();
      displayNeedsUpdate = true;
    }

    // R-19 (FIN-45): while a 2WD1M overlay is open, BACK closes the overlay
    // (handled below) instead of leaving the dashboard.
    if (!uiIsNetworkMenu() && backPressed && !trimEditorActive && !tripOverlayActive) {
      uiHandleBackPressed();
      displayNeedsUpdate = true;
    }

    if (!uiIsNetworkMenu() && uiIsDiscovery()) {
      if (navLeft || navUp) uiDiscoveryNavigate(-1);
      else if (navRight || navDown) uiDiscoveryNavigate(+1);
      if (selectEdgePressed) uiDiscoverySelect();
    }

    if (selectEdgePressed && !uiIsDiscovery() && !uiIsDashboard() && !uiIsGreeting()) {
      uiStopAutoReconnect(); // user takes over -> manual retry
      uiRetryConnect();
      displayNeedsUpdate = true;
    }

    if (uiIsReturnConfirmationActive()) {
      if (navLeft) uiToggleConfirmChoice(-1);
      else if (navRight) uiToggleConfirmChoice(+1);
      if (selectEdgePressed) {
        if (uiConsumeReturnConfirmed()) {
          if (isConnected()) {
  #if defined(ARDUINO_ARCH_ESP32)
            SerialBT.disconnect();
  #endif
          }
          initUI();
          setStatus("Disconnected");
          setComingSoon(false);
        } else {
          uiCancelReturnConfirmation();
        }
      }
    }

    // R-19 (FIN-45): 2WD1M SW overlays — trip readout (short press) + trim
    // editor (hold). Consume input before the per-mode SW dispatch.
    if (uiIsDashboard() && modeIndex == MODE_2WD1M) {
      if (trimEditorActive) {
        // R-20 (owner: "make max steer AND trim editable from the remote"): the
        // editor has TWO fields — TRIM (±1) and the STEERING LIMIT (±5). Left/
        // right switch the field, up/down edit the highlighted value, Select
        // sends BOTH (TRIM<n> + STEER<n>), Back cancels. Car truth echoes back
        // via STATE TRIM=/STEER= and re-syncs every surface.
        if (backPressed) {
          trimEditorActive = false;
          trimEditorField = 0;
          displayNeedsUpdate = true;
        } else if (selectEdgePressed) {
          char cmd[16];
          snprintf(cmd, sizeof(cmd), "TRIM%d", trimValue);
          enqueueBTCommand(cmd, true, false);  // car persists + echoes via STATE
          snprintf(cmd, sizeof(cmd), "STEER%d", steerValue);
          enqueueBTCommand(cmd, true, false);
          trimEditorActive = false;
          trimEditorField = 0;
          char buf[28]; snprintf(buf, sizeof(buf), "Trim:%+d Steer:%d", trimValue, steerValue);
          setStatus(buf);
          savePersistentState();
          displayNeedsUpdate = true;
        } else {
          static unsigned long lastTrimNav = 0;
          if ((navUp || navDown || navLeft || navRight) && (millis() - lastTrimNav > 150)) {
            if (navLeft || navRight) {
              trimEditorField = navRight ? 1 : 0;  // right → Steer, left → Trim
            } else if (trimEditorField == 0) {
              trimValue += (navUp ? 1 : -1);
              if (trimValue < TRIM_MIN) trimValue = TRIM_MIN;
              if (trimValue > TRIM_MAX) trimValue = TRIM_MAX;
            } else {
              steerValue += (navUp ? STEER_STEP : -STEER_STEP);
              if (steerValue < STEER_LIMIT_MIN) steerValue = STEER_LIMIT_MIN;
              if (steerValue > STEER_LIMIT_MAX) steerValue = STEER_LIMIT_MAX;
            }
            lastTrimNav = millis();
            displayNeedsUpdate = true;
          }
        }
      } else if (tripOverlayActive) {
        if (joySwHeldEdge) {
          // R-20b (owner: "there is no option to edit those values from the
          // remote"): the SW press that opened this readout CONTINUED into a
          // hold — the hold edge fires while the overlay is open because the
          // press edge always lands first. Hand off to the two-field
          // Trim + Max-steer editor (this is what makes the editor reachable).
          tripOverlayActive = false;
          trimEditorActive = true;
          trimEditorField = 0;  // open on Trim, like a direct hold
          displayNeedsUpdate = true;
        } else if (backPressed) {
          tripOverlayActive = false;
          displayNeedsUpdate = true;
        } else if (selectEdgePressed) {
          enqueueBTCommand("TRIPRESET", true, false);
          tripAvgValue = 0;
          maxSteerValue = 0;
          setStatus("Trip reset");
          displayNeedsUpdate = true;
        }
      } else if (joySwHeldEdge && isConnected()) {
        trimEditorActive = true;
        trimEditorField = 0;  // R-20: editor opens on the Trim field
        displayNeedsUpdate = true;
      } else if (joySwPressedEdge && isConnected()) {
        tripOverlayActive = true;
        displayNeedsUpdate = true;
      }
    }

    if (joySwPressedEdge && uiIsDashboard() && modeIndex != MODE_2WD1M) {
      // R-35 (round-8, owner): joystick SW is per-mode.
      //   MODE_ESP_SER (webserver)  -> saved-networks menu
      //   AUTO                       -> PID calibration toggle
      //   any other mode             -> nothing
      // R-19: 2WD1M short/hold are handled by the overlay block above.
      // The old wifiLinked gate is dropped: the network menu only makes sense in
      // ESP_SER, and calibration must not require a WiFi link.
      if (modeIndex == MODE_ESP_SER) {
        uiEnterNetworkMenu();
      } else if (modeIndex == autoIdx || inputMode == INPUT_AUTO) {
        if (!uiIsCalibrating()) {
          uiEnterCalibration();
          uiSetCalibSelection(0);
        } else {
          uiExitCalibration();
        }
      }
      displayNeedsUpdate = true;
    }

    if (uiIsCalibrating()) {
      static unsigned long lastSelNav = 0;
      const unsigned long SEL_DEBOUNCE = 180;
      if (navLeft && (millis() - lastSelNav > SEL_DEBOUNCE)) {
        calibSelection = (calibSelection - 1 + 5) % 5;
        lastSelNav = millis();
        displayNeedsUpdate = true;
      } else if (navRight && (millis() - lastSelNav > SEL_DEBOUNCE)) {
        calibSelection = (calibSelection + 1) % 5;
        lastSelNav = millis();
        displayNeedsUpdate = true;
      }

      bool navNow = navUp || navDown || joy1NavUp || joy1NavDown;
      if (navNow) {
        if (!navPressed) {
          navPressed = true;
          navPressStart = millis();
          lastAdjustTime = 0;
        }
        unsigned long held = millis() - navPressStart;

        float baseStep = 0.01f;
        if (calibSelection == 0) baseStep = 0.01f;
        else if (calibSelection == 1) baseStep = 0.001f;
        else if (calibSelection == 2) baseStep = 1.0f;
        else if (calibSelection == 3) baseStep = 0.001f;
        else if (calibSelection == 4) baseStep = 0.01f;

        int stages = 0;
        if (held >= ACCEL_THRESHOLD_MS) {
          unsigned long extra = held - ACCEL_THRESHOLD_MS;
          stages = extra / 500;
          if (stages > 6) stages = 6;
        }
        float multiplier = powf(2.0f, (float)stages);
        float step = baseStep * multiplier;

        bool coarse = (joy1NavUp || joy1NavDown);
        if (coarse) step *= 10.0f;

        if (millis() - lastAdjustTime >= ADJUST_INTERVAL_MS) {
          bool increase = navUp || joy1NavUp;
          bool decrease = navDown || joy1NavDown;

          if (increase) {
            if (calibSelection == 0) calibKp += step;
            else if (calibSelection == 1) calibKd += step;
            else if (calibSelection == 2) calibOut += step;
            else if (calibSelection == 3) calibKi += step;
            else if (calibSelection == 4) calibOff += step;
          } else if (decrease) {
            if (calibSelection == 0) calibKp -= step;
            else if (calibSelection == 1) calibKd -= step;
            else if (calibSelection == 2) calibOut -= step;
            else if (calibSelection == 3) calibKi -= step;
            else if (calibSelection == 4) calibOff -= step;
          }

          if (calibKp < 0.0f) calibKp = 0.0f;
          if (calibKi < 0.0f) calibKi = 0.0f;
          if (calibKd < 0.0f) calibKd = 0.0f;
          if (calibOut < -10000.0f) calibOut = -10000.0f;
          if (calibOut > 10000.0f) calibOut = 10000.0f;
          if (calibOff < -10000.0f) calibOff = -10000.0f;
          if (calibOff > 10000.0f) calibOff = 10000.0f;

          displayNeedsUpdate = true;
          lastAdjustTime = millis();
        }
      } else {
        navPressed = false;
        navPressStart = 0;
        lastAdjustTime = 0;
      }

      if (selectEdgePressed) {
        uiSaveCalibrationAndSend();
      }
    } else {
      // R-32: the whole dashboard-input path (NAV/DRIVE/calibration-save) is
      // suppressed while the saved-networks menu is open.
      if (isConnected() && !uiIsNetworkMenu()) {
        if (uiIsDashboard() && selectEdgePressed && !uiIsReturnConfirmationActive() &&
            !trimEditorActive && !tripOverlayActive) {
          if (inputMode == INPUT_DRIVE) {
            // Enter NAV mode to adjust the top-bar fields (mode / speed / steer
            // limit). Nothing is changed or sent while driving.
            inputMode = INPUT_NAV;
            previewModeIndex = modeIndex;
            steerPreviewActive = false;
            setTopFieldLocal(TOP_MODE);
            displayNeedsUpdate = true;
          } else {
            if (currentTopField == TOP_MODE) {
              if (previewModeIndex != -1) {
                // 2026-09-15: always confirm the preview — the owner decision
                // lets the driver toggle to ANY mode (even COMING SOON ones).
                // The car accepts every token and gates drive by its registry;
                // unavailable modes simply show COMING SOON on both screens.
                // R-33: arm the in-flight grace window BEFORE the send so stale
                // pre-change echoes can't mirror the display back (round-6 fix).
                clearSendQueue();
                beginModeChange(previewModeIndex, modeIndex);
                sendModeImmediate(previewModeIndex);
                modeIndex = previewModeIndex;
                previewModeIndex = -1;
                inputMode = INPUT_DRIVE;
                steerPreviewActive = false;
                setTopFieldLocal(TOP_NONE);
                savePersistentState();  // persist last mode for boot restore
                displayNeedsUpdate = true;
              } else {
                inputMode = INPUT_DRIVE;
                setTopFieldLocal(TOP_NONE);
                displayNeedsUpdate = true;
              }
            } else if (currentTopField == TOP_SPEED) {
              char spCmd[16];
              snprintf(spCmd, sizeof(spCmd), "SPD%d", speedValue);
              enqueueBTCommand(spCmd, true, false);
              char buf[48]; snprintf(buf, sizeof(buf), "Speed:%d", speedValue);
              setStatus(buf);
              setComingSoon(false);
              inputMode = INPUT_DRIVE;
              setTopFieldLocal(TOP_NONE);
              savePersistentState();  // persist confirmed speed for boot restore
              displayNeedsUpdate = true;
            } else {
              inputMode = INPUT_DRIVE;
              setTopFieldLocal(TOP_NONE);
              displayNeedsUpdate = true;
            }
          }
        }

        if (uiIsDashboard() && inputMode == INPUT_NAV && !uiIsReturnConfirmationActive() &&
            !trimEditorActive && !tripOverlayActive) {
          static unsigned long lastNavTime = 0;
          const unsigned long NAV_DEBOUNCE = 120;
          if (millis() - lastNavTime > NAV_DEBOUNCE) {
            if (navLeft) {
              setTopFieldLocal(TOP_MODE);
              displayNeedsUpdate = true;
              lastNavTime = millis();
            } else if (navRight) {
              // R-20 (owner: speed editable in 2WD1M too): the right NAV field
              // is SPEED in EVERY mode — the steer limit lives in the SW
              // editor (trim + max steer), never the top bar.
              setTopFieldLocal(TOP_SPEED);
              displayNeedsUpdate = true;
              lastNavTime = millis();
            } else if (navUp) {
              if (currentTopField == TOP_MODE) {
                if (previewModeIndex == -1) previewModeIndex = modeIndex;
                previewModeIndex = previewStep(previewModeIndex, -1);
                displayNeedsUpdate = true;
              } else {
                int oldSpeed = speedValue;
                speedValue = clampInt(speedValue + SPEED_STEP, SPEED_MIN, SPEED_MAX);
                if (speedValue != oldSpeed) displayNeedsUpdate = true;
              }
              lastNavTime = millis();
            } else if (navDown) {
              if (currentTopField == TOP_MODE) {
                if (previewModeIndex == -1) previewModeIndex = modeIndex;
                previewModeIndex = previewStep(previewModeIndex, +1);
                displayNeedsUpdate = true;
              } else {
                int oldSpeed = speedValue;
                speedValue = clampInt(speedValue - SPEED_STEP, SPEED_MIN, SPEED_MAX);
                if (speedValue != oldSpeed) displayNeedsUpdate = true;
              }
              lastNavTime = millis();
            }
          }
        }

        if (uiIsDashboard() && inputMode == INPUT_DRIVE && !uiIsReturnConfirmationActive() &&
            !trimEditorActive && !tripOverlayActive) {
          // Speed and steering limit are NEVER changed live while driving.
          // They are only adjustable in NAV mode while the respective top-bar
          // field is highlighted (Select enters NAV, Select again confirms and
          // sends SPD/SERVO). This keeps the displayed speed stable in DRIVE,
          // AUTO and all other modes instead of drifting toward the minimum.
          if (newDir != currentDir) {
            currentDir = newDir;
            displayNeedsUpdate = true;
            if (modeIndex != autoIdx && modeIndex != MODE_2WD1M) {
              sendDirectionImmediate(currentDir);
            }
          } else {
            if (currentDir != DIR_STOP && (millis() - lastCmdSendTime >= DRIVE_RESEND_MS)) {
              if (modeIndex != autoIdx && modeIndex != MODE_2WD1M) {
                sendDirectionImmediate(currentDir);
              }
            }
          }
        }

        // R-34: the 2WD1M joystick→SPD/SERVO emitter only runs while the user is
        // actually driving on the dashboard (DRIVE input, no return-confirmation
        // overlay, no saved-router menu open). It must never fire during NAV,
        // AUTO, the confirmation prompt, or the network menu — saturating the car
        // BT RX there dropped the mode-change commit token (R-33 slow-mode-out).
        if (uiIsDashboard() && inputMode == INPUT_DRIVE && !uiIsReturnConfirmationActive() && !uiIsNetworkMenu() &&
            !trimEditorActive && !tripOverlayActive) {
          processDriveForCurrentMode();

          // R-20 (owner: "the right joysticks up and down should change the
          // current speed"): right-stick Y (the navUp/navDown source on
          // dual-joystick builds) STEPS the fixed speed setting while driving
          // 2WD1M — 5-unit grid, 150 ms repeat, throttle-free (a bare SPD<n> is
          // a setting, not a drive). Single-joystick builds are excluded: there
          // the stick Y IS the throttle, so speed steps come from NAV only.
#ifdef JOY2_X_PIN
          if (modeIndex == MODE_2WD1M) {
            static unsigned long lastSpdStepMs = 0;
            if ((navUp || navDown) && (millis() - lastSpdStepMs >= 150)) {
              int oldSpeed = speedValue;
              speedValue = clampInt(speedValue + (navUp ? SPEED_STEP : -SPEED_STEP),
                                    SPEED_MIN, SPEED_MAX);
              if (speedValue != oldSpeed) {
                savePersistentState();
                displayNeedsUpdate = true;
              }
              lastSpdStepMs = millis();
            }
          }
#endif
        }

        // R-33: bounded re-send / grace-timeout handling for the in-flight
        // mode change (cheap no-op when nothing is pending).
        serviceModeChange();

        if (millis() - lastQueuedSendTime >= QUEUE_INTERVAL_MS) {
          flushSendQueue();
        }
      }
    }
  }

  static int lastPreview = -2;
  if (previewModeIndex != lastPreview) {
    lastPreview = previewModeIndex;
    displayNeedsUpdate = true;
  }

  static unsigned long lastUIDraw = 0;
  if (displayNeedsUpdate && (millis() - lastUIDraw >= UI_MIN_INTERVAL_MS)) {
    if (uiIsNetworkMenu()) {
      drawNetworkMenu();
    } else if (uiIsDashboard()) {
      drawDashboard();
    } else {
      drawConnectionScreen(true);
    }
    displayNeedsUpdate = false;
    lastUIDraw = millis();
  }

  unsigned long elapsed = millis() - loopStart;
  if (elapsed < MAIN_LOOP_MIN_MS) delay(MAIN_LOOP_MIN_MS - elapsed);
}
