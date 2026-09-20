# TODO — Genum_REMOTE_ESP32

> 🔁 **RESUME POINT (2026-09-19): `TRACKS/NEXT-SESSION.md`** — R-20 (v1.6.4) +
> R-20b (v1.6.5) shipped & pushed: fixed-speed 2WD1M, right-stick speed steps,
> SPEED NAV-editable in all modes, two-field SW editor reachable via press→hold
> handoff. Open: OTA + verify (compile figures CI-verified 2026-09-20).

> 🆕 **2026-09-17 — FINALIZATION PHASE.** Release plan: `../../guide/RELEASE-FINALIZATION-PLAN.md`,
> checklist `../../guide/FINALIZATION-TODO.md`, failsafe `../../guide/FINALIZATION-FAILSAFE.md`.
> **RC v1.6.1 (`a3884f4`)** — the open item is the **device gate** (OTA R-38 verify), plus the
> Phase-2/3 residue + parity sweep and the Phase-4 doc consolidation. Deferred features (R-11,
> autonomous routines) are declared out of scope for this release.

> 🔁 **ROUND-13 HANDOFF (2026-09-17, IMPLEMENTED — v1.6.1, COMPILE PASSED, OTA FLASH + VERIFY PENDING):**
> R-38 DONE — **webserver-mode (ESP_SER) telemetry typography unified.** The SSID / AP / IP
> lines on the remote's ESP_SER dashboard now render in **ONE standard font (`FONT_TINY` 5x8)**
> at a **fixed 9 px row rhythm** — the per-line 6x10→5x8 auto-switch (`drawBodyDataLine`) is gone,
> and the ESP_CLI (client) frame uses the same font + rhythm (its role header just pushes the
> same 3 data rows down one row). All telemetry lines fit body y 14..54; none under the bottom
> status bar. Display-only — no protocol/drive-path/failsafe change (R-1/R-8/R-9/R-10/R-13 hold).
> Run sheet: `guide/DEVICE-ROUND-13-2026-09-17.md`. Flash = **OTA only** (round-10 §6 procedure,
> USB retired). Remaining: owner OTA-upload v1.6.1 + verify R-38a..d + splash v1.6.1.

> ✅ **ROUND-10 HANDOFF (2026-09-17, IMPLEMENTED + FLASHED OVER USB ONCE — v1.6.0):**
> R-37 DONE — **the cable is retired.** Always-on OTA: softAP `ESP32_Remote_OTA` +
> ArduinoOTA (hostname `esp32-remote`, port 3232, upload password `OTA_PASSWORD`) started in
> `setup()` (`initOta()`), `ArduinoOTA.handle()` in `loop()`; OTA `onStart` → `safeStopAndClearQueue()`
> (FAILSAFE R-1). Partition scheme **default → `min_spiffs`** (1.9 MB APP x2 OTA slots/
> 128 KB SPIFFS) — **supersedes the stale "no OTA slot" claim in CATALOG.md §6.1/R-8**;
> NVS offset 0x9000 unchanged → all settings (calibration, speed/steer/mode, R-36 cache) persist.
> Build grew to **1,752,323 B (89%) / RAM 73,004 B (22%)**. First (only) USB flash done at
> COM8, 115200, hash-verified. Run sheet: `guide/DEVICE-ROUND-10-2026-09-17.md`. Next-time
> flash procedure (documented): join `ESP32_Remote_OTA`, upload via Arduino IDE network port / arduino-cli.

> ✅ **ROUND-8 HANDOFF (2026-09-17, DONE — pushed `130c49c`, flashed, owner device-verified — v1.5.3):**
> R-35 DONE — the left-joystick SW button is now **per-mode** (`Genum_REMOTE_ESP32.ino:313`):
> `modeIndex == MODE_ESP_SER` → saved-networks menu; `modeIndex == autoIdx || inputMode ==
> INPUT_AUTO` → PID calibration toggle; any other mode → nothing. The old `wifiLinked`
> gate is dropped. Run sheet + failsafe: `guide/DEVICE-ROUND-8-2026-09-17.md`. **Flashed
> 2026-09-17 (COM8, 115200) + owner device verify "all fine for most of the things";
> R-35a..c per-check result not itemized.** No drive-path or
> failsafe change (R-1/R-8/R-9 hold).

> ✅ **ROUND-7 HANDOFF (2026-09-17, IMPLEMENTED — v1.5.2, compile 1,145,980 B/87%, RAM 47,428 B):**
> R-34 DONE — `processDriveForCurrentMode()` (`.ino:547`) is now gated on
> `uiIsDashboard() && inputMode == INPUT_DRIVE && !uiIsReturnConfirmationActive() && !uiIsNetworkMenu()`.
> Run sheet + failsafe: `guide/DEVICE-ROUND-7-2026-09-17.md`. Root cause of the slow
> mode change OUT of 2WD1M was: `processDriveForCurrentMode()` flooding
> SPD/SERVO every resend interval while the NAV mode menu / return-confirmation /
> saved-router menu was open → the 2WD1M car's BT RX overflowed → the commit token
> was dropped, R-33 retries stretched it to 0.6–2.5 s+. Now the
> commit lands on a quiet link (parity with the app/car button).
> Remaining: owner flash + verify R-34a/b (+ R-33a..d regression).

> 🔁 **ROUND-6 HANDOFF (2026-09-17, IMPLEMENTED — v1.5.1):** R-33 done (bounded
> mode-change window in `state.cpp` + `comms.cpp` NACK abort + `.ino` commit/service
> calls); compile **1,145,960 B/87% (RAM 47,428 B)**. Run sheet + failsafe:
> `guide/DEVICE-ROUND-6-2026-09-17.md` (incl. §6 failsafe note + FAILSAFE.md R-9).
> Remaining: owner flash + device verify (R-33a..R-33d). Scope: user-commit-only
> mode persistence; stale in-flight echo never rewrites the mode; timeout/NACK reverts
> to the previous mode.

> 🔁 **ROUND-5 HANDOFF (2026-09-16, IMPLEMENTED — v1.5.0):** R-28..R-32 done; compile
> **1,145,360 B/87% (RAM 47,412 B)**. Run sheet + failsafe: `guide/DEVICE-ROUND-5-2026-09-16.md`
> (incl. §6 failsafe note + F-27/F-28 + FAILSAFE.md R-9/R-10). Remaining: owner flash +
> device verify (R-28a..R-32a). Pairs with wireless v1.7.1 (ROUTERS;USE/NETW;).

> 🔁 **ROUND-4 HANDOFF (2026-09-16):** R-26/R-27 IMPLEMENTED + pushed (`7f2a05b`,
> v1.4.0, compile 1,141,644 B/87%). Run sheet + failsafe note: `guide/DEVICE-ROUND-4-2026-09-16.md`.
> Remaining: owner flash + device verify (R-26a/R-27a). Scope:
> ESP_CLI/ESP_SER no longer flash a COMING SOON availability mark (their frame IS
> their status), greeting name → `Esp32 Remote`. NO protocol changes; parked
> non-web modes keep their COMING SOON / WORK IN PROGRESS marks.

> Ordered, actionable. Remote-local items (R-*); shared ecosystem items live in
> `Genum_WIRELESS_CAR/TRACKS/INTEGRATION.md` (A-*/W-* items) and are referenced, not
> duplicated. Owner flashes via Arduino IDE; verify headless compile first.

> 🔁 **ROUND-3 HANDOFF (2026-09-16):** R-22..R-25 IMPLEMENTED + pushed (`d678691`,
> v1.3.0, compile 1,141,616 B/87%). Remaining items below are **device-verify or
> owner-decision only** — R-3 (pair matrix), R-7 (reconnect timing) = physical; R-11
> (WiFi provisioning from the remote) = DEFERRED plan-only, do NOT implement without
> owner go. Failsafe run sheet: `guide/DEVICE-ROUND-3-2026-09-15.md` §4 + `guide/FAILSAFES.md`
> F-25/F-26. Next AI resume point: `guide/SESSION-HANDOFF-2026-09-14.md`.

## Round-9 (saved-networks menu hardening, 2026-09-17) — v1.5.4 IMPLEMENTED, COMPILE PASSED, FLASH + OWNER VERIFY PENDING

> Docs-first phase complete (run sheet `guide/DEVICE-ROUND-9-2026-09-17.md`). Pairs with
> wireless v1.7.5 (T-66: the car now leads its `NETW;` list with its OWN protected
> network `WirelessCar_Wifi` — the remote cache must hold 7 names, not 6).
> All code landed; headless compile PASSED (default partition — size in run-sheet §4).
> Owner: flash remote **v1.5.4 first**, then wireless v1.7.5; verify R-36a/b (run-sheet §5).

- [x] **R-36 · Saved-networks load + capacity hardening** ✅ implemented 2026-09-17 —
      `state.cpp` `loadSavedNetworks()` now guards each NVS host: an empty/too-long/
      failed `getString()` (≥ `NETW_NAME_LEN`, e.g. a corrupt or hand-written key)
      trims the key instead of letting `getString()` silently truncate a stray name
      into the menu; the first-gap boundary stays honest. `NETW_MAX_SAVED` 6→7
      (`state.h:90`) so the list fits the car's own reserved network + 6 user routers
      without wrap. UI is count-driven (`ui_connect.cpp` loops) — no hardcoded 6.
      Selecting the own network from the menu sends `ROUTERS;USE;<name>` → the car
      reverts to its default (T-66), which is the intended semantics.
- [x] **v1.5.4 · Version + docs** ✅ `config.h` FW_VERSION 1.5.4; README changelog;
      INDEX/TODO flipped to implemented; compile **default partition PASSED** (see
      run-sheet §4). R-1 safe-stop / R-8 whitelist / R-9 truth / R-10 system-token
      rule untouched.

## Round-8 (joystick SW per-mode, 2026-09-17) — v1.5.3 IMPLEMENTED, PUSHED, FLASHED, OWNER DEVICE-VERIFIED

> Docs-first phase complete (run sheet + failsafe R-35, `guide/DEVICE-ROUND-8-2026-09-17.md`).
> Code landed; headless compile PASSED (default partition 1,145,968 B / 87%, RAM 47,428 B);
> pushed `130c49c`. **Flashed 2026-09-17** (COM8, 115200). **Owner device verify: "worked out
> all fine for most of the things"** — R-35a..c exercised OK, no failsafe regression; per-check
> result not itemized, any residual item logged next session.

- [x] **R-35 · Left-joystick SW per-mode routing** ✅ implemented 2026-09-17 — the SW
      handler (`Genum_REMOTE_ESP32.ino:313`) no longer keys off `wifiLinked`. New:
      `modeIndex == MODE_ESP_SER` → `uiEnterNetworkMenu()` (saved networks; webserver mode
      only); `modeIndex == autoIdx || inputMode == INPUT_AUTO` → PID calibration toggle;
      any other mode → nothing. Network menu + calibration entry points unchanged
      (`ui_connect.cpp` `uiEnterNetworkMenu`, `uiEnterCalibration`) — only the routing that
      chooses between them changed. R-1/R-8/R-9 + R-33 window untouched.
- [x] **v1.5.3 · Version + docs** ✅ `config.h` FW_VERSION 1.5.3; README changelog;
      INDEX/TODO flipped to implemented; compile **default partition PASSED 1,145,968 B
      (87%) / RAM 47,428 B (14%)**.

## Round-5 (owner report + saved-networks, 2026-09-16) — v1.5.0 IMPLEMENTED — compile PASSED 87% = 1,145,360 B; DEVICE VERIFY PENDING

> Docs-first phase complete (run sheet + failsafe F-27/F-28, R-9/R-10). All items
> IMPLEMENTED; owner flash remote → wireless v1.7.1 → app 2.0.6, then verify
> R-28a..R-32a (run-sheet §5).

- [x] **R-28 · Kill the 2WD1M revert: car truth wins (guide F-27)** — `restoreCarMemory()`
      (`state.cpp:453-476`) no longer restores `modeIndex` (keeps speed/steer). Mode is
      car-authoritative via `STATE;MODE=…` → `applyRemoteState()` mirror. R-9 rule added
      (FAILSAFE.md). `setCarStub()` WIP-guard added: binary `CAP=STUB` cannot downgrade an
      `AVAIL_WIP` token (pairs with R-29).
- [x] **R-29 · ESP_CLI shows WORK IN PROGRESS (re-enable marks)** — `ui_misc.cpp`
      `drawModePreview()` + `drawDashboard()`: R-26's `!isWebMode` gates dropped —
      `drawAvailMarkBody(idx)` runs for ALL modes (ESP_CLI = car `AVAIL_WIP` → bold
      WORK IN PROGRESS; LIVE ESP_SER still renders its frame because
      `modeAvailLabel(ESP_SER)==""`). Stuck client frame gone.
- [x] **R-30 · Greeting autofit** — `ui_core.cpp drawGreetingScreen()`: title font cascade
      FONT_BIG→FONT_SMALL→FONT_TINY (largest that fits `boxW-12`) + both lines vertically
      centered in the box — full `Esp32 Remote` + `-Press Select-`.
- [x] **R-31 · Parse + cache `NETW;` line** — `comms.cpp` new branch right after the CAPS
      branch: `NETW;<ssid>;…` (names only) → cache (state.cpp, PREF_NS `remote`, keys
      `wifi0..wifi5`), `REQ_NETW` via `sendBTLineImmediate` alongside `REQ_STATE`;
      `wifiLinked` set on NETW, cleared on BT disconnect.
- [x] **R-32 · Left-joystick SW saved-networks menu** — entry outside the AUTO gate
      (`.ino` SW handler): `wifiLinked` → `uiEnterNetworkMenu()`, else AUTO calibration
      preserved. UI = Discovery-list template (`ui_connect.cpp`, 3 rows + scroll, rowH 12),
      Select → `ROUTERS;USE;<ssid>` (system token, FAILSAFE R-10), Back exits, menu
      intercepts all dashboard input/draw while active.
- [x] **v1.5.0 · Version + docs** — `config.h` FW_VERSION 1.5.0; README changelog (round-5);
      INDEX/TODO flipped; compile **1,145,360 B (87%) / RAM 47,412 B** — appended to the
      run sheet below.

## P0 — correctness / docs parity

- [x] **R-1 · README naming mismatch** ✅ resolved 2026-09-14 (v1.1.3)
      DECISION: keep the folder/sketch name **`Genum_REMOTE_ESP32`** (repo canonical
      name, GitHub parity with the other fleet repos); the legacy
      `Remote_V10_0_2___V7_0_3_two_joys__V1.1.1_2WD1M_3_0_0` name is retired.
      README Quick Start + file-structure tree updated; provenance kept as a comment
      in the `.ino` first lines. Fresh clones build by opening `Genum_REMOTE_ESP32.ino`.
- [x] **R-2 · Version + changelog discipline** ✅ resolved 2026-09-14 (v1.1.3)
      v1.1.2 released (2026-08-12 date stands). Changelog entry template adopted:
      `**YYYY-MM-DD — vX.Y.Z (released|unreleased):** what + why` — new entries on top.

## P1 — fleet pairing QA

- [ ] **R-3 · Pair-matrix test on hardware** — pair the remote with each car and record
      results in `GUIDE.md` §2: 2WD1M (full), self-balance (full), wireless car
      (**✅ R1-partial done 2026-09-14**: pairing + drive + all 9 tokens + `STATE;` sync
      verified on hardware; matrix row updated). Remaining cars: 2WD1M re-verify,
      self-balance re-verify. Any surprise → incident here (R-number) and/or in the
      car's TRACKS FAILSAFE.
- [x] **R-4 · Unknown-mode feedback (NACK)** ✅ implemented 2026-09-14 (remote v1.2.0,
      compile PASSED 86%) — fleet agreed an explicit NACK line so a silent half-set
      state can never mask an unsupported mode. Cars (wireless v1.5.0, self-balance
      SB-1, 2WD1M TD-3) reply `NACK;E=UNKNOWN_MODE;ARG=<token>` from their
      `setModeFromString()` unknown branch when connected. comms.cpp
      `parseTelemetryLine()` recognizes `NACK;` (and `NACK:`), marks the car stub
      (`setCarStub(arg, true)`) and sets `Not supported by car` in the status bar.
      Device gate: send an unsupported token → status shows the message + the mode
      preview marks it COMING SOON from car truth.

## P2b — device-round-2 OLED polish (IMPLEMENTED 2026-09-15 — compile PASSED 86% = 1,138,268 B (13% headroom); DEVICE VERIFY PENDING)

> Owner field report (device round after R13 flash): **ESP_CLI (client mode) takes
> long to appear on the OLED, sometimes never displays**; COMING SOON / IN PROGRESS
> parked marks not vertically centered; **ESP_SER dashboard doesn't show the
> connected WiFi name + broadcast IP in the body space** — line 3 glyphs overflow
> past the bottom status bar; mode-name bar had "(soon)" residue (car-side, T-37);
> 4WD4M card status line flooding with duplicates. App-side companion batch
> (A-11..A-16) lives in `genumsolutions-app/mobile/TESTING.md` R14. Device-round-2
> fail-safe plan in `guide/FLASH-CHECKLIST-2026-09-15.md` §1 / `TRACKS/FAILSAFE.md`.

- [x] **R-17 · ESP_CLI body frame** ✅ implemented 2026-09-15 (compile PASSED 86%) —
      `drawWebModeDashboard(true)` shows "WiFi client - browser is server" + SSID/AP/IP
      from `carWifi*` in FONT_TINY (4 lines fit the 40 px body), rendered on mode entry
      for both preview + active paths. **Kills the slow/never-display ESP_CLI bug.**
- [x] **R-18 · Parked marks vertical centering** ✅ implemented 2026-09-15 — new
      `centeredBodyBaseline()` helper (true center baseline = bodyY + (bodyH − (asc+dsc))/2 + asc
      ≈ 39, was ≈ 41) + `drawCenteredBodyTitle()` (FONT_BIG→SMALL→TINY fallback + clip);
      wired into drawAvailMarkBody, drawModePreview centered title, and drawDashboard
      centered title so parked marks AND non-dashboard titles share the same math.
- [x] **R-19 · ESP_SER fits + shows network name + broadcast IP** ✅ implemented
      2026-09-15 (compile PASSED 86%) — the `carWifiSsid[0] || carWifiAp[0]` gate is gone:
      the web dashboard branch ALWAYS renders (placeholder `(connecting…)` when state is
      empty). Shared `drawWebModeDashboard(false)` = exactly 3 FONT_SMALL lines in body
      y=14..54 (SSID / AP / IP, baselines 26/38/50) under a `setClipWindow` guard that is
      RESTORED before drawBottomStatus so nothing can draw under the bottom bar.
      **Kills the network-name-was-absent + line-3-hidden overflow.**
- [x] **R-21 · Status dedupe** ✅ implemented 2026-09-15 (compile PASSED 86%) —
      `setStatusLocked()` returns early when the text is unchanged (no repaint);
      `applyRemoteState()` sets `displayNeedsUpdate` only when an input actually changed.
      **Kills the 4WD4M status flooding.** (App-side A-16 mirrors this in useControlHub.)
- [x] **OLED fleet consistency (remote half)** ✅ done in this pass — FONT + spacing
      confirmed against the fleet standard (dynamic H1 + underline, `Mode:` H2, computed
      grid); the new web-mode frames reuse FONT_SMALL (ESP_SER) / FONT_TINY (ESP_CLI);
      no standalone redesign.
- [ ] **R-20 · (reserved — not in this batch)**

## P2 — UX / safety polish

- [x] **R-5 · Stale-telemetry UX** ✅ implemented 2026-09-14 (v) — remote v1.1.5;
      sticky-status hardening in v1.1.6.
      comms.cpp stale-telemetry path rebuilt edge-triggered: **warn** at 5 s
      (`TELEMETRY_FRESH_MS`) → status bar `TELEM STALE` (link degrading, car NOT yet
      stopped); **stop** at 15 s (`TELEMETRY_FRESH_MS × 3`) → REQ_STATE + safe-stop ONCE
      per episode + status `TELEM LOST - STOP` (names the reason — loss-of-link is now
      distinguishable from a user stop); **recovery** → flags re-armed + `Telem OK`
      confirmation so a stale status never lies. Latent bug fixed in the same path: the
      15 s stop previously re-fired EVERY loop iteration (~100×/s of REQ_STATE+SPD0+
      SERVO90 spam) until telemetry returned; now fires once and re-arms only on
      recovery/disconnect. Flags also reset on connect edges.
      **v1.1.6 — sticky warning:** `TELEM STALE`/`TELEM LOST - STOP` are set via
      `setStickyStatus()` (priority lock in state.cpp); plain `setStatus()`/
      `clearStatus()` calls are suppressed while the lock is held, so local actions
      (speed edit, menu nav, telemetry mirror) can no longer wash the warning off the
      bar mid-episode. Lock releases on recovery (`Telem OK`), disconnect edges, and
      (re)connect; warn→stop escalation still wins. Unconditional writer kept private
      for the lock itself.
- [x] **R-6 · Per-car persistent memory** ✅ implemented 2026-09-14 (remote v1.2.0,
      compile PASSED 86%) — Preferences ns `remote`, keys `pS:XXXXXX`/`pM:XXXXXX`/
      `pT:XXXXXX` where the suffix is the paired device's last 3 MAC bytes (6 hex),
      per the app's `deviceMemoryService.ts` model. `comms.cpp` connect edge →
      `setPairedCarMac(uiGetLastTarget())` + `restoreCarMemory()` (clamped to
      SPEED/STEER/MODE bounds); `state.cpp` saves each change with a 1 s debounce.
      Old single-slot `lastSpeed`/`lastMode`/`lastSteer` remain as pre-R-6 fallback,
      so existing saved state is never orphaned. Device gate: pair car A → set
      speed/mode/steer → re-pair car B → its own values return; re-pair A → A's
      values return.
- [ ] **R-11 · WiFi provisioning from the remote (DEFERRED — plan-only 2026-09-14)** —
      owner wants remote-side WiFi credential entry for cars eventually (touch-screen
      entry on future remote hardware). The car side already accepts `WIFICFG;<ssid>;<pass>`
      over SPP (car T-23) — the remote would reuse the same system command. Blocked on
      hardware (no keyboard UI today); do not build until the touch-screen remote
      exists. Full batch context: `Genum_WIRELESS_CAR/TRACKS/INTEGRATION.md` §2c (A-8
      persistence semantics).
- [x] **R-12 · ESP_SER dashboard WiFi display** ✅ implemented 2026-09-14 (remote
      v1.2.0, compile PASSED 86%) — the car's STATE lines now carry `SSID=<name>` and
      `AP=<name>@<ip>` (car v1.5.0, T-31); comms.cpp parses both keys into
      `wifiSsid`/`wifiAp` (state.cpp/h); the ESP_SER dashboard frame renders
      `Wi-Fi: <ssid> · AP:<name>@<ip>` so the car-hosted page's network + broadcast id
      are visible without the app. Device gate: pair with car v1.5.0 → ESP_SER frame
      shows the live SSID (or fallback AP) immediately on mode entry.
- [x] **R-16 · ESP_SER live IP line (pair with car R-13)** ✅ implemented 2026-09-15
      (remote v1.2.0, compile PASSED 86%) — car v1.5.0 STATE lines now also carry
      `IP=<station|192.168.4.1>`; comms.cpp parses it into `carWifiIp[36]` (state.cpp/h);
      the ESP_SER dashboard frame's third line shows `IP: <addr>` when known, else the
      old `Wi-Fi: <ssid> · AP:<name>@<ip>` summary. Device gate: pair with car v1.5.0 →
      ESP_SER frame shows the LIVE reachable IP (AP fallback shows 192.168.4.1).
- [x] **R-13 · Rename "BLUETOOTH" display → "4WD4M" (half of X-6)** ✅ implemented
      2026-09-14 (remote v1.2.0) — `MODE_NAMES[0]` → `4WD4M`. Executed together with
      the full X-8 token rename (R-15) + car T-30/T-32 + app catalog in one session.
- [x] **R-14 · Project metadata + vendor notice (half of X-7)** ✅ — closed in the
      evening batch (v1.2.0); detail below in P0b. `config.h` gains
      `FW_NAME`/`FW_VERSION`/`FW_VENDOR` ("GENUM SOLUTIONS PVT. LTD."); header
      blocks on every source file; boot splash shows name + version. Shared
      template with the fleet (X-7).
- [x] **R-15 · Wire token rename `BT` → `4WD4M` (X-8)** ✅ implemented 2026-09-14
      (remote v1.2.0, compile PASSED 86%) — `MODE_CMDS[0]` → `"4WD4M"`;
      `mapTokenToModeIndex()` keeps `"BT"` as a PERMANENT legacy alias (receivers
      accept both, senders emit the new one — INTEGRATION.md §2d X-8 matrix).
      Device gate: mixed-pair matrix — new remote + old car (v1.4.0): old car ignores
      the unknown `4WD4M` token (mode unchanged, no crash); new remote + new car:
      `MODE=4WD4M` mirrors; legacy `MODE=BT` still mirrors via the alias.
- [ ] **R-7 · Reconnect tuning** — 4 attempts × 2 s window + 800 ms pause ≈ 11 s of
      silence before the retry prompt. Confirm on hardware that the prompt timing feels
      right with the 2WD1M car powered off, and document the observed timing.

## P3 — hygiene

- [x] **R-8 · Flash headroom** ✅ analyzed 2026-09-14, **SUPERSEDED by R-37 (2026-09-17)**
      — the original figure (`1,136,688 B / 1,310,720 B = 86.7%`, bound by the then-default
      1.3 MB table) and the phrase "no OTA slot to repurpose" were **inaccurate**: the table
      already had OTA slots; slot *size* was the limit. Round-10/R-37 moved the remote to
      **`min_spiffs`** (1.9 MB APP × 2 OTA slots + 128 KB SPIFFS; NVS @0x9000 unchanged) →
      true dual-OTA at **1,752,091 B / 89%** (v1.6.1). `huge_app` (3 MB, no-OTA) stays the
      *next* lever only past ~95%. Full rewritten analysis: `CATALOG.md` §6.1. R-9's `#if`
      gate realized −1,224 B. Drop candidates (NOT applied): `discovered[MAX_DISC_DEV]`
      800 B static RAM (`MAX_DISC_DEV 14` ≈ −240 B RAM; `DISC_INQUIRY_LEN` untouched per R-7);
      PROGMEM for the `MODE_*`/status tables (~240 B) not worth the diff alone.
- [x] **R-9 · Debug serial gates** ✅ implemented 2026-09-14 (v1.2.0) — `config.h` gains
      `FW_LOG_LEVEL` (default 1) + `FW_LOG(...)` + `FW_LOG_VERBOSE(...)` (level-2
      `#if`-compiled-out). 30 Serial calls swept: calibration logs (hardware.cpp ×14),
      boot banner, drive trace + connect/disconnect/recovery notices → verbose; pairing
      passkey/OK, `SerialBT.begin` fail, queue-full, NACK, disconnect/stale warnings
      stay always-on. Compile: **1,136,688 B (86%), RAM 47,196 B (14%)** (−1,224 B).
- [x] **R-10b · Cycle sync with app A-7** ✅ implemented 2026-09-14 (v1.1.7):
      NAV mode preview now SKIPS car-reported/legacy-unavailable modes
      (`previewSkipUnavailable()` in the .ino, bounded by MODE_COUNT so an
      all-unavailable map can't spin), and Select refuses to confirm an unavailable
      preview. With wireless car v1.4.0 the walk is BT ↔ ESP_SER — matching the app's
      `cycleMode` exactly. Compile PASSED (86%, +72 B).
- [x] **R-10 · Stub availability from car truth (pairs with car T-19/W-10)** ✅
      implemented 2026-09-14 (v) — remote v1.1.4. `comms.cpp` STATE handler parses the
      bare `CAP=STUB` flag (both `CAP=STUB` key=value and bare-token shapes) and caches
      it per mode token via `setCarStub()`; `carStubMap`/`carStubMapValid` (state.cpp)
      reset on every fresh connect (`tryConnectAddr`); `isModeAvailable()` (ui_core.cpp)
      now returns `!carSaysStub(idx)` with the legacy BT/AUTO/2WD1M table as fallback
      for CAP-less cars and pre-STATE cycles. Compile PASSED (86%, unchanged).
      Device gate: pair with the wireless car v1.4.0+ → mode preview shows COMING SOON
      for PATH/OBS_US/OBS_IR/MAN/AUTO/ESP_CLI/2WD1M and full status for BT/ESP_SER.      App parity (2026-09-14): the app's remote screen now parses the same flag
      per token (`carStubMap` + `isTokenComingSoon()` with the same fleet fallback
      semantics) — see `Genum_WIRELESS_CAR/TRACKS/INTEGRATION.md` §2c item A-7.
      Difference from this remote: the app's `cycleMode` walks live tokens only
      (this remote's NAV preview also skips unavailable modes since v1.1.7), and
      unknown tokens (not in the fallback tables, not reported by the car) gate OFF
      in the app. Keep the two consumers semantically aligned when the fleet protocol
      evolves. Note: car `CAP=STUB` was briefly retired in v1.4.0 (iv); reinstated in
      (v) for exactly this consumer (see car GUIDE §6.7 + CATALOG).

## P0b — evening batch 2026-09-14 (T-27..T-31 fleet set) — DONE, device round pending

> Implemented in the same session as the fleet X-8 rename. Wire token is now
> `4WD4M` with a permanent `BT` legacy alias (D-4 superseded by owner's X-8 go).
> Device verification folds into the combined flash round: car R3 (v1.5.0) +
> remote v1.2.0 + app R12 checklist.

- [x] **R-14 · Project metadata + vendor notice (X-7)** ✅ implemented 2026-09-14
      (remote v1.2.0) — `config.h` gains `FW_NAME`/`FW_VERSION`/`FW_VENDOR`
      (GENUM SOLUTIONS PVT. LTD.); boot splash shows name + version + vendor;
      README gains a vendor notice. Fleet-shared template: INTEGRATION.md §2d X-7.

## Device-round-4 (owner test report 2026-09-16) — IMPLEMENTED, device verify pending

> Full run sheet: `guide/DEVICE-ROUND-4-2026-09-16.md`. Remote half of the round-4
> batch; docs BEFORE code. Owner flash + verify gate after push.

- [x] **R-26 · ESP_CLI/ESP_SER: no availability flash** ✅ implemented 2026-09-16
      (compile PASSED 87% = 1,141,644 B) — `drawDashboard()` and `drawModePreview()`
      compute `cmd`/`isWebMode` FIRST and skip `drawAvailMarkBody(idx)` for ES
      ESP_SER/ESP_CLI in both functions — so before the car's CAPS arrives the
      fallback can no longer paint a one-frame COMING SOON over the web frame.
      The web frame always renders (R-17/R-19 dashboards). Parked non-web modes
      keep their CAPS-driven marks. Verify R-26a.
- [x] **R-27 · Greeting name `Esp32 Remote`** ✅ implemented 2026-09-16 (compile
      PASSED 87%) — `config.h` FW_NAME `"ESP Remote"` → `"Esp32 Remote"` (v1.4.0);
      README changelog entry added. No code path keys off the string. Verify R-27a.

## Device-round-3 (owner test report 2026-09-15) — NOTE LOGGED

> Full run sheet: `guide/DEVICE-ROUND-3-2026-09-15.md`. Scope freeze: OLED mark/dashboard +
> metadata + send-path, no protocol changes.
> ✅ **IMPLEMENTED 2026-09-16** — compile PASSED **87% = 1,141,616 B** / RAM 47,276 B;
> flash + verify pending (see `../../guide/FLASH-CHECKLIST-2026-09-15.md` §2).

- [x] **R-22 — Mark parity with cars (fonts + wording)** ✅ — COMING SOON matches the wireless
      car: bold `9x18B` cascade, no trailing dots; the WIP phrase is now `WORK IN PROGRESS`
      (single-line, largest-fit). New `FONT_MARK_*` (bold) variant keeps regular screens on
      9x18_tf. Web modes mark too: car-CAPS truth drives preview + active marks (ESP_CLI = WIP
      shows the mark; LIVE ESP_SER keeps its frame).
- [x] **R-23 — ESP_SER dashboard fit + real data** ✅ — web-mode lines stay inside body
      14..54 each on its own clipped line; long SSID/AP/IP auto-font down (6x10 → 5x8) via
      `drawBodyDataLine()`; IP always visible fed by the car's `IP=` (T-38 mirror).
- [x] **R-24 — Metadata: `ESP Remote`** ✅ — `config.h` FW_NAME `"ESP Remote"` (v1.3.0);
      greeting shows the human name + version + vendor.
- [x] **R-25 — Mode-token send reliability** ✅ — `sendModeImmediate()` holds the token in a
      one-slot `pendingModeIdx` when `SerialBT.connected()` is false and flushes it the moment
      the link returns (pairs with wireless T-41; deliberately NOT the normal queue, which
      dequeues-and-drops while disconnected).

## Done

*(nothing yet — first entries land with the R-10 client half or R-3 matrix completion)*

## R-18 — AUTO live I value (2026-09-18, v1.6.2, pushed `aabdeb3`)
- **Fixed:** normal (non-calibrating) AUTO dashboard now draws OUT + **I** + OFF —
  I was deliberately omitted outside the PID editor; x-positions already existed
  (fit proven by the calibrating branch). No other views touched.
- Compile: 1,752,115 B (89% min_spiffs, official partition) / RAM 73,004 B — 0 err.
- Verify (owner): AUTO mode — I value visible immediately, before any PID editor.
  Flash via OTA or USB per CATALOG.

## R-20b — editor reachable (2026-09-19, v1.6.5)
- **Owner report after v1.6.4: the Trim + Max-steer editor was never reachable.**
  Root cause: the SW **press** edge opens the trip overlay first (press always
  precedes hold), and the 600 ms **hold** edge then fired INSIDE the
  trip-overlay branch where nothing consumed it — every press/hold landed on the
  readout, which only SHOWS max-steer (exactly the owner's "editor window with
  max steer but no option to edit").
- Fix: while the trip overlay is open, a SW hold edge now hands off to the
  two-field editor (opens on Trim) — press→hold = readout→editor, and a short
  press still opens/closes the readout. All R-19 semantics preserved.
- Verify (owner): in 2WD1M — SW press = trip readout; keep holding ≥600 ms =
  the EDITOR ("> Trim", "Steer"); L/R switch field, U/D edit, SEL sends
  TRIM+STEER (car echoes via STATE), BACK exits.

## R-20 — fixed-speed 2WD1M + two-field editor (2026-09-19, v1.6.4, UNPUSHED)
- **Fixed-speed drive (owner: "the speed of the car will be fixed for now, not
  gradually increasing")**: `processDriveForCurrentMode()` no longer maps stick
  deflection to proportional SPD. Left-stick Y picks FORWARD/BACKWARD at the full
  `speedValue` setting; release sends `SPD0`. No ramping.
- **Right-stick Y = speed step (owner: "the right joysticks up and down should
  change the current speed")**: while driving 2WD1M, right-stick up/down STEPS the
  setting (±SPEED_STEP, 150 ms repeat, persisted). Single-joystick builds excluded
  (`#ifdef JOY2_X_PIN` — there the stick Y IS the throttle).
- **Top-right = SPEED, editable in ALL modes**: NAV selection no longer skips the
  right slot in 2WD1M (the R-19 `TOP_STEER` NAV branches are gone; enum value kept
  as a legacy placeholder). Up/down edits speed, Select commits + persists.
- **SW editor is now two-field and actually editable**: Trim + **Max steer** (R-20
  addition), field toggle via SW short press, joystick nudges ±1, Select sends
  `TRIM<n>` + `STEER<n>` (car persists + echoes). `steerEditorField` state added;
  editor ignores car-truth `STEER=` mirrors until committed (no clobber).
- **Car-truth mirror**: STATE `;STEER=` (10..90) updates `steerValue` + persists
  (skipped while the editor is open) — remote/app/car stay in sync as soon as the
  link syncs.
- Compile: ✅ CI-verified 2026-09-20 (arduino compile-sketches, `min_spiffs`, core 3.3.11): **1,753,183 B (89%) / RAM 73,036 B (22%)** — 0 errors. Single build covers v1.6.4→v1.6.6 as pushed (R-20/R-20b/R-21/R-21b all in source).
- Verify (owner): 2WD1M — hold a direction: speed constant (no ramp); right-stick
  up/down changes it; NAV top-right speed edits in every mode; SW hold → toggle
  Trim/Max steer, commit both; bar/status calm (car side).

## R-19 — FIN-45 2WD1M SW overlays (2026-09-19, v1.6.3, pushed `8229c7a`)
- **SW short press (2WD1M, dashboard, connected)** → trip overlay: Trip (avg |speed|),
  Max steer; SEL resets (TRIPRESET), BACK closes.
- **SW hold ≥600 ms** → trim editor: joystick nudges ±1 (clamped ±45), SEL sends
  `TRIM<n>` (car persists + echoes), BACK cancels. Input suppressed in
  NAV/DRIVE/calibration paths while an overlay is open.
- **Top-right slot** = SPEED in ALL modes now (2WD1M's steer-limit moved out of the
  top bar — it stays available through the car-truth extras/steer limiting).
- `trimValue` mirror with dedicated `lastTrim` key (calibOff hack removed); TRIM
  from STATE only marks changes when the value differs (no per-cycle repaint/NVS).
- Compile: 1,753,399 B (89% min_spiffs) / RAM 73,028 B — 0 err.
- Verify (owner): OTA or USB; SW press/hold in 2WD1M; top-right shows speed.
