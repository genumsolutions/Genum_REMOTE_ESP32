# NEXT SESSION — Genum_REMOTE_ESP32 (R-21 pushed v1.6.6; R-20/R-20b shipped 2026-09-19)

**Current state:** **v1.6.6** in `config.h` — R-21 fix `90735ea` + docs `748a256` +
FW_VERSION bump `ff02bb8`, all pushed (`main` == origin, tree clean). R-20 `bdb0d4f`,
R-20b `5d2b1f4` already in. **Still UNCOMPILED in this tree** (no arduino-cli — see
item 1).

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
   - `config.h` `FW_VERSION` bumped to `"1.6.6"` (`ff02bb8`).
   - ⏳ **OWNER: compile + OTA** (v1.6.6 — uncompiled in this tree).
2. ⏳ **COMPILE (covers v1.6.6)** — R-20 {`bdb0d4f`} / R-20b {`5d2b1f4`} / R-21
   {`90735ea`+`ff02bb8`} figures ALL PENDING (arduino-cli not on the dev machine).
   Expected delta vs v1.6.3 (1,753,399 B / 89% min_spiffs): small (editor handoff
   branch + speed-step block + telemetry tweaks); 89% still fits but verify.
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
4. 🔜 **FIN-36:** version-defining commit for `v1.6.6` = `ff02bb8` (the config.h
    bump; same feat-vs-fix debate as the car — decided 2026-09-19 in the guide
    audit: bump commit wins. Tag NOT created until after the device gate).
5. ✅ **RELEASE-NOTES-DRAFT.md** (guide/, FIN-35) refreshed to **v1.6.6** with the
   R-20/R-20b/R-21 bullets (2026-09-19). Compile figures still PENDING — refresh
   the build line after the OWNER compile.

## Do-not-regress

- The press→hold handoff (trip overlay → editor) is what makes the editor
  reachable — do not "simplify" it back to press-only dispatch.
- Emitter gates (`processDriveForCurrentMode` + the DRIVE/NAV blocks) must all
  exclude `trimEditorActive || tripOverlayActive` — overlay tokens must never
  compete with the SPD/SERVO flood on the car link.
- `TOP_STEER` enum value is kept ONLY as a legacy placeholder — no NAV branch
  may route to it (the steer limit lives in the SW editor, never the top bar).
