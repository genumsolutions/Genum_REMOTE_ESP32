// state.cpp
// Shared runtime state definitions and persistence.
// Extended to accept authoritative STATE messages from the car and to
// handle signed SPD for 2WD1M.

#include "state.h"
#include "ui.h"
#include "comms.h" // sendModeImmediate() for the R-33 in-flight mode-change retry
#include <string.h>

// Include Preferences only when compiling for ESP32
#if defined(ARDUINO_ARCH_ESP32)
  #include <Preferences.h>
#endif

// --------------------------- Defaults and definitions ---------------------------

// Direction / mode / input
Direction currentDir = DIR_STOP;
InputMode inputMode = INPUT_DRIVE;

// Joystick calibration (primary)
int joyCenterX = DEFAULT_JOY_CENTER;
int joyCenterY = DEFAULT_JOY_CENTER;

// Optional second joystick center (shared globally)
#ifdef JOY2_X_PIN
int joy2CenterX = DEFAULT_JOY2_CENTER;
int joy2CenterY = DEFAULT_JOY2_CENTER;
#endif

// Speed
int speedValue = 170;

// Steering limit (2WD1M mode)
int steerValue = STEER_DEFAULT;
int trimEditorField = 0;  // R-20: SW editor field — 0 = Trim, 1 = Max steer
int previewSteer = STEER_DEFAULT;
// R-19 (FIN-45): 2WD1M steering trim + SW overlays + trip mirrors
int trimValue = 0;
int tripAvgValue = 0;
int maxSteerValue = 0;
bool trimEditorActive = false;
bool steerPreviewActive = false;

// Timing
unsigned long lastCmdSendTime = 0;

// Display
bool displayNeedsUpdate = true;

// --------------------------- Telemetry / PID ---------------------------
float pidKp = 12.00f;
float pidKi = 3.000f;
float pidKd = 1.000f;
float lastOut = 0.0f;
float lastOff = 0.0f;
int telemetryAngle = 0;
unsigned long telemetryTimestamp = 0;

// --------------------------- Calibration ---------------------------
float calibKp = 12.00f;
float calibKi = 3.000f;
float calibKd = 1.000f;
float calibOut = 0.0f;
float calibOff = 0.0f;
int calibSelection = 0;

bool navPressed = false;
unsigned long navPressStart = 0;
unsigned long lastAdjustTime = 0;
const unsigned long ACCEL_THRESHOLD_MS = 2000UL;
const unsigned long ADJUST_INTERVAL_MS = 120UL;

// --------------------------- Status ---------------------------
char statusMessage[64] = "";
// R-12: car WiFi truth for the ESP_SER dashboard (STATE keys SSID=/AP= from
// webserver-mode cars; SSID never includes the password). Empty = unknown.
char carWifiSsid[36] = "";
char carWifiAp[36] = "";
// R-13: car's live reachable IP (STATE key IP= from v1.5.0 webserver-mode
// cars: station IP when joined, else the AP fallback 192.168.4.1).
char carWifiIp[36] = "";
// R-31: saved router names cache (names-only; replaced wholesale on NETW; sync).
char savedNetworks[NETW_MAX_SAVED][NETW_NAME_LEN] = {};
int savedNetworksCount = 0;
// R-32: WiFi-capable car linked flag (set on NETW; arrival, cleared on BT disconnect).
bool wifiLinked = false;
bool comingSoonFlag = false;
// R-5 follow-up: sticky-status lock. Non-empty while comms owns the status
// bar with a safety message (TELEM STALE / TELEM LOST - STOP); plain
// setStatus() calls are suppressed so local UI actions can't overwrite the
// warning while telemetry is degraded. Cleared on recovery or disconnect.
static char stickyStatus[16] = "";

// Debounce
unsigned long lastBtnBackTime = 0;
unsigned long lastBtnSelectTime = 0;
unsigned long lastJoySwTime = 0;

// Bluetooth / discovery
volatile bool connectRequested = false;
volatile uint8_t pendingAddr[6] = {0};
volatile char pendingName[32] = {0};
uint8_t targetAddr[6] = {0};

// Modes (R-13/X-6: the drive mode is named by OPERATION — 4WD4M, 4-wheel-drive
// 4-motors — not by transport; R-15/X-8: the wire token is "4WD4M", with "BT"
// accepted as a permanent legacy alias in mapTokenToModeIndex).)
// 2026-12-25: ESP_SER and ESP_CLI are retired fleet-wide. The list matches the
// cars' MODE_REGISTRY (7 modes).
const char *MODE_NAMES[] = {
  "4WD4M", "PathFollowing", "Obstacle_US",
  "ObstacleIR", "Manual", "Autonomous", "2WD1M"
};
const char *MODE_CMDS[] = { "4WD4M", "PATH", "OBS_US", "OBS_IR", "MAN", "AUTO", "2WD1M" };
const int MODE_COUNT = MODE_SLOT_CAP;
int modeIndex = 0;
int previewModeIndex = -1;

// --------------------------- R-33: in-flight mode-change window state ---------------------------
bool modeChangeActive = false;
int modeChangeSentIdx = -1;
int modeChangePreIdx = -1;
unsigned long modeChangeStartMs = 0;
unsigned long modeChangeLastSendMs = 0;
int modeChangeSends = 0;
// The car echoes STATE every ~1 s and token turnaround is near-immediate, so a
// 2.5 s grace covers 2 stale echoes plus retries; committing re-sends the token
// up to 3 times ~700 ms apart before falling back to car truth.
static const unsigned long MODE_CHANGE_GRACE_MS   = 2500UL;
static const unsigned long MODE_CHANGE_RETRY_MS   = 700UL;
static const int           MODE_CHANGE_MAX_SENDS  = 3;
static const unsigned long MODE_CHANGE_FIRST_DELAY_MS = 600UL; // longer first wait: give the healthy echo time

// --------------------------- R-10: car-truth stub map ---------------------------
// The paired car announces stub modes on its STATE lines (;CAP=STUB — registry
// sourced) and its FULL availability map on the CAPS;... line (2026-09-15,
// ModeAvail LIVE/WIP/CS per the owner's per-car matrix). Until a car reports a
// token, the remote keeps its legacy fallback. Reset on every fresh connect.
static bool s_carStubMap[MODE_SLOT_CAP] = {};
static bool s_carStubMapValid[MODE_SLOT_CAP] = {};
bool carStubMap[MODE_SLOT_CAP] = {};
bool carStubMapValid[MODE_SLOT_CAP] = {};

// 2026-09-15: 3-state per-mode availability (CAPS=true source of truth).
static int s_carAvailMap[MODE_SLOT_CAP] = {};
static bool s_carAvailMapValid[MODE_SLOT_CAP] = {};
int carAvailMap[MODE_SLOT_CAP] = {};
bool carAvailMapValid[MODE_SLOT_CAP] = {};

// Legacy hard-coded availability fallback (pre-R-10). With the owner's
// allow-all + mark decision (2026-09-15) the fallback is: every mode default
// available EXCEPT MANUAL (hard COMING SOON fleet-wide, app A-7 parity).
static bool legacyModeAvailable(int idx) {
  if (idx < 0 || idx >= MODE_COUNT) return false;
  const char *cmd = MODE_CMDS[idx];
  if (!cmd) return false;
  return strcmp(cmd, "MAN") != 0;
}

void resetCarStubMap() {
  for (int i = 0; i < MODE_COUNT; ++i) {
    carStubMap[i] = false;
    carStubMapValid[i] = false;
    carAvailMap[i] = AVAIL_UNKNOWN;
    carAvailMapValid[i] = false;
  }
  displayNeedsUpdate = true;
}

void setCarStub(const char *modeToken, bool isStub) {
  if (!modeToken || !modeToken[0]) return;
  for (int i = 0; i < MODE_COUNT; ++i) {
    if (MODE_CMDS[i] && strcasecmp(MODE_CMDS[i], modeToken) == 0) {
      // R-29 WIP-guard: the car's cap key (CAPS;ESP_CLI:WIP) is authoritative —
      // a binary CAP=STUB from STATE must never downgrade an AVAIL_WIP token
      // to COMING SOON/stub (that single-frame downgrade is what re-locked
      // ESP_CLI into its fake client frame). Only the car's own LIVE/CS/WIP
      // cap updates move availability.
      if (isStub && carAvailMapValid[i] && carAvailMap[i] == AVAIL_WIP) return;
      carStubMap[i] = isStub;
      carStubMapValid[i] = true;
      carAvailMap[i] = isStub ? AVAIL_CS : AVAIL_LIVE;
      carAvailMapValid[i] = true;
      displayNeedsUpdate = true;
      return;
    }
  }
}

// 2026-09-15: authoritative per-mode availability from CAPS (covers all 9).
void setCarAvailModeToken(const char *modeToken, CarAvail avail) {
  if (!modeToken || !modeToken[0]) return;
  for (int i = 0; i < MODE_COUNT; ++i) {
    if (MODE_CMDS[i] && strcasecmp(MODE_CMDS[i], modeToken) == 0) {
      carAvailMap[i] = static_cast<int>(avail);
      carAvailMapValid[i] = true;
      // Keep the legacy binary map consistent for code paths that still read it.
      carStubMap[i] = (avail != AVAIL_LIVE);
      carStubMapValid[i] = true;
      displayNeedsUpdate = true;
      return;
    }
  }
}

// CAPS;TOKEN:STATE;TOKEN:STATE;... -> carAvailMap (see cars' buildCapsMap()).
// Accepts ":" or "=" separators and a leading "CAPS" prefix if present.
void applyCapsMap(const char *caps) {
  if (!caps || !caps[0]) return;
  const char *p = caps;
  if (strncasecmp(p, "CAPS", 4) == 0) {
    p += 4;
    if (*p == ';' || *p == ':' || *p == ' ') ++p;
  }
  char buf[160];
  strncpy(buf, p, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';

  char *saveptr = nullptr;
  char *tok = strtok_r(buf, ";", &saveptr);
  while (tok) {
    char *sep = strchr(tok, ':');
    if (!sep) sep = strchr(tok, '=');
    if (sep) {
      *sep = '\0';
      char *token = tok;
      char *state = sep + 1;
      while (*state && isspace((unsigned char)*state)) ++state;
      for (char *q = state; *q; ++q) *q = (char)toupper((unsigned char)*q);
      CarAvail avail = AVAIL_CS;
      if (strcmp(state, "LIVE") == 0) avail = AVAIL_LIVE;
      else if (strcmp(state, "WIP") == 0) avail = AVAIL_WIP;
      setCarAvailModeToken(token, avail);
    } else if (strcasecmp(tok, "CAP") == 0) {
      // CAP-shaped row (older firmware): current token only is sent on STATE.
    }
    tok = strtok_r(nullptr, ";", &saveptr);
  }
  displayNeedsUpdate = true;
}

bool carSaysStub(int idx) {
  if (idx < 0 || idx >= MODE_COUNT) return true; // out of range = treat unavailable
  if (carAvailMapValid[idx]) return carAvailMap[idx] != AVAIL_LIVE;
  if (carStubMapValid[idx]) return carStubMap[idx];
  return !legacyModeAvailable(idx); // no car truth yet -> legacy fallback
}

CarAvail carAvailStatus(int idx) {
  if (idx < 0 || idx >= MODE_COUNT) return AVAIL_CS;
  if (carAvailMapValid[idx]) return static_cast<CarAvail>(carAvailMap[idx]);
  if (carStubMapValid[idx]) return carStubMap[idx] ? AVAIL_CS : AVAIL_LIVE;
  return legacyModeAvailable(idx) ? AVAIL_LIVE : AVAIL_CS;
}

const char *modeAvailLabel(int idx) {
  switch (carAvailStatus(idx)) {
    case AVAIL_CS:  return "COMING SOON";
    case AVAIL_WIP: return "WORK IN PROGRESS";
    default:        return "";
  }
}

// Send queue flush cadence (queue storage lives in comms.cpp)
unsigned long lastQueuedSendTime = 0;

// --------------------------- Helpers ---------------------------
static inline void safeCopyInternal(char *dst, const char *src, size_t dstLen) {
  if (!dst || !src || dstLen == 0) return;
  strncpy(dst, src, dstLen - 1);
  dst[dstLen - 1] = '\0';
}

void safeCopyStr(char *dst, const char *src, size_t dstLen) {
  safeCopyInternal(dst, src, dstLen);
}

void safeCopyStrVolatile(volatile char *dst, const char *src, size_t dstLen) {
  if (!dst || !src || dstLen == 0) return;
  char *tmp = (char*)dst;
  strncpy(tmp, src, dstLen - 1);
  tmp[dstLen - 1] = '\0';
}

// Unconditional writer — bypasses the sticky gate. Only the sticky API and
// the gate itself route through this.
// R-21 (device-round-2): only flags a repaint when the text actually changes —
// the old unconditional `displayNeedsUpdate = true` re-rendered the dashboard
// on every identical STATE/status write and flooded the 4WD4M status card.
static void setStatusLocked(const char *s) {
  if (!s || !s[0]) return;
  if (strcmp(statusMessage, s) == 0) return;
  safeCopyInternal(statusMessage, s, sizeof(statusMessage));
  displayNeedsUpdate = true;
}

void setStatus(const char *s) {
  if (!s) return;
  // Sticky lock (R-5 follow-up): while comms holds the bar with a telem
  // warning, routine local setStatus() calls are silently dropped so the
  // warning can't be washed away by e.g. a speed edit or menu navigation.
  if (stickyStatus[0] && strcmp(stickyStatus, s) != 0) return;
  setStatusLocked(s);
}

void clearStatus() {
  // Same gate as setStatus(): a clear must not wipe an active sticky warning.
  if (stickyStatus[0]) return;
  statusMessage[0] = '\0';
  displayNeedsUpdate = true;
}

void setStickyStatus(const char *s) {
  if (!s) return;
  // (Re)acquire the lock and write through it. Deliberately allows
  // warn -> stop escalation: the newer, more severe message wins.
  safeCopyInternal(stickyStatus, s, sizeof(stickyStatus));
  setStatusLocked(s);
}

void clearStickyStatus() {
  stickyStatus[0] = '\0';
}

void setComingSoon(bool v) {
  comingSoonFlag = v;
  displayNeedsUpdate = true;
}

// Definitions live with the mode arrays (R-10 car-truth stub map).

bool isTelemetryFresh() {
  unsigned long now = millis();
  if (telemetryTimestamp == 0) return false;
  return (now - telemetryTimestamp) < TELEMETRY_FRESH_MS;
}

// --------------------------- Persistence ---------------------------

#if defined(ARDUINO_ARCH_ESP32)
static const char *PREF_NS = "remote";
static const char *KEY_PID_KP = "pidKp";
static const char *KEY_PID_KI = "pidKi";
static const char *KEY_PID_KD = "pidKd";
static const char *KEY_LASTOUT = "lastOut";
static const char *KEY_LASTOFF = "lastOff";
static const char *KEY_CAL_KP = "calKp";
static const char *KEY_CAL_KI = "calKi";
static const char *KEY_CAL_KD = "calKd";
static const char *KEY_CAL_OUT = "calOut";
static const char *KEY_CAL_OFF = "calOff";
static const char *KEY_LAST_SPEED = "lastSpeed";
static const char *KEY_LAST_MODE = "lastMode";
static const char *KEY_MODE_SCHEMA = "modeVer";
static const int MODE_SCHEMA_CURRENT = 2;  // 2 = 7 modes (ESP_SER/ESP_CLI retired)
static const char *KEY_LAST_STEER = "lastSteer";
static const char *KEY_LAST_TRIM = "lastTrim";  // R-19 (FIN-45)
#endif

// --------------------------- R-6: per-car persistent memory ---------------------------
// The UX-continuity values (lastSpeed/lastSteer/lastMode) are ALSO keyed by the
// paired car's short MAC suffix (last 3 bytes), mirroring the app's
// deviceMemoryService.ts, so switching remote <-> car re-arms each car's last
// drive settings. Value-change debounce guards NVS flash wear (see the save
// block in savePersistentState()).
static uint8_t s_pairedMac[6] = {0};
static bool s_hasPairedMac = false;
static int s_cachedSpeed = 0;
static int s_cachedMode = 0;
static int s_cachedSteer = 0;
static bool s_cacheInit = false;

static void macSuffixKey(const char *prefix, const uint8_t mac[6], char *out, size_t outLen) {
  // Last 3 bytes -> 6 hex chars. Total key length stays well under the 15-byte
  // Preferences key limit (e.g. "pS:A1B2C3" = 9).
  snprintf(out, outLen, "%s%02X%02X%02X", prefix, mac[3], mac[4], mac[5]);
}

void setPairedCarMac(const uint8_t mac[6]) {
  if (!mac) { s_hasPairedMac = false; return; }
  memcpy(s_pairedMac, mac, 6);
  bool has = false;
  for (int i = 0; i < 6; ++i) if (mac[i]) { has = true; break; }
  s_hasPairedMac = has;
}

void loadPersistentState() {
#if defined(ARDUINO_ARCH_ESP32)
  Preferences prefs;
  if (prefs.begin(PREF_NS, true)) {
    pidKp = prefs.getFloat(KEY_PID_KP, pidKp);
    pidKi = prefs.getFloat(KEY_PID_KI, pidKi);
    pidKd = prefs.getFloat(KEY_PID_KD, pidKd);
    lastOut = prefs.getFloat(KEY_LASTOUT, lastOut);
    lastOff = prefs.getFloat(KEY_LASTOFF, lastOff);
    calibKp = prefs.getFloat(KEY_CAL_KP, pidKp);
    calibKi = prefs.getFloat(KEY_CAL_KI, pidKi);
    calibKd = prefs.getFloat(KEY_CAL_KD, pidKd);
    calibOut = prefs.getFloat(KEY_CAL_OUT, lastOut);
    calibOff = prefs.getFloat(KEY_CAL_OFF, lastOff);
    if (lastOut < 0.0f) lastOut = 0.0f;
    if (lastOut > 100.0f) lastOut = 100.0f;
    if (lastOff < -90.0f) lastOff = -90.0f;
    if (lastOff > 90.0f) lastOff = 90.0f;
    if (calibOut < 0.0f) calibOut = 0.0f;
    if (calibOut > 100.0f) calibOut = 100.0f;
    if (calibOff < -90.0f) calibOff = -90.0f;
    if (calibOff > 90.0f) calibOff = 90.0f;

    // Load mirrored speed and mode if present
    speedValue = prefs.getInt(KEY_LAST_SPEED, speedValue);
    if (speedValue < SPEED_MIN) speedValue = SPEED_MIN;
    if (speedValue > SPEED_MAX) speedValue = SPEED_MAX;
    int storedMode = prefs.getInt(KEY_LAST_MODE, -1);
    int modeSchema = prefs.getInt(KEY_MODE_SCHEMA, 1);
    if (modeSchema < MODE_SCHEMA_CURRENT) {
      // Saved before ESP_SER/ESP_CLI were retired: convert the old 9-mode index
      // (0 4WD4M, 1 ESP_SER, 2 PATH, 3 OBS_US, 4 OBS_IR, 5 MAN, 6 AUTO,
      // 7 ESP_CLI, 8 2WD1M) to the new 7-mode index; retired -> -1.
      static const int kOldToNew[9] = {0, -1, 1, 2, 3, 4, 5, -1, 6};
      if (storedMode >= 0 && storedMode < 9) storedMode = kOldToNew[storedMode];
    }
    if (storedMode >= 0 && storedMode < MODE_COUNT) {
      modeIndex = storedMode;
    }

    // Load mirrored steering setting (2WD1M) if present
    int storedSteer = prefs.getInt(KEY_LAST_STEER, steerValue);
    if (storedSteer < STEER_MIN) storedSteer = STEER_MIN;
    if (storedSteer > STEER_MAX) storedSteer = STEER_MAX;
    steerValue = storedSteer;
    previewSteer = steerValue;

    // R-19 (FIN-45): local trim mirror for boot continuity (car is authoritative)
    int storedTrim = prefs.getInt(KEY_LAST_TRIM, trimValue);
    if (storedTrim < -45) storedTrim = -45;
    if (storedTrim > 45) storedTrim = 45;
    trimValue = storedTrim;

    prefs.end();
  }
  // R-31: load the saved-network name cache (opens its own Preferences).
  loadSavedNetworks();
#else
  // Non-ESP32 builds: no persistent storage available; keep defaults.
  (void)pidKp; (void)pidKi; (void)pidKd; (void)lastOut; (void)lastOff;
  (void)calibKp; (void)calibKi; (void)calibKd; (void)calibOut; (void)calibOff;
  (void)speedValue; (void)modeIndex;
#endif
}

void savePersistentState() {
#if defined(ARDUINO_ARCH_ESP32)
  Preferences prefs;
  if (prefs.begin(PREF_NS, false)) {
    prefs.putFloat(KEY_PID_KP, pidKp);
    prefs.putFloat(KEY_PID_KI, pidKi);
    prefs.putFloat(KEY_PID_KD, pidKd);
    prefs.putFloat(KEY_LASTOUT, lastOut);
    prefs.putFloat(KEY_LASTOFF, lastOff);
    prefs.putFloat(KEY_CAL_KP, calibKp);
    prefs.putFloat(KEY_CAL_KI, calibKi);
    prefs.putFloat(KEY_CAL_KD, calibKd);
    prefs.putFloat(KEY_CAL_OUT, calibOut);
    prefs.putFloat(KEY_CAL_OFF, calibOff);

    // Save mirrored speed and mode for UX continuity
    prefs.putInt(KEY_LAST_SPEED, speedValue);
    prefs.putInt(KEY_LAST_MODE, modeIndex);
    prefs.putInt(KEY_MODE_SCHEMA, MODE_SCHEMA_CURRENT);

    // Save mirrored steering setting (2WD1M) for UX continuity
    prefs.putInt(KEY_LAST_STEER, steerValue);

    // R-19 (FIN-45): local trim mirror for boot continuity (the car's NVS
    // remains authoritative; this only pre-loads the display before connect).
    prefs.putInt(KEY_LAST_TRIM, trimValue);

    // R-6: per-car mirror (lastSpeed/lastSteer/lastMode keyed by short MAC
    // suffix). Written on change, with a 1 s debounce, to limit NVS wear.
    if (s_hasPairedMac) {
      char kS[16], kM[16], kT[16];
      macSuffixKey("pS:", s_pairedMac, kS, sizeof(kS));
      macSuffixKey("pM:", s_pairedMac, kM, sizeof(kM));
      macSuffixKey("pT:", s_pairedMac, kT, sizeof(kT));
      static unsigned long lastPerCarWrite = 0;
      unsigned long now = millis();
      bool changed = (!s_cacheInit) ||
                     (speedValue != s_cachedSpeed) ||
                     (modeIndex != s_cachedMode) ||
                     (steerValue != s_cachedSteer);
      if (changed && (now - lastPerCarWrite >= 1000)) {
        prefs.putInt(kS, speedValue);
        prefs.putInt(kM, modeIndex);
        prefs.putInt(kT, steerValue);
        s_cachedSpeed = speedValue;
        s_cachedMode = modeIndex;
        s_cachedSteer = steerValue;
        s_cacheInit = true;
        lastPerCarWrite = now;
      }
    }

    prefs.end();
  }
#else
  // Non-ESP32 builds: nothing to save.
  (void)pidKp; (void)pidKi; (void)pidKd; (void)lastOut; (void)lastOff;
  (void)calibKp; (void)calibKi; (void)calibKd; (void)calibOut; (void)calibOff;
  (void)speedValue; (void)modeIndex;
#endif
}

// --------------------------- R-6: per-car restore + R-10 helpers ---------------------------
// (setPairedCarMac/macSuffixKey/cache vars live with the persistence section
// above so savePersistentState() can use them.)

// --------------------------- R-31: saved-networks name cache ---------------------------
// Names-only UX cache of the car's saved routers (pushed wholesale by the car's
// NETW; packets). Keys are short ("wifi0".."wifi5") within the 15-byte
// Preferences key limit; values are the SSID names (never passwords).
void loadSavedNetworks() {
  savedNetworksCount = 0;
#if defined(ARDUINO_ARCH_ESP32)
  Preferences prefs;
  if (prefs.begin(PREF_NS, true)) {
    for (int i = 0; i < NETW_MAX_SAVED; ++i) {
      char k[8]; snprintf(k, sizeof(k), "wifi%d", i);
      if (!prefs.isKey(k)) break; // entries are contiguous; stop at the first gap
      // R-36 (round-9): guard against a too-long/corrupt host. getString()
      // would silently truncate at NETW_NAME_LEN and leave a stray name in the
      // menu; trim the key so the FIRST gap stays an honest boundary.
      size_t blen = prefs.getBytesLength(k);
      if (blen == 0 || blen > NETW_NAME_LEN - 1 || !prefs.getString(k, savedNetworks[i], NETW_NAME_LEN)) {
        savedNetworks[i][0] = '\0';
        prefs.remove(k);
        continue;
      }
      if (savedNetworks[i][0]) ++savedNetworksCount;
    }
    prefs.end();
  }
#endif
}

// Replace the cache wholesale from a "NETW;name1;name2;..." packet, persist it,
// and stamp the UI. (Only names — the car never sends passwords off-device.)
// The persist is change-guarded so the car's periodic NETW re-emission (every
// STATE cycle) never wears NVS.
void setSavedNetworks(const char *packet) {
  if (!packet) return;
  char next[NETW_MAX_SAVED][NETW_NAME_LEN] = {};
  int nextCount = 0;
  const char *p = packet;
  while (*p && *p != ';') ++p; // skip the "NETW" prefix
  while (*p == ';') ++p;
  while (*p && nextCount < NETW_MAX_SAVED) {
    const char *start = p;
    while (*p && *p != ';') ++p;
    int len = p - start;
    if (len > 0 && len < NETW_NAME_LEN) {
      memcpy(next[nextCount], start, (size_t)len);
      next[nextCount][len] = '\0';
      ++nextCount;
    }
    while (*p == ';') ++p;
  }
  bool changed = (nextCount != savedNetworksCount);
  if (!changed) {
    for (int i = 0; i < nextCount; ++i) {
      if (strcmp(next[i], savedNetworks[i]) != 0) { changed = true; break; }
    }
  }
  if (!changed) return; // identical — nothing to cache, write, or redraw
  savedNetworksCount = nextCount;
  for (int i = 0; i < NETW_MAX_SAVED; ++i) memcpy(savedNetworks[i], next[i], NETW_NAME_LEN);
#if defined(ARDUINO_ARCH_ESP32)
  Preferences prefs;
  if (prefs.begin(PREF_NS, false)) {
    for (int i = 0; i < NETW_MAX_SAVED; ++i) {
      char k[8]; snprintf(k, sizeof(k), "wifi%d", i);
      if (i < savedNetworksCount && savedNetworks[i][0]) prefs.putString(k, savedNetworks[i]);
      else prefs.remove(k);
    }
    prefs.end();
  }
#endif
  displayNeedsUpdate = true;
}

void restoreCarMemory() {
  if (!s_hasPairedMac) return;
#if defined(ARDUINO_ARCH_ESP32)
  char kS[16], kM[16], kT[16];
  macSuffixKey("pS:", s_pairedMac, kS, sizeof(kS));
  macSuffixKey("pM:", s_pairedMac, kM, sizeof(kM));
  macSuffixKey("pT:", s_pairedMac, kT, sizeof(kT));
  Preferences prefs;
  if (prefs.begin(PREF_NS, true)) {
    int spd = prefs.getInt(kS, -1);
    if (spd >= SPEED_MIN && spd <= SPEED_MAX) speedValue = spd;
    // R-28 (guide F-27): mode is car-authoritative. The NVS per-car mode MUST
    // NOT be restored on link-up — doing so re-applied a stale cached mode
    // (pM:<mac>, refreshed behind a 1 s debounce) on EVERY BT reconnect edge,
    // flipping the remote back to 2WD1M while the car stayed put. The car's
    // STATE;MODE= arrives ms after the connect edge and is mirrored instead.
    // Per-car memory is UX continuity (speed/steer) only, never mode authority.
    int steer = prefs.getInt(kT, -1);
    if (steer >= STEER_MIN && steer <= STEER_MAX) { steerValue = steer; previewSteer = steer; }
    prefs.end();
    s_cacheInit = true;
    s_cachedSpeed = speedValue;
    s_cachedMode = modeIndex;
    s_cachedSteer = steerValue;
    displayNeedsUpdate = true;
  }
#endif
}

// --------------------------- Remote state sync ---------------------------

// Helper: map canonical mode token to local modeIndex (MODE_CMDS tokens)
static int mapTokenToModeIndex(const char *token) {
  if (!token) return -1;
  for (int i = 0; i < MODE_COUNT; ++i) {
    if (MODE_CMDS[i] && strcasecmp(MODE_CMDS[i], token) == 0) return i;
  }
  // Accept synonyms (X-8: "BT" is the PERMANENT legacy alias for 4WD4M —
  // pre-v1.5.0 cars emit MODE=BT on their STATE lines; both map to index 0.)
  if (strcasecmp(token, "BT") == 0) return 0; // legacy 4WD4M alias
  // 2026-12-25: ESP_SER / ESP_CLI are retired — unknown tokens return -1.
  return -1;
}

// Only accept short allowed statuses for display (same whitelist as car)
static bool isAllowedDriveStatusRemote(const char* s) {
  if (!s || !s[0]) return false;
  const char* allowed[] = {
    "Forward","Backward","Left","Right","Stopped","Stop","Steer Left","Steer Right","EMERGENCY STOP","Speed set","Trim updated"
  };
  for (size_t i = 0; i < sizeof(allowed)/sizeof(allowed[0]); ++i) {
    size_t plen = strlen(allowed[i]);
    if (strncasecmp(s, allowed[i], plen) == 0) return true;
  }
  return false;
}

// --------------------------- R-33: in-flight mode-change window ---------------------------
// See the state.h block comment. beginModeChange() is called from the Select
// commit path right before the token send; serviceModeChange() every loop tick.

void beginModeChange(int newIdx, int preIdx) {
  modeChangeActive = true;
  modeChangeSentIdx = newIdx;
  modeChangePreIdx = preIdx;
  modeChangeStartMs = millis();
  modeChangeLastSendMs = modeChangeStartMs; // first send happens right after commit
  modeChangeSends = 1;
}

void abortModeChange() {
  modeChangeActive = false;
  modeChangeSentIdx = -1;
  modeChangePreIdx = -1;
}

void serviceModeChange() {
  if (!modeChangeActive) return;
  unsigned long now = millis();

  // Bounded retry: re-send the held token if the car keeps echoing the old mode.
  // (If BT is momentarily down, sendModeImmediate() parks it in the R-25 held
  // slot and flushSendQueue() delivers it the moment the link is back.)
  unsigned long waitMs = (modeChangeSends <= 1) ? MODE_CHANGE_FIRST_DELAY_MS : MODE_CHANGE_RETRY_MS;
  if (modeChangeSends < MODE_CHANGE_MAX_SENDS &&
      (now - modeChangeLastSendMs) >= waitMs) {
    sendModeImmediate(modeChangeSentIdx);
    modeChangeSends++;
    modeChangeLastSendMs = now;
    return;
  }

  // Grace timeout: the car never adopted the requested mode (or never echoed a
  // change). Fall back to car truth — the car stayed on the pre-change mode —
  // and tell the driver the change did not take.
  if ((now - modeChangeStartMs) >= MODE_CHANGE_GRACE_MS) {
    if (modeIndex != modeChangePreIdx) {
      modeIndex = modeChangePreIdx;
      setStatus("Mode change failed");
      savePersistentState();
      displayNeedsUpdate = true;
    }
    abortModeChange();
  }
}

// applyRemoteState: authoritative update from car
// modeToken: canonical token string (e.g., "BT", "2WD1M", "AUTO") or nullptr to skip.
// spd: -1 to skip, otherwise the absolute speed value the car echoes.
// trimPtr: pointer to trim value or nullptr if not present.
// status: short status string or nullptr if not present.
void applyRemoteState(const char *modeToken, int spd, const int *trimPtr, const char *status) {
  bool changed = false;

  // Mode: apply authoritative mode from car. While an in-flight mode change is
  // pending (R-33), an echo of the PRE-CHANGE mode is a stale frame — mirroring
  // it is what flipped the display back to 2WD1M. Skip the mirror for that
  // echo; adopt the moment the mode actually moves (usually the requested one).
  if (modeToken) {
    int mIdx = mapTokenToModeIndex(modeToken);
    if (mIdx >= 0 && mIdx < MODE_COUNT) {
      if (modeChangeActive) {
        if (mIdx == modeChangePreIdx) {
          // stale echo of the old mode — keep showing the user's selection
        } else {
          modeChangeActive = false;
          modeChangeSentIdx = -1;
          modeChangePreIdx = -1;
          if (modeIndex != mIdx) {
            modeIndex = mIdx;
            changed = true;
          }
        }
      } else {
        if (modeIndex != mIdx) {
          modeIndex = mIdx;
          changed = true;
        }
      }
    } else {
      // Unknown token: ignore but notify
      char buf[64];
      snprintf(buf, sizeof(buf), "Unknown mode: %s", modeToken);
      setStatus(buf);
    }
  }

  // Speed: the car echoes an ABSOLUTE speed value in every mode.
  //  - Non-2WD1M: the last speed setting (already 100..255, 5-unit steps).
  //  - 2WD1M: the magnitude of the last signed drive command (also 100..255).
  // Mirror it directly on the same step grid. NEVER rescale a 0..255 joystick
  // fraction here: the car's magnitude is already a real speed, and rescaling
  // would show e.g. 203 for 170 and corrupt the persisted speedValue.
  // While the user is adjusting fields in NAV mode the car still echoes its OLD
  // speed (it only changes once the user confirms with Select), so the mirror
  // would snap the highlighted value back every STATE cycle and make speed
  // changes appear impossible. Skip the mirror during NAV editing.
  if (inputMode != INPUT_NAV && spd != -1) {
    int mag = spd < 0 ? -spd : spd;
    if (mag > 0 && mag <= 255) {
      int newSpeed = quantizeSpeedToStep(mag, SPEED_STEP); // clamps SPEED_MIN..SPEED_MAX
      if (newSpeed != speedValue) {
        speedValue = newSpeed;
        changed = true;
      }
    }
  }

  // Trim: authoritative car value (car persists its own NVS copy). Only mark a
  // change when the value actually differs — the car now sends ;TRIM= on EVERY
  // STATE line, and an unconditional flag here repainted the screen (and hit
  // NVS) every 1.5 s. R-19 fix.
  if (trimPtr) {
    int t = *trimPtr;
    if (t < -45) t = -45;
    if (t > 45) t = 45;
    if (t != trimValue) {
      trimValue = t;
      changed = true;
    }
  }

  // Status: only set if allowed drive status
  if (status && status[0]) {
    if (isAllowedDriveStatusRemote(status)) {
      setStatus(status);
    } else {
      // ignore verbose or unknown statuses
    }
  }

  // Mark telemetry timestamp fresh
  telemetryTimestamp = millis();

  // Persist mirrored values for UX continuity
  if (changed) {
    savePersistentState();
  }

  // R-21: redraw ONLY when an input actually changed (mode/speed/trim/status).
  // Identical back-to-back STATE lines no longer force a repaint every cycle
  // (was the 4WD4M status-flooding on the remote OLED).
  if (changed) {
    displayNeedsUpdate = true;
  }
}
