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

Run everything in a **WSL2 (Ubuntu) terminal**, from the repo folder. Do the one-time setup below first.

| Env | Build | Flash | Monitor (115200) |
|---|---|---|---|
| `robot` | `pio run -e robot` | `pio run -e robot -t upload` | `pio device monitor -e robot` |
| `remote` | `pio run -e remote` | `pio run -e remote -t upload` | `pio device monitor -e remote` |
| `servo_center` | `pio run -e servo_center` | `pio run -e servo_center -t upload` | `pio device monitor -e servo_center` |
| `pca_cal` | `pio run -e pca_cal` | `pio run -e pca_cal -t upload` | `pio device monitor -e pca_cal` |
| `native` | `pio test -e native` builds and runs the tests | – | – |

- Before you flash or monitor, [attach the board to WSL](#connect-a-board-to-wsl).
- With two boards attached, add `--upload-port /dev/ttyUSB0` to flash and `-p /dev/ttyUSB0` to monitor, with the right number. `ls /dev/ttyUSB* /dev/ttyACM*` shows the ports.
- `servo_center` drives its servo to center **as soon as it boots**. Its pin is `SERVO_PIN` at the top of `src/tools/servo_center/main.cpp`.

## One-time setup (WSL2)

**1. Compiler, for the native tests.** Skip this if `g++ --version` already works.

```bash
sudo apt update && sudo apt install -y g++ python3-venv curl
```

**2. PlatformIO.** A PlatformIO installed on Windows doesn't count: WSL needs its own.

```bash
curl -fsSL -o /tmp/get-platformio.py https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py
python3 /tmp/get-platformio.py
mkdir -p ~/.local/bin
ln -s ~/.platformio/penv/bin/pio ~/.local/bin/pio
```

The installer may end with a `FileNotFoundError` about a `.piocore-installer-…` folder. That's only its cleanup step, and it can be ignored if `pio --version` works in step 4.

**3. Permission to use serial ports.**

```bash
sudo usermod -aG dialout $USER
```

**4. Restart WSL** so steps 2 and 3 take effect. This closes everything running in Ubuntu. In Windows PowerShell:

```powershell
wsl --terminate Ubuntu
```

Open Ubuntu again and check: `pio --version` prints a version, and `groups` includes `dialout`.

**5. USB passthrough.** WSL2 can't see USB devices by itself, so Windows needs `usbipd-win`. In Windows PowerShell:

```powershell
winget install dorssel.usbipd-win
```

## Connect a board to WSL

**First unplug the ESP32's 5V connector** (the one from buck #2, or the boost module on the remote). It must be unplugged whenever USB is connected (`PLAN.md` section 3).

These commands run in **Windows PowerShell**, because Windows owns the USB port. Keep an Ubuntu terminal open while you do it.

```powershell
usbipd list                          # find the board (CH340 / USB-SERIAL) and its BUSID, e.g. 2-3
usbipd bind --busid 2-3              # once per board, in PowerShell opened as administrator
usbipd attach --wsl --busid 2-3      # every time you plug the board in or restart WSL
```

Then in WSL, `ls /dev/ttyUSB*` should show `/dev/ttyUSB0`.

- While a board is attached to WSL, Windows programs can't use it. `usbipd detach --busid 2-3` gives it back.
- "Permission denied" on `/dev/ttyUSB0` means step 3 or 4 was missed.
