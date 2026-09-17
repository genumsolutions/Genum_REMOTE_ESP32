# Genum_REMOTE_ESP32 — ESP32 Remote Controller

ESP32-based Bluetooth (SPP master) remote controller for the GENUM car fleet
(2WD1M, self-balancing, and the wireless car). It was designed for a car with
one BO/brushed drive motor + one steering servo; when paired with the
differential self-balancing car in this workspace, the 2WD1M mode's signed
`SPD<±255>` and `SERVO<0..180>` commands map to forward/backward + left/right
tank steering. It features two joysticks, an SH1106 128x64 I2C OLED (U8g2),
mode switching, joystick calibration, telemetry parsing, and a small
coalescing command queue with safe-stop on disconnect or stale telemetry.

## Requirements (metadata)

- 2 analog joysticks: left = drive; right = steering (X) in non-2WD1M modes /
  steering-limit + nav input in 2WD1M mode.
- 2 buttons (Select, Back) + joystick click (auto-mode calibration).
- 1.3" OLED SH1106 128x64 I2C (U8g2); full UI: greeting, discovery,
  connecting, dashboard with mode preview, reconnect prompt, tuning screens.
- Speed range 100..255 in 5-unit steps (`SPD<n>` no-colon format), adjusted
  only in NAV mode while the Speed field is highlighted — never live while
  driving (see Control Mapping).
- 2WD1M mode: left stick = BO motor (F/B), right stick X = servo steering
  clamped to the configured limit; steering limit 0..180 in 5° steps is set in
  NAV via right-stick up/down and saved with Select (never moves the servo).
- Safe stop on disconnect/stale telemetry; fast silent auto-reconnect to the
  last known device before showing the retry prompt.
- Persistent EEPROM state (speed, steering limit, mode, joystick calibration),
  Bluetooth pair PIN `"1234"`.

## Build Metadata

| Item        | Value                                                      |
|-------------|------------------------------------------------------------|
| Board       | ESP32 Dev Module (`esp32:esp32:esp32`, Arduino core 3.3.11)|
| Partition   | `PartitionScheme=min_spiffs` — 1.9 MB APP x2 OTA slots + 128 KB SPIFFS |
| Language    | Arduino C++ (sketch + `.h`/`.cpp` modules)                 |
| Libraries   | U8g2 (SH1106 OLED); BluetoothSerial + WiFi + ArduinoOTA + Preferences (ESP32 core) |
| Last build  | 1,752,091 B flash (89%), 73,004 B RAM (22%) — compiles clean (v1.6.1 round-13, R-38 web-mode telemetry typography) |
| Build tool  | `arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=min_spiffs"` |
| First flash | USB once (`arduino-cli upload ... --port COMx` at 115200); every later update is OTA |

## Changelog

### 2026-09-17 — round-13 (v1.6.1, R-38)

> Run sheet: `guide/DEVICE-ROUND-13-2026-09-17.md`. Owner request: the webserver-mode
> telemetry data font must be **standard, fit the available space, and be consistent +
> unified in size/style**. Display-only change — no protocol change, no drive-path
> change, no failsafe change (R-1/R-8/R-9/R-10/R-11/R-13 hold). Delivered via **OTA**
> (USB retired at round-10).

- **R-38 · web-mode telemetry typography unified:** the ESP_SER (webserver-mode)
  dashboard's SSID / AP / IP rows — which used to auto-switch between 6x10 and 5x8
  per line (long names shrank, short names stayed big) — now render through ONE
  standard helper (`drawWebDataRow()`: **FONT_TINY 5x8**, fixed **9 px row rhythm**,
  `"Label: value"` style). The ESP_CLI (client) frame uses the exact same font +
  rhythm for its SSID/AP/IP rows; its role header just pushes those rows down one
  row. Every webserver-mode telemetry line sits fully inside the body (y 14..54) —
  last baseline 44 (server) / 51 (client), none under the bottom status bar.
  `clipToWidth()` remains only as a last-resort safety net, never the font-switcher.
  Build: **1,752,091 B (89%) / RAM 73,004 B (22%)**.

### 2026-09-17 — round-10 (v1.6.0, R-37 OTA)

> Run sheet: `guide/DEVICE-ROUND-10-2026-09-17.md`. **The cable is retired.** From this
> build onward the remote runs an always-on Wi-Fi softAP + ArduinoOTA listener, so every
> future firmware update is delivered over the air (see [Flash via OTA](#flash-via-ota)).
> No protocol change, no failsafe change — R-1/R-8/R-9/R-10/R-11 hold.

- **R-37 · always-on OTA support:** `WiFi.h` + `ArduinoOTA.h` added; `initOta()`
  (`Genum_REMOTE_ESP32.ino`) starts softAP **`ESP32_Remote_OTA`** (open AP, upload
  password `OTA_PASSWORD`, hostname `esp32-remote`, port 3232) in `setup()`;
  `ArduinoOTA.handle()` runs every `loop()`. Partition scheme switched **default →
  `min_spiffs`** (1.9 MB app × 2 OTA slots + 128 KB SPIFFS; was 1.2 MB × 2 + 1.5 MB
  SPIFFS) — the remote never used SPIFFS, and NVS stays at fixed offset `0x9000`, so
  **all settings survive the partition change** (calibration, speed/steer/mode, R-36
  saved-networks cache). OTA `onStart` issues the standard safe-stop
  `safeStopAndClearQueue()` (SPD0 + SERVO90 + queue clear) so wheels can't move mid-flash
  (FAILSAFE R-1). Build grew to **1,752,323 B (89%) / RAM 73,004 B (22%)** — the first
  flash (the only cable flash) was done at COM8/115200, hash-verified.

> Run sheet: `guide/DEVICE-ROUND-9-2026-09-17.md`. Pairs with wireless v1.7.5 (T-66:
> the car now leads its `NETW;` list with its OWN protected `WirelessCar_Wifi` — the
> remote cache must hold 7 names, not 6). No protocol change, no failsafe change
> (R-1/R-8/R-9/R-10/R-11 hold).

- **R-36 · saved-networks capacity + load hardening:** `NETW_MAX_SAVED` **6 → 7**
  (`state.h`) so the menu shows the car's own reserved network plus up to 6 user
  routers without wrap or overflow; the saved-networks menu UI is count-driven, so no
  hardcoded 6. `loadSavedNetworks()` (`state.cpp`) now guards every NVS host — an
  empty / too-long (≥ `NETW_NAME_LEN`) / failed `getString()` read trims the key
  instead of silently truncating a stray name into the menu, keeping the first-gap
  boundary honest (no wrap on a malformed NETW load). Selecting the own network from
  the menu sends `ROUTERS;USE;<name>` → the car reverts to its default (T-66).

### 2026-09-17 — device-round-8 (v1.5.3, R-35)

> Run sheet: `guide/DEVICE-ROUND-8-2026-09-17.md`. No protocol change, no failsafe
> change (R-1/R-8/R-9/R-11 hold).

- **R-35 · joystick SW is per-mode:** the left-joystick SW edge (`Genum_REMOTE_ESP32.ino`)
  no longer keys off `wifiLinked`. It now routes by the current mode — `MODE_ESP_SER` →
  the saved-networks menu; `modeIndex == autoIdx || inputMode == INPUT_AUTO` → the PID
  calibration toggle; any other mode → nothing. The saved-networks menu is therefore only
  reachable in webserver mode, and AUTO calibration no longer requires a WiFi link. Entry
  points (`uiEnterNetworkMenu`, `uiEnterCalibration`) are unchanged — only the routing
  between them changed; the network menu still emits only `ROUTERS;USE;<ssid>` (R-10).

### 2026-09-17 — device-round-7 (v1.5.2, R-34)

> Run sheet: `guide/DEVICE-ROUND-7-2026-09-17.md`. No protocol change, no failsafe
> change (R-1/R-8/R-9 hold).

- **R-34 · gate the 2WD1M analog emitter behind the driving UI:** `processDriveForCurrentMode()`
  (comms.cpp) was called **unconditionally** every loop — in NAV, AUTO, the return-confirmation
  overlay, and the saved-router (network) menu, it kept streaming `SPD<SERVO>` to 2WD1M at
  `DRIVE_RESEND_MS` intervals. Even with its own resend throttle, opening the network menu while
  a 2WD1M car was paired meant a continuous one-way SPD/SERVO flood saturating the car's BT RX;
  a mode token sent at the same moment got dropped and `serviceModeChange()`'s R-33 retries made
  the change feel 0.6–2.5 s late. The call is now gated on
  `uiIsDashboard() && inputMode == INPUT_DRIVE && !uiIsReturnConfirmationActive() && !uiIsNetworkMenu()`
  — the emitter only runs while the user is actually driving, mirroring the existing line-526
  direction gate. Direction re-send / SPEED-SERVO behavior on the dashboard is unchanged.

### 2026-09-17 — device-round-6 (v1.5.1, R-33)

> Run sheet + failsafe note: `guide/DEVICE-ROUND-6-2026-09-17.md` (FAILSAFE R-1/R-8/R-9
> hold). No protocol change, no drive-path change.

- **R-33 · bounded mode-change window (user-commit-only persistence):** committing a
  mode now calls `beginModeChange(sentIdx, preIdx)`; `serviceModeChange()` (run each
  loop) resends the token up to 3× at 700 ms after a 600 ms lead-in. The mirror in
  `applyRemoteState()` **skips echoes equal to the pre-change index while the window is
  pending** (that stale in-flight `STATE;MODE=` was silently rewriting and persisting
  the old mode) and **adopts + clears** on any changed echo — car truth always wins
  (R-9). If no confirming echo arrives within `MODE_CHANGE_GRACE_MS` (2500 ms), or the
  car replies `UNKNOWN_MODE;ARG=<token>`, `abortModeChange()` reverts to the previous
  mode, saves, and shows "Mode change failed" (NACK keeps the car-stub status). The
  held-token path (R-25) still parks/delivers the token on reconnect; the R-8
  drive-token whitelist is untouched.

### 2026-09-16 — device-round-5 (v1.5.0, R-28..R-32)

> Run sheet + failsafe note: `guide/DEVICE-ROUND-5-2026-09-16.md` (guide F-27/F-28,
> FAILSAFE R-9/R-10). Pairs with the wireless car **v1.7.1** (`ROUTERS;USE` /
> `NETW;` — the saved-networks feature).

- **R-28 · car truth wins after link-up (2WD1M-revert root cause):** `restoreCarMemory()`
  no longer restores `modeIndex`. The stale per-car cached mode (`pM:<mac>`, refreshed
  behind a 1 s debounce) was being re-applied on EVERY Bluetooth connect edge, flipping
  the remote back to 2WD1M while the car stayed put. The car's `STATE;MODE=` (mid-
  `REQ_STATE`) is now the only authority the remote mirrors.
- **R-29 · ESP_CLI shows WORK IN PROGRESS again:** the availability MARK is re-enabled
  for ALL modes in `drawModePreview()` + `drawDashboard()` — ESP_CLI (car CAPS `WIP`)
  renders the bold WORK IN PROGRESS mark instead of the endless fake client frame, and
  `setCarStub()` gained a guard so a binary `CAP=STUB` can never downgrade an
  `AVAIL_WIP` token in a single frame.
- **R-30 · greeting autofit:** the title now cascades FONT_BIG→SMALL→TINY (largest
  that fits) and both lines are vertically centered in the box — full `Esp32 Remote` +
  `-Press Select-`, no more truncation.
- **R-31 · saved-networks cache:** new `NETW;name1;name2;…` SPP branch (after CAPS),
  names cached to NVS (`wifi0..wifi5`, names-only — passwords never leave the car),
  `REQ_NETW` issued alongside `REQ_STATE`.
- **R-32 · left-joystick SW saved-networks menu:** when a WiFi-capable car is linked
  (NETW received), clicking the joystick opens a scrollable 3-row list; Select emits
  `ROUTERS;USE;<ssid>` (a system token — switches the car's router, never drives),
  Back exits, and the SW keeps its AUTO-calibration role when no network car is linked
  (FAILSAFE R-10).

### 2026-09-16 — device-round-4 (v1.4.0, R-26/R-27, unreleased)

- **R-26 · ESP_CLI/ESP_SER never flash a COMING SOON mark:** the availability body
  (`drawAvailMarkBody`) is skipped for web modes in BOTH the preview and the active
  dashboard, so before the car's CAPS table arrives the fallback cannot paint
  `COMING SOON` over the web frame (one-frame flash, owner report round-4). The web
  frame is their status — always rendered instantly. Parked NON-web modes (PATH,
  OBS_*, MAN, AUTO, BLUETOOTH-parked leaves) keep their CAPS-driven
  `COMING SOON` / `WORK IN PROGRESS` marks.
- **R-27 · identity `Esp32 Remote`:** `config.h` FW_NAME `"ESP Remote"` →
  `"Esp32 Remote"` (v1.4.0) — greeting + OLED header + docs now use the round-4
  human set; no code path keys off the string.

### 2026-09-15 — device-round-3 (v1.3.0, R-22..R-25)

- **R-22 · WORK IN PROGRESS / COMING SOON parity:** the OLED mark mirrors the cars'
  fleet cascade — bold `9x18B` → `6x13B` → `5x8`, single-line `WORK IN PROGRESS` /
  `COMING SOON` (no trailing dots), dead-centre in the body, bottom status intact.
  Web modes mark too: marks are driven by the car's reported CAPS rather than
  assumed — a mode that is only WIP in the car (e.g. `ESP_CLI`) shows the mark on
  the remote too, while a live `ESP_SER` keeps its normal live frame (`LIVE` modes
  show no mark even in preview; the preview web path no longer force-skips the mark).
- **R-23 · ESP_SER/ESP_CLI dashboard fit + real data:** every web-mode line stays
  inside the body (14..54) on its own clipped line; long SSID/AP/IP auto-font down
  from `6x10` to `5x8` so a long network name is never silently cut; `IP:` remains
  visible on its own line fed by the car's `IP=` STATE key (T-38 mirror).
- **R-24 · identity + greeting:** top bar title = `FW_NAME` (`ESP Remote`), version
  metadata + vendor moved to the OLED header (`ESP Remote v1.3.0 · Work in progress`
  when WIP) so the human name stays on the greeting line.
- **R-25 · mode-request resilience:** if BT drops between a D-pad tap and the link
  returning, the mode token is held (`pendingModeIdx`) and resent the moment
  `flushSendQueue()` sees the link back — no mode silently lost to the remote.
  Note: the fix deliberately does NOT use the normal send queue, which dequeues
  commands even while disconnected (they'd be dropped); a dedicated one-slot hold
  flushes only when `SerialBT.connected()`.

Compile: **1,141,616 B flash (87%), 47,276 B RAM (14%)** — clean.

- **2026-09-15 — device-round-3 (v1.3.0, R-22..R-25):** parked marks match the cars —
  bold `9x18B` cascade, `COMING SOON` (no trailing dots) and single-line
  `WORK IN PROGRESS`; web modes now mark from car CAPS truth (ESP_CLI = WIP shows the
  mark like the car OLED; LIVE ESP_SER keeps its frame); web-mode dashboards keep
  every line inside the body with SSID/AP/IP auto-font (R-23, fed by the car's
  `IP=`/`SSID=` STATE keys); identity is the folder-derived
  `ESP Remote` v1.3.0 and the greeting renders the human name; `sendModeImmediate()`
  holds a mode token when BT is briefly down and resends it the moment the link returns
  (R-25 — pairs with car T-41; the normal send queue would DEQUEUE-and-drop while
  disconnected). Build **1,141,616 B (87%)** / RAM 47,276 B.

- **2026-09-15 (v2; R-13 — car IP on the ESP_SER dashboard):** `comms.cpp` parses
  the new `IP=` key on STATE lines into `carWifiIp` (v1.5.0 wireless cars announce
  their station IP or the `192.168.4.1` AP fallback); the ESP_SER dashboard's third
  line now shows **`IP: <address>`** (falling back to the old "WiFi: joined router /
  fallback AP" summary for pre-v1.5.0 cars). Build **1,137,572 B (86%)** / RAM 47,276 B.
- **2026-09-15 — v1.2.0 (unreleased, compile PASSED 86%):** fleet **allow-all/mark**
  (owner decision): the remote now accepts **every** token — NAV preview walks all 9
  modes and **Select always confirms** (no refusal); per-car availability truth
  comes from the car's `CAPS;4WD4M:LIVE;…;2WD1M:CS` broadcast (start + on mode
  change) parsed by `applyCapsMap()` into a 3-state per-token cache (fallback:
  legacy live-table when the car omits CAPS; supersedes the v1.1.7 CAP=STUB-only
  read), and the preview frames render **IN PROGRESS / COMING SOON** marks via
  `drawAvailMarkBody`. Build **1,137,496 B (86%)** / RAM 47,244 B.
- **2026-09-14 — R-9/R-8 (rolled into v1.2.0):** `config.h` gains `FW_LOG_LEVEL`
  (default 1) + `FW_LOG(...)` (always-on warnings/errors) and `FW_LOG_VERBOSE(...)`
  (level-2, `#if`-compiled-out so the strings never link). 30 Serial calls swept
  (`hardware.cpp` calibration logs, `comms.cpp` drive trace + connect/recovery
  notices, `.ino` boot banner → verbose; pairing passkey/OK, `SerialBT.begin` fail,
  queue-full, NACK, disconnect/stale warnings stay always-on). Recompiles at
  **1,136,688 B flash (86%)** (−1,224 B); full headroom analysis in
  `TRACKS/CATALOG.md` §6.1 (R-8).
- **2026-09-14 — v1.2.0 (unreleased, compile PASSED 86%):** R-4 **NACK feedback** and
  R-6 **per-car persistent memory** folded into the v1.2.0 batch.
  **R-4 — "Not supported by car":** `parseTelemetryLine()` recognizes the fleet
  NACK reply `NACK;E=UNKNOWN_MODE;ARG=<token>` (tolerates `:` separators); the car
  is marked unavailable (`setCarStub(arg,true)`) and the status bar shows
  `Not supported by car` — so an unsupported mode can never leave a silent half-set
  state. Pairs with the v1.5.0 cars' `setModeFromString()` unknown-branch reply.
  **R-6 — per-car memory:** the remote now remembers each paired car's last
  **speed**, **mode** and **steer limit** independently. `comms.cpp` calls
  `setPairedCarMac()` (last 3 MAC bytes) + `restoreCarMemory()` on every connect;
  value changes persist (1 s debounce) to Preferences ns `remote`, keys
  `pS:XXXXXX`/`pM:XXXXXX`/`pT:XXXXXX`. Old single-slot saves remain as the
  fallback for pre-R-6 pairing (no data loss). Depot doc: TRACKS/TODO.md R-6.
  **R-13/R-15 — 4WD4M rename:** `MODE_NAMES[0]` display → `4WD4M`, `MODE_CMDS[0]`
  wire token → `4WD4M`; `mapTokenToModeIndex()` keeps `"BT"` as a PERMANENT legacy
  alias so pre-v1.5.0 cars' `MODE=BT` STATE lines still mirror (compat matrix:
  INTEGRATION.md §2d X-8). Select guard now checks availability for both spellings.
  **R-12 — ESP_SER WiFi display:** STATE lines may carry `SSID=<name>` and
  `AP=<name>@<ip>` keys — parsed into `wifiSsid`/`wifiAp` (state.cpp/h) and shown on
  the ESP_SER dashboard frame (Wi-Fi: SSID · AP:name@ip), so the owner sees the
  car-hosted web page's network + broadcast id on the remote at a glance.
  **R-14 — metadata:** `config.h` gains `FW_NAME`/`FW_VERSION`/`FW_VENDOR`
  (GENUM SOLUTIONS PVT. LTD.); boot splash now shows `4WD4M REMOTE v1.2.0` +
  vendor line; vendor notice added to this README.
  Device gate: flash with car v1.5.0 in the same session → NAV walk = 4WD4M ↔
  ESP_SER, ESP_SER dashboard shows the car's SSID/AP, splash shows v1.2.0; then
  the mixed-pair matrix (R12-8) — new remote + old car (v1.4.0) must still mirror
  via the BT alias.
- **2026-09-14 — v1.1.7 (unreleased):** R-10 sync with app A-7 — NAV mode preview
  cycles LIVE modes only: car-reported stub modes (`CAP=STUB`) and legacy-unavailable
  tokens are skipped (`previewSkipUnavailable()`, bounded walk), and Select refuses to
  confirm an unavailable preview (belt-and-braces; no token sent). With the wireless
  car v1.4.0 the NAV walk is BT ↔ ESP_SER — identical to the app's mode cycle.
- **2026-09-14 — v1.1.6 (released):** R-5 follow-up — the stale-telemetry warning is
  now STICKY. `TELEM STALE` / `TELEM LOST - STOP` lock the status bar
  (`setStickyStatus()`); routine local `setStatus()`/`clearStatus()` calls are
  suppressed while the lock is held, so a speed edit, menu navigation, or the telemetry
  status mirror can no longer overwrite the warning mid-episode. The lock releases on
  telemetry recovery (`Telem OK`), disconnect, and re-connect; warn→stop escalation
  still wins (more severe message replaces the lesser one).
- **2026-09-14 — v1.1.5 (released):** R-5 — stale-telemetry UX. The driver now SEES
  the link degrade before the failsafe: status bar shows `TELEM STALE` at 5 s
  (TELEMETRY_FRESH_MS, car not yet stopped), then `TELEM LOST - STOP` at 15 s when the
  remote safe-stops the car (REQ_STATE + SPD0 + SERVO90) — loss-of-link is now
  distinguishable from a user stop. Recovery re-arms the flags and confirms `Telem OK`.
  Also fixes a latent spam bug: the 15 s stop used to re-fire every loop iteration
  (~100×/s) until telemetry returned; it is now edge-triggered (once per stale
  episode, re-armed on recovery/disconnect). The warn text could be overwritten by
  local UI actions — resolved in v1.1.6 (sticky lock).
- **2026-09-14 — v1.1.4 (released):** R-10 — COMING SOON now reflects CAR TRUTH.
  The remote parses `;CAP=STUB` on the car's `STATE;` lines, caches it per mode token
  (`carStubMap`, reset on every fresh connect), and `isModeAvailable()` reads the cached
  flag; until a car reports a token (or for cars without CAP support) the legacy
  availability table (BT/AUTO/2WD1M) still applies, so older cars behave exactly as
  before. Pairs with the wireless car v1.4.0 (v): `CAP=STUB` reinstated on its STATE
  lines (registry-sourced, same flag as its WS JSON `"stub":true`). With the wireless
  car v1.4.0 the remote now shows COMING SOON for ESP_SER-deck-claimed modes correctly:
  BT + ESP_SER available; PATH/OBS_US/OBS_IR/MAN/AUTO/ESP_CLI/2WD1M coming soon — and
  AUTO flips to coming-soon on cars that don't implement it (previously shown as
  available by the hardcoded table).
- **2026-09-14 — v1.1.3 (released):** Repo + sketch renamed to the canonical
  **`Genum_REMOTE_ESP32`** (folder/sketch parity; legacy name
  `Remote_V10_0_2___V7_0_3_two_joys__V1.1.1_2WD1M_3_0_0` retired — R-1). The
  old Arduino rule "the `.ino` must keep the folder name" still applies, just
  with the new name. Head-only change: the first line of the `.ino` keeps the
  legacy name as a provenance comment. No firmware behavior change.
  (Repo home: `github.com/genumsolutions/Genum_REMOTE_ESP32`.)
- **2026-08-12 — v1.1.2 (released):** Speed/steer no longer change live while
  driving. Removed `updateSpeedFromJoystick2()` and its deferred-save block:
  the right joystick only edits the highlighted top-bar field in NAV mode
  (Select to enter/confirm). Fixes the right stick changing speed "any time"
  and AUTO/other modes resetting the displayed speed toward 100 (root cause:
  analog drift past the deadzone re-mapped `speedValue` toward `SPEED_MIN` and
  sent `SPD<n>` every loop). AUTO and all other modes now keep the last saved
  speed. NAV-guarded speed mirroring in `applyRemoteState()`/SPD handlers was
  already in place so the car echo can no longer snap back an in-progress edit.
- **2026-08-11 — v1.1.1:** Fixed Bluetooth SPP connect failure (pairing trap):
  `tryConnectAddr()` now connects with `ESP_SPP_SEC_NONE` + `ESP_SPP_ROLE_MASTER`
  matching the car's non-secure SPP server; `initComms()` sets a fixed PIN
  (`esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_FIXED, BT_PAIR_PIN_LEN, BT_PAIR_PIN)`);
  the GAP callback handles `PIN_REQ`/`CFM_REQ`/`KEY_NOTIF`/`AUTH_CMPL` and no
  longer drops auth events. Car side: server keeps `ESP_SPP_SEC_NONE` and sets
  the same PIN via `SerialBT.setPin()`.

## Flash via OTA (v1.6.0+)

From v1.6.0 the remote is flashed **over Wi-Fi — no cable, forever**. The remote
always hosts a small open AP; the BT controller to the cars keeps working while
it is up (ESP32 Wi-Fi + BT coexist), and an OTA update issues a safe-stop the
moment it starts.

**Next-time procedure (exactly):**

1. Power on the remote (or leave it on — the AP is always up).
2. On your computer/phone, join the Wi-Fi network **`ESP32_Remote_OTA`** (open, no
   password). The remote keeps its own IP `192.168.4.1` by default.
3. Upload the new `.bin`:
   - **Arduino IDE 2.x:** the remote appears as a **network port** `esp32-remote`
     (Tools ▸ Port ▸ Network ports). Set *Tools ▸ Partition Scheme ▸ Minimal
     SPIFFS (1.9MB APP with OTA/128KB SPIFFS)*, check *Tools ▸ Enable OTA
     upload*, then Upload as usual.
   - **arduino-cli:** `& arduino-cli upload "E:\...\Genum_REMOTE_ESP32" --fqbn
     "esp32:esp32:esp32:PartitionScheme=min_spiffs" --port "esp32-remote"`
     (or the IP if mDNS isn't resolving).
   - **espota.py fallback:** `python espota.py -i 192.168.4.1 -p 3232 -a <OTA_PASSWORD> -f firmware.bin`
4. The remote reboots into the new build. If anything goes wrong mid-flash, the
   dual-OTA layout falls back to the previously working firmware automatically.

Notes: the AP is open so you can join it; the upload itself is guarded by
`OTA_PASSWORD` (`config.h`). Give the remote ~10 s after power-on before the AP
is served. If you ever brick the OTA path (power loss mid-upload), a **USB**
re-flash always still works — use the first-flash command in Build Metadata.

## Quick Start

Prerequisites:
- Arduino IDE (or PlatformIO) with the **esp32** board package (tested with `esp32:esp32:esp32`).
- Library: **U8g2** (SH1106 OLED). `BluetoothSerial` and `Preferences` ship with the ESP32 core.

Build:
1. Open `Genum_REMOTE_ESP32.ino` in the IDE — **the sketch folder and the
   `.ino` must both be named `Genum_REMOTE_ESP32`** (the Arduino IDE requires
   folder/sketch name parity, and this repo is the canonical home; the legacy
   `Remote_V10_0_2___V7_0_3_two_joys__V1.1.1_2WD1M_3_0_0` name is retired —
   see the 2026-09-14 changelog entry for the rename decision).
2. Verify pin assignments in `config.h` match your wiring.
3. Compile and upload to the ESP32. First flash uses the USB cable:
   ```
   arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=min_spiffs"
   arduino-cli upload   --fqbn "esp32:esp32:esp32:PartitionScheme=min_spiffs,UploadSpeed=115200" --port COMx
   ```
   (Every later flash is OTA — see [Flash via OTA](#flash-via-ota).)

First boot:
- If no stored calibration exists the joysticks auto-calibrate — keep them
  centered until the calibration message disappears.
- Pair the host/car with PIN defined by `BT_PAIR_PIN` (default `"1234"`).

## Hardware and Pin Map (`config.h`)

| Component        | Signal            | Pin | Notes                            |
|------------------|-------------------|-----|----------------------------------|
| Joystick 1       | X (ADC1_CH6)      | 34  | `JOY_X_PIN`                      |
| Joystick 1       | Y (ADC1_CH7)      | 35  | `JOY_Y_PIN`                      |
| Joystick 1       | Push switch       | 25  | `JOY_SW_PIN`, active-low         |
| Back button      | Digital input     | 26  | `BTN_BACK_PIN`, active-low       |
| Select button    | Digital input     | 27  | `BTN_SELECT_PIN`, active-low     |
| Joystick 2 (opt) | X                 | 32  | `JOY2_X_PIN`                     |
| Joystick 2 (opt) | Y                 | 33  | `JOY2_Y_PIN`                     |
| Joystick 2 (opt) | Push switch       | 14  | `JOY2_SW_PIN`, active-low        |
| OLED (SH1106)    | I2C (SCL/SDA)     | 22/21 | default ESP32 I2C pins          |

> All buttons use `INPUT_PULLUP` and are active-low. Joystick 2 is optional:
> define `JOY2_X_PIN` in `config.h` to enable it. Keep `config.h` as the single
> source of truth for pins and timing.

## Control Mapping (2WD1M mode)

- **Left joystick Y** → motor speed: `SPD<value>`, signed `-255..255`
  (positive = forward, negative = reverse).
- **Right joystick X** → servo steering: `SERVO<angle>`, `0..180`, centered on 90.
- The steering is limited to the remote-set **maximum allowable steering angle**
  (`Steer` in the dashboard top bar, `0..180` in 5° steps): the joystick may
  command the servo up to `±Steer` around center 90. Default `90` = full
  lock-to-lock range (for drifting); a smaller value narrows steering.
- Setting the limit works **like speed in the Bluetooth modes**, but it is only
  possible while the **Steer field is highlighted** (top bar navigation): press
  **Select** to enter the top-bar browser, move Left/Right to the `Steer` field,
  then Up/Down adjusts the limit in 5° steps. **Select** confirms and saves it
  (`Steer limit:<n>` status). The top bar always shows the limit, never the
  live servo angle.
- While driving in 2WD1M the right stick Y is **not** used to change the limit —
  the limit only changes in NAV when the field is highlighted, exactly like the
  speed field in the other modes. Steering (right stick X) never moves the
  servo outside the current limit.
- Changing the Steer limit never moves the servo by itself — it is only applied
  while driving (joystick deflected).
- If joystick 2 is not present, joystick 1 X is used for steering.
- The 2WD1M top bar shows **Steer limit** instead of **Speed** (speed has no use
  there); all other modes show Speed `100..255` in 5-unit steps.

## File Structure

```
Genum_REMOTE_ESP32/
├── Genum_REMOTE_ESP32.ino      main loop, input handling, state machine glue
├── config.h                    single source of truth: pins, timing, ranges, queue sizes
├── state.h / state.cpp         shared runtime globals, persistence, applyRemoteState()
├── hardware.h / hardware.cpp   ADC reads, joystick calibration/smoothing, buttons
├── comms.h / comms.cpp         Bluetooth master, discovery, send queue, telemetry parse, safe-stop
├── ui.h                        UI API + layout constants
├── ui_core.cpp                 UI state machine, top bar, greeting, calibration flow
├── ui_connect.cpp              discovery/connecting/failed/success/reconnect screens, uiTick()
├── ui_misc.cpp                 dashboard dispatcher, bottom status bar, mode preview
├── ui_bluetooth.cpp            Bluetooth-mode dashboard
├── ui_autonomous.cpp           Auto-mode dashboard (PID/angle/OUT/OFF + calibration view)
├── TRACKS/                     tracking docs (INDEX/GUIDE/CATALOG/FAILSAFE/TODO)
└── ui.md                       screen storyboard reference
```

## Command Protocol (no-colon format)

Commands sent to the car (newline-terminated):

| Purpose      | Example           | Notes                                   |
|--------------|-------------------|-----------------------------------------|
| Direction    | `F` `B` `L` `R` `S` | non-2WD1M modes                    |
| Speed        | `SPD170` / `SPD-120` | 2WD1M uses signed `-255..255`     |
| Servo        | `SERVO90`         | `0..180`, center 90                     |
| Mode select  | `2WD1M` `BT` `AUTO` ... | tokens from `MODE_CMDS[]`         |
| Calibration  | `CFG;Kp:12.00;Ki:3.000;Kd:1.000;OUT:0;OFF:0` | sent on save        |
| Request state| `REQ_STATE`        | sent on connect / stale telemetry       |

Telemetry received from the car:
- `STATE;MODE=2WD1M;SPD=120;TRIM=0;STATUS=Forward` — authoritative state,
  handled by `applyRemoteState()` (keeps the mode/speed mirror in sync).
- `TEL;Kp:12.30;Ki:0.50;Kd:3.10;OUT:050;OFF:+0.75;ANGLE:+12.34` — live AUTO
  telemetry from the self-balancing car; updates the AUTO dashboard
  (P/D/I, OUT, OFF, Angle) and marks telemetry fresh.
- `SPD<value>` — simple speed feedback (updates display).

## Configuration Constants (`config.h`)

Key macros and current values:

| Macro                     | Value  | Purpose                                  |
|---------------------------|--------|------------------------------------------|
| `BT_PAIR_PIN`             | `"1234"` | Bluetooth pairing PIN                 |
| `DRIVE_RESEND_MS`         | `30`   | minimum resend interval for drive cmds    |
| `QUEUE_INTERVAL_MS`       | `50`   | queue flush cadence                       |
| `CONNECTING_TIMEOUT_MS`   | `5000` | connect attempt timeout (UI)              |
| `CONN_SUCCESS_MS`         | `900`  | "Connected!" display duration             |
| `DISC_INQUIRY_LEN`        | `6`    | discovery inquiry length in 1.28s units (~8s) |
| `AUTO_RECONNECT_TIMEOUT_MS` | `2000` | per-attempt connect window while reconnecting |
| `AUTO_RECONNECT_INTERVAL_MS` | `800` | pause between silent reconnect attempts |
| `AUTO_RECONNECT_MAX_ATTEMPTS` | `4`  | max silent attempts before retry prompt   |
| `DEADZONE` / `DEADZONE2`  | `400`  | joystick deadzone (ADC units)             |
| `CAL_SAMPLES` / `CAL_SAMPLES2` | `60` | calibration samples per axis          |
| `SMOOTH_SAMPLES` / `SMOOTH_SAMPLES2` | `6` | smoothing weight             |
| `DEBOUNCE_MS`             | `200`  | button debounce                           |
| `SELECT_LONG_MS`          | `1500` | long-press threshold for Select           |
| `TELEMETRY_FRESH_MS`      | `5000` | telemetry considered stale after this     |
| `BT_READ_TIMEOUT_MS`      | `200`  | STATE request timeout on connect          |
| `SEND_QUEUE_SIZE`         | `24`   | outgoing command queue size               |
| `SEND_CMD_MAXLEN`         | `32`   | max command length in queue               |
| `SPEED_MIN`/`SPEED_MAX`/`SPEED_STEP` | `100`/`255`/`5` | UI speed range (5-unit steps) |
| `STEER_MIN`/`STEER_MAX`/`STEER_STEP` | `0`/`180`/`5`   | 2WD1M max steering limit range (top bar) |
| `STEER_DEFAULT`          | `90`  | default max steering limit (90 = full range) |
| `STEER_HALF_RANGE`       | `90`  | raw joystick sweep before the limit clamp; 90 = full 0..180 |
| `MAIN_LOOP_MIN_MS`        | `10`   | minimum main-loop iteration time          |

## Persistence (Preferences)

- Joystick calibration: namespace `remote_cfg`, keys `joyX`, `joyY`, `joy2X`, `joy2Y`.
- PID/calibration/UX: namespace `remote`, keys `pidKp`, `pidKi`, `pidKd`,
  `lastOut`, `lastOff`, `calKp`, `calKi`, `calKd`, `calOut`, `calOff`,
  `lastSpeed`, `lastMode`, `lastSteer`.

> Keys are stable on purpose; renaming them breaks backward compatibility.

## Command Queue and Coalescing

- `enqueueBTCommandSafe(cmd, coalesce, highPriority)` adds commands.
- `SPD`/`SERVO`/`STEER` entries are coalesced (latest value replaces a queued
  entry) and throttled by `DRIVE_RESEND_MS` to avoid flooding.
- When the queue is full, the oldest entry is dropped (logged).
- `sendBTLineImmediate()` bypasses the queue — reserved for critical commands
  (safe-stop, connect-time STATE requests).
- On disconnect or stale telemetry, `safeStopAndClearQueue()` clears the queue
  and sends the neutral commands `SPD0` and `SERVO90`.

## Calibration

- First boot with no stored calibration runs `calibrateJoystick()` (collects
  `CAL_SAMPLES`, discards min/max, saves center).
- Startup auto-correct samples 20 readings and adjusts the center if drift
  exceeds 30 ADC units — keep joysticks centered during boot.
- Manual recalibration: enter AUTO mode dashboard, long-press Select to enter
  calibration, navigate with the joystick, Select saves and sends the `CFG;...`
  line.

## Troubleshooting

- Noisy joystick readings: check wiring and ADC1 pins (34/35), raise
  `DEADZONE`/`SMOOTH_SAMPLES`.
- Bluetooth discovery shows nothing: confirm `initComms()` succeeded
  (`SerialBT.begin()`), ensure the car is discoverable.
- Pairing fails: verify the host PIN matches `BT_PAIR_PIN`.
- Car does not stop on disconnect: verify the car handles `SPD0`/`SERVO90`.
- UI sluggish: `delay()` calls exist only in calibration and connect retry
  paths (startup-only by design).

## Coding Standards

- All pins/timing constants live in `config.h`; do not re-define them elsewhere.
- UI modules must not touch pins directly (joystick reads happen in the main
  loop / `hardware.*`).
- Shared buffers written from the GAP callback are `volatile` and copied under
  `noInterrupts()`/`interrupts()` before use.
- Use `safeCopyStr` / `safeCopyStrVolatile` for all string copies.
- Keep `Preferences` keys stable.
- Prefer the public APIs declared in the headers over ad-hoc `extern` statements.
