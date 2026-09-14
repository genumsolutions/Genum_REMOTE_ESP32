# CATALOG — Genum_REMOTE_ESP32

> Factual inventory of the remote as built (v1.1.2). The full usage reference is
> `../README.md`; this file is the quick-scan catalog for engineering work.

## 1. Hardware

| Peripheral | Pin(s) | Notes |
|---|---|---|
| Joystick 1 X / Y (ADC1) | 34 / 35 | left stick = drive |
| Joystick 1 push | 25 | auto-mode calibration entry |
| Back / Select buttons | 26 / 27 | active-low, `INPUT_PULLUP` |
| Joystick 2 X / Y | 32 / 33 | right stick = steering (2WD1M), nav in other modes |
| Joystick 2 push | 14 | |
| OLED SH1106 1.3" | I2C SCL 22 / SDA 21 | U8g2 |
| Bluetooth | SPP master, fixed PIN `1234` | connect = `ESP_SPP_SEC_NONE` + role MASTER (v1.1.1 fix); PIN answered in the GAP callback (`ESP_BT_GAP_PIN_REQ_EVT`, `esp_bt_gap_set_pin` in `initComms()`) — NOT via `SerialBT.setPin` |

## 2. UI screens (storyboard: `../ui.md`)

Greeting → Discovery → Connecting → Connected! → Dashboard (per-mode) →
Reconnect prompt / retry → Auto-mode tuning + calibration. Top bar navigation
(Select = enter/confirm) edits the highlighted field only: Speed (100..255 step 5) or,
in 2WD1M, Steer limit (0..180 step 5). **Speed/steer never change live while driving**
(v1.1.2 fix, guide F-4).

## 3. Protocol

Outgoing (newline-terminated): `F` `B` `L` `R` `S`, `SPD<n>` (signed ±255 in 2WD1M,
100..255 otherwise), `SERVO<n>` (0..180), `CFG;Kp:..;Ki:..;Kd:..;OUT:..;OFF:..`,
`REQ_STATE`, mode tokens from `MODE_CMDS[]` = `BT ESP_SER PATH OBS_US OBS_IR MAN AUTO
ESP_CLI 2WD1M`.

Incoming: `STATE;MODE=..;SPD=..;TRIM=..;STATUS=..` (authoritative, via
`applyRemoteState()`), `TEL;Kp:..;Ki:..;Kd:..;OUT:..;OFF:..;ANGLE:..` (AUTO live PID),
`SPD<n>` echo (positive only; `SPD0` = stop echo ignored).

Timing: `DRIVE_RESEND_MS` 30, `QUEUE_INTERVAL_MS` 50, `TELEMETRY_FRESH_MS` 5000,
`BT_READ_TIMEOUT_MS` 200, reconnect 4×(2000 ms window, 800 ms pause) then prompt
(10 s timeout).

## 4. Persistence keys (stable — never rename)

| Namespace | Keys |
|---|---|
| `remote_cfg` | `joyX`, `joyY`, `joy2X`, `joy2Y` |
| `remote` | `pidKp`, `pidKi`, `pidKd`, `lastOut`, `lastOff`, `calKp`, `calKi`, `calKd`, `calOut`, `calOff`, `lastSpeed`, `lastMode`, `lastSteer` |

## 5. Safety machinery

- Send queue: 24 × 32 chars; `SPD`/`SERVO`/`STEER` coalesce; oldest dropped when full;
  `sendBTLineImmediate()` bypasses for critical lines (safe-stop, connect-time
  `REQ_STATE`).
- Disconnect / stale telemetry → `safeStopAndClearQueue()` sends `SPD0` + `SERVO90` and
  clears queued drive commands before any reconnect attempt.
- Shared buffers written from the GAP callback are `volatile`, copied under
  `noInterrupts()`/`interrupts()` via `safeCopyStr(Volatile)`.

## 6. Build

| Item | Value |
|---|---|
| Board / core | `esp32:esp32:esp32`, Arduino core 3.3.11 |
| Libraries | U8g2; BluetoothSerial + Preferences (core) |
| Last build | 1,133,320 B flash (86%) / 47,060 B RAM (14%) |
| Command | `arduino-cli compile --fqbn esp32:esp32:esp32`; owner flashes via Arduino IDE (guide F-19) |
