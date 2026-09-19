# NEXT SESSION — Genum_REMOTE_ESP32 (R-21: balance telemetry fix; R-20/R-20b shipped 2026-09-19)

**Current state:** v1.6.5 pushed (`5d2b1f4` fix + `660ed92` docs; R-20 feat was
`bdb0d4f`). R-21 (balance telemetry, UNCOMPILED in this tree — see item 1). Tree
clean, `main` == origin.

## Open items

1. 🔜 **R-21 — balance-bot AUTO telemetry fix (remote-side fault; car correct):**
   - `Genum_REMOTE_ESP32.ino` calibration adjust now clamps `calibOut` 0..100 and
     `calibOff` -90..90 (was ±10000 → already-saved OFF>90 stayed in NVS and the
     AUTO dashboard showed it as the car echoed the clamped 90 = the ">9000 /
     out of sync" symptom).
   - `ui_core.cpp` `uiSaveCalibrationAndSend`: same clamps + sends `OFF:%+.2f`
     (was `OFF:%d`, so `+0.75°` rounded to 0/1 on the car round-trip).
   - `state.cpp` `loadPersistentState`: clamps `lastOut`/`lastOff`/`calibOut`/
     `calibOff` on boot — repairs previously-persisted bad values.
   - `ui_autonomous.cpp` `drawAutoDashboard`: `offBuf` = `OFF:%.1f` (dropped the
     invalid `\xB0` byte + 2nd decimal) so the wide-OFF truncation cascade no
     longer strips OUT down to "OUT:" — full `OUT:nnn` value now always renders.
   - ⏳ **OWNER: compile + OTA** (candidate v1.6.6).
2. ⏳ **OWNER: compile v1.6.5** (arduino-cli not on the dev machine — R-20/R-20b
   figures PENDING). Expected delta vs v1.6.3 (1,753,399 B / 89% min_spiffs):
   small (editor handoff branch + speed-step block); 89% still fits but verify.
3. ⏳ **OWNER: OTA upload + verify** (flash procedure = round-10 §6, OTA only):
   - Top-right slot = SPEED in ALL modes; NAV left/right = MODE ↔ SPEED; U/D
     edits the highlighted field; SEL commits + persists.
   - While driving 2WD1M: right-stick Y steps speed (±5, 150 ms repeat,
     dual-joystick builds only — `#ifdef JOY2_X_PIN`).
   - Fixed-speed drive: left stick = direction at `speedValue`; NO proportional
     ramp; release = `SPD0`.
   - **SW editor:** press = trip overlay; **keep holding ≥600 ms = two-field
     editor** ("> Trim" / "Steer"); L/R switch field, U/D edit (trim ±1,
     steer ±5), SEL sends `TRIM<n>` + `STEER<n>`, BACK exits.
   - Car-truth mirror: STATE `;STEER=` updates `steerValue` + persists
     (suppressed while the editor is open).
4. 🔜 **FIN-36:** version-defining commit for `v1.6.5` = `5d2b1f4` (same audit
   note as the car re: feat-vs-fix target — decide at audit time).
5. 🔜 **RELEASE-NOTES-DRAFT.md** (guide/, FIN-35) still describes v1.6.3 —
   refresh to v1.6.5 with the R-20/R-20b bullets when the device gate passes.

## Do-not-regress

- The press→hold handoff (trip overlay → editor) is what makes the editor
  reachable — do not "simplify" it back to press-only dispatch.
- Emitter gates (`processDriveForCurrentMode` + the DRIVE/NAV blocks) must all
  exclude `trimEditorActive || tripOverlayActive` — overlay tokens must never
  compete with the SPD/SERVO flood on the car link.
- `TOP_STEER` enum value is kept ONLY as a legacy placeholder — no NAV branch
  may route to it (the steer limit lives in the SW editor, never the top bar).
