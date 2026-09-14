# TODO — Genum_REMOTE_ESP32

> Ordered, actionable. Remote-local items (R-*); shared ecosystem items live in
> `Genum_WIRELESS_CAR/TRACKS/INTEGRATION.md` (A-*/W-* items) and are referenced, not
> duplicated. Owner flashes via Arduino IDE; verify headless compile first.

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
- [ ] **R-4 · Unknown-mode feedback** — when the car doesn't recognize a mode token,
      surface `Not supported by car` in the status bar instead of a silent no-op.
      Requires cars to reply (STATE/echo). Update: the wireless car now answers
      `REQ_STATE` and pushes `STATE;` (car T-2, done 2026-09-13) — the reply channel
      exists; remaining work is remote-side detection of the car's
      `Unknown mode: <token>` OLED status (whitelisted to `Stopped` in STATE) or an
      explicit NACK line agreed fleet-wide.

## P2 — UX / safety polish

- [ ] **R-5 · Stale-telemetry UX** — `TELEMETRY_FRESH_MS` (5 s) triggers safe-stop via
      `isTelemetryFresh()`; verify what the driver *sees*: add an explicit "TELEM STALE"
      status/instrument before the stop fires so loss-of-link is distinguishable from a
      user stop. (Check `ui_autonomous.cpp` first.)
- [ ] **R-6 · Per-car persistent memory** — key `lastSpeed`/`lastSteer`/`lastMode` by
      paired MAC (Preferences key per device or one JSON blob), mirroring the app's
      `deviceMemoryService.ts`. Watch flash wear; write on change with debounce.
- [ ] **R-7 · Reconnect tuning** — 4 attempts × 2 s window + 800 ms pause ≈ 11 s of
      silence before the retry prompt. Confirm on hardware that the prompt timing feels
      right with the 2WD1M car powered off, and document the observed timing.

## P3 — hygiene

- [ ] **R-8 · Flash headroom** — 86% flash with one mode set to grow (more cars/modes).
      Before adding features, list what can be dropped (discovery names? UI strings?)
      and note the partition headroom in `CATALOG.md` §6.
- [ ] **R-9 · Debug serial gates** — wrap `Serial.print` diagnostics behind a `DEBUG`
      flag like the car plan (T-13) so production logs stay clean.
- [ ] **R-10 · Stub availability from car truth (pairs with car T-19/W-10)** — replace
      the hardcoded `isModeAvailable()` (ui_core.cpp: BT/AUTO/2WD1M) with the paired
      car's `CAP=STUB` flag on its `STATE;` lines (cache per car, refreshed each STATE
      cycle). COMING SOON then reflects what the car actually implements — matters as
      the wireless car ships real PATH/OBS/AUTO handlers (car R1 finding W-8/W-10,
      2026-09-14).
      ✅ **UNBLOCKED 2026-09-14 (iii):** car T-19 is IMPLEMENTED — the wireless car
      (v1.3.1-P1c) now emits `STATE;…;CAP=STUB` for PATH/OBS_US/OBS_IR/AUTO and
      `"stub":true` in WS JSON. R-10 is now the remaining half: parse + cache the
      flag here and drive `isModeAvailable()` from it.

## Done

*(nothing yet — first entries land with the R-10 client half or R-3 matrix completion)*
