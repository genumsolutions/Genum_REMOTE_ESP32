#ifndef COMMS_H
#define COMMS_H

#include <Arduino.h>
#include "config.h"
#include "state.h"

#if defined(ARDUINO_ARCH_ESP32)
  #include <BluetoothSerial.h>
#else
  class BluetoothSerial;
#endif

#define MAX_DISC_DEV 20
#define DISC_NAME_LEN 32

typedef struct {
  char name[DISC_NAME_LEN];
  uint8_t mac[6];
} DiscoveredDevice;

#if defined(ARDUINO_ARCH_ESP32)
  extern BluetoothSerial SerialBT;
#else
  extern void* SerialBT;
#endif

extern bool btAvailable;

void initComms();
void startDiscovery();
bool tryConnectAddr(const uint8_t addr[6]);

void processIncomingBT();
void parseTelemetryLine(const char *line);

void sendBTLineImmediate(const char *s);

void sendModeImmediate(int modeIndex);

bool enqueueBTCommand(const char *cmd, bool coalesce = false, bool highPriority = false);
bool enqueueBTCommandSafe(const char *cmd, bool coalesce, bool highPriority);
bool dequeueBTCommand(char *outBuf, int outBufLen);
void flushSendQueue();
void clearSendQueue();

void processDriveForCurrentMode();

// Safety helper
void safeStopAndClearQueue();

#endif // COMMS_H
