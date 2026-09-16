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
| Last build | **1,145,960 B flash (87%) / 47,428 B RAM (14%)** — v1.5.1 + R-33 (device-round-6: bounded mode-change window — stale in-flight `STATE;MODE=` echo skipped while pending, bounded resend 3×/700 ms, `MODE_CHANGE_GRACE_MS` 2500 ms timeout + matching `UNKNOWN_MODE` NACK revert; `savePersistentState()` persists user intent only), arduino-cli 1.5.1 + core 3.3.11 (2026-09-17) |
| Command | `arduino-cli compile --fqbn esp32:esp32:esp32`; owner flashes via Arduino IDE (guide F-19) |

### 6.1 R-8 · Flash headroom analysis (2026-09-14)

**Current:** 1,141,644 B of 1,310,720 B = **87.10% → ~13% headroom (169 kB)**, bound by the
default 1.3 MB no-OTA partition. U8g2 + BluetoothSerial are the fixed majority; there is
no OTA slot that can be repurposed.

**Cost of the R-9 offsets already realized:** −1,224 B flash (level-2 strings now `#if`'d).

**Drop candidates (analyzed, NOT applied — need owner go-ahead):**
- `static DiscoveredDevice discovered[MAX_DISC_DEV]` (`ui_connect.cpp:8`) = 20 × 40 B =
  **800 B static RAM** (RAM, not flash — frees headroom for future buffers). `MAX_DISC_DEV
  14` ≈ −240 B RAM; do not touch `DISC_INQUIRY_LEN` (R-7 tuning contract).
- String tables `MODE_NAMES`/`MODE_CMDS` (`state.cpp:95-99`, ~130 B) + status whitelist
  (`state.cpp:410-412`, ~110 B) press into PROGMEM — small win, not worth the diff alone.
- Hot-path drives/every-char debug prints — **already gated by R-9** (level 1 ships clean).

**Escalation lever:** the car's `huge_app` partition (3 MB no-OTA) frees ~2 MB on this
remote too if a real feature needs it (e.g. R-11 provisioning UI). Decision gate: migrate
the remote to `huge_app` when a planned feature would push past ~90%.

| Item | Value |
|---|---|
| R-9 gate | `FW_LOG_LEVEL` in `config.h` (default 1); set 2 to compile verbose diagnostics back in |
| VR-1 | re-read after any firmware change — reconcile size in this table + `README.md` + `INDEX.md` |
