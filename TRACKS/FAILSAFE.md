# FAILSAFE — Genum_REMOTE_ESP32

> Remote-local rules (R-numbers). Workspace incidents live in `../../guide/FAILSAFES.md`
> (F-numbers — F-4 speed drift was a remote firmware fix, recorded there). Read before
> touching comms/UI/safety code.

## Rules

### R-1 · Safe-stop is sacred
`safeStopAndClearQueue()` must always send `SPD0` + `SERVO90` **immediately** (queue
bypass) on disconnect or stale telemetry, and only *then* start reconnect. Any new code
path that can break the BT link (deep-sleep, mode change, OTA) must call it first.
Regression test: pull car power while driving → wheels stop within one command cycle,
no queued `F` resumes them after reconnect.

### R-2 · Never mirror speed/steer outside NAV
v1.1.2 root cause (guide F-4): analog drift re-sent `SPD<n>` while driving. Keep the
NAV-highlighted-only edit path; `applyRemoteState()` mirrors must stay quantized to the
5-step grid and skipped while NAV-editing. Any new "quick adjust" feature must go through
the same guard.

### R-3 · GAP callback buffers are volatile
Shared strings written from the Bluetooth GAP callback (`pendingAddr`, `pendingName`)
are copied under `noInterrupts()`/`interrupts()` via `safeCopyStrVolatile`. New callback
data follows the same pattern — never read a callback-written buffer directly.

### R-4 · Coalescing protects the link
`SPD`/`SERVO`/`STEER` coalesce and `DRIVE_RESEND_MS` throttles — do not bypass with
`enqueueBTCommand(..., coalesce=false)` for continuous streams; use
`sendBTLineImmediate()` only for stop/`REQ_STATE`-class commands. Flooded SPP buffers
cause exactly the "car ignores commands" symptom.

### R-5 · Preferences keys are a contract
Renaming/removing keys orphans user calibration and tuning on updated devices. Add new
keys with defaults; keep old ones readable for one release if values migrate.

### R-6 · UI never touches pins
Joystick/button reads live in `hardware.*` + the main loop; `ui_*.cpp` renders state
only. A UI module that reads ADC directly will double-consume smoothing state.

### R-7 · Discovery is the slow path
`DISC_INQUIRY_LEN 6` (~8 s) is tuned; don't lower it casually — shorter inquiries miss
phones/cars mid-discoverable-window and look like "broken Bluetooth" (hard to debug on
hardware). Any change gets a device A/B note here.

### R-8 · Only MODE tokens are ever held (R-25)
R-25 holds ONE pending mode request (`pendingModeIdx`) when BT is briefly down and
flushes it on the next link-up — safety-relevant difference: the hold is only written by
`sendModeImmediate()` (mode tokens), never by drive paths. Drive/servo/speed commands
still go through the normal queue (R-4 coalescing) or `sendBTLineImmediate()` (safe-stop,
R-1) and are NEVER held. A held widget can therefore only change the car's MODE, never
resume motion. New code must not widen this: any future "held command" must be
whitelisted to mode/system tokens, with the drive/stall semantics reviewed in `FAILSAFES.md`.

### R-9 · Car truth always wins after a link-up (round-5, R-28)
`restoreCarMemory()` restores SPEED/STEER only — it must NEVER overwrite the live
`modeIndex` again. The mode is car-authoritative: `STATE;MODE=…` arrives milliseconds
after the connect edge (plus `REQ_STATE`), and the remote mirrors it via
`applyRemoteState()`. This is the root-cause fix for the round-5 2WD1M revert (guide
F-27): the old behaviour re-applied a stale per-car cached mode (`pM:<mac>`, refreshed
behind a 1 s debounce) on EVERY BT reconnect edge, flipping the remote back to 2WD1M
while the car stayed put. New code must not re-introduce remote-NVS-over-car-truth for
any mode/state; per-car memory is UX continuity (speed/steer), never mode authority.

### R-10 · SW-network menu sends system tokens only (round-5, R-32)
The left-joystick SW saved-networks menu emits `ROUTERS;USE;<ssid>` (and the parse-side
`REQ_NETW`) via `sendBTLineImmediate()` — a SYSTEM token that can only switch the car's
Wi-Fi router, never drive or stall. It shares R-8's "held/whitelist" discipline: it must
never send drive letters, and it must never reset the safe-stop path. Passwords are never
stored on the remote — only names; switching uses the car's stored pair. (Round-8/R-35
narrowed WHEN the SW edge opens this menu — ESP_SER mode only; see R-12. The old
"otherwise AUTO-calibration" fallback is superseded there.)

### R-11 · A mode only changes on user commit or confirming car truth (round-6, R-33)
`modeIndex` may change only via (a) `beginModeChange()` on an explicit user Select,
(b) a matching confirming `STATE;MODE=` echo, or (c) the explicit revert in
`abortModeChange()` (grace timeout `MODE_CHANGE_GRACE_MS` or a matching
`UNKNOWN_MODE;ARG=<token>` NACK). While a change window is pending, an echo equal to
`modeChangePreIdx` is the stale in-flight value and must be SKIPPED — never adopted.
`savePersistentState()` must therefore persist user intent only, never a racing echo.
This bounds R-9: car truth wins once it *changes*, but a stale pre-change echo cannot
rewrite the mode or the persisted `lastMode`/`pM` values. The window may revert the
displayed mode but must never emit a drive command, delay safe-stop, or widen R-8's
held-token whitelist.

### R-12 · Joystick SW is per-mode (round-8, R-35)
The left-joystick SW button routes by the current mode: `modeIndex == MODE_ESP_SER` →
`uiEnterNetworkMenu()`; else `modeIndex == autoIdx || inputMode == INPUT_AUTO` →
PID-calibration toggle; any other mode → nothing. The `wifiLinked` gate is
dropped, so the network menu cannot appear outside webserver mode and calibration never
requires a WiFi link. This is an entry-point routing change only: R-10's token discipline
(`ROUTERS;USE;<ssid>` system token, names only) still governs what the network menu sends;
R-1 safe-stop, R-8's held-token whitelist and R-11's mode-change window are untouched.

### R-13 · OTA never moves the car (round-10, R-37)
The always-on OTA listener (`ESP32_Remote_OTA` softAP + ArduinoOTA) issues the standard
safe-stop the instant a firmware update starts: the `onStart` handler calls
`safeStopAndClearQueue()` (SPD0 + SERVO90 + queue clear, comms.cpp), so a flash can never
leave the car powered mid-update — same contract as a disconnect (R-1). The AP is open
(join freely) but the OTA upload itself is guarded by `OTA_PASSWORD` so bystanders can't
overwrite firmware; a power-loss mid-flash falls back to the previous build via the dual-OTA
partition layout, and a full recovery re-flash over USB is always possible.

## Verification matrix (hardware, before closing a milestone)

| # | Check | Pass criteria |
|---|---|---|
| VR-1 | Compile | `arduino-cli compile --fqbn esp32:esp32:esp32` 0 errors, size noted in `CATALOG.md` §6 |
| VR-2 | Boot calibration | fresh flash → auto-cal completes with sticks centered; stored flash skips it |
| VR-3 | Pair + connect | 2WD1M car pairs with PIN 1234; "Connected!" screen; silent reconnect works after car power cycle |
| VR-4 | Drive | left stick = signed SPD, right X = servo (clamped by Steer limit); stops on release |
| VR-5 | Safe-stop | kill car power mid-drive → `SPD0`+`SERVO90` sent, queue cleared, no motion on reconnect |
| VR-6 | NAV edits | speed/steer change ONLY in NAV with field highlighted; Select saves + sends |
| VR-7 | Mode tokens | all 9 tokens send; unsupported mode on a car degrades gracefully (status message, no crash) |
| VR-8 | AUTO telemetry | self-balance car: TEL lines update P/D/I/OUT/OFF/Angle; stale after 5 s → stale indicator (once R-5 lands) |

## Incident log (remote-local)

*(empty — remote incidents currently live in `../../guide/FAILSAFES.md` F-4; new
remote-only incidents get R-numbers here)*
