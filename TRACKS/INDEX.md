# Genum_REMOTE_ESP32 — TRACKS

> **Entry point for the hand-held remote's tracking docs.** Catalog / guide / to-do /
> failsafe for `Genum_REMOTE_ESP32` live here. Docs only — no firmware in this folder.
> (The remote's own code docs stay in its `README.md` + `ui.md`; this folder tracks
> *work*, not usage.)

## Status snapshot (2026-09-14 — after wireless-car R1 + car P1c)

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
| Firmware version | **v1.2.0 (compile PASSED 2026-09-15, 86%): 4WD4M wire token + display (X-8, permanent `BT` alias), ESP_SER Wi-Fi/AP display (R-12), ESP_SER `IP:` dashboard line from STATE `IP=` (R-13, `carWifiIp`), metadata + vendor splash (R-14), fleet allow-all + 3-state `CAPS` marks (`applyCapsMap`/`drawAvailMarkBody`, preview walks all 9) — 1,137,572 B (R-9 + R-10 + R-13 batch)** |
| Role | Bluetooth SPP **master** remote; 2 joysticks + Select/Back + SH1106 OLED |
| Modes offered | 9 (`MODE_CMDS[]`): 4WD4M (ex-BT, alias kept), ESP_SER, PATH, OBS_US, OBS_IR, MAN, AUTO, ESP_CLI, 2WD1M |
| Primary pairing | 2WD1M car (signed `SPD` + `SERVO`); also drives BT/AUTO-capable cars incl. self-balance |
| Safe behavior | safe-stop (`SPD0`+`SERVO90`) + queue clear on disconnect / stale telemetry; silent auto-reconnect ×4 then prompt; stale-telemetry UX: `TELEM STALE` warn at 5 s → `TELEM LOST - STOP` + safe-stop at 15 s (once per episode, R-5); warning is sticky — local UI actions cannot overwrite it until recovery/disconnect (v1.1.6) |
| Persistence | Preferences ns `remote_cfg` (joystick calibration) + `remote` (PID, speed, mode, steer) |
| Build | **1,141,616 B flash (87%) / 47,276 B RAM (14%)** — v1.3.0 + R-22..R-25 (device-round-3: fleet-bold mark cascade + car-CAPS-driven marks, identity/metadata + vendor splash, web-mode dashboard fit + SSID/AP/IP font-down, held-pending-mode resend), `arduino-cli compile --fqbn esp32:esp32:esp32` |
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
