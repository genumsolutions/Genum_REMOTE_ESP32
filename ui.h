#ifndef UI_H
#define UI_H

#include <Arduino.h>
#include <U8g2lib.h>
#include <cstring>

// Shared display instance (defined in ui_core.cpp)
extern U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2;

// Fonts (u8g2 font pointers)
#define FONT_BIG   u8g2_font_9x18_tf
#define FONT_SMALL u8g2_font_6x10_tf
#define FONT_TINY  u8g2_font_5x8_tf
// R-22 (round-3): bold mark cascade — matches the cars' COMING SOON /
// WORK IN PROGRESS mark (bold 9x18B → 6x13B → 5x8). Regular screens keep
// FONT_BIG above.
#define FONT_MARK_BIG   u8g2_font_9x18B_tr
#define FONT_MARK_SMALL u8g2_font_6x13B_tr
#define FONT_MARK_TINY  u8g2_font_5x8_tr

// Layout constants (single source of truth)
constexpr int TOP_BAR_HEIGHT        = 14;
constexpr int BOTTOM_STATUS_HEIGHT  = 10;
constexpr int BODY_TOP_PADDING      = 6;

// Top field selection for the top line
enum TopField { TOP_NONE = 0, TOP_MODE = 1, TOP_SPEED = 2, TOP_STEER = 3 };

// Public UI initialization and drawing
void initUI();
void drawDashboard();
void drawConnectionScreen(bool searching);
void uiTick();

// Screen drawers (used by ui_core / ui_connect / ui_misc)
void drawDiscoveryScreen();
void drawConnectingScreen_public();
void drawConnFailedScreen_public();
void drawConnSuccessScreen_public();
void drawReconnectPrompt_public();
void drawWorkInProgressScreen();
void drawHomeIcon(int x, int y);

// Discovery UI helpers (called from comms/main)
void uiAddDiscoveredDevice(const char *name, const uint8_t addr[6]);
void uiNotifyAnyInput();
void uiDiscoveryNavigate(int dir);
void uiDiscoverySelect();
void uiEnterDiscovery();

// Query helpers for main loop
bool uiIsDiscovery();
bool uiIsDashboard();
bool uiIsGreeting();
bool uiIsConnecting();
bool uiIsConnFailed();

// Mode / SPD helpers
int clampInt(int v, int lo, int hi);
void sendModeByIndex(int idx);
// Quantize a value to the nearest multiple of `step` inside SPEED_MIN..SPEED_MAX
// (also usable for the 0..180 steering range). Defined in ui_misc.cpp.
int quantizeSpeedToStep(int v, int step);

// UI control API
void uiSetTopField(TopField f);
void uiRequestReturnConfirmation();
bool uiConsumeReturnConfirmed();
bool uiIsReturnConfirmationActive();
void uiToggleConfirmChoice(int dir);
void uiCancelReturnConfirmation();
void uiHandleBackPressed();
void uiRetryConnect();

// Mode availability check
bool isModeAvailable(int idx);

// Auto Mode and Coming Soon dashboards
void drawAutoDashboard(int angle, float kp, float ki, float kd, float out, float off);

// Bluetooth dashboard (mode-specific)
void drawBluetoothDashboard();

// Calibration helpers
void uiEnterCalibration();
void uiExitCalibration();
bool uiIsCalibrating();
void uiSetCalibSelection(int sel); // 0..4
int uiGetCalibSelection();

// Called by main when user confirms save (select button)
void uiSaveCalibrationAndSend();

// Reconnect prompt handler and helpers
void uiShowReconnectPrompt();
void uiReconnectChoice(bool retry);
bool uiIsReconnectPromptActive();
int uiGetConfirmChoice(); // Return current confirm choice (0 = left, 1 = right)

// Auto-reconnect helpers (fast retry of the last known device after a drop)
const uint8_t *uiGetLastTarget();
void uiStartAutoReconnect();
void uiStopAutoReconnect();

// Connection success helper
void uiEnterConnSuccess();

// Connection-flow state transitions (defined in ui_core.cpp)
void uiEnterConnecting();
void uiEnterConnFailed();

// Shared timestamp used by ui_core for the "Connected!" screen (defined in ui_connect.cpp)
extern unsigned long connSuccessStart;

// Clear connecting timer helper
void uiClearConnectingTimer();

// Enter dashboard (called after short success message)
void uiEnterDashboard();

// Shared display helpers (available to mode modules)
void drawBorder();
void clipToWidth(char *s, int maxW, const uint8_t *font);
void drawTopLine(const char *modeName, int speed);
void drawBottomStatus(const char *bottomText);
void normalizeNameForDisplay(char *out, int outLen, const char *in, const uint8_t addr[6]);

// Preview helper (declared so drawDashboard can call it)
void drawModePreview(int previewIdx);

// R-32: saved-networks SW menu (left joystick click opens it when a WiFi-capable
// car is linked; the menu only ever sends ROUTERS;USE system tokens — see
// Genum_REMOTE_ESP32.ino + FAILSAFE R-10).
void drawNetworkMenu();

// R-19 (FIN-45): 2WD1M SW overlays — trip readout + trim editor modal.
// Returns true when an overlay rendered (caller skips the normal body).
bool draw2wd1mOverlays();
bool uiIsNetworkMenu();
void uiEnterNetworkMenu();
void uiExitNetworkMenu();
void uiNetMenuNavigate(int dir);
void uiNetMenuSelect();

#endif // UI_H
