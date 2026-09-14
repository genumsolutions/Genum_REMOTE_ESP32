#ifndef HARDWARE_H
#define HARDWARE_H

#include <Arduino.h>
#include "state.h"   // includes config.h

// NOTE: joyCenterX and joyCenterY are defined in state.cpp and intentionally shared.
//       joystick2 centers are also stored in state.cpp to keep a single source of truth.

// Initialization
void initHardware();

// Input helpers
int readRawADC(int pin);
bool readButton(int pin); // active-low buttons expected (returns true when pressed)

// Joystick helpers (calibration)
Direction joystickToDirection(int rawX, int rawY);
void calibrateJoystick();
void saveCalibration();
void loadCalibration();
void startupAutoCorrectCalibration();

// Centralized smoothing API (exposed so main.ino can call)
void updateSmoothing(int rawX, int rawY);
Direction getSmoothedDirection();
int getSmoothedX();
int getSmoothedY();

// --------------------------- Joystick2 API (optional) ---------------------------
#ifdef JOY2_X_PIN
void calibrateJoystick2();
void saveCalibration2();
void loadCalibration2();
void startupAutoCorrectCalibration2();

void updateSmoothing2(int rawX, int rawY);
int getSmoothedX2();
int getSmoothedY2();

// Accessors for joystick2 center (now stored in state.cpp)
int getJoy2CenterX();
int getJoy2CenterY();
#endif // JOY2_X_PIN

#endif // HARDWARE_H
