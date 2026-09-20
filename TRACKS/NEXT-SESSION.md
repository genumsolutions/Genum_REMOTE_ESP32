# NEXT SESSION — Genum_REMOTE_ESP32 (R-21 pushed + 2WD1M editor fixes, wind v1.6.6; R-20/R-20b shipped)

**Current state:** **v1.6.6** in `config.h` — R-21 balance fix `90735ea` + docs `748a256` +
FW_VERSION bump `ff02bb8`, pushed; **2WD1M editor fixes (R-21b, owner-reported 2026-09-19)
UNCOMMITTED/UNCOMPILED — see item 6** (`main` == origin, working tree dirty). R-20 `bdb0d4f`,
R-20b `5d2b1f4` already in. **No firmware compiled in this tree** (no arduino-cli — see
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
   - ⏳ **OWNER: OTA** (v1.6.6 — compile CI-verified 2026-09-20: 1,753,183 B / 89%
     min_spiffs / 73,036 B RAM, 0 errors, run 35521040547).
2. ✅ **COMPILE (covered v1.6.6) — CI-verified 2026-09-20** (run 35521040547, after the
   sketch-paths workflow fix; R-20 {`bdb0d4f`} / R-20b {`5d2b1f4`} / R-21
   {`90735ea`+`ff02bb8`} + R-21b all in the one pushed build): **1,753,183 B (89%
   min_spiffs) / RAM 73,036 B (22%) — 0 errors.** 89% still fits; figure recorded in
   TODO.md R-20 + CATALOG.md + release notes.
3. ⏳ **OWNER: OTA upload + verify** (flash procedure = round-10 §6, OTA only):
   - Top-right slot = SPEED in ALL modes; NAV left/right = MODE ↔ SPEED; U/D
     edits the highlighted field; SEL commits + persists.
   - While driving 2WD1M: right-stick Y steps speed (±5, 150 ms repeat,
     dual-joystick builds only — `#ifdef JOY2_X_PIN`).
   - Fixed-speed drive: left stick = direction at `speedValue`; NO proportional
     ramp; release = `SPD0`.
   - **SW editor:** **hold ≥600 ms opens the two-field editor directly**
     ("> Trim" / "Steer"); **U/D on the left stick switch the field** (up → Trim,
     down → Steer; was its left/right), right-stick U/D (or left-stick L/R on
     single-stick builds) edits (trim ±1, steer ±5), SEL sends `TRIM<n>` +
     `STEER<n>`, BACK exits. The old trip-overlay preview is GONE.
   - Car-truth mirror: STATE `;STEER=` updates `steerValue` + persists
     (suppressed while the editor is open).
4. 🔜 **FIN-36:** version-defining commit for `v1.6.6` = `ff02bb8` (the config.h
    bump; same feat-vs-fix debate as the car — decided 2026-09-19 in the guide
    audit: bump commit wins. Tag NOT created until after the device gate).
5. ✅ **RELEASE-NOTES-DRAFT.md** (guide/, FIN-35) refreshed to **v1.6.6** with the
   R-20/R-20b/R-21 bullets (2026-09-19). Compile figures still PENDING — refresh
   the build line after the OWNER compile.
6. 🔜 **R-21b — 2WD1M editor page fixes (owner-reported 2026-09-19; UNCOMPILED):**
   - **Overflow:** `draw2wd1mOverlays` (ui_misc.cpp) drew 4 rows at fixed baselines
     `bodyY+14/28/42/52`; the last guide row's glyphs ran past the 128x64 bottom /
     into the reserved 54..64 status band. Now: guide rows REMOVED + the two data
     rows are bottom-anchored inside the body band (`reservedBottom`,
     `usableTop/Bottom`, 2 bands) — nothing overflows.
   - **Flash:** the SW press edge armed the "Trip/Max steer" readout overlay, so a
     hold rendered it for ~600 ms before the editor. The trip overlay page +
     press-edge arming are GONE; hold ≥600 ms opens the editor DIRECTLY.
   - **Guide text:** the "L/R field  U/D edit" / "SEL=send  BACK=exit" rows are
     removed from the editor (2 clean data rows remain).
   - **Axis:** editor field switch moved from the left stick's LEFT/RIGHT to its
     UP/DOWN (`joy1NavUp/joy1NavDown`: up → Trim, down → Steer). EDIT stick stays
     U/D on dual-stick builds (`navUp/navDown`); on single-stick builds it falls
     back to the freed L/R axis. `tripOverlayActive` state + guards removed.
   - ⏳ **OWNER: OTA** (rides on v1.6.6, no bump; compile already CI-verified).

## Do-not-regress

- The hold→editor handoff is what makes the editor reachable — do not
  "simplify" it back to press-only dispatch. (R-21 removed the intermediate
  trip-overlay preview; the hold MUST still open the editor directly.)
- Emitter gates (`processDriveForCurrentMode` + the DRIVE/NAV blocks) must all
  exclude `trimEditorActive` — editor tokens must never compete with the
  SPD/SERVO flood on the car link.
- `TOP_STEER` enum value is kept ONLY as a legacy placeholder — no NAV branch
  may route to it (the steer limit lives in the SW editor, never the top bar).
