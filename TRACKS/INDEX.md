# Genum_REMOTE_ESP32 — TRACKS

> **Entry point for the hand-held remote's tracking docs.** Catalog / guide / to-do /
> failsafe for `Genum_REMOTE_ESP32` live here. Docs only — no firmware in this folder.
> (The remote's own code docs stay in its `README.md` + `ui.md`; this folder tracks
> *work*, not usage.)

## Status snapshot (2026-09-17 — device-round-13 R-38 IMPLEMENTED v1.6.1, COMPILE PASSED, OTA VERIFY PENDING)

> 🔁 **ROUND-13 (2026-09-17) — R-38 IMPLEMENTED (v1.6.1), compile
> **PASSED min_spiffs (size in run-sheet §4)** — v1.6.1 run
> sheet `guide/DEVICE-ROUND-13-2026-09-17.md`: the **webserver-mode (ESP_SER)
> dashboard telemetry** (SSID / AP / IP) now uses ONE standard font (`FONT_TINY` 5x8)
> + a fixed 9 px row rhythm — no per-line 6x10→5x8 auto-switch, and the ESP_CLI
> client frame shares the exact same font + rhythm (its role header pushes its
> data rows down one row). Every telemetry line sits fully inside body y 14..54,
> none under the bottom status bar. Display-only; no protocol/drive-path/failsafe
> change (R-1/R-8/R-9/R-10/R-13 hold). Owner: upload v1.6.1 **via OTA** (round-10 §6,
> USB retired) → verify R-38a..d (run-sheet §5) → splash v1.6.1.

> ✅ **ROUND-10 (2026-09-17) — R-37 IMPLEMENTED + FLASHED (v1.6.0), compile
> **PASSED min_spiffs — 1,752,323 B (89%) / 73,004 B RAM (22%)** — v1.6.0 run
> sheet `guide/DEVICE-ROUND-10-2026-09-17.md`: always-on OTA — softAP
> `ESP32_Remote_OTA` + ArduinoOTA (`esp32-remote:3232`, password `OTA_PASSWORD`).
> Partition switched default → `min_spiffs` (1.9 MB APP x2 OTA slots / 128 KB SPIFFS);
> NVS unchanged (0x9000) → settings survive. OTA `onStart` → `safeStopAndClearQueue()`
> (FAILSAFE R-13). First (only) USB flash at COM8/115200, hash-verified.
> **This is the last cable flash** — every later remote update is OTA.
> Owner: verify OTA-1..OTA-5 (run-sheet §5); then wireless v1.7.5 → app OTA.

> ✅ **ROUND-9 (2026-09-17) — R-36 IMPLEMENTED (v1.5.4), compile
> **PASSED (default partition; size in run-sheet §4)** — v1.5.4 run
> sheet `guide/DEVICE-ROUND-9-2026-09-17.md` (pairs with wireless v1.7.5 T-66, which
> now leads the car's `NETW;` list with its OWN protected `WirelessCar_Wifi` — the
> remote cache must hold **7** names): `NETW_MAX_SAVED` 6→7 (`state.h:90`) and
> `loadSavedNetworks()` (`state.cpp`) guards each NVS host against empty/too-long/
> failed `getString()` reads — trims the key instead of silently truncating a stray
> name into the menu, keeping the first-gap boundary honest. UI is count-driven so no
> hardcoded 6. Selecting the own network from the menu = `ROUTERS;USE;<name>` → car
> reverts to its default (T-66). No drive-path/failsafe change (R-1/R-8/R-9/R-10 hold).
> Owner: flash **remote v1.5.4 first** → wireless v1.7.5 → verify R-36a/b (run-sheet §5).

> ✅ **ROUND-8 (2026-09-17) — R-35 IMPLEMENTED (v1.5.3), compile **1,145,968 B
> (87%) / RAM 47,428 B**, PUSHED `130c49c`** — v1.5.3 run
> sheet `guide/DEVICE-ROUND-8-2026-09-17.md`: the left-joystick **SW button is now
> per-mode** (owner). Old behaviour keyed off `wifiLinked` (network menu when linked, AUTO
> calibration otherwise). New (`Genum_REMOTE_ESP32.ino:313`):
> `modeIndex == MODE_ESP_SER` → saved-networks menu; `modeIndex == autoIdx || inputMode ==
> INPUT_AUTO` → PID calibration toggle; any other mode → nothing. The `wifiLinked` gate is
> dropped (the network menu is only meaningful in ESP_SER; calibration no longer needs a
> WiFi link). R-1/R-8/R-9 + R-33 window unchanged, no drive-path/failsafe change. **FLASHED
> 2026-09-17** (COM8, app 1,146,112 B @0x10000, hash-verified, `UploadSpeed=115200`; the
> 921600 default hit the esptool `md5sum … E632` error). **Owner device verify 2026-09-17:
> "worked out all fine for most of the things"** — per-mode SW exercised OK, no failsafe
> regression; per-check R-35a..c result not itemized, any residual item logged next session.

> ✅ **ROUND-7 (2026-09-17) — R-34 IMPLEMENTED (v1.5.2), compile **1,145,980 B
> (87%) / RAM 47,428 B**, push PENDING** — v1.5.2 run
> sheet `guide/DEVICE-ROUND-7-2026-09-17.md`: the slow mode change OUT of 2WD1M was a
> **2WD1M-only SPD/SERVO SPP flood** — `processDriveForCurrentMode()` (`.ino:547`) ran
> unconditionally every loop, streaming signed drive lines every resend even while the NAV
> mode menu / return-confirmation / saved-router menu was open, so the car's BT RX
> overflowed and the commit token was the lost line
> (R-33 retries stretched one drop into 0.6–2.5 s+). Fix (R-34): the call is now gated on
> `uiIsDashboard() && inputMode == INPUT_DRIVE && !uiIsReturnConfirmationActive() && !uiIsNetworkMenu()`
> so the commit lands on a quiet link — instant mode change, parity
> with the app/car button. R-1/R-8/R-9 + R-33 window unchanged. Owner gate: flash + verify
> R-34a/R-34b (+ R-33a..d regression).

> 🔁 **ROUND-6 (2026-09-17, IMPLEMENTED — v1.5.1, compile **1,145,960 B/87%
> RAM 47,428 B**)** makes the mode flip robust (R-33): a bounded mode-change window
> (`beginModeChange`/`serviceModeChange`/`abortModeChange`) skips the stale in-flight
> `STATE;MODE=` echo, resends the token (3× / 700 ms) and, on grace timeout
> (`2500 ms`) or a matching `UNKNOWN_MODE` NACK, reverts to the pre-change index with
> a "Mode change failed" status + save. The mirror in `applyRemoteState()` now only
> adopts a **changed** echo — **`savePersistentState()` persists user intent, never a
> racing echo**. No drive-path/failsafe change (R-1/R-8/R-9 hold). Round-6 fleet
> numbers: wireless **v1.7.2** (web flicker/data/labels + greeting), 2WD1M **v1.0.3** /
> self-balance **v1.2.1** (greeting), app **2.0.6 OTA** (RouterPanel gating, saved-net
> persistence, layout band, theme toggle; rolls round-5+6). Run sheet + failsafe:
> `guide/DEVICE-ROUND-6-2026-09-17.md`; owner flash + verify R-33a..R-33d pending.
> Commit `2f7f0ce` (pushed, `main`).

> 🔁 **ROUND-5 (2026-09-16, IMPLEMENTED — v1.5.0, compile **1,145,360 B/87% REMAIN
> RAM 47,412 B**)** fixes the owner's 2WD1M-revert (R-28 root cause: stale per-car
> mode restore on every BT connect edge — guide F-27), ESP_CLI now shows **WORK IN
> PROGRESS** re-enabled marks + `setCarStub()` WIP-guard (R-29), greeting autofit
> (R-30), and the NEW **saved-networks** feature: `NETW;` names parse/cache (NVS
> `wifi0..wifi5`) + `REQ_NETW` (R-31) + left-joystick SW saved-network menu →
> `ROUTERS;USE;<ssid>` over BT (R-32). Numbers locked: remote **v1.5.0**, wireless
> **v1.7.1**, app **2.0.6 OTA**. Run sheet + failsafe:
> `guide/DEVICE-ROUND-5-2026-09-16.md`; rules R-9 (car truth wins) + R-10 (SW menu =
> system token only). Owner flash + verify R-28a..R-32a pending.

> 🔁 **ROUND-4 (2026-09-16) — R-26/R-27 IMPLEMENTED + pushed** (`7f2a05b`, v1.4.0,
> compile **1,141,644 B / 87% RAM 47,276 B**). R-26: ESP_CLI/ESP_SER no longer flash a
> COMING SOON availability mark — their frame IS their status (kills the pre-CAPS flash).
> R-27: greeting name `Esp32 Remote`. No protocol changes; parked non-web modes keep their
> COMING SOON / WORK IN PROGRESS marks. Run sheet + failsafe note:
> `guide/DEVICE-ROUND-4-2026-09-16.md`; verify R-26a/R-27a. Older snapshot facts below
> still hold.

> ✅ **FLEET ALLOW-ALL/MARK (2026-09-15):** remote v1.2.0 now parses the car's
> `CAPS;4WD4M:LIVE;…;2WD1M:CS` broadcast (start + mode change) into a per-token
> 3-state cache via `applyCapsMap()` (fallback live-table when car omits CAPS);
> **mode preview walks all 9 tokens** (Select always confirms — no refusal), and
> the preview frames render IN PROGRESS / COMING SOON marks via
> `drawAvailMarkBody`. Compile PASSED: **1,137,496 B (86%)**. Device verification
> folds into the combined FLASH-CHECKLIST session (Stage C EXTRA + R-10 rounds).

> ⚠️ The remote source tree was deleted and re-added fresh on 2026-09-13 (owner reset).
> Current code is the v1.1.2 baseline below. Its README changelog (v1.1.1/v1.1.2
> notes) matches this source — verified 2026-09-13 (`esp_bt_gap_set_pin` in comms.cpp,
> NAV-guarded drive logic in the .ino).
>
> ✅ **2026-09-14 progress (remote unchanged, ecosystem moved):** device round **R1**
> against the wireless car PASSED remote-side (pairing `WIRELESS CAR`, drive, all 9
> tokens, `STATE;` sync, fast mode switching — GUIDE §2 row updated). Car-side R1
> defects (W-8..W-13) were rectified in the car's **P1c batch (v1.3.1-P1c,
> compile-verified; R2 device round pending)** — including T-19, which puts
> `CAP=STUB` on the car's `STATE;` lines.
>
> ✅ **2026-09-14 (v) — R-10 IMPLEMENTED (remote v1.1.4, compile PASSED 86%):** the
> remote now parses `;CAP=STUB` off the car's STATE lines, caches it per token
> (reset on fresh connect), and `isModeAvailable()` reflects car truth with the
> legacy BT/AUTO/2WD1M table as fallback. Device gate: pair with the wireless car
> v1.4.0+ (its `CAP=STUB` was reinstated in (v) for exactly this consumer) → COMING
> SOON must match the car's own OLED for all 9 tokens. R1 evidence in
> `Genum_WIRELESS_CAR/TRACKS/DEVICE-TESTS.md`.

| Item | Value |
|---|---|
| Firmware version | **v1.6.1 (ROUND-13 — R-38 webserver-mode telemetry typography, compile PASSED min_spiffs 1,752,091 B/89% / RAM 73,004 B; OTA flash + verify pending):** ESP_SER SSID/AP/IP rows = ONE standard font (FONT_TINY 5x8) + fixed 9 px rhythm — no per-line 6x10→5x8 auto-switch, unified with the ESP_CLI frame; all rows fit body y 14..54. Display-only (no protocol/drive/failsafe change). Flash via OTA (round-10 §6, USB retired). — on top of v1.6.0 R-37 (round-10 OTA, flashed COM8) |
| Role | Bluetooth SPP **master** remote; 2 joysticks + Select/Back + SH1106 OLED |
| Modes offered | 9 (`MODE_CMDS[]`): 4WD4M (ex-BT, alias kept), ESP_SER, PATH, OBS_US, OBS_IR, MAN, AUTO, ESP_CLI, 2WD1M |
| Primary pairing | 2WD1M car (signed `SPD` + `SERVO`); also drives BT/AUTO-capable cars incl. self-balance |
| Safe behavior | safe-stop (`SPD0`+`SERVO90`) + queue clear on disconnect / stale telemetry; silent auto-reconnect ×4 then prompt; stale-telemetry UX: `TELEM STALE` warn at 5 s → `TELEM LOST - STOP` + safe-stop at 15 s (once per episode, R-5); warning is sticky — local UI actions cannot overwrite it until recovery/disconnect (v1.1.6) |
| Persistence | Preferences ns `remote_cfg` (joystick calibration) + `remote` (PID, speed, mode, steer) |
| Build | **1,752,091 B flash (89%) / 73,004 B RAM (22%)** — v1.6.1 + R-38 (round-13: web-mode telemetry typography unified — one standard font + rhythm for ESP_SER/ESP_CLI), `arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=min_spiffs"` |
| Log gates | ✅ **R-9 (2026-09-14):** `FW_LOG_LEVEL`/`FW_LOG_VERBOSE` in config.h — 30 Serial calls swept, level-2 strings compile OUT (−1,224 B); full R-8 headroom analysis in CATALOG.md §6.1 |

## File map

| File | What it is | Read when |
|---|---|---|
| `INDEX.md` | This file — snapshot + rules | Every session |
| `CATALOG.md` | Hardware pins, UI screens, protocol, persistence keys, constants | Touching hardware/protocol/UI |
| `GUIDE.md` | The remote's ecosystem role, per-car capability matrix, target UX, milestones | Planning work |
| `TODO.md` | Actionable to-do list (P0..P3) | Picking work |
| `FAILSAFE.md` | Remote-local rules (R-numbers) + verification matrix | Before/after firmware changes |

## Relationship to other docs

- `../../guide/` — workspace ledger (app/website releases, F-number incidents). The
  remote's F-4 incident lives there; remote-local rules get R-numbers here.
- `../README.md` — full usage/protocol reference (keep in sync: it is the source the
  app catalog was built from).
- `../ui.md` — screen storyboard; new screens get drawn there first (same discipline as
  the self-balance car's `storyboard.md`).

## Rules of use

1. Update the snapshot + `TODO.md` at the end of every session touching the remote.
2. Firmware changes are "done" only after headless compile passes **and** a device test
   round is recorded (owner flashes via Arduino IDE — guide F-19).
3. New protocol lines or mode tokens: update `../README.md` §protocol, `CATALOG.md`
   here, and the app/website catalogs (`roboCarCatalog.ts` both copies) in the same
   change (guide F-21).
4. Keep `config.h` the single source of truth for pins/timing; never redefine elsewhere.
