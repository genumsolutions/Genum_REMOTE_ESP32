#ifndef CONFIG_H
#define CONFIG_H

// =====================================================================
// Genum_REMOTE_ESP32 — hand-held ESP32 remote (Bluetooth SPP master)
// File: config.h — project-wide constants (pins, timing, identity)
// Property of GENUM SOLUTIONS PVT. LTD.
// =====================================================================

// ---- R-14 project identity (single source; boot splash + docs) ----
#define FW_NAME    "Esp32 Remote"
#define FW_VERSION "1.6.6"  // R-21: balance AUTO telemetry fix (clamp OFF/OUT to car ranges, float OFF in CFG, OUT value always shown)
#define FW_VENDOR  "GENUM SOLUTIONS PVT. LTD."

// ---- R-37 OTA (over-the-air) update identity (round-10, v1.6.0) ----
// The remote runs an ALWAYS-ON softAP + ArduinoOTA listener so every future
// firmware update is delivered over Wi-Fi - no USB cable. Partition scheme must
// be "Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)" (min_spiffs): dual
// 1.875 MB OTA slots; NVS offset 0x9000 is unchanged so all settings survive.
#define OTA_AP_SSID     "ESP32_Remote_OTA"
#define OTA_HOSTNAME    "esp32-remote"
#define OTA_AP_PASS     ""              // open AP: join freely (see OTA_PASSWORD)
#define OTA_PASSWORD    "1234"          // upload auth in the flashing tool
#define OTA_PORT        3232

// ---- R-9 serial log gates (fleet parity with Genum_WIRELESS_CAR T-15) ----
// FW_LOG_LEVEL 1: always-on warnings/errors only. Set to 2 to also compile in
// the verbose debug lines (level-2 calls are #if'd OUT, so at level 1 their
// strings never link — saves flash). Default 1 = shipping baseline.
#ifndef FW_LOG_LEVEL
  #define FW_LOG_LEVEL 1
#endif
#if FW_LOG_LEVEL >= 2
  #define FW_LOG_VERBOSE(...) Serial.printf(__VA_ARGS__)
#else
  #define FW_LOG_VERBOSE(...) ((void)0)
#endif
#define FW_LOG(...) Serial.printf(__VA_ARGS__)

#ifndef BT_PAIR_PIN
  #define BT_PAIR_PIN "1234"
#endif
#ifndef BT_PAIR_PIN_LEN
  #define BT_PAIR_PIN_LEN 4
#endif

#define UI_MIN_INTERVAL_MS     90
#define UI_SCROLL_INTERVAL_MS  300

// Lower DRIVE_RESEND_MS to make drive commands go faster to the car in 2WD1M
#define DRIVE_RESEND_MS        30
#define QUEUE_INTERVAL_MS      50

#define CONNECTING_TIMEOUT_MS  5000
#define CONN_SUCCESS_MS        900

// Discovery inquiry length in 1.28s units (8 ~= 10s). Lower = faster result list.
#define DISC_INQUIRY_LEN       6

// Auto-reconnect: quickly retry the last known device before showing the prompt.
#define AUTO_RECONNECT_TIMEOUT_MS  2000   // per-attempt connect window while reconnecting
#define AUTO_RECONNECT_INTERVAL_MS 800    // pause between attempts (failed screen feedback)
#define AUTO_RECONNECT_MAX_ATTEMPTS 4

#define ADC_MIN_VAL            0
#define ADC_MAX_VAL            4095
#define DEFAULT_JOY_CENTER     2048
#define DEADZONE               400

#define CAL_SAMPLES            60
#define SMOOTH_SAMPLES         6

#define JOY_X_PIN              34
#define JOY_Y_PIN              35
#define JOY_SW_PIN             25
#define BTN_BACK_PIN           26
#define BTN_SELECT_PIN         27

// Optional second joystick (define pins to enable)
#define JOY2_X_PIN             32
#define JOY2_Y_PIN             33
#define JOY2_SW_PIN            14

#define DEFAULT_JOY2_CENTER     2048
#define DEADZONE2               400
#define CAL_SAMPLES2            60
#define SMOOTH_SAMPLES2         6

#define DEBOUNCE_MS            200
#define SELECT_LONG_MS         1500

// R-19 (FIN-45): 2WD1M SW overlays — trim editor opens on SW hold, trip
// readout on SW short press. Steering trim edit range (matches the car).
#define TRIM_EDITOR_HOLD_MS    600
#define TRIM_MIN               (-45)
#define TRIM_MAX               (45)

#define TELEMETRY_FRESH_MS     5000
#define BT_READ_TIMEOUT_MS     200

#define STOP_FLASH_MS          1000
#define NOTIFY_MS              1500

#define SEND_QUEUE_SIZE        24
#define SEND_CMD_MAXLEN        32

#define SPEED_MIN              100
#define SPEED_MAX              255
#define SPEED_STEP             5

// Steering limit (2WD1M mode) - replaces speed in the top bar of the 2WD1M dashboard.
// This is the MAXIMUM allowable steering angle: the joystick may command the servo
// up to +/-steerValue around center (90). Adjusting the limit never moves the servo.
#define STEER_MIN              0
#define STEER_MAX              180
#define STEER_STEP             5
#define STEER_DEFAULT          90
// Half-sweep of joystick steering before the limit clamp is applied.
// 90 => raw joystick sweep of 0..180; the limit then clamps it if smaller.
#define STEER_HALF_RANGE       90
// R-20: steering servo travel limit (STEER token range) — matches the cars'
// car-persisted limit (max |servo − 90|). The top-right slot stays SPEED in
// every mode; the limit is edited in the 2WD1M SW editor and mirrored from
// the car's STATE ;STEER= (car truth).
#define STEER_LIMIT_MIN        10
#define STEER_LIMIT_MAX        90

#define RECONNECT_PROMPT_TIMEOUT_MS  10000

#define MAIN_LOOP_MIN_MS       10

#endif // CONFIG_H
