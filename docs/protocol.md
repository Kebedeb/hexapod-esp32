# Robot <-> remote protocol

This is the text protocol between the remote and the robot. It was derived from
`legacy/robot_py/esp_parse_update.py`, `legacy/robot_py/esp_context.py` and
`legacy/remote_py/sender.py`; the numeric examples come from running the legacy parser on a PC.

- **Legacy** is what the MicroPython firmware does today.
- **New** is what `PLAN.md` specifies for the C++ port. The parser arrives in Phase 2 and ESP-NOW in Phase 3.

The strings live in one place in code: `lib/protocol/protocol.h`.

## 1. Transport and format

| Item | Value |
|---|---|
| Radio | ESP-NOW, 250 bytes maximum per message, one direction only (remote → robot) |
| Other inputs | Legacy: BLE UART service with the same text. New: USB Serial lines at 115200 (BLE comes after v1.0) |
| Addressing | The remote has the robot's Wi-Fi STA MAC hard-coded. The robot prints its MAC at boot |
| Delivery | Legacy remote sends without waiting for an ACK, so a message can be lost silently |
| Message | One or more `key:value` pairs joined with `;`. A trailing `;` is allowed |
| Case | Keys and values are case-sensitive |
| Spaces | Not trimmed inside a message. Don't send any |

```
gait:WALK
gait:WALK;speed:50;J_XY:30|-80
```

Pairs are applied left to right, so `J_mode:tilt;J_XY:0|50` uses tilt for that `J_XY`.

## 2. Keys

"Range" is what the **new** parser allows: values outside it are clamped, and the clamp is reported so it can be logged. Legacy has no limits and stores whatever arrives.

| Key | Type | Range | Default | Effect on the robot |
|---|---|---|---|---|
| `gait` | enum | `STOP` `WALK` `CE` `LEG` `ROLL` `wavl` `wavr` | `STOP` | Selects the active gait (section 3) |
| `J_mode` | enum | `steer` `sides` `shift` `tilt` | `steer` | Selects how later `J_XY` messages are used (section 4). Moves nothing by itself |
| `J_XY` | int`\|`int | −100..100 each (radius clamped to 100) | none | Joystick position, x right and y forward. Sets several fields at once (section 4). Not stored |
| `speed` | int, % | 0..100 | 0 | Walking speed. 0 means stand and follow the target smoothly. 1 → 10 substeps per frame, 100 → 1 substep |
| `turn_angle` | number, deg | −30..30 (joystick gives −10..10) | 0 | Turn per step in WALK |
| `dx`, `dy` | number, mm | −60..60 (joystick gives −45..45) | 0 | WALK: stride at speed > 0, body shift at speed 0 |
| `rx`, `ry` | number, slope in % | −50..50 (joystick gives −35..35) | 0 | Body tilt. Foot z changes by `rx/100` per mm of x and `ry/100` per mm of y |
| `rz` | number, deg | −30..30 | 0 | Body yaw: rotates all foot positions. The remote never sends it |
| `spread` | int, mm | 70..140 (remote sends 85..110) | 115 | Foot distance from the body center |
| `height` | int, mm | 60..160 (remote sends 80..150) | 120 | Body height above the feet |
| `raise` | int, mm | 0..90 (remote sends 40..80) | 55 | How high a foot lifts in a step |
| `ce_value` | int, % | 0..100 | 100 | CE only. 0 = collapsed (femur 94°, tibia −113°), 100 = expanded (femur 0°, tibia 0°), linear between. Coxa stays at 0°. **New:** the collapsed pose is also limited to the mechanical limits measured in Phase 1 |
| `espi` | int, ms | 20..500 | 90 | Duration of one interpolation substep |
| `servoi` | int, ms | – | 150 | **Legacy:** move time sent to the USC-1 controller (`T150`). **New:** accepted and ignored |
| `leg_num` | int | 0..5 | 0 | LEG only: which leg to move |
| `coxa` | int, deg | −29..29 (IK limit) | 0 | LEG only: joint angle |
| `femur` | int, deg | −70..90 (IK limit) | 0 | LEG only: joint angle |
| `tibia` | int, deg | −90..36 (IK limit) | 0 | LEG only: joint angle |

Notes:

- Legacy also accepts and stores `J_x` and `J_y`, but nothing reads them. They're dropped in the new firmware.
- `motion_smooth_rate` isn't a key. It's changed as a side effect of `shift` and `tilt`.

## 3. Gaits

| Value | What it does |
|---|---|
| `STOP` | Holds the current pose. This is the gait at power-on |
| `WALK` | Tripod gait. At speed 0 it stands, and applies body shift and tilt |
| `CE` | Collapse/expand, controlled by `ce_value` |
| `LEG` | Moves one leg using `leg_num`, `coxa`, `femur`, `tibia` |
| `ROLL` | **Legacy:** crashes the gait thread, because it reads two keys that don't exist. **New:** not ported; treated as `STOP` and logged |
| `wavl` | Waves leg 4, then switches itself to `WALK` |
| `wavr` | Waves leg 5, then switches itself to `WALK` |

The waves ignore `spread` and `height`: they use a fixed 115 mm and 120 mm, with a fixed body shift and tilt.

## 4. `J_XY` joystick modes

### Step 1: polar conversion

```
radius = min(round(sqrt(x² + y²)), 100)
theta  = atan2(y, x)                       legacy: rounded to a whole radian
                                           new:    not rounded
X = round(radius · cos(theta))
Y = round(radius · sin(theta))
```

### Step 2: the mode formulas

A dash means the field **keeps its previous value**.

| Mode | `dx` | `dy` | `rx` | `ry` | `speed` | `turn_angle` | `motion_smooth_rate` |
|---|---|---|---|---|---|---|---|
| `steer` | 0 | Y · 0.45 | – | – | radius | round(X · 0.10) | – |
| `sides` | X · 0.45 | Y · 0.45 | – | – | radius | 0 | – |
| `shift` | X · 0.45 | Y · 0.45 | – | – | 0 | 0 | 0.35 |
| `tilt` | – | – | X · 0.35 | Y · 0.35 | 0 | 0 | 0.55 |

### Leaving a mode

**New:** leaving `tilt` sets `rx` and `ry` to 0, and leaving `shift` sets `dx` and `dy` to 0. Legacy keeps the old values, so the robot could walk tilted.

### What the legacy rounding does

Legacy has only 7 possible directions, so a straight push isn't straight:

| Sent | Mode | Legacy result | New result |
|---|---|---|---|
| `J_XY:0\|88` (full forward) | `steer` | dy 36.0, turn **−4** | dy 39.6, turn 0 |
| `J_XY:0\|88` | `sides` | dx **−16.65**, dy 36.0 | dx 0, dy 39.6 |
| `J_XY:-100\|0` (full left) | `sides` | dx −44.55, dy **6.3** | dx −45.0, dy 0 |
| `J_XY:100\|0` (full right) | `sides` | dx 45.0, dy 0 | same |

## 5. What the legacy remote sends

Every send is followed by a 50 ms pause. "+50" marks an extra pause in the code.

### Startup

The remote waits 2 s (`boot.py`), then sends:

1. `gait:WALK` (+50)
2. `J_mode:steer`
3. `J_XY:x|y`, continuously from then on

These are sent **once**. If the robot isn't listening yet, it stays in `STOP` until a button that sends a gait is pressed.

### Joystick

- Sent on every pass of the main loop: about every 50 ms while the value is changing, and about every 150 ms (~6.7 Hz) while it isn't.
- x is `map(raw, 110, 3650, -100, 100)` and y is `map(raw, -250, 4195, 100, -100)`, truncated to integers. Values with magnitude below 4 become 0.
- The output isn't clamped. With a 0..4095 ADC, x covers −106..125 and y covers −95..88. The robot's radius clamp handles the overshoot.

**New:** a fixed 10 Hz, whether or not the value changed. It doubles as the link heartbeat.

### Buttons

Each toggle advances **before** it sends, so the first press gives the second entry of its list.

| Button | GPIO | Press | Messages, in order |
|---|---|---|---|
| b0 (stick click) | 32 | 1st, 3rd, … (collapse) | `gait:CE`, `ce_value:5` |
| | | 2nd, 4th, … (expand) | `ce_value:100`, `gait:WALK` |
| b1 | 14 | 1st, 3rd, … | `J_mode:shift` |
| | | 2nd, 4th, … | `J_mode:tilt` |
| b2 | 27 | every | `gait:wavr` |
| b3 | 26 | every | `gait:wavl` |
| b4 | 25 | 1st, 3rd, … | `J_mode:sides`, `gait:WALK` |
| | | 2nd, 4th, … | `J_mode:steer`, `gait:WALK` |
| b5 | 33 | 1st, 4th, … (standard) | `gait:WALK` (+50), `height:120` (+50), `raise:55` (+50), `spread:110` |
| | | 2nd, 5th, … (high) | `gait:WALK` (+50), `height:150` (+50), `raise:80` (+50), `spread:85` |
| | | 3rd, 6th, … (low) | `gait:WALK` (+50), `height:80` (+50), `raise:40` (+50), `spread:105` |

- A held button repeats its action on every loop pass. The code has a debounce constant but never uses it.
- The remote doesn't know the robot's state. If the robot restarts, the toggles can be out of step with it.
- "Standard" sends spread 110, while the robot's power-on default is 115.

## 6. Legacy quirks and what changes

Numbers match `PLAN.md` section 10.

| # | Legacy | New |
|---|---|---|
| 1 | List aliasing turned the walk interpolation into a compounding approach | True timed interpolation; `espi` and speed get retuned on the robot |
| 2 | `frame == 0 \| frame == 2` precedence bug: only frame 2 (and, for the second test, frame 3) matched | The intended logic, both frames of each pair |
| 3 | Joystick angle rounded to whole radians, 7 directions | Continuous angle |
| 4 | Negative and decimal values were stored as strings. A decimal such as `height:12.5` then crashed the thread that used it | Typed parsing. Negatives and decimals are valid; junk is rejected |
| 5 | CE and ROLL snapped angles instantly | CE is interpolated; ROLL is removed |
| 6 | No link-loss handling for ESP-NOW: the last command keeps running | Failsafe, see #12 |
| 7 | Busy loops in the gaits | State machines with ticks |
| 8 | Buttons re-trigger while held | Edge-detected, with 30 ms debounce |
| 9 | Servo smoothing done by the USC-1 (`T150`) | Done in `motion_task` |
| 10 | `rx`/`ry` stay set after leaving tilt, and `dx`/`dy` after leaving shift | Reset when leaving that mode |
| 11 | No range checks | Clamped to the ranges in section 2 |
| 12 | Link loss ignored | Failsafe: no message for 500 ms sets `speed`, `dx`, `dy` and `turn_angle` to 0. Gait, height, spread and tilt stay. The next message resumes control, with no need to resend the gait |

**Collapse starts by expanding.** b0 sends `gait:CE` before `ce_value:5`, so CE first heads for the old value of 100. In the new firmware CE is interpolated, and a new `ce_value` mid-move simply changes the target.

## 7. Sending decimals

`buildFloatMessage()` writes two decimals (`dx:12.50`). Use it only with the new robot firmware: the legacy robot crashes on decimals (quirk 4).
