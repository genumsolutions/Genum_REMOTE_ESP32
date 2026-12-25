#ifndef REMOTE_STATE_H
#define REMOTE_STATE_H

#include <Arduino.h>
#include "config.h"

// --------------------------- Enums ---------------------------
enum Direction { DIR_NONE = -1, DIR_STOP = 0, DIR_FORWARD, DIR_BACKWARD, DIR_LEFT, DIR_RIGHT };

// Added MODE_2WD1M to support car with 1 BO motor + servo steering
// 2026-12-25: ESP_SER and ESP_CLI are retired fleet-wide (the web layer is the
// always-on connection channel, not a mode). The list now matches the cars'
// MODE_REGISTRY: 4WD4M, PATH, OBS_US, OBS_IR, MAN, AUTO, 2WD1M.
enum ModeType {
  MODE_NONE = -1,
  MODE_BT = 0,
  MODE_PATH,
  MODE_OBS_US,
  MODE_OBS_IR,
  MODE_MANUAL,
  MODE_AUTO,
  MODE_2WD1M
};

#define MODE_SLOT_CAP 7

enum InputMode { INPUT_NONE = -1, INPUT_DRIVE = 0, INPUT_NAV, INPUT_AUTO };

// --------------------------- Shared runtime state (externs) ---------------------------

// Direction / mode / input
extern Direction currentDir;
extern InputMode inputMode;

// Joystick calibration
extern int joyCenterX;
extern int joyCenterY;

// Optional second joystick center (shared globally so multiple modules can read/write)
#ifdef JOY2_X_PIN
extern int joy2CenterX;
extern int joy2CenterY;
#endif

// Speed (use macros from config.h: SPEED_MIN, SPEED_MAX, SPEED_STEP)
extern int speedValue;

// Steering limit (2WD1M mode): the top-bar right field shows this instead of speed.
extern int steerValue;           // user-set MAXIMUM allowable steering angle (STEER_MIN..STEER_MAX)
extern int trimEditorField;      // R-20: SW editor field — 0 = Trim, 1 = Max steer
extern int previewSteer;         // live joystick-derived servo angle while driving (clamped by steerValue)
extern int trimValue;            // R-19 (FIN-45): 2WD1M steering trim −45..+45 (car-persisted; mirrored from STATE)
extern int tripAvgValue;         // R-19: car's TRIP= (avg |speed| over moving seconds) from STATE
extern int maxSteerValue;       // R-19: car's MSTEER= (max |steer deviation| seen) from STATE

// R-19: 2WD1M SW overlay — trim/steer editor modal (hold).
extern bool trimEditorActive;    // joystick-driven trim editor modal (2WD1M only)
extern bool steerPreviewActive;  // true when previewSteer should be shown

// Timing
extern unsigned long lastCmdSendTime;

// Display
extern bool displayNeedsUpdate;

// --------------------------- Telemetry / PID ---------------------------
extern float pidKp;
extern float pidKi;
extern float pidKd;
extern float lastOut;
extern float lastOff;

extern int telemetryAngle;
extern unsigned long telemetryTimestamp; // millis() when last telemetry received

// --------------------------- Calibration / UI adjust state ---------------------------
extern float calibKp;
extern float calibKi;
extern float calibKd;
extern float calibOut;
extern float calibOff;
extern int calibSelection; // 0..4

extern bool navPressed;
extern unsigned long navPressStart;
extern unsigned long lastAdjustTime;
extern const unsigned long ACCEL_THRESHOLD_MS;
extern const unsigned long ADJUST_INTERVAL_MS;

// R-12: car WiFi truth for the ESP_SER dashboard (from STATE SSID=/AP= keys).
extern char carWifiSsid[36];
extern char carWifiAp[36];
// R-13: the car's live reachable IP (`;IP=` on STATE lines, v1.5.0 cars) —
// shown on the ESP_SER dashboard so the user can open the car's page / WS.
extern char carWifiIp[36];

// R-31: saved router names (names-only, synced from the car's NETW; packets).
// Passwords live ONLY on the car; this is a display/UX cache for the remote's
// SW menu. R-36 (round-9): 6 user slots + 1 slot for the car's OWN, protected
// network (WirelessCar_Wifi) that the car now leads its NETW; list with.
#define NETW_MAX_SAVED 7
#define NETW_NAME_LEN 20
extern char savedNetworks[NETW_MAX_SAVED][NETW_NAME_LEN];
extern int savedNetworksCount;
void loadSavedNetworks();
void setSavedNetworks(const char *packet);

// R-32: true when the connected car is WiFi-capable (emitted NETW;). Cleared
// on BT disconnect; used to gate the SW-network-menu entry (true → menu,
// false → AUTO calibration toggle). No passwords leave the car.
extern bool wifiLinked;

// --------------------------- Status ---------------------------
extern char statusMessage[64];
extern bool comingSoonFlag;

// Debounce / long-press
extern unsigned long lastBtnBackTime;
extern unsigned long lastBtnSelectTime;
extern unsigned long lastJoySwTime;

// Bluetooth / discovery
extern volatile bool connectRequested;
extern volatile uint8_t pendingAddr[6];
extern volatile char pendingName[32];
extern uint8_t targetAddr[6];

// Modes arrays and indices
extern const char *MODE_NAMES[];
extern const char *MODE_CMDS[];
extern const int MODE_COUNT;
extern int modeIndex;
extern int previewModeIndex;

// R-10: per-car stub truth from the paired car's STATE;...;CAP=STUB lines.
// Indexed by MODE_CMDS[] index. Until the car reports (or for cars with no
// CAP support), entries fall back to the remote's legacy availability table.
// Reset to defaults whenever a new connect starts.
extern bool carStubMap[MODE_SLOT_CAP];
extern bool carStubMapValid[MODE_SLOT_CAP];
void resetCarStubMap();
void setCarStub(const char *modeToken, bool isStub);
bool carSaysStub(int idx);

// 2026-09-15 / CAPS: per-car availability is now THREE-state, matching the
// cars' ModeAvail model (owner matrix for each car announced on every
// sendState() via the CAPS;... line). The legacy CAP=STUB binary flag remains
// for the current-token path; the CAPS map is authoritative per device.
//   AVAIL_CS   -> mode registered but not functional (COMING SOON)
//   AVAIL_WIP  -> in progress (IN PROGRESS)
//   AVAIL_LIVE -> functional
enum CarAvail { AVAIL_UNKNOWN = -1, AVAIL_CS = 0, AVAIL_WIP = 1, AVAIL_LIVE = 2 };
extern int carAvailMap[MODE_SLOT_CAP];
extern bool carAvailMapValid[MODE_SLOT_CAP];
void setCarAvailModeToken(const char *modeToken, CarAvail avail);
void applyCapsMap(const char *caps);
CarAvail carAvailStatus(int idx);
// Short mark label for idx: "COMING SOON", "WORK IN PROGRESS", or "" (LIVE / unknown).
const char *modeAvailLabel(int idx);

// Send queue timing (queue storage itself lives in comms.cpp)
extern unsigned long lastQueuedSendTime;

// --------------------------- Small state API ---------------------------
void safeCopyStr(char *dst, const char *src, size_t dstLen);
void safeCopyStrVolatile(volatile char *dst, const char *src, size_t dstLen);

void setStatus(const char *s);
void clearStatus();
// R-5 follow-up: sticky status. While a sticky message is locked (e.g.
// TELEM STALE / TELEM LOST - STOP), plain setStatus()/clearStatus() calls
// from local UI code cannot overwrite it. Only comms.cpp's stale-telemetry
// handler sets/clears the lock (on warning, stop, recovery, disconnect).
void setStickyStatus(const char *s);
void clearStickyStatus();
void setComingSoon(bool v);

bool isTelemetryFresh();

void loadPersistentState();
void savePersistentState();

// R-6: per-car persistent memory (lastSpeed/lastSteer/lastMode keyed by the
// paired car's short MAC suffix — mirrors the app's deviceMemoryService.ts).
// Call setPairedCarMac() on the connect edge (with the device just selected),
// then restoreCarMemory() binds that car's stored UX values. Writes happen in
// savePersistentState() and are debounced by value (flash-wear guard).
void setPairedCarMac(const uint8_t mac[6]);
void restoreCarMemory();

// --------------------------- R-33: in-flight mode-change grace window ---------------------------
// When the user commits a mode (Select on the top-bar MODE field) the remote
// shows the new mode and sends the token fire-and-forget. The car's next STATE
// echo can still be the OLD mode for a frame (token dropped / SPP flap / NACK),
// and mirroring that stale echo is what flipped the display back (round-6 bug).
// While the window is active the remote:
//   - does NOT mirror an echo equal to the pre-change mode (no flip-back),
//   - re-sends the held token up to MODE_CHANGE_MAX_SENDS times,
//   - adopts the echo the moment it differs from the pre-change mode,
//   - on grace timeout or a matching UNKNOWN_MODE NACK, reverts to car truth.
// R-9 car-truth is preserved: this only delays/stabilizes the MIRROR, it never
// delays or blocks the 2 s safe-stop / stale-telemetry machinery.
extern bool modeChangeActive;
extern int modeChangeSentIdx;
extern int modeChangePreIdx;
extern unsigned long modeChangeStartMs;
extern unsigned long modeChangeLastSendMs;
extern int modeChangeSends;
// Start (or restart) the in-flight window. newIdx = mode the user committed
// (already displayed), preIdx = modeIndex at commit time (pre-mirror truth).
void beginModeChange(int newIdx, int preIdx);
// Called every main-loop tick: drives the retry timer and the grace-timeout
// revert. Cheap no-op when no change is in flight.
void serviceModeChange();
// Abort the window WITHOUT reverting the display (used for explicit failures
// like a matching UNKNOWN_MODE NACK, where the caller already knows car truth).
void abortModeChange();

// --------------------------- Remote state sync API ---------------------------
// Apply authoritative state received from the car.
// modeToken: canonical token string (e.g., "BT", "2WD1M", "AUTO") or nullptr to skip.
// spd: -1 to skip, otherwise absolute speed value (0..255 or signed -255..255 depending on protocol).
// trimPtr: pointer to trim value or nullptr if not present.
// status: short status string or nullptr if not present.
void applyRemoteState(const char *modeToken, int spd, const int *trimPtr, const char *status);

#endif // REMOTE_STATE_H
