# CATALOG — Genum_REMOTE_ESP32

> Factual inventory of the remote as built (**v1.6.4** — R-20 in source, compile pending; last compile-verified build v1.6.3). The full usage reference is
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
`REQ_STATE`, mode tokens from `MODE_CMDS[]` = `4WD4M ESP_SER PATH OBS_US OBS_IR MAN AUTO
ESP_CLI 2WD1M` (`BT` = permanent legacy alias for `4WD4M`, X-8/R-15).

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
| Partition | **`min_spiffs`** since round-10/R-37 (v1.6.0): **1.9 MB APP × 2 OTA slots + 128 KB SPIFFS** (`PartitionScheme=min_spiffs`) |
| Libraries | U8g2; BluetoothSerial + WiFi + ArduinoOTA + Preferences (core) |
| Last build | ✅ **1,753,399 B flash (89% min_spiffs) / 73,028 B RAM (22%)** — **v1.6.3 + R-19** (2WD1M SW short = trip overlay, SW hold ≥600 ms = trim editor; top-right slot = SPEED in all modes; dedicated `lastTrim` key; per-STATE TRIM dedupe) — supersedes v1.6.2 + R-18 AUTO-I (1,752,115 B) and v1.6.1 + R-38 round-13 typography (1,752,091 B). arduino-cli + core 3.3.11 (2026-09-19). **Compile-verified; device flash/verify pending (owner OTA queue)** — ⚠️ **v1.6.4 (R-20) is in source, compile PENDING** (owner build required; arduino-cli unavailable on the dev machine at edit time) |
| Command | `arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=min_spiffs"`; first flash via USB (COM port, 115200), every later update OTA (see README "Flash via OTA") |

### 6.1 R-8 · Flash headroom analysis (2026-09-14) — SUPERSEDED by R-37

**R-37 rewritten this analysis (2026-09-17):** the claim that the remote has "no OTA slot
that can be repurposed" was **inaccurate** — the default ESP32 table already contained OTA
slots (1.2 MB × 2); the real limit was slot *size*, not OTAs existence. Switching to
`min_spiffs` gives **1.875 MB app slots with true dual-OTA** (a failed update falls back to
the previous firmware) for **+606 kB of headroom trade** (spent on WiFi + ArduinoOTA:
1,141,644 B → 1,752,323 B). NVS stays at fixed `0x9000`, so the partition change is
data-lossless; SPIFFS shrank 1.5 MB → 128 KB but the remote never used it.

**Original analysis (kept for history), now stale:**
we said the build sat at 87.10% (~169 kB headroom) bound by a "1.3 MB no-OTA partition" and
that `huge_app` was the escalation lever. R-37's `min_spiffs` move achieved dual-OTA at 89%
— `huge_app` remains the *next* lever (3 MB, no-OTA) only if a future feature pushes past
~95%.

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
