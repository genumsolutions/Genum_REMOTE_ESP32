# Genum_REMOTE_ESP32 — TRACKS

> 🆕 **2026-09-17 — FINALIZATION PHASE (industrial release).** Plan:
> `../../guide/RELEASE-FINALIZATION-PLAN.md` · checklist `../../guide/FINALIZATION-TODO.md` ·
> do-not-break + recovery `../../guide/FINALIZATION-FAILSAFE.md` · nav `../../guide/INDEX.md`.
> **RC:** v1.6.1 (`a3884f4`, R-38). **#1 gate = OTA flash + device verify the round-13 increment.**
> Code + compile done, device un-verified. Trackers get consolidated in Phase 4 — do not
> restructure or delete them before then.

> **Entry point for the hand-held remote's tracking docs.** Catalog / guide / to-do /
> failsafe for `Genum_REMOTE_ESP32` live here. Docs only — no firmware in this folder.
> (The remote's own code docs stay in its `README.md` + `ui.md`; this folder tracks
> *work*, not usage.)## Status snapshot (2026-09-18 — v1.6.1 COMPILE PASSED, OTA VERIFY PENDING)

> ⚠️ Source tree reset 2026-09-13 (owner); current code = v1.1.2 baseline rebuilt forward.

| Round | Date | Version | Key changes | Status |
|---|---|---|---|---|
| R-13 | 2026-09-17 | v1.6.1 | ESP_SER telemetry typography unified (one font + rhythm) | ✅ Code · ⏳ OTA verify |
| R-10 | 2026-09-17 | v1.6.0 | Always-on OTA + min_spiffs partition (USB retired) | ✅ Flashed COM8 |
| R-9 | 2026-09-17 | v1.5.4 | Saved-networks capacity 6→7 + NVS guard | ✅ Code · ⏳ Flash |
| R-8 | 2026-09-17 | v1.5.3 | Joystick SW per-mode routing | ✅ Flashed + owner verified |
| R-7 | 2026-09-17 | v1.5.2 | 2WD1M mode-change flood fix (R-34) | ✅ Code · ⏳ Flash |
| R-6 | 2026-09-17 | v1.5.1 | Bounded mode-change window (R-33) | ✅ Code · ⏳ Flash |
| R-5 | 2026-09-16 | v1.5.0 | 2WD1M revert fix + saved-networks (R-28..R-32) | ✅ Code · ⏳ Flash |
| R-4 | 2026-09-16 | v1.4.0 | Web modes no COMING SOON flash + greeting | ✅ Pushed |
| FLEET | 2026-09-15 | v1.2.0 | Allow-all/mark + CAPS 3-state + 9-token preview | ✅ Compile passed |
| R-10b | 2026-09-14 | v1.1.7 | Cycle sync with app A-7 (skip unavailable) | ✅ Done |
| R-10 | 2026-09-14 | v1.1.4 | CAP=STUB parsing + car-truth availability | ✅ Done |

> Full per-round handoff details: `TODO.md`. Run sheets: `guide/DEVICE-ROUND-*`.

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
