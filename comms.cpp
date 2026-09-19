// comms.cpp
// Queue, discovery, send/receive helpers, drive+steer integration.
// Adjusted to enforce single command format (no-colon), coalesce SERVO, add safe-stop on disconnect/stale.
// Updated: faster immediate sends for 2WD1M, restored SPD telemetry parsing, reduced servo sweep, inverted steering.

#include "comms.h"
#include "hardware.h"
#include "state.h"
#include "ui.h"
#include <cstring>
#include <cctype>
#include <cmath>

#if defined(ARDUINO_ARCH_ESP32)
  #include "esp_bt_main.h"
  #include "esp_gap_bt_api.h"
  #include "esp_spp_api.h"
  #include <esp_bt_device.h>
  #include <esp_bt_defs.h>
  #include <esp_bt.h>
#endif

#if defined(ARDUINO_ARCH_ESP32)
BluetoothSerial SerialBT;
#else
void* SerialBT = nullptr;
#endif

bool btAvailable = false;

// R-25 (round-3): a mode token that couldn't be sent because BT was
// momentarily down. flushSendQueue() must NOT deliver it through the normal
// queue — that queue dequeues entries even while disconnected (they are
// dropped). This holds the ONE mode request until the link returns.
static int pendingModeIdx = -1;

static void macToShortStr(const uint8_t mac[6], char *out, int outLen) {
  if (!out || outLen <= 0) return;
  snprintf(out, outLen, "%02X%02X%02X", mac[3], mac[4], mac[5]);
}

#if defined(ARDUINO_ARCH_ESP32)
// NOTE: this callback REPLACES the BluetoothSerial library's internal GAP callback
// (esp_bt_gap_register_callback has a single slot), so it must also handle the
// security/pairing events the library would otherwise answer on our behalf.
static void btGapCallback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param) {
  if (event == ESP_BT_GAP_PIN_REQ_EVT) { // legacy pairing: answer with the fixed PIN
    esp_bt_gap_pin_reply(param->pin_req.bda, true, BT_PAIR_PIN_LEN, (uint8_t*)BT_PAIR_PIN);
    return;
  }
  if (event == ESP_BT_GAP_CFM_REQ_EVT) { // SSP numeric comparison: auto-confirm
    esp_bt_gap_ssp_confirm_reply(param->cfm_req.bda, true);
    return;
  }
  if (event == ESP_BT_GAP_KEY_NOTIF_EVT) { // SSP passkey display
    Serial.printf("[BT] Pairing passkey: %06u\n", (unsigned int)param->key_notif.passkey);
    return;
  }
  if (event == ESP_BT_GAP_AUTH_CMPL_EVT) {
    if (param->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS) {
      Serial.println("[BT] Pairing OK");
    } else {
      Serial.printf("[BT] Pairing failed, status=%d\n", (int)param->auth_cmpl.stat);
    }
    return;
  }
  if (event == ESP_BT_GAP_DISC_STATE_CHANGED_EVT) return;
  if (event != ESP_BT_GAP_DISC_RES_EVT) return;

  uint8_t mac[6];
  for (int i = 0; i < 6; ++i) mac[i] = param->disc_res.bda[i];

  char nameBuf[DISC_NAME_LEN];
  nameBuf[0] = '\0';
  bool hasName = false;

  for (int i = 0; i < param->disc_res.num_prop; ++i) {
    if (param->disc_res.prop[i].type == ESP_BT_GAP_DEV_PROP_EIR) {
      uint8_t *eir = (uint8_t *)param->disc_res.prop[i].val;
      uint8_t nameLen = 0;
      uint8_t *namePtr = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &nameLen);
      if (!namePtr || nameLen == 0) {
        namePtr = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &nameLen);
      }
      if (namePtr && nameLen > 0) {
        int copyLen = (nameLen < (int)sizeof(nameBuf)-1) ? nameLen : (int)sizeof(nameBuf)-1;
        memcpy(nameBuf, namePtr, copyLen);
        nameBuf[copyLen] = '\0';
        hasName = true;
        break;
      }
    } else if (param->disc_res.prop[i].type == ESP_BT_GAP_DEV_PROP_BDNAME) {
      uint8_t *bdname = (uint8_t *)param->disc_res.prop[i].val;
      if (bdname) {
        int bl = strlen((char*)bdname);
        int copyLen = (bl < (int)sizeof(nameBuf)-1) ? bl : (int)sizeof(nameBuf)-1;
        memcpy(nameBuf, bdname, copyLen);
        nameBuf[copyLen] = '\0';
        hasName = true;
        break;
      }
    }
  }

  if (!hasName) {
    char tmp[16];
    macToShortStr(mac, tmp, sizeof(tmp));
    snprintf(nameBuf, sizeof(nameBuf), "BT_%s", tmp);
  }

  noInterrupts();
  for (int i = 0; i < 6; ++i) pendingAddr[i] = mac[i];
  safeCopyStrVolatile(pendingName, nameBuf, sizeof(pendingName));
  connectRequested = true;
  interrupts();
}
#endif

void initComms() {
#if defined(ARDUINO_ARCH_ESP32)
  if (!SerialBT.begin("REMOTE_CTRL", true)) {
    btAvailable = false;
    Serial.println("[COMMS] SerialBT.begin failed");
    return;
  }
  btAvailable = true;
  // Fixed PIN for legacy pairing (answered from btGapCallback on PIN_REQ).
  esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_FIXED, BT_PAIR_PIN_LEN, (uint8_t*)BT_PAIR_PIN);
  esp_bt_gap_register_callback(btGapCallback);
#else
  btAvailable = false;
#endif
}

void startDiscovery() {
#if defined(ARDUINO_ARCH_ESP32)
  if (!btAvailable) return;
  esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, DISC_INQUIRY_LEN, 0);
#endif
}

bool tryConnectAddr(const uint8_t addr[6]) {
#if defined(ARDUINO_ARCH_ESP32)
  if (!btAvailable) return false;
  if (SerialBT.connected()) return true; // already connected (idempotent)
  // R-10: stale stub truth belongs to the PREVIOUS car/session — wipe it so
  // the new paired car's first STATE cycle rebuilds the map from its own CAP
  // flags (with the legacy fallback covering the gap until then).
  resetCarStubMap();
  uint8_t a[6]; memcpy(a, addr, 6);
  // Standard SPP master connect. The security level MUST match the car's
  // ESP_SPP_SEC_NONE server: the library's default (AUTHENTICATE|ENCRYPT) forces
  // pairing on every connect, which fails because the car runs a SEC_NONE server.
  return SerialBT.connect(a, 0, ESP_SPP_SEC_NONE, ESP_SPP_ROLE_MASTER);
#else
  (void)addr; return false;
#endif
}

// Outgoing queue (simple ring)
static const int OUT_QUEUE_SIZE = SEND_QUEUE_SIZE;
static char outQueue[OUT_QUEUE_SIZE][SEND_CMD_MAXLEN];
static int outHead = 0;
static int outTail = 0;
static int outCount = 0;

static unsigned long lastFlushTime = 0;
static unsigned long lastDriveSendTime = 0;
static unsigned long lastSpdSendTime = 0;

static bool isPrintableCommand(const char *s) {
  if (!s) return false;
  int len = strlen(s);
  if (len == 0) return false;
  for (int i = 0; i < len; ++i) {
    unsigned char c = (unsigned char)s[i];
    if (c < 32 || c == 127) return false;
  }
  return true;
}

static void enqueueRaw(const char *cmd) {
  if (!isPrintableCommand(cmd)) return;
  if (outCount >= OUT_QUEUE_SIZE) {
    // drop oldest
    outHead = (outHead + 1) % OUT_QUEUE_SIZE;
    outCount--;
    Serial.println("[COMMS] Queue full: dropping oldest entry");
  }
  strncpy(outQueue[outTail], cmd, SEND_CMD_MAXLEN - 1);
  outQueue[outTail][SEND_CMD_MAXLEN - 1] = '\0';
  outTail = (outTail + 1) % OUT_QUEUE_SIZE;
  outCount++;
}

bool enqueueBTCommandSafe(const char *cmd, bool coalesceSPD, bool highPriority) {
  if (!isPrintableCommand(cmd)) return false;

#if defined(ARDUINO_ARCH_ESP32)
  if (btAvailable && SerialBT.connected()) {
    // Throttle immediate SPD/SERVO/STEER to avoid flooding
    unsigned long now = millis();
    if ((strncmp(cmd, "SPD", 3) == 0 || strncmp(cmd, "SERVO", 5) == 0 || strncmp(cmd, "STEER", 5) == 0) &&
        (now - lastSpdSendTime) < DRIVE_RESEND_MS) {
      // coalesce into queue instead of immediate send
      // fall through to queueing logic
    } else {
      SerialBT.println(cmd);
      if (strncmp(cmd, "SPD", 3) == 0 || strncmp(cmd, "SERVO", 5) == 0 || strncmp(cmd, "STEER", 5) == 0) {
        lastSpdSendTime = now;
      }
      lastQueuedSendTime = now;
      return true;
    }
  }
#endif

  // Coalesce SPD/SERVO/STEER updates to avoid flooding (queued mode)
  if (coalesceSPD && (strncmp(cmd, "SPD", 3) == 0 || strncmp(cmd, "SERVO", 5) == 0 || strncmp(cmd, "STEER", 5) == 0)) {
    unsigned long now = millis();
    if (now - lastSpdSendTime < DRIVE_RESEND_MS) {
      int idx = outTail;
      for (int i = 0; i < outCount; ++i) {
        idx = (idx - 1 + OUT_QUEUE_SIZE) % OUT_QUEUE_SIZE;
        if ((strncmp(outQueue[idx], "SPD", 3) == 0 && strncmp(cmd, "SPD", 3) == 0) ||
            (strncmp(outQueue[idx], "SERVO", 5) == 0 && strncmp(cmd, "SERVO", 5) == 0) ||
            (strncmp(outQueue[idx], "STEER", 5) == 0 && strncmp(cmd, "STEER", 5) == 0)) {
          strncpy(outQueue[idx], cmd, SEND_CMD_MAXLEN - 1);
          outQueue[idx][SEND_CMD_MAXLEN - 1] = '\0';
          return true;
        }
      }
    }
  }

  if (highPriority) {
    if (outCount >= OUT_QUEUE_SIZE) {
      outHead = (outHead + 1) % OUT_QUEUE_SIZE;
      outCount--;
    }
    outHead = (outHead - 1 + OUT_QUEUE_SIZE) % OUT_QUEUE_SIZE;
    strncpy(outQueue[outHead], cmd, SEND_CMD_MAXLEN - 1);
    outQueue[outHead][SEND_CMD_MAXLEN - 1] = '\0';
    outCount++;
    return true;
  }

  enqueueRaw(cmd);
  return true;
}

bool enqueueBTCommand(const char *cmd, bool coalesce, bool highPriority) {
  return enqueueBTCommandSafe(cmd, coalesce, highPriority);
}

bool dequeueBTCommand(char *outBuf, int outBufLen) {
  if (!outBuf || outBufLen <= 0) return false;
  if (outCount <= 0) return false;

  strncpy(outBuf, outQueue[outHead], outBufLen - 1);
  outBuf[outBufLen - 1] = '\0';
  outHead = (outHead + 1) % OUT_QUEUE_SIZE;
  outCount--;
  return true;
}

void clearSendQueue() {
  outHead = 0;
  outTail = 0;
  outCount = 0;
}

void flushSendQueue() {
#if defined(ARDUINO_ARCH_ESP32)
  // R-25: deliver a held mode request the moment BT is back (checked every
  // flush tick, before the cadence gate, so it doesn't wait out the queue
  // interval again after the guard in the main loop).
  if (pendingModeIdx >= 0 && btAvailable && SerialBT.connected()) {
    const char *cmd = MODE_CMDS[pendingModeIdx];
    if (cmd && cmd[0]) {
      SerialBT.println(cmd);
      FW_LOG("[COMMS] resent held mode '%s'\n", cmd);
      lastQueuedSendTime = millis();
    }
    pendingModeIdx = -1;
  }
#endif

  unsigned long now = millis();
  if ((now - lastFlushTime) < (unsigned long)QUEUE_INTERVAL_MS) {
    return;
  }

  if (outCount == 0) return;

  char buf[SEND_CMD_MAXLEN];
  if (!dequeueBTCommand(buf, sizeof(buf))) return;

#if defined(ARDUINO_ARCH_ESP32)
  if (btAvailable && SerialBT.connected()) {
    SerialBT.println(buf);
  }
#else
  (void)buf;
#endif

  if (strncmp(buf, "SPD", 3) == 0 || strncmp(buf, "SERVO", 5) == 0 || strncmp(buf, "STEER", 5) == 0) {
    lastSpdSendTime = now;
  }

  lastFlushTime = now;
}

void sendModeImmediate(int idx) {
  if (idx < 0 || idx >= MODE_COUNT) return;
  const char *cmd = MODE_CMDS[idx];
  if (!cmd || cmd[0] == '\0') return;
#if defined(ARDUINO_ARCH_ESP32)
  if (btAvailable && SerialBT.connected()) {
    sendBTLineImmediate(cmd);
    lastQueuedSendTime = millis();
    return;
  }
#endif
  // BT briefly down (car-side WiFi/OLED churn can drop SPP mid-toggle) — hold
  // the mode request and resend on the next flush tick once the link is back.
  pendingModeIdx = idx;
  lastQueuedSendTime = millis();
  FW_LOG("[COMMS] BT down: mode '%s' held for resend\n", cmd);
}

void processDriveForCurrentMode() {
  unsigned long now = millis();

  if ((now - lastDriveSendTime) < (unsigned long)DRIVE_RESEND_MS) {
    return;
  }

#if defined(ARDUINO_ARCH_ESP32)
  if (!btAvailable || !SerialBT.connected()) {
    return;
  }
#else
  return;
#endif

  // Ensure modeIndex constant exists (enum in state.h)
  if (modeIndex != MODE_2WD1M) return;

  int smLeftX = getSmoothedX();
  int smLeftY = getSmoothedY();
  int leftCenterX = joyCenterX;
  int leftCenterY = joyCenterY;

#ifdef JOY2_X_PIN
  int smRightX = getSmoothedX2();
  int smRightY = getSmoothedY2();
  int rightCenterX = getJoy2CenterX();
  int rightCenterY = getJoy2CenterY();
#else
  int smRightX = smLeftX;
  int rightCenterX = leftCenterX;
#endif

  // R-20 (owner: "the speed of the car will be fixed for now, not gradually
  // increasing"): the LEFT stick picks FORWARD/BACKWARD only — the magnitude
  // is always the speed SETTING (speedValue). Right-stick Y steps that
  // setting (handled in the main loop); there is no proportional ramping.
  int dy = smLeftY - leftCenterY;
  int spdRaw = 0;
  if (abs(dy) > DEADZONE) {
    spdRaw = (dy < 0) ? speedValue : -speedValue;
  }

  // Compute servo deviation from center (90) from the right joystick horizontal.
  // The remote-set steerValue is the MAXIMUM allowable steering angle: the joystick
  // deviation is clamped to +/-steerValue, so the servo never exceeds the limit.
  // Adjusting the limit alone never moves the servo (joystick centered -> 90).
  int dx = smRightX - rightCenterX;
  int deviation = 0;
  if (abs(dx) > DEADZONE2) {
    if (dx < 0) {
      // Inverted: left movement should increase servo angle (turn left -> larger angle)
      float denom = (float)(rightCenterX - ADC_MIN_VAL);
      if (denom < 100.0f) denom = 100.0f;
      float frac = (float)(rightCenterX - smRightX) / denom;
      if (frac < 0.0f) frac = 0.0f;
      if (frac > 1.0f) frac = 1.0f;
      deviation = +(int)roundf(frac * (float)STEER_HALF_RANGE);
    } else {
      // Inverted: right movement should decrease servo angle (turn right -> smaller angle)
      float denom = (float)(ADC_MAX_VAL - rightCenterX);
      if (denom < 100.0f) denom = 100.0f;
      float frac = (float)(smRightX - rightCenterX) / denom;
      if (frac < 0.0f) frac = 0.0f;
      if (frac > 1.0f) frac = 1.0f;
      deviation = -(int)roundf(frac * (float)STEER_HALF_RANGE);
    }
  }

  // Clamp deviation to the maximum allowable steering angle
  if (deviation > steerValue) deviation = steerValue;
  if (deviation < -steerValue) deviation = -steerValue;

  int servoVal = 90 + deviation;
  if (servoVal < STEER_MIN) servoVal = STEER_MIN;
  if (servoVal > STEER_MAX) servoVal = STEER_MAX;

  char buf[SEND_CMD_MAXLEN];

  // SPD: send signed -255..255 (no-colon format)
  snprintf(buf, sizeof(buf), "SPD%d", spdRaw);

  // For 2WD1M we prefer immediate sends to reduce latency; still update timestamps.
  if (btAvailable && SerialBT.connected()) {
    sendBTLineImmediate(buf);
    lastSpdSendTime = now;
  } else {
    enqueueBTCommandSafe(buf, true, false);
  }

  // SERVO: send 0..180 (immediate for lower latency)
  snprintf(buf, sizeof(buf), "SERVO%d", servoVal);
  if (btAvailable && SerialBT.connected()) {
    sendBTLineImmediate(buf);
    lastSpdSendTime = now;
  } else {
    enqueueBTCommandSafe(buf, true, false);
  }

  // Update live steering preview for the UI top bar (2WD1M shows steering instead of speed)
  previewSteer = servoVal;
  steerPreviewActive = true;
  displayNeedsUpdate = true;

  // Debug trace (only when a value changed - keeps the hot path fast)
  static int lastDbgSpd = INT32_MIN, lastDbgServo = INT32_MIN;
  if (spdRaw != lastDbgSpd || servoVal != lastDbgServo) {
    FW_LOG_VERBOSE("[DRIVE] SPD=%d SERVO=%d\n", spdRaw, servoVal);
    lastDbgSpd = spdRaw;
    lastDbgServo = servoVal;
  }

  lastDriveSendTime = now;
  lastSpdSendTime = now;
}

// Small case-insensitive token helpers for telemetry lines like
// "TEL;Kp:12.00;Ki:3.000;Kd:1.000;OUT:050;OFF:+0.75;ANGLE:+12.34".
static const char *findTokenCI(const char *src, const char *key) {
  if (!src || !key) return nullptr;
  size_t n = strlen(key);
  if (n == 0) return src;
  for (const char *p = src; *p; ++p) {
    size_t i = 0;
    while (p[i] && key[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)key[i])) ++i;
    if (i == n) return p;
  }
  return nullptr;
}

static float tokenFloat(const char *src, const char *key) {
  const char *p = findTokenCI(src, key);
  if (!p) return 0.0f;
  p += strlen(key);
  if (*p == ':' || *p == '=') ++p;
  while (*p && isspace((unsigned char)*p)) ++p;
  return atof(p);
}

static int tokenInt(const char *src, const char *key) {
  const char *p = findTokenCI(src, key);
  if (!p) return 0;
  p += strlen(key);
  if (*p == ':' || *p == '=') ++p;
  while (*p && isspace((unsigned char)*p)) ++p;
  return atoi(p);
}

// parseTelemetryLine: extended to handle STATE;... and REQ_STATE and simple SPD telemetry
void parseTelemetryLine(const char *line) {
  if (!line) return;

  while (*line && isspace((unsigned char)*line)) ++line;
  if (*line == '\0') return;

  // Handle live AUTO telemetry from the car: TEL;Kp:..;Ki:..;Kd:..;OUT:..;OFF:..;ANGLE:..
  // Updates the AUTO dashboard values and marks telemetry fresh.
  if (strncasecmp(line, "TEL;", 4) == 0 || strncasecmp(line, "TEL:", 4) == 0) {
    pidKp = tokenFloat(line, "Kp");
    pidKi = tokenFloat(line, "Ki");
    pidKd = tokenFloat(line, "Kd");
    lastOut = (float)tokenInt(line, "OUT");
    lastOff = tokenFloat(line, "OFF");
    telemetryAngle = (int)roundf(findTokenCI(line, "ANGLE") ? tokenFloat(line, "ANGLE") : tokenFloat(line, "ANG"));
    telemetryTimestamp = millis();
    displayNeedsUpdate = true;
    return;
  }

  // R-4: fleet NACK line from the car — e.g. `NACK;E=UNKNOWN_MODE;ARG=<token>`
  // when the car did not recognize a mode token (mixed-pair case). Surface it
  // in the status bar instead of a silent no-op and drop the token from the
  // NAV preview for this session (car truth: it will never be available).
  if (strncasecmp(line, "NACK;", 5) == 0 || strncasecmp(line, "NACK:", 5) == 0) {
    char buf[128];
    strncpy(buf, line, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char err[32] = "";
    char arg[32] = "";
    char *saveptr2 = nullptr;
    char *tok = strtok_r(buf, ";", &saveptr2); // "NACK"
    while ((tok = strtok_r(nullptr, ";", &saveptr2)) != nullptr) {
      char *eq = strchr(tok, '=');
      if (!eq) eq = strchr(tok, ':');
      if (!eq) continue;
      *eq = '\0';
      if (strcasecmp(tok, "E") == 0) {
        safeCopyStr(err, eq + 1, sizeof(err));
      } else if (strcasecmp(tok, "ARG") == 0) {
        safeCopyStr(arg, eq + 1, sizeof(arg));
      }
    }
    if (strcasecmp(err, "UNKNOWN_MODE") == 0 && arg[0]) {
      // R-33: if this NACK answers OUR in-flight mode token, close the grace
      // window and let car truth win (revert to the pre-change mode — the car
      // rejected the token outright, it will never become available here).
      if (modeChangeActive && modeChangeSentIdx >= 0) {
        const char *reqTok = MODE_CMDS[modeChangeSentIdx];
        if (reqTok && strcasecmp(reqTok, arg) == 0) {
          int revertIdx = modeChangePreIdx;
          abortModeChange();
          if (revertIdx >= 0 && revertIdx < MODE_COUNT && modeIndex != revertIdx) {
            modeIndex = revertIdx;
            savePersistentState();
            displayNeedsUpdate = true;
          }
        }
      }
      setCarStub(arg, true); // car truth: unknown token == never available here
      setStatus("Not supported by car");
      Serial.printf("[COMMS] NACK: UNKNOWN_MODE for '%s'\n", arg);
    }
    telemetryTimestamp = millis();
    displayNeedsUpdate = true;
    return;
  }

  // CAPS;TOKEN:STATE;... — full per-car availability map announced by the
  // cars' sendState() (2026-09-15, ModeAvail LIVE/WIP/CS per owner matrix).
  if (strncasecmp(line, "CAPS", 4) == 0) {
    applyCapsMap(line);
    telemetryTimestamp = millis();
    displayNeedsUpdate = true;
    return;
  }

  // R-31: saved router names — the car emits NETW;name1;name2;... over SPP
  // after STATE/CAPS, on change, and on REQ_NETW (names only; passwords never
  // leave the car). Fed to the remote's SW saved-networks menu.
  if (strncasecmp(line, "NETW", 4) == 0) {
    setSavedNetworks(line);
    wifiLinked = true;
    telemetryTimestamp = millis();
    displayNeedsUpdate = true;
    return;
  }

  // Handle STATE messages first
  if (strncasecmp(line, "STATE;", 6) == 0 || strncasecmp(line, "STATE", 5) == 0) {
    char buf[256];
    strncpy(buf, line, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char *saveptr = nullptr;
    char *tok = strtok_r(buf, ";", &saveptr); // "STATE"
    char modeTok[32] = "";
    int spd = -1;
    int trim = INT32_MIN;
    int trip = INT32_MIN;    // R-19 (FIN-45): car's TRIP= (avg |speed|)
    int msteer = INT32_MIN;  // R-19: car's MSTEER= (max |steer deviation|)
    int steerLim = INT32_MIN; // R-20: car's STEER= (steering travel limit)
    char statusTok[128] = "";
    // R-10: CAP=STUB flag has no '=value' — it is a bare token; collect it.
    bool capStub = false;

    while ((tok = strtok_r(nullptr, ";", &saveptr)) != nullptr) {
      // R-10: bare flag token (no key=value) — CAP=STUB arrives as just "CAP"
      // after the '=' split fails on older firmware shapes; match both forms.
      if (strcasecmp(tok, "CAP=STUB") == 0 || strcasecmp(tok, "CAP:STUB") == 0 ||
          strcasecmp(tok, "CAP STUB") == 0 || strcasecmp(tok, "CAP") == 0 ||
          strcasecmp(tok, "STUB") == 0) {
        capStub = true;
        continue;
      }
      char *eq = strchr(tok, '=');
      if (!eq) eq = strchr(tok, ':');
      if (!eq) continue;
      *eq = '\0';
      char *k = tok;
      char *v = eq + 1;
      while (*k && isspace((unsigned char)*k)) ++k;
      while (*v && isspace((unsigned char)*v)) ++v;
      for (char *p = k; *p; ++p) *p = (char)toupper((unsigned char)*p);

      if (strcmp(k, "MODE") == 0) {
        strncpy(modeTok, v, sizeof(modeTok) - 1);
        modeTok[sizeof(modeTok) - 1] = '\0';
      } else if (strcmp(k, "SPD") == 0) {
        spd = atoi(v);
      } else if (strcmp(k, "TRIM") == 0) {
        trim = atoi(v);
      } else if (strcmp(k, "TRIP") == 0) {
        trip = atoi(v);
      } else if (strcmp(k, "MSTEER") == 0) {
        msteer = atoi(v);
      } else if (strcmp(k, "STEER") == 0) {
        steerLim = atoi(v);
      } else if (strcmp(k, "STATUS") == 0) {
        strncpy(statusTok, v, sizeof(statusTok) - 1);
        statusTok[sizeof(statusTok) - 1] = '\0';
      } else if (strcmp(k, "CAP") == 0) {
        // key=value shape: CAP=STUB (v chosen above is the value token)
        if (strcasecmp(v, "STUB") == 0) capStub = true;
      } else if (strcmp(k, "SSID") == 0) {
        // R-12: webserver-mode cars carry their configured SSID (never the
        // password) on STATE lines for the ESP_SER dashboard.
        strncpy(carWifiSsid, v, sizeof(carWifiSsid) - 1);
        carWifiSsid[sizeof(carWifiSsid) - 1] = '\0';
        displayNeedsUpdate = true;
      } else if (strcmp(k, "AP") == 0) {
        // R-12: AP fallback broadcast id (ESP32_Car_<mac>).
        strncpy(carWifiAp, v, sizeof(carWifiAp) - 1);
        carWifiAp[sizeof(carWifiAp) - 1] = '\0';
        displayNeedsUpdate = true;
      } else if (strcmp(k, "IP") == 0) {
        // R-13: the car's live reachable IP (station IP or AP fallback),
        // shown on the ESP_SER dashboard.
        strncpy(carWifiIp, v, sizeof(carWifiIp) - 1);
        carWifiIp[sizeof(carWifiIp) - 1] = '\0';
        displayNeedsUpdate = true;
      }
    }

    // R-10: cache the car's stub truth. The flag on a STATE line describes the
    // MODE announced on that same line (car-side registry isStub). Cars that
    // never send CAP leave carSaysStub() on its legacy fallback.
    if (modeTok[0]) {
      setCarStub(modeTok, capStub);
    }

    applyRemoteState(modeTok[0] ? modeTok : nullptr, spd, (trim != INT32_MIN) ? &trim : nullptr, statusTok[0] ? statusTok : nullptr);
    // R-19 (FIN-45): trip/max-steer mirrors (2WD1M-family STATE extras)
    if (trip != INT32_MIN && tripAvgValue != trip) {
      tripAvgValue = trip;
      displayNeedsUpdate = true;
    }
    if (msteer != INT32_MIN && maxSteerValue != msteer) {
      maxSteerValue = msteer;
      displayNeedsUpdate = true;
    }
    // R-20: mirror the car's steering travel limit (car truth). Skipped while
    // the SW editor is open — the local edit wins until Select commits.
    if (steerLim != INT32_MIN && !trimEditorActive &&
        steerLim >= STEER_LIMIT_MIN && steerLim <= STEER_LIMIT_MAX &&
        steerValue != steerLim) {
      steerValue = steerLim;
      previewSteer = steerLim;
      savePersistentState();
      displayNeedsUpdate = true;
    }
    return;
  }

  // Handle simple telemetry tokens like "SPD:120" or "SPD120"
  if (strncasecmp(line, "SPD:", 4) == 0) {
    int spd = atoi(line + 4);
    if (spd < 0) spd = -spd;
    if (inputMode != INPUT_NAV && spd > 0) {  // SPD0 = stop echo; keep the current displayed speed
      speedValue = quantizeSpeedToStep(spd, SPEED_STEP);
      telemetryTimestamp = millis();
      displayNeedsUpdate = true;
    }
    return;
  }
  if (strncasecmp(line, "SPD", 3) == 0 && strlen(line) > 3) {
    // SPD123 (no colon)
    int spd = atoi(line + 3);
    if (spd < 0) spd = -spd;
    if (inputMode != INPUT_NAV && spd > 0) {  // SPD0 = stop echo; keep the current displayed speed
      speedValue = quantizeSpeedToStep(spd, SPEED_STEP);
      telemetryTimestamp = millis();
      displayNeedsUpdate = true;
    }
    return;
  }

  // Other telemetry lines may be ignored here; car may send STATE messages instead.
  (void)line;
}

void processIncomingBT() {
#if defined(ARDUINO_ARCH_ESP32)
  if (!btAvailable) return;
  static char lineBuf[256];
  static int linePos = 0;
  static bool lastConnected = false;
  static unsigned long stateRequestDeadline = 0;
  static bool stateReceivedSinceConnect = false;
  // R-5: stale-telemetry UX. Edge-triggered flags so the driver SEES the link
  // degrade (TELEM STALE at 5 s) BEFORE the safe-stop fires (15 s), and the
  // stop itself fires ONCE per stale episode (previously the block re-sent
  // REQ_STATE + SPD0 + SERVO90 every ~10 ms loop until telemetry returned).
  static bool staleWarned = false;
  static bool staleStopFired = false;

  bool connectedNow = SerialBT.connected();

  if (connectedNow && !lastConnected) {
    stateReceivedSinceConnect = false;
    stateRequestDeadline = millis() + BT_READ_TIMEOUT_MS;
    staleWarned = false;
    staleStopFired = false;
    clearStickyStatus(); // R-5 follow-up: release the bar for "Connected"
    // R-6: bind this session to the paired car's memory and re-arm its last
    // speed/steer/mode (null-safe: no device selected yet -> no per-car keys).
    setPairedCarMac(uiGetLastTarget());
    restoreCarMemory();
    FW_LOG_VERBOSE("[COMMS] Connected - waiting for STATE from car");
  }
  if (!connectedNow && lastConnected) {
    stateReceivedSinceConnect = false;
    stateRequestDeadline = 0;
    staleWarned = false;
    staleStopFired = false;
    clearStickyStatus(); // R-5 follow-up: release the bar for "Disconnected"
    wifiLinked = false; // R-32: no WiFi-capable car on the new link until NETW arrives
    Serial.println("[COMMS] Disconnected - issuing safe stop");
    safeStopAndClearQueue();
  }
  lastConnected = connectedNow;

  while (SerialBT.available()) {
    char c = (char)SerialBT.read();
    if (c == '\r') continue;
    if (c == '\n') {
      lineBuf[linePos] = '\0';
      if (linePos > 0) {
        if (strncasecmp(lineBuf, "STATE", 5) == 0) {
          stateReceivedSinceConnect = true;
        }
        parseTelemetryLine(lineBuf);
      }
      linePos = 0;
    } else {
      if (linePos < (int)sizeof(lineBuf) - 1) {
        lineBuf[linePos++] = c;
      } else {
        linePos = 0;
        Serial.println("[COMMS] telemetry line overflow");
      }
    }
  }

if (connectedNow && !stateReceivedSinceConnect && stateRequestDeadline != 0 && millis() > stateRequestDeadline) {
FW_LOG_VERBOSE("[COMMS] No STATE received - requesting state from car");
  sendBTLineImmediate("REQ_STATE");
    sendBTLineImmediate("REQ_NETW"); // R-31: names-only saved-router sync
    stateRequestDeadline = millis() + (BT_READ_TIMEOUT_MS * 4);
  }

  // ---- R-5: stale-telemetry UX (see flags above) ----
  // Warning phase (TELEMETRY_FRESH_MS = 5 s): the link is degrading but the
  // car has NOT been stopped yet — tell the driver so loss-of-link stays
  // distinguishable from a user stop.
  const bool haveTelemetry = telemetryTimestamp != 0;
  const bool fresh = isTelemetryFresh();

  if (connectedNow && haveTelemetry && !fresh && !staleWarned) {
    staleWarned = true;
    // Sticky (R-5 follow-up): while the link is degraded, local UI actions
    // (speed edits, menu nav) must NOT wash this warning off the status bar.
    setStickyStatus("TELEM STALE");
    Serial.println("[COMMS] Telemetry stale (warn) - watching for recovery");
  }
  // Recovery: telemetry returned after a warning — re-arm both phases and
  // confirm on the status bar so a lingering TELEM STALE never lies.
  if (connectedNow && haveTelemetry && fresh && staleWarned) {
    staleWarned = false;
    staleStopFired = false;
    clearStickyStatus(); // release before writing the all-clear
    setStatus("Telem OK");
    FW_LOG_VERBOSE("[COMMS] Telemetry restored");
  }

  // Stop phase (TELEMETRY_FRESH_MS * 3 = 15 s): request state and safe-stop —
  // ONCE per stale episode (edge-triggered; re-armed by recovery above or a
  // disconnect). The status line names the reason so the driver knows the car
  // was stopped by the remote's failsafe, not by their own input.
  if (connectedNow && haveTelemetry && !fresh &&
      (millis() - telemetryTimestamp) > (TELEMETRY_FRESH_MS * 3)) {
    if (!staleStopFired) {
      staleStopFired = true;
      Serial.println("[COMMS] Telemetry stale - requesting state and issuing safe stop");
      sendBTLineImmediate("REQ_STATE");
      safeStopAndClearQueue();
      // Sticky escalation warn -> stop: the newer, more severe message wins
      // and stays until recovery or disconnect.
      setStickyStatus("TELEM LOST - STOP");
    }
  }
#endif
}

void sendBTLineImmediate(const char *s) {
#if defined(ARDUINO_ARCH_ESP32)
  if (!btAvailable || !SerialBT.connected() || !s) return;
  SerialBT.print(s);
  SerialBT.print("\n");
  lastQueuedSendTime = millis();
#else
  (void)s;
#endif
}

void safeStopAndClearQueue() {
  // Clear queued drive commands and send neutral commands immediately
  clearSendQueue();
  // SPD0 and SERVO90 are the neutral commands (no-colon format)
  sendBTLineImmediate("SPD0");
  sendBTLineImmediate("SERVO90");
  lastSpdSendTime = millis();
  FW_LOG_VERBOSE("[COMMS] Safe stop sent (SPD0, SERVO90) and queue cleared");
}
