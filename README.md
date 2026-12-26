# hexapod_esp32

C++ firmware (PlatformIO, Arduino framework) for the KULYA hexapod robot and its remote. It's a port of the original MicroPython firmware to new hardware: a PCA9685 plus 2 servos driven directly by the ESP32.

**Status:** Phase 0, scaffold. The robot doesn't move yet.

| File | What's in it |
|---|---|
| `PLAN.md` | The project plan and source of truth |
| `report.md` | What was done in each phase, and how to test it |
| `hw_exp.md` | Wiring and the safety checklist. **Read it before powering anything** |
| `docs/protocol.md` | The messages between the remote and the robot |
| `docs/architecture.md` | Tasks, boot sequence, failsafe |

## Environments

| Env | What it is | Runs on |
|---|---|---|
| `robot` (default) | Robot firmware | robot ESP32 |
| `remote` | Remote firmware | remote ESP32 |
| `servo_center` | Bench tool: center one servo and measure its trim | any ESP32 |
| `pca_cal` | Bench tool: PCA9685 calibration (stub until Phase 1) | robot ESP32 |
| `native` | Unit tests for `lib/` | your PC |

## Commands

Use the PlatformIO terminal in VS Code. In any other terminal `pio` may not be on `PATH`; on Windows it's at `%USERPROFILE%\.platformio\penv\Scripts\pio.exe`.

| Env | Build | Flash | Monitor (115200) |
|---|---|---|---|
| `robot` | `pio run -e robot` | `pio run -e robot -t upload` | `pio device monitor -e robot` |
| `remote` | `pio run -e remote` | `pio run -e remote -t upload` | `pio device monitor -e remote` |
| `servo_center` | `pio run -e servo_center` | `pio run -e servo_center -t upload` | `pio device monitor -e servo_center` |
| `pca_cal` | `pio run -e pca_cal` | `pio run -e pca_cal -t upload` | `pio device monitor -e pca_cal` |
| `native` | `pio test -e native` builds and runs the tests | – | – |

- With two boards connected, add `--upload-port COMx` to flash and `-p COMx` to monitor. `pio device list` shows the ports.
- `servo_center` drives its servo to center **as soon as it boots**. Its pin is `SERVO_PIN` at the top of `src/tools/servo_center/main.cpp`.

## One-time setup for the native tests (Windows)

`pio test -e native` needs `gcc` and `g++` on `PATH`, and PlatformIO doesn't include them:

```
winget install BrechtSanders.WinLibs.POSIX.UCRT
```

Restart VS Code, then check with `g++ --version`.
