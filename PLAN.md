# HEXAPOD_ESP32 — Project Plan

> **Single source of truth** for the C++ port of the KULYA hexapod firmware (robot + remote).
> If code and this file disagree, stop and flag it in `report.md` — don't silently pick one.
> Last updated: 2026-12-25

---

## 0. Goal

Port the working MicroPython firmware (robot + remote) to C++ with PlatformIO, adapted to:

- **PCA9685** (16 ch) + **2 servos driven directly by the ESP32**, instead of the old USC-1 24-channel serial servo controller
- **The new horn centering and measured trims** (section 4)
- **The same text protocol** between the remote and the robot, so old and new firmware can be mixed during the transition

Movement logic (IK, gaits, joystick modes) comes from the Python. Known Python bugs are **fixed, not reproduced** (section 10). New features come only after the robot walks.

---

## 1. Workflow

### Roles
| Who | Does |
|---|---|
| **Biruk** | Runs Claude Code, flashes, tests on hardware, reports results, syncs the repo and `report.md` to the planning chat |
| **Planning chat (claude.ai)** | Owns this plan, writes each phase's prompt for Claude Code, reviews `report.md` and diffs, decides on changes |
| **Claude Code** | Implements one phase at a time in the repo, keeps `report.md` and `hw_exp.md` current |

### The loop (one iteration per phase)
1. Planning chat writes the phase prompt.
2. Biruk creates the phase branch named in the prompt.
3. Claude Code implements the phase, makes sure every touched env builds, and updates `report.md` (and `hw_exp.md` if wiring is affected). It **proposes** the commits in `report.md` but never commits or pushes.
4. Biruk commits and pushes using the proposed messages, flashes, runs the hardware checks listed for that phase, and adds the results to the "Hands-on results" section in `report.md`.
5. The repo and `report.md` go back to the planning chat for review. Then either a fix prompt, or the next phase.

### Dev environment
- **Host:** Windows with **WSL2 (Ubuntu)**. The repo lives in the WSL filesystem.
- **Editor and build:** VS Code connected to WSL, with the **PlatformIO extension installed on the WSL side**. Biruk builds, uploads and monitors from the **PlatformIO sidebar** (Project Tasks → env → General / Platform / Advanced), not from a terminal.
- **USB:** the ESP32 reaches WSL through `usbipd-win`. The one-time setup lives in `README.md`. After that, `usbipd attach --wsl --auto-attach` keeps the board attached across resets and replugging.
- **Git:** Biruk uses VS Code's Source Control panel.
- **Claude Code** may use the terminal for its own builds. But every instruction it writes for Biruk (in `report.md` "How to check it", `README.md`, `hw_exp.md`) must be given as **VS Code / PlatformIO sidebar steps**, e.g. "PlatformIO sidebar → robot → General → Upload and Monitor". Terminal commands appear only in the one-time setup section of `README.md`.

### Repo files with a fixed role
| File | Owner | Purpose |
|---|---|---|
| `PLAN.md` | planning chat | This file. Claude Code reads it and doesn't edit it, except to fix typos. It proposes changes in `report.md`. |
| `CLAUDE.md` | planning chat | Standing rules Claude Code loads automatically every session |
| `report.md` | Claude Code (+ Biruk's test results) | Running software report, newest phase at the top (format in section 12). Git-ignored; Biruk sends it to the planning chat directly. |
| `hw_exp.md` | Claude Code | How to wire the hardware, generated from the actual pin and channel constants in code (section 13) |
| `README.md` | Claude Code | Short: what this is, one-time setup, how to flash each environment |

### Git conventions
- **Biruk does all git operations**: creating branches, committing, pushing, merging and tagging. Claude Code never runs `git commit`, `git push`, `git checkout -b`, `git merge` or `git tag`. Read-only commands like `git status`, `git diff` and `git log` are fine.
- The planning chat names the branch in each phase prompt, e.g. `phase-1-power-pca`.
- Claude Code proposes the commit structure in `report.md`: which files go in which commit, with messages in the form `phase N: <what>`.
- `main` holds only phases that passed their hardware checks. Tag each passed phase with `v0.N`.
- `legacy/` is **untracked and git-ignored**. It's reference material only.

---

## 2. System overview

```
┌───────────── REMOTE (ESP32 #2) ─────────────┐         ESP-NOW (2.4 GHz)         ┌─────────────────── ROBOT (ESP32 #1) ───────────────────┐
│ joystick X/Y (ADC1) + 6 buttons             │  "gait:WALK;J_XY:30|-80" text ──► │ ESP-NOW rx ─► queue ─► command parser ─► RobotState      │
│ inputs ─► edge detect ─► message builder    │                                    │ USB Serial  ─► (same queue, for bench testing)           │
│ sends J_XY continuously (~10 Hz heartbeat)  │                                    │ gait task (100 Hz): state ─► IK ─► leg targets           │
└─────────────────────────────────────────────┘                                    │ motion task (50 Hz): interpolate ─► angle→pulse          │
                                                                                   │      ├─► PCA9685 ch 0–15 (16 servos, I2C)               │
                                                                                   │      └─► GPIO25 / GPIO26 (2 servos, LEDC)               │
                                                                                   └──────────────────────────────────────────────────────────┘
```

---

## 3. Hardware facts (summary; full wiring goes in `hw_exp.md`)

### Robot
- **MCU:** ESP32-WROOM-32 dev board (CH340, USB-C), board `esp32dev`
- **Servos:** 18 × MG90S
- **Servo driver:** 1 × PCA9685 at I2C address 0x40
- **I2C:** SDA = GPIO21, SCL = GPIO22, 400 kHz
- **PCA9685 OE:** GPIO27 (active low; held HIGH until the firmware is ready, so outputs stay off)
- **Status LED:** GPIO2 (blinks = no remote link, solid = linked)
- **Direct servos:** leg 5 femur = **GPIO25**, leg 5 tibia = **GPIO26** (not GPIO14, which emits PWM at boot)

**Servo channel map**

| Leg | Coxa | Femur | Tibia |
|---|---|---|---|
| 0 | PCA 0 | PCA 1 | PCA 2 |
| 1 | PCA 3 | PCA 4 | PCA 5 |
| 2 | PCA 6 | PCA 7 | PCA 8 |
| 3 | PCA 9 | PCA 10 | PCA 11 |
| 4 | PCA 12 | PCA 13 | PCA 14 |
| 5 | PCA 15 | GPIO25 | GPIO26 |

**Power**
- **Pack:** 2S 18500 2000 mAh (7.4 V nominal, 8.4 V full), charged by an 8.4 V USB-C boost charging/protection module
- **Buck #1 (Mini560, 5 V):** feeds the PCA9685 **V+ terminal** (16 servos). About 3 A continuous without a heatsink, 5 A peak.
- **Buck #2 (Mini560, 5 V):** feeds the ESP32 **5V/VIN pin** and the **2 direct servos**
- **Capacitors:** 1000 µF across each servo rail
- **Ground:** all grounds common (both bucks, PCA9685, ESP32, direct servos)
- **ESP32 5V feed:** buck #2 → ESP32 5V/VIN through **its own JST connector**, unplugged whenever USB is connected (until we confirm the board has a USB diode). The direct servos keep their own connection to buck #2.
- **PCA9685 VCC (logic):** from the ESP32's **3.3 V** pin
- **Low battery:** the Mini560 needs about 2 V of headroom, so its output sags once the pack drops below about 7 V

### Remote (pins taken from `legacy/remote_py/sender.py`)
- **MCU:** ESP32 dev board, 1 × 18500 cell + 1S 5 V/2 A USB-C boost/charge module → ESP32 5V/VIN pin (same USB rule as the robot)
- **Joystick:** X = GPIO35, Y = GPIO34 (ADC1, 11 dB attenuation)
- **Buttons:** INPUT_PULLUP, active low
  - b0 = GPIO32 (joystick press)
  - b1 = GPIO14
  - b2 = GPIO27
  - b3 = GPIO26
  - b4 = GPIO25
  - b5 = GPIO33
- **Spare input:** there are 7 physical inputs (6 ring buttons + stick click) but only 6 are used. Biruk will confirm which ring button is unwired.

---

## 4. Calibration data (measured 2026-12-25)

Trims are in µs. The joint is exactly in its reference pose at `1500 + trim`. 11.111 µs ≈ 1°.

| Leg | Coxa | Femur | Tibia |
|---|---|---|---|
| 0 | +60 | +90  | 0   |
| 1 | +60 | −110 | 0   |
| 2 | +60 | +90  | −50 |
| 3 | +70 | 0    | 0   |
| 4 | +30 | 0    | −40 |
| 5 | 0   | 0    | 0   |

**Reference pose** (horns were attached at these angles):

| Joint | Reference pose | IK angle at reference | Higher pulse moves it | Direction sign |
|---|---|---|---|---|
| Coxa | radial | 0° | clockwise, seen from above | +1 |
| Femur | about 7° above horizontal | +7° | up | +1 |
| Tibia | knee about 67° | −23° | toward the body | −1 |

The coxa is +1 because clockwise from above is the same sign as IK T2. The tibia is −1 because "toward the body" is the opposite sign to IK T4.

**Angle → pulse:**
```
pulse_us = clamp( 1500 + trim[leg][joint] + dir[joint] * (angle_deg - ref_deg[joint]) * 11.111 , 500, 2500 )
ref_deg = { 0, +7, -23 }    dir = { +1, +1, -1 }
```
This replaces the old `deg2pulse` + `3000 - …` + `T2/T3/T4offset` + `calibration` logic. The old per-leg calibration values are **obsolete**.

---

## 5. Conventions

### Geometry
- Coordinates are body-centered, x/y horizontal, **z up** (feet are at negative z), in mm.
- **Leg n is mounted at `leg_angle = 60·n` degrees**, counterclockwise seen from above, measured from +x. This is the same numbering as the Python. Physically, any leg can be 0; the rest go counterclockwise.
- **Link lengths** (unchanged from the Python, confirmed against the rebuilt CAD):
  - origin to coxa: 41 mm
  - coxa: 10 mm
  - femur: 81 mm
  - tibia: 134 mm
- **IK joint limits** (logical degrees): coxa −29..29, femur −70..90, tibia −90..36.

### Code
- **C++17, Arduino framework.** No exceptions. No heap allocation after `setup()`. No `String` in hot paths; use fixed buffers with `snprintf`.
- **Units in names:** `_deg`, `_mm`, `_us`, `_ms`, `_hz`. All public angles are in degrees (`float`).
- **Floats:** `float` only, never `double` (the ESP32 FPU is single precision), with `sinf`, `cosf`, `acosf`, `atan2f`. Clamp `acosf` arguments to [−1, 1] and treat an unreachable point as "keep the current angles". Never let NaN reach a servo.
- **Hardware separation:** code in `lib/` is **pure logic** (math, parsing), with no Arduino, FreeRTOS or hardware headers. Hardware and RTOS code lives in `src/`. This is for organization; we don't write unit tests.
- **Testing philosophy:** the robot is the test. Each phase gets a short hands-on check on the hardware (section 11). No unit-test suites, golden files or edge-case coverage. A serial debug command is worth more than a test.
- **Constants:** every pin, channel, timing value and limit lives in `config.h` or `calibration.h`. No magic numbers in logic files.

### Documentation (required)
- **File header:** every file starts with a comment block giving its purpose, what it owns, what it depends on, and the legacy Python file it replaces (if any).
- **Public functions:** every public function gets a Doxygen-style comment covering what it does, its parameters with units, its return value, and its thread or ISR safety.
- **Behavior changes:** any deliberate behavior change from the Python gets a `// CHANGE vs legacy: …` comment and an entry in `report.md`.

---

## 6. File tree

```
HEXAPOD_ESP32/
├── platformio.ini                  # envs: robot, remote, servo_center, pca_cal  (section 8)
├── PLAN.md                         # this file
├── CLAUDE.md                       # standing rules for Claude Code
├── README.md                       # one-time setup + how to flash each env
├── report.md                       # Claude Code's running software report
├── hw_exp.md                       # hardware wiring explanation (generated from code constants)
├── .gitignore                      # adds legacy/
│
├── docs/
│   ├── protocol.md                 # robot<->remote message protocol (keys, types, ranges, examples)
│   ├── architecture.md             # tasks, timing, data flow, boot sequence, failsafe
│   └── legacy_port_notes.md        # the earlier port analysis (old src/discussion.md), kept for reference
│
├── legacy/                         # UNTRACKED, git-ignored, read-only reference
│   ├── robot_py/                   # boot.py, run.py, esp_*.py
│   └── remote_py/                  # boot.py, sender.py
│
├── include/
│   └── README                      # (PlatformIO default, leave)
│
├── lib/                            # PURE LOGIC: no Arduino/RTOS includes
│   ├── protocol/
│   │   ├── protocol.h              # key names, Gait / JMode enums, string<->enum helpers
│   │   ├── protocol.cpp
│   │   ├── message_builder.h       # remote side: build "key:value" messages into a buffer
│   │   └── message_builder.cpp
│   │
│   └── hexa_core/
│       ├── geometry.h              # LegGeometry struct, link lengths, leg angles, IK limits
│       ├── kinematics.h            # ik(), spreadPoint()  (from esp_inverse_kinematics.py)
│       ├── kinematics.cpp
│       ├── servo_math.h            # angleToPulseUs() using trims/dirs/refs (section 4)
│       ├── servo_math.cpp
│       ├── interpolator.h          # per-leg linear move + low-pass smoothing; onTarget()
│       ├── interpolator.cpp
│       ├── robot_state.h           # RobotState struct (old RC_data) + defaults
│       ├── command_parser.h        # parse "k:v;k:v" -> apply to RobotState, incl. J_XY joystick modes
│       └── command_parser.cpp      #   (from esp_parse_update.py)
│
├── src/
│   ├── robot/                      # env: robot
│   │   ├── main.cpp                # setup(): init order + task creation; loop(): idle
│   │   ├── config.h                # pins, PCA address/osc freq, channel map, timing, failsafe timeout
│   │   ├── calibration.h           # trims[6][3], dir[3], ref_deg[3]
│   │   ├── state.h / state.cpp     # global RobotState + mutex + snapshot/update helpers
│   │   ├── legs.h / legs.cpp       # 6 legs: geometry + current/target angles + interpolators
│   │   ├── servo_out.h / .cpp      # PCA9685 + LEDC backend; writeLeg(); soft start; OE control
│   │   ├── motion_task.h / .cpp    # 50 Hz: interpolate -> servo_out   (from esp_legmover.py)
│   │   ├── comms.h / comms.cpp     # ESP-NOW rx callback + USB Serial line reader -> message queue
│   │   ├── command_task.h / .cpp   # drains queue -> command_parser; failsafe; status LED
│   │   ├── gait_task.h / .cpp      # 100 Hz: runs the active gait (from esp_gait_selector.py)
│   │   └── gaits/
│   │       ├── gait.h              # Gait interface: enter(), update(now_ms), exit()
│   │       ├── gait_stop.cpp       # hold pose
│   │       ├── gait_walk.cpp       # tripod gait   (from esp_gait_walk.py)
│   │       ├── gait_ce.cpp         # collapse/expand (from esp_gait_ce.py)
│   │       ├── gait_wave.cpp       # wavl + wavr, parameterized by leg (from esp_gait_wavl/wavr.py)
│   │       └── gait_leg.cpp        # single-leg joint control (from esp_gait_leg.py)
│   │
│   ├── remote/                     # env: remote
│   │   ├── main.cpp                # setup/loop: read inputs -> send messages
│   │   ├── config.h                # pins, joystick calibration, robot MAC, send rate
│   │   ├── inputs.h / inputs.cpp   # joystick mapping + deadband; buttons with debounce + edge detect
│   │   └── sender.h / sender.cpp   # ESP-NOW peer setup + send; button actions (from sender.py)
│   │
│   └── tools/
│       ├── servo_center/main.cpp   # env: servo_center  (the existing centering sketch, moved here)
│       └── pca_cal/main.cpp        # env: pca_cal  (measure PCA9685 pulse with pulseIn, find osc freq)
│
└── test/                           # Phase 0 tests only (protocol, robot_state). No new tests.
```

---

## 7. What goes where (file responsibilities)

### `lib/protocol`
- **Contents:** the exact key strings (`gait`, `J_XY`, `J_mode`, `speed`, `spread`, `height`, `raise`, `ce_value`, `rz`, `espi`, `servoi`, `leg_num`, `coxa`, `femur`, `tibia`, `dx`, `dy`, `rx`, `ry`, `turn_angle`), the `Gait` enum (`STOP, WALK, CE, LEG, ROLL, WAVL, WAVR`) and the `JMode` enum (`STEER, SIDES, SHIFT, TILT`).
- **Wire strings:** keep them case-exact: `WALK`, `CE`, `LEG`, `ROLL`, `STOP`, `wavl`, `wavr`, `steer`, `sides`, `shift`, `tilt`.
- **Shared:** used by both robot and remote.

### `lib/hexa_core/kinematics`
A port of `IK()` and `getSpread_xyz()`.
- **Return:** a `bool` for success plus 3 angles. On failure (unreachable point or NaN), return false so the caller keeps its current angles.
- **Limits:** apply the IK joint limits.
- **Legacy x-nudge bug:** `if y==0: x+=…` doesn't need to be kept. Proper clamping makes it unnecessary.

### `lib/hexa_core/servo_math`
`angleToPulseUs(leg, joint, angle_deg)` implements the section 4 formula, with a hard clamp to 500–2500 µs.

### `lib/hexa_core/interpolator`
Replaces the substep and low-pass logic in `esp_legmover.py`. Two modes, chosen per move:
- **Timed move** (walking, `speed ≥ 1`): linear from start to target over `duration_ms`. The duration comes from the legacy `speed2steps(speed) × espi` (10…1 steps × 90 ms, i.e. about 900…90 ms per frame). Easing is optional and must be documented if used.
- **Smooth follow** (`speed == 0`, body shift/tilt): exponential low-pass. The legacy rate `r` was applied every 90 ms. Convert it to a per-tick rate: `r_tick = r^(tick_ms/90)`. Snap to the target when within 0.5°.
- **On target:** `onTarget()` is an explicit flag set when a move completes. It replaces the old float list equality and the aliasing side effects.

### `lib/hexa_core/command_parser`
Port of `parse_and_update()`.
- **Values:** typed parsing (`strtol` / `strtof`) that accepts negative numbers and decimals and rejects junk. Unknown keys are ignored.
- **J_XY:** keep the four joystick-mode formulas, but **don't round the angle to whole radians**. The radius is still clamped to 100.
- **Mode side effects:** shift sets `motion_smooth_rate = .35`, tilt sets `.55`.
- **Mode change resets:** leaving `tilt` sets rx/ry to 0; leaving `shift` sets dx/dy to 0.
- **Range clamps** (out-of-range values are clamped and reported in the return value, so the caller can log them):

  | Key | Range | Key | Range |
  |---|---|---|---|
  | speed | 0–100 | ce_value | 0–100 |
  | height | 60–160 | turn_angle | −30–30 |
  | spread | 70–140 | dx, dy | −60–60 |
  | raise | 0–90 | rx, ry | −50–50 |
  | espi | 20–500 | rz | −30–30 |
  | leg_num | 0–5 | coxa / femur / tibia | IK limits |

- **No I/O:** pure function, `parse(const char*, RobotState&)`.

### `src/robot/servo_out`
The only file that touches servo hardware.
- **First action at boot:** send "all outputs off" (ALL_LED_OFF) to the PCA9685 over I2C. This covers an ESP32 reset while the PCA keeps power and keeps driving its last pulses. OE on GPIO27 is a second safeguard.
- **Per-joint mechanical limits:** every pulse is clamped to that joint's measured min/max angle (from `calibration.h`, measured in Phase 1), and also to 500–2500 µs.
- **PCA9685:** Adafruit driver, 50 Hz, `setOscillatorFrequency(PCA_OSC_HZ)` with the value measured in `pca_cal`.
- **Direct servos:** GPIO25/26 via ESP32Servo (the same library the trims were measured with).
- **`writeAll(angles[6][3])`:** converts each angle with `servo_math`.
- **`softStart()`:** with OE held high, sets all channels to full-off, pulls OE low, then turns on one servo every ~80 ms at its reference-pose pulse, then the two direct servos. This limits inrush current and prevents a violent snap at power-on.

### `src/robot/motion_task`
Runs at 50 Hz on core 1 using `vTaskDelayUntil`.
- **Each tick:** advance the interpolators, then `servo_out.writeAll(current)`.
- **Hardware interpolation is gone.** The old USC-1 smoothed each command over `T150`; the PCA9685 and LEDC don't, so this task is now the only smoothing.
- **`servoi`:** obsolete. It's accepted by the parser and ignored.

### `src/robot/comms`
- **ESP-NOW receive callback:** runs on core 0. It only copies the payload into a FreeRTOS queue (fixed 250-byte slots) and timestamps it.
- **USB Serial:** lines typed at 115200 go into **the same queue**, so `gait:WALK;J_XY:0|50` can be typed in the serial monitor for bench testing without the remote.
- **MAC:** print the robot's MAC at boot. It goes into `src/remote/config.h`.

### `src/robot/command_task`
- **Parsing:** drains the queue and calls `command_parser` on the shared state, under the mutex.
- **Failsafe:** if no message arrives within `FAILSAFE_MS` (default 500), **zero the motion inputs** (`speed`, `dx`, `dy`, `turn_angle`) and blink the LED. Gait, height, spread and tilt are left as they are. In WALK this means the robot finishes its step and stands still. The next message from the remote resumes control, with no need to resend the gait.
- **Status LED:** solid while the link is alive.

### `src/robot/gait_task` and `gaits/`
A 100 Hz loop that calls `active->update(now)`. On a gait change it calls `exit()` then `enter()`.
- **No busy loops:** gaits are **state machines**, with no `while` loops and no `sleep`.
- **Frame advance:** a gait moves to its next frame when every leg reports `onTarget()`.
- **`gait_walk`:** the tripod with frames 1–4, groups {0,2,4} and {1,3,5}. Fix the precedence bug as follows:
  - When `speed ≤ 0` and the legs are mid-step (frames 0 or 2), finish the step at speed 25.
  - When `speed ≤ 0` and the legs are grounded (frames 1 or 3), stop lifting and hold, with all feet down and the body shifted by −dx/−dy.
  - Document any deviation from this.
- **`gait_ce`:** maps `ce_value` 0..100 from the collapse pose to femur 0 / tibia 0, coxa 0. The collapse pose is the legacy femur 94 / tibia −113, **limited to the mechanical limits measured in Phase 1**. A new `ce_value` mid-move simply retargets. It **must go through the interpolator** (the Python snapped instantly and relied on USC-1 smoothing). Values are clamped by `servo_math`.
- **`gait_wave`:** one implementation, with the waving leg as a parameter (wavl = leg 4, wavr = leg 5). It ends by switching to WALK, as in the Python.
- **`gait_leg`:** bounds-check `leg_num` (0–5).
- **ROLL:** not ported. If received, it's treated as STOP and logged.

### `src/remote`
Port of `sender.py`, with the **same messages and the same button mapping**:
- **b0:** collapse/expand toggle
- **b1:** tilt/shift toggle
- **b2:** wavr
- **b3:** wavl
- **b4:** steer/sides toggle + WALK
- **b5:** height cycle low/standard/high + WALK

**Fixes:**
- 30 ms debounce with action on the press edge only, so holding a button doesn't re-trigger.
- `J_XY` sent at a fixed 10 Hz even when unchanged (this is the heartbeat).
- The robot MAC is set in `config.h`.

**Joystick calibration** is copied from the Python:
- x: `map(raw, 110, 3650, -100, 100)`
- y: `map(raw, -250, 4195, 100, -100)`
- deadband: 4

### `src/tools`
- **`servo_center`:** the existing centering sketch. Its pin should become configurable.
- **`pca_cal`:** outputs 1500 µs on PCA channel 0. A jumper goes from that channel's signal pin to GPIO34. The sketch measures the pulse with `pulseIn`, sweeps `setOscillatorFrequency` until it reads 1500 ± 2 µs, and prints the value to put in `config.h`.

---

## 8. `platformio.ini` environments

| Env | Builds | Notes |
|---|---|---|
| `robot` | `src/robot/` + `lib/` | Adafruit PWM Servo Driver, ESP32Servo |
| `remote` | `src/remote/` + `lib/protocol` | |
| `servo_center` | `src/tools/servo_center/` | ESP32Servo |
| `pca_cal` | `src/tools/pca_cal/` | Adafruit PWM Servo Driver |
| `native` | `lib/` + `test/` | Kept from Phase 0 only. Not required, not extended. |

- Use `build_src_filter` per env, for example `+<robot/>`.
- **Keep the platform that currently builds** (from the existing `platformio.ini`) and **pin** the platform and library versions. Record the versions in `report.md`.
- `monitor_speed = 115200`.

---

## 9. Robot runtime architecture

| Task | Core | Rate | Priority | Owns |
|---|---|---|---|---|
| Wi-Fi / ESP-NOW (system) | 0 | — | — | rx callback → queue only |
| `command_task` | 0 | event + 50 ms timeout | 3 | parsing, state writes, failsafe, LED |
| `gait_task` | 1 | 100 Hz | 2 | leg targets |
| `motion_task` | 1 | 50 Hz | 4 | current angles → servos |

**Shared data**
- `RobotState` is protected by one mutex. Tasks take a snapshot copy under the lock and work on the copy.
- Leg targets are written by `gait_task` and read by `motion_task`, protected by a second mutex or a double buffer.

**Boot sequence**
1. Serial starts, then the banner and MAC print.
2. OE goes HIGH so outputs are disabled.
3. I2C and the PCA9685 initialize.
4. Legs are initialized to the reference pose.
5. `softStart()` runs.
6. Comms start.
7. Tasks start, with gait STOP.
8. Nothing moves until a gait message arrives.

**Defaults** (from `esp_context.py`):

| Setting | Default |
|---|---|
| spread | 115 |
| height | 120 |
| raise | 55 |
| espi | 90 |
| ce_value | 100 |
| J_mode | steer |
| motion_smooth_rate | 0.25 (the effective legacy start value) |

---

## 10. Deliberate behavior changes vs the Python

| # | Legacy behavior | New behavior |
|---|---|---|
| 1 | List aliasing turned the walk interpolation into a compounding approach | True timed interpolation; tune `espi` and speed on the robot |
| 2 | `frame == 0 \| frame == 2` precedence bug | Intended logic (section 7, gait_walk) |
| 3 | Joystick angle rounded to whole radians (7 directions) | Continuous angle |
| 4 | `isdigit()` parsing turned negatives and decimals into strings, which could crash threads | Typed parsing |
| 5 | CE and ROLL snapped angles instantly | CE interpolated; ROLL removed |
| 6 | No link-loss handling for ESP-NOW | Failsafe (see #12) |
| 7 | Busy loops in gaits | State machines with ticks |
| 8 | Remote buttons re-trigger while held | Edge-detected |
| 9 | Servo smoothing done by USC-1 (`T150`) | Done in `motion_task` |
| 10 | rx/ry stay set after leaving tilt (walks tilted); dx/dy stay set after leaving shift | Reset on leaving that mode |
| 11 | No range checks on any value | Clamped to the parser ranges (section 7) |
| 12 | Link loss ignored | Failsafe zeroes motion inputs (section 7) |

---

## 11. Phases

Each phase ends when every env it touches builds, `report.md` is updated, and Biruk's hands-on check passes. **The robot stays lifted** (body on a stand, feet off the table) until Phase 3.

| Phase | Deliverable | Hands-on check (Biruk) |
|---|---|---|
| **0. Scaffold** ✅ | Folder tree, envs, `lib/protocol`, `robot_state.h`, docs skeletons | `servo_center` still works; `robot` prints its banner and MAC |
| **1. Servos** | `pca_cal` tool; `hw_exp.md` power + PCA wiring; `calibration.h` (trims + per-joint mechanical limits); `servo_math`; `servo_out` (ALL_LED_OFF at boot, clamps, soft start); robot `main` that holds the reference pose. Serial commands: `servo <leg> <joint> <deg>`, `jog <leg> <joint> <±deg>`, `pose ref`, `limits` (print table) | Wire power, check both buck outputs read about 5 V; run `pca_cal` and note the value; every joint sits in its reference pose, nothing snaps at power-on; + moves the right way; jog each femur up and each tibia in (2° steps) to find the last safe angle and report it |
| **2. Stand + move** | `kinematics`, `interpolator`, `motion_task`, `command_parser`, `comms` (USB Serial only), `command_task`. Serial commands: `foot <leg> <x> <y> <z>`, `stand`, `sit`; plus protocol lines (`J_mode:shift;J_XY:30|0`) typed in the monitor | Stand and sit smoothly; shift and tilt by typed messages look right; a `foot` command puts the foot roughly where expected |
| **3. Walk** | ESP-NOW receive + failsafe; `gait_task` + STOP, WALK, CE, wave, LEG | With the **existing Python remote**: lifted first, then on the floor. Walk, steer, sides, height modes, collapse/expand, waves. Switch the remote off mid-walk and the robot stops |
| **4. Remote** | `src/remote` in C++ (same messages, edge-detected buttons) | Behaves like the Python remote; holding a button doesn't re-trigger |
| **5. Tune** | Tuning of speed / espi / smoothing, docs tidy-up, `v1.0` | Walks reliably across one full battery charge |

**After v1.0:** battery voltage monitoring, BLE phone app (pinned), new gaits, camera/speaker/mic (would need another board, e.g. an ESP32-S3/CAM).

---

## 12. `report.md` format

Newest phase on top. Entries are **SHORT** and have only these parts:

```markdown
## Phase N — <title>   (YYYY-MM-DD, branch phase-N-xxx)
### What changed
- a few bullets
### Wiring changes
- no, or: yes, see hw_exp.md
### What Biruk does
- press the upload arrow, then what the robot should do
- mention the serial monitor (plug icon) only if it's actually needed
### Proposed commits
1. `phase N: <what>` — files: …
### Questions
- only if blocking; otherwise leave this part out
```

Biruk only uses the **upload arrow** and, optionally, the **serial monitor**. Don't ask him to run tools, tests, or other envs unless there is no other way.

---

## 13. `hw_exp.md` required contents

Claude Code generates this from the real constants in `config.h`, `calibration.h` and `src/remote/config.h`, and updates it whenever they change.

**Robot**
- Power wiring: battery → charger/BMS → switch → both bucks → loads
- Ground rules and capacitor placement
- PCA9685 wiring (VCC, V+, SDA, SCL, OE)
- The full channel map table (section 3)
- Direct servo pins
- Status LED meaning

**Remote**
- Power wiring
- Joystick and button pins, and which physical button is which

**Safety checklist (before every first power-on)**
- Horns are on
- Robot is lifted
- Bucks have been measured
- Polarity has been checked

**Other**
- A "what changed" note at the top of the file whenever the wiring changes.

---

## 14. Open items
- [ ] Biruk: confirm which remote ring button is unwired (the 7th input)
- [ ] Biruk: decide which physical leg is leg 0 and mark it on the body
- [ ] Phase 1: PCA9685 oscillator value
- [ ] Biruk: PCA9685 OE-to-GND resistance; whether the ESP32 board has a USB diode
- [ ] Phase 1: per-joint mechanical limits
- [ ] Phase 5: retune `espi`, speed mapping and smoothing on the real robot