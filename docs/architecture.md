# Robot firmware architecture

> **Skeleton, to be filled as phases land.** Taken from `PLAN.md` sections 7 and 9. Nothing here is
> implemented yet: the Phase 0 robot firmware only prints a banner and its MAC address.

## Tasks

| Task | Core | Rate | Priority | Owns | Lands in |
|---|---|---|---|---|---|
| Wi-Fi / ESP-NOW (system) | 0 | – | – | receive callback → queue only | Phase 3 |
| `command_task` | 0 | on message, 50 ms timeout | 3 | parsing, state writes, failsafe, LED | Phase 2 (failsafe: Phase 3) |
| `gait_task` | 1 | 100 Hz | 2 | leg targets | Phase 3 |
| `motion_task` | 1 | 50 Hz | 4 | current angles → servos | Phase 2 |

## Data flow

```
ESP-NOW rx callback ─┐
                     ├─► message queue ─► command_task ─► RobotState ─► gait_task ─► leg targets ─► motion_task ─► servo_out
USB Serial lines ────┘                    (parser)        (mutex)       (100 Hz)     (2nd lock)     (50 Hz)       PCA9685 + GPIO25/26
```

## Shared data

- `RobotState` (`lib/hexa_core/robot_state.h`) is protected by one mutex. Tasks copy it under the lock and work on the copy.
- Leg targets are written by `gait_task` and read by `motion_task`, protected by a second mutex or a double buffer. *To be decided in Phase 2.*

## Boot sequence

1. I2C starts, and the **first command sent is "all outputs off"** (ALL_LED_OFF). The PCA9685 keeps driving its last pulses if only the ESP32 resets.
2. OE goes HIGH, as a second safeguard.
3. Serial starts, then the banner and MAC print. *(Phase 0 does only this step.)*
4. The PCA9685 is configured (50 Hz, measured oscillator value).
5. Legs are initialized to the reference pose.
6. `softStart()` runs: one servo about every 80 ms, each at its reference-pose pulse.
7. Comms start, then the tasks, with gait `STOP`.
8. Nothing moves until a gait message arrives.

## Servo limits

Every pulse is clamped twice: to that joint's measured mechanical limits (`calibration.h`, Phase 1), and to 500–2500 µs.

## Failsafe

- No message for `FAILSAFE_MS` (default 500) sets `speed`, `dx`, `dy` and `turn_angle` to 0, and the status LED blinks.
- Gait, height, spread and tilt stay as they are. In WALK, the robot finishes its step and stands still.
- The next message resumes control and the LED goes solid. The gait doesn't need to be sent again.

## Collapse / expand

CE moves through the interpolator. A new `ce_value` in the middle of a move just changes the target. The collapsed pose is the legacy one (femur 94°, tibia −113°), held within the measured mechanical limits.

## To be filled

- [ ] Phase 1: servo layer and soft-start details
- [ ] Phase 2: queue sizes, stack sizes, locking
- [ ] Phase 3: ESP-NOW and gait state machines
- [ ] Phase 4: remote firmware
