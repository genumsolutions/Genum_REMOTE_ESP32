Here’s a **short, copy‑paste‑ready storyboard** of all screens with updated properties, timing, and button outputs. You can drop this directly into your README for future reference:

---

## 📺 Screen Flow & Properties

### 1. Greeting Screen
```
+--------------------------------+
|                                |
|        ESP REMOTE              |
|                                |
|       -Press Select-           |
|                                |
+--------------------------------+
```
- **Top Line (Control Panel Bar)**: Not shown yet.  
- **Body Space**: Centered greeting message.  
- **Bottom Line (Control & Status Bar)**: Not active.  
- **Action**: Press **Select** → enters Discovery.

---

### 2. Discovery Screen
```
+--------------------------------+
| Select device (N)     [Home]   |
| > Device_A                     |
|   Device_B                     |
|   Device_C                     |
+--------------------------------+
```
- **Top Line**: Header with device count.  
- **Body Space**: Scrollable list of discovered devices.  
- **Bottom Line**: Not active.  
- **Action**: Joystick navigation, **Select** → Connecting.

---

### 3. Connecting Screen (Timed Delay)
```
+--------------------------------+
|   Connecting to:               |
|                                |
|        Device_A                |
|                                |
+--------------------------------+
```
- **Top Line**: Mode/Speed bar not yet active.  
- **Body Space**: Connection attempt message.  
- **Bottom Line**: Not active.  
- **Timing**: Shows for a few seconds before success/failure.  
- **Note**: The device name always fits inside the box — the big font is used
  when it fits, otherwise a smaller font is picked and the name is clipped as a
  last resort (measured with the actual font, so it never overflows the screen).

---

### 4. Connection Failed Screen
```
+--------------------------------+
|   Connect failed               |
|                                |
|        Device_A                |
|                                |
|   [Retry]        [Back]        |
+--------------------------------+
```
- **Top Line**: Not active.  
- **Body Space**: Failure message + device name.  
- **Bottom Line**: Not active.  
- **Button Outputs**:  
  - **Retry** → attempts reconnect.  
  - **Back** → returns to Discovery.

---

### 5. Connection Success Screen
```
+--------------------------------+
|                                |
|        Connected!              |
|                                |
+--------------------------------+
```
- **Top Line**: Not active.  
- **Body Space**: Success message.  
- **Bottom Line**: Not active.  
- **Action**: Proceeds to Dashboard after short delay.

---

### 6. Dashboard Screen (Common Layout)
```
+--------------------------------+
| Mode: Bluetooth | Speed: 170   |  ← Control Panel Bar
|                                |
|            Forward             |  ← Body Space (mode-specific)
|                                |
|   CONNECTED / READY            |  ← Control & Status Bar (inverted)
+--------------------------------+
```
- **Top Line (Control Panel Bar)**: Mode name + value, separated by vertical line.  
  - Right field shows **Speed** for Bluetooth and other modes.  
  - Right field shows **Steering angle** (Steer) for **2WD1M** (speed has no use
    there). See section 6b below.  
- **Body Space**: Mode‑specific telemetry or direction.  
- **Bottom Line (Control & Status Bar)**: Inverted text, centered, dynamically scaled.  
- **Top Bar Navigation** (after Select to enter mode-browse):  
  - Left/Right: switch between `Mode` and the right field (Speed or Steer).  
  - Up/Down on `Mode`: cycle through modes.  
  - Up/Down on right field: adjust value in 5-unit steps (only while the field
    is highlighted — in 2WD1M the right stick Y does nothing to the limit
    outside this browse state).  
  - Select: confirm and send the command.

### 6b. 2WD1M Dashboard
```
+--------------------------------+
| Mode: 2WD1M | Steer: 90        |  ← Control Panel Bar
|                                |
|            Forward             |  ← Body Space (same as Bluetooth mode)
|                                |
|   CONNECTED / READY            |  ← Control & Status Bar (inverted)
+--------------------------------+
```
- **Top Line**: Mode + **Steering limit** (Steer) instead of Speed. The top bar
  always shows the LIMIT (max angle the remote will pass to the car), never the
  live servo angle.  
- **Body Space**: Identical to the Bluetooth dashboard (Forward/Backward/Left/
  Right/Stop based on the current direction).  
- **Steer range**: `0..180`, adjustable in `5°` steps
  (`STEER_MIN=0`, `STEER_MAX=180`, `STEER_STEP=5` in `config.h`).  
- **Setting it (like speed in the other modes)**: the limit is adjusted **only
  while the `Steer` field is highlighted** (top bar navigation in NAV): press
  **Select** to enter the top-bar browser, move Left/Right to the `Steer` field,
  then Up/Down adjusts it in 5° steps, and **Select** confirms and saves it
  (`Steer limit:<n>` status). While driving in 2WD1M the right stick Y does
   **not** change the limit — this matches the speed field in BT mode exactly.
- **Meaning**: it is the **maximum allowable steering angle**. While driving, the
  right joystick left/right steers the servo up to `±Steer` around center (90). Default
  `90` = full lock-to-lock range (for drifting); a smaller value narrows steering.  
- **Changing the limit never moves the servo** — the servo only moves from the
  joystick while driving (and is clamped to the limit).  
- Select on Steer only records the limit (status `Steer limit:<n>`) and persists
  it; no `SERVO` command is sent on confirm.

---

### 7. Auto Dashboard (Telemetry Example)
```
+--------------------------------+
| Mode: AUTO  | Speed: 10        |
|                                |
|   [Angle: 12.5°] (inverted)    |
|                                |
|   P:0.20              D:0.005  |
|                                |
| OUT:+45%    I:0.002    OFF:1.2 |
|                                |
|   CALIBRATING                  |
+--------------------------------+
```
- **Top Line**: Mode + Speed.  
- **Body Space**:  
  - Row1: Angle (inverted).  
  - Row2: P & D evenly spaced.  
  - Row3: OUT, I, OFF evenly spaced.  
- **Bottom Line**: Inverted status bar.  

---

### 8. Reconnect Prompt
```
+--------------------------------+
|   Disconnected. Retry?         |
|                                |
|   [Retry]        [Cancel]      |
+--------------------------------+
```
- **Top Line**: Not active.  
- **Body Space**: Prompt message.  
- **Bottom Line**: Not active.  
- **Button Outputs**:  
  - **Retry** → reconnect attempt.  
  - **Cancel** → return to Discovery.

---

### 9. Coming Soon Screen
```
+--------------------------------+
| Mode: MODE  | Speed: 0         |
|                                |
|        COMING SOON...          |
|                                |
|   WAITING                      |
+--------------------------------+
```
- **Top Line**: Mode + Speed.  
- **Body Space**: Placeholder message.  
- **Bottom Line**: Inverted status bar.  

---

## 🧩 Common Properties:  After the sucessful connections the dashboard has following parts.
- **Top Line (Control Panel Bar)**: Always shows `<Mode> | <value>` with vertical separator.
  - `<value>` = **Speed** (100..255, 5-unit steps) for Bluetooth and other modes.
  - `<value>` = **Max steering limit** (0..180, 5° steps) for 2WD1M — setting it never moves the servo.
- **Bottom Line (Control & Status Bar)**: Always inverted, centered, dynamically scaled text.  
- **Body Space**: Varies by mode (Greeting, Discovery, Connecting, Dashboard, Auto Telemetry, Reconnect, Coming Soon).  
- The 2WD1M body is identical to the Bluetooth body; only the top-bar right field differs (Steer limit instead of Speed).

---

👉 This is now a **complete storyboard with defined properties and button outputs**.