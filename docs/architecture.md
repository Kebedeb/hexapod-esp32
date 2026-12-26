# Robot firmware architecture

> **Skeleton, to be filled as phases land.** Taken from `PLAN.md` section 9. Nothing here is
> implemented yet: the Phase 0 robot firmware only prints a banner and its MAC address.

## Tasks

| Task | Core | Rate | Priority | Owns | Lands in |
|---|---|---|---|---|---|
| Wi-Fi / ESP-NOW (system) | 0 | – | – | receive callback → queue only | Phase 4 |
| `command_task` | 0 | on message, 50 ms timeout | 3 | parsing, state writes, failsafe, LED | Phase 4 |
| `gait_task` | 1 | 100 Hz | 2 | leg targets | Phase 5 |
| `motion_task` | 1 | 50 Hz | 4 | current angles → servos | Phase 4 |

## Data flow

```
ESP-NOW rx callback ─┐
                     ├─► message queue ─► command_task ─► RobotState ─► gait_task ─► leg targets ─► motion_task ─► servo_out
USB Serial lines ────┘                    (parser)        (mutex)       (100 Hz)     (2nd lock)     (50 Hz)       PCA9685 + GPIO25/26
```

## Shared data

- `RobotState` (`lib/hexa_core/robot_state.h`) is protected by one mutex. Tasks copy it under the lock and work on the copy.
- Leg targets are written by `gait_task` and read by `motion_task`, protected by a second mutex or a double buffer. *To be decided in Phase 4.*

## Boot sequence

1. Serial starts, then the banner and MAC print. *(Phase 0 does only this step.)*
2. OE goes HIGH so the PCA9685 outputs are disabled.
3. I2C and the PCA9685 initialize.
4. Legs are initialized to the reference pose.
5. `softStart()` runs: one servo about every 80 ms, each at its reference-pose pulse.
6. Comms start.
7. Tasks start, with gait `STOP`.
8. Nothing moves until a gait message arrives.

## Failsafe

- No message for `FAILSAFE_MS` (default 500) → gait `STOP`, and the status LED blinks.
- A new message restores the link and the solid LED, but doesn't resume a gait. The remote has to send the gait again.

## To be filled

- [ ] Phase 2: servo layer and soft-start details
- [ ] Phase 4: queue sizes, stack sizes, locking, measured timing
- [ ] Phase 5: gait state machines
- [ ] Phase 6: remote firmware
