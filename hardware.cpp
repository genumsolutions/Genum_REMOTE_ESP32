// hardware.cpp
// Changelog:
// - Added optional second joystick support (calibration, smoothing, persistence).
// - Second joystick code is compiled only if JOY2_X_PIN is defined in config.h.
// - Documented shared globals usage and kept Preferences usage minimal and safe.
// - Kept calibration blocking behavior but documented as startup-only.

#include "hardware.h"
#if defined(ARDUINO_ARCH_ESP32)
  #include <Preferences.h>
#else
  // Provide a stub type to avoid compile errors on non-ESP32 builds
  struct PreferencesStub { void begin(const char*, bool){}; void end(){}; void putInt(const char*, int){}; int getInt(const char*, int){ return -1; } };
#endif
#include "config.h"
#include "state.h"

#if defined(ARDUINO_ARCH_ESP32)
static Preferences prefs;
#else
static PreferencesStub prefs;
#endif

static const char *PREF_NAMESPACE = "remote_cfg";
static const char *PREF_JOYX = "joyX";
static const char *PREF_JOYY = "joyY";
#ifdef JOY2_X_PIN
  static const char *PREF_JOY2X = "joy2X";
  static const char *PREF_JOY2Y = "joy2Y";
#endif

// Exponential smoothing state (module-local)
// Note: implemented as a weighted average using SMOOTH_SAMPLES.
static int smoothX = DEFAULT_JOY_CENTER;
static int smoothY = DEFAULT_JOY_CENTER;

#ifdef JOY2_X_PIN
// Second joystick smoothing state (module-local)
static int smoothX2 = DEFAULT_JOY_CENTER;
static int smoothY2 = DEFAULT_JOY_CENTER;
#endif

// Initialization
void initHardware() {
  pinMode(JOY_SW_PIN, INPUT_PULLUP);
  pinMode(BTN_BACK_PIN, INPUT_PULLUP);
  pinMode(BTN_SELECT_PIN, INPUT_PULLUP);

#ifdef JOY2_SW_PIN
  pinMode(JOY2_SW_PIN, INPUT_PULLUP);
#endif

  loadCalibration();

  // Validate loaded calibration; if invalid, perform a full calibration
  if (joyCenterX < 0 || joyCenterY < 0 || joyCenterX < ADC_MIN_VAL || joyCenterX > ADC_MAX_VAL || joyCenterY < ADC_MIN_VAL || joyCenterY > ADC_MAX_VAL) {
    FW_LOG_VERBOSE("Calibrating joystick center (first-time). Keep joystick at rest...\n");
    calibrateJoystick();
    saveCalibration();
  } else {
    // Startup auto-correct is intended for boot-time only.
    startupAutoCorrectCalibration();
  }

#ifdef JOY2_X_PIN
  loadCalibration2();

  if (joy2CenterX < 0 || joy2CenterY < 0 || joy2CenterX < ADC_MIN_VAL || joy2CenterX > ADC_MAX_VAL || joy2CenterY < ADC_MIN_VAL || joy2CenterY > ADC_MAX_VAL) {
    FW_LOG_VERBOSE("Calibrating joystick2 center (first-time). Keep joystick2 at rest...\n");
    calibrateJoystick2();
    saveCalibration2();
  } else {
    startupAutoCorrectCalibration2();
  }
#endif
}

int readRawADC(int pin) {
  int v = analogRead(pin);
  if (v < ADC_MIN_VAL) v = ADC_MIN_VAL;
  if (v > ADC_MAX_VAL) v = ADC_MAX_VAL;
  return v;
}

bool readButton(int pin) {
  // Hardware uses active-low buttons (INPUT_PULLUP). Return true when pressed.
  return digitalRead(pin) == LOW;
}

Direction joystickToDirection(int rawX, int rawY) {
  int cx = rawX - joyCenterX;
  int cy = rawY - joyCenterY;
  if (abs(cx) < DEADZONE) cx = 0;
  if (abs(cy) < DEADZONE) cy = 0;
  if (cx == 0 && cy == 0) return DIR_STOP;
  if (abs(cy) >= abs(cx)) {
    if (cy < 0) return DIR_FORWARD;
    else return DIR_BACKWARD;
  } else {
    if (cx < 0) return DIR_RIGHT; // Note: orientation mapping; document if hardware differs
    else return DIR_LEFT;
  }
}

void calibrateJoystick() {
  // Collect samples and compute center. Discard min/max to reduce accidental movement impact.
  long sumX = 0;
  long sumY = 0;
  int minX = ADC_MAX_VAL;
  int maxX = ADC_MIN_VAL;
  int minY = ADC_MAX_VAL;
  int maxY = ADC_MIN_VAL;

  for (int i = 0; i < CAL_SAMPLES; ++i) {
    int x = analogRead(JOY_X_PIN);
    int y = analogRead(JOY_Y_PIN);
    sumX += x;
    sumY += y;
    if (x < minX) minX = x;
    if (x > maxX) maxX = x;
    if (y < minY) minY = y;
    if (y > maxY) maxY = y;
    delay(8); // preserve original timing behavior (startup-only)
  }

  if (CAL_SAMPLES > 2) {
    joyCenterX = (int)((sumX - minX - maxX) / (CAL_SAMPLES - 2));
    joyCenterY = (int)((sumY - minY - maxY) / (CAL_SAMPLES - 2));
  } else {
    joyCenterX = (int)(sumX / CAL_SAMPLES);
    joyCenterY = (int)(sumY / CAL_SAMPLES);
  }

  FW_LOG_VERBOSE("Joystick calibrated: centerX=%d centerY=%d\n", joyCenterX, joyCenterY);
}

void saveCalibration() {
#if defined(ARDUINO_ARCH_ESP32)
  prefs.begin(PREF_NAMESPACE, false);
  prefs.putInt(PREF_JOYX, joyCenterX);
  prefs.putInt(PREF_JOYY, joyCenterY);
  prefs.end();
  FW_LOG_VERBOSE("Calibration saved to Preferences.\n");
#else
  (void)PREF_NAMESPACE; (void)PREF_JOYX; (void)PREF_JOYY;
#endif
}

void loadCalibration() {
#if defined(ARDUINO_ARCH_ESP32)
  prefs.begin(PREF_NAMESPACE, true); // read-only
  int storedX = prefs.getInt(PREF_JOYX, -1);
  int storedY = prefs.getInt(PREF_JOYY, -1);
  prefs.end();
  if (storedX >= 0 && storedY >= 0) {
    joyCenterX = storedX;
    joyCenterY = storedY;
    FW_LOG_VERBOSE("Loaded calibration: centerX=%d centerY=%d\n", joyCenterX, joyCenterY);
  } else {
    FW_LOG_VERBOSE("No stored calibration found.\n");
  }
#else
  (void)PREF_NAMESPACE; (void)PREF_JOYX; (void)PREF_JOYY;
#endif
}

void startupAutoCorrectCalibration() {
  const int SAMPLES = 20;
  long sumX = 0;
  long sumY = 0;
  for (int i = 0; i < SAMPLES; ++i) {
    sumX += analogRead(JOY_X_PIN);
    sumY += analogRead(JOY_Y_PIN);
    delay(6); // preserve original timing behavior (startup-only)
  }
  int avgX = (int)(sumX / SAMPLES);
  int avgY = (int)(sumY / SAMPLES);
  const int THRESH = 30; // threshold to consider drift
  if (abs(avgX - joyCenterX) > THRESH || abs(avgY - joyCenterY) > THRESH) {
    joyCenterX = avgX;
    joyCenterY = avgY;
    saveCalibration();
    FW_LOG_VERBOSE("Startup auto-correct applied: centerX=%d centerY=%d\n", joyCenterX, joyCenterY);
    setStatus("Calib auto-correct");
  } else {
    FW_LOG_VERBOSE("Startup calibration within threshold; no change.\n");
  }
}

#ifdef JOY2_X_PIN
void calibrateJoystick2() {
  long sumX = 0;
  long sumY = 0;
  int minX = ADC_MAX_VAL;
  int maxX = ADC_MIN_VAL;
  int minY = ADC_MAX_VAL;
  int maxY = ADC_MIN_VAL;

  for (int i = 0; i < CAL_SAMPLES2; ++i) {
    int x = analogRead(JOY2_X_PIN);
    int y = analogRead(JOY2_Y_PIN);
    sumX += x;
    sumY += y;
    if (x < minX) minX = x;
    if (x > maxX) maxX = x;
    if (y < minY) minY = y;
    if (y > maxY) maxY = y;
    delay(8); // preserve original timing behavior (startup-only)
  }

  if (CAL_SAMPLES2 > 2) {
    joy2CenterX = (int)((sumX - minX - maxX) / (CAL_SAMPLES2 - 2));
    joy2CenterY = (int)((sumY - minY - maxY) / (CAL_SAMPLES2 - 2));
  } else {
    joy2CenterX = (int)(sumX / CAL_SAMPLES2);
    joy2CenterY = (int)(sumY / CAL_SAMPLES2);
  }

  FW_LOG_VERBOSE("Joystick2 calibrated: centerX=%d centerY=%d\n", joy2CenterX, joy2CenterY);
}

void saveCalibration2() {
#if defined(ARDUINO_ARCH_ESP32)
  prefs.begin(PREF_NAMESPACE, false);
  prefs.putInt(PREF_JOY2X, joy2CenterX);
  prefs.putInt(PREF_JOY2Y, joy2CenterY);
  prefs.end();
  FW_LOG_VERBOSE("Joystick2 calibration saved to Preferences.\n");
#else
  (void)PREF_NAMESPACE; (void)PREF_JOY2X; (void)PREF_JOY2Y;
#endif
}

void loadCalibration2() {
#if defined(ARDUINO_ARCH_ESP32)
  prefs.begin(PREF_NAMESPACE, true); // read-only
  int storedX = prefs.getInt(PREF_JOY2X, -1);
  int storedY = prefs.getInt(PREF_JOY2Y, -1);
  prefs.end();
  if (storedX >= 0 && storedY >= 0) {
    joy2CenterX = storedX;
    joy2CenterY = storedY;
    FW_LOG_VERBOSE("Loaded joystick2 calibration: centerX=%d centerY=%d\n", joy2CenterX, joy2CenterY);
  } else {
    FW_LOG_VERBOSE("No stored joystick2 calibration found.\n");
  }
#else
  (void)PREF_NAMESPACE; (void)PREF_JOY2X; (void)PREF_JOY2Y;
#endif
}

void startupAutoCorrectCalibration2() {
  const int SAMPLES = 20;
  long sumX = 0;
  long sumY = 0;
  for (int i = 0; i < SAMPLES; ++i) {
    sumX += analogRead(JOY2_X_PIN);
    sumY += analogRead(JOY2_Y_PIN);
    delay(6); // preserve original timing behavior (startup-only)
  }
  int avgX = (int)(sumX / SAMPLES);
  int avgY = (int)(sumY / SAMPLES);
  const int THRESH = 30; // threshold to consider drift
  if (abs(avgX - joy2CenterX) > THRESH || abs(avgY - joy2CenterY) > THRESH) {
    joy2CenterX = avgX;
    joy2CenterY = avgY;
    saveCalibration2();
    FW_LOG_VERBOSE("Startup auto-correct applied (joy2): centerX=%d centerY=%d\n", joy2CenterX, joy2CenterY);
    setStatus("Calib2 auto-correct");
  } else {
    FW_LOG_VERBOSE("Startup joystick2 calibration within threshold; no change.\n");
  }
}
#endif // JOY2_X_PIN

// --------------------------- Centralized smoothing API ---------------------------

void updateSmoothing(int rawX, int rawY) {
  // Weighted average smoothing: smooth = (smooth*(N-1) + raw) / N
  smoothX = (int)(((long)smoothX * (SMOOTH_SAMPLES - 1) + rawX) / SMOOTH_SAMPLES);
  smoothY = (int)(((long)smoothY * (SMOOTH_SAMPLES - 1) + rawY) / SMOOTH_SAMPLES);
}

Direction getSmoothedDirection() {
  return joystickToDirection(smoothX, smoothY);
}

int getSmoothedX() { return smoothX; }
int getSmoothedY() { return smoothY; }

#ifdef JOY2_X_PIN
void updateSmoothing2(int rawX, int rawY) {
  smoothX2 = (int)(((long)smoothX2 * (SMOOTH_SAMPLES - 1) + rawX) / SMOOTH_SAMPLES);
  smoothY2 = (int)(((long)smoothY2 * (SMOOTH_SAMPLES - 1) + rawY) / SMOOTH_SAMPLES);
}

int getSmoothedX2() { return smoothX2; }
int getSmoothedY2() { return smoothY2; }

// Optional accessors for joystick2 center (useful if other modules want to read them)
int getJoy2CenterX() { return joy2CenterX; }
int getJoy2CenterY() { return joy2CenterY; }
#endif
