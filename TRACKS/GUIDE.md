# GUIDE — Genum_REMOTE_ESP32 (integration)

> The remote's role in the fleet, what each car supports from the remote's 9 modes, the
> target roadmap, and how the remote relates to the app's on-screen remote.

## 1. Role

The remote is the **training-wheels-free controller**: a dedicated SPP master that pairs
with any GENUM car, offers all 9 mode tokens, and mirrors the app's Remote Control
screen 1:1 (the app's `DriveControls`/`useControlHub` was modeled on this remote's UX —
NAV-guarded speed edits, top-bar fields, mode preview).

Two control surfaces exist for every car:
| Surface | Transport | Best for |
|---|---|---|
| This ESP remote | Bluetooth SPP | demos, classrooms, no-phone environments, low latency |
| Company app remote screen | Android BT-classic/BLE/WiFi | everyday control, telemetry UI, updates via OTA |
| Website `/robocar` | WebSocket (WiFi cars only) | desktop, browser-based demos |

## 2. Per-car capability matrix (what the remote can actually drive)

| Car | Works today | Notes / gaps |
|---|---|---|
| **2WD1M car** | ✅ full | native target: signed SPD + SERVO + steer limit |
| **Self-balance car** (`Genum_SELF_BALANCE_CAR`) | ✅ full | AUTO dashboard: PID/OUT/OFF tuning, `TEL;` live angle, calibration flow |
| **Wireless car** (`Genum_WIRELESS_CAR`) | ✅ **verified R1 (2026-09-14)**: pairs (`WIRELESS CAR`), drives, all 9 tokens accepted, `STATE;` sync works, fast mode switching | car-side R1 defects (W-8..W-13 there) are car-local; **R-10 (2026-09-15):** `isModeAvailable()` now reads the car's `CAPS;…` 3-state broadcast (`applyCapsMap`, per-token LIVE/WIP/CS cache, fallback live-table if the car omits CAPS); preview walks all 9 and Select always confirms; preview frames render IN PROGRESS/COMING SOON marks |
| PATH / OBS_US / OBS_IR / MAN modes on any car | ❌ stubs | remote shows "COMING SOON" — matches car firmware today; R1 note: the car's own OLED had the same problem (W-8, car-side fix T-18) |
| ESP_CLI / ESP_SER modes | ⚠️ token only | remote sends the token; actual web-client control lives in the app/site |

Roadmap rule: when a car gains a mode (e.g. wireless car OBS_US), the remote needs **no**
code if the protocol is unchanged — the dashboard already renders status; verify only
that the car's `STATE;` lines update the dashboard correctly.

## 3. Target roadmap

1. **State-sync hardening** — the remote already syncs via `REQ_STATE` →
   `applyRemoteState()`. Every car it pairs with must answer (wireless car: TODO T-2
   there). Until then, document per-car sync status in §2 and keep the remote tolerant:
   unknown/missing STATE must never blank the dashboard.
2. **Mode awareness (optional, v1.2 idea)** — a tiny "car reply handshake": after
   sending a mode token, if the car echoes "Unknown mode", show `Not supported by car`
   in the status bar instead of silently switching. Keeps the 9-mode strip honest when
   paired across the fleet.
3. **BLE coexistence (research)** — app uses BLE for some cars; ESP32 classic SPP and BLE
   can coexist on one controller but with RAM cost (86% flash already). Only pursue if a
   BLE-only car enters the fleet.
4. **Persisted per-car memory** — remember last speed/steer **per paired MAC**, not
   globally, so switching cars doesn't drag the wrong speed limit along (mirrors the
   app's `deviceMemoryService.ts`).

## 4. Milestones

| # | Milestone | Items |
|---|---|---|
| MR-0 | Docs parity | R-1, R-2 (README/version consistency) |
| MR-1 | Fleet pairing QA | R-3 matrix test on real cars, record results here |
| MR-2 | UX guards | R-4 unknown-mode feedback (NACK) ✅, R-5 stale-telemetry UX ✅ |
| MR-3 | Per-car memory | R-6 (MAC-keyed Preferences) ✅ |

## 5. App parity contract

The app's remote-control screen replicates this remote. Whenever behavior changes here
(speed edit guard, reconnect cadence, safe-stop contents), the matching app change is
listed in the shared `INTEGRATION.md` (A-*) and both land together — the app's catalog
files even quote this remote's `MODE_CMDS[]`. Reverse: app-only features (device memory,
mode filtering by car) are candidates for R-6/R-4 here.
