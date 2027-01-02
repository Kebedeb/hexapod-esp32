# hexapod_esp32

C++ firmware (PlatformIO, Arduino framework) for the KULYA hexapod robot and its remote. It's a port of the original MicroPython firmware to new hardware: a PCA9685 plus 2 servos driven directly by the ESP32.

**Status:** Phase 1. The robot powers its servos into the reference pose and holds it.

| File | What's in it |
|---|---|
| `PLAN.md` | The project plan and source of truth |
| `hw_exp.md` | Wiring and the safety checklist. **Read it before powering anything** |
| `docs/protocol.md` | The messages between the remote and the robot |
| `docs/architecture.md` | Tasks, boot sequence, failsafe |

## Flash and monitor

Do the one-time setup below first. Then, in VS Code:

1. **Unplug the ESP32's 5V connector.** For the robot, switch the battery on next. Plug in USB last. Never have USB and the 5V connector in together.
2. Connect only the board you want to flash.
3. Click the PlatformIO icon in the sidebar, then **Project Tasks → (env) → General → Upload and Monitor**.

| Env | What it is | Board |
|---|---|---|
| `robot` | Robot firmware | robot |
| `remote` | Remote firmware | remote |
| `servo_center` | Center one servo and measure its trim | any |
| `pca_cal` | PCA9685 calibration (stub until Phase 1) | robot |

- To build without flashing, use **General → Build**. To only watch the output, use **General → Monitor**.
- If you missed the startup text, press the board's EN/RST button.
- `servo_center` drives its servo to center **as soon as it boots**. Its pin is `SERVO_PIN` at the top of `src/tools/servo_center/main.cpp`.
- Ignore the `native` env. It's left over from Phase 0.

## One-time setup (WSL2)

**1. Serial port permission.** In an Ubuntu terminal:

```bash
sudo usermod -aG dialout $USER
```

Then restart Ubuntu so it takes effect. This closes everything running in it. In Windows PowerShell:

```powershell
wsl --terminate Ubuntu
```

**2. VS Code in WSL.**

1. Install the **WSL** extension (Microsoft) in VS Code.
2. Press F1 and run **WSL: Connect to WSL**. The bottom-left corner should then show "WSL: Ubuntu".
3. Use **File → Open Folder** to open this repo.

**3. PlatformIO in WSL.** In that same window, open Extensions, find **PlatformIO IDE** and click **Install in WSL: Ubuntu**. An install on the Windows side doesn't count. Reload the window when it asks.

**4. USB passthrough.** In Windows PowerShell **opened as administrator**, with the board plugged in:

```powershell
winget install dorssel.usbipd-win
```

Open a new administrator PowerShell, so it finds `usbipd`, then share the board:

```powershell
usbipd list                     # find the board (CH340 / USB-SERIAL) and its BUSID, e.g. 2-3
usbipd bind --busid <id>        # once per board and USB port
```

**5. Attach the board.** In a normal PowerShell, with VS Code connected to WSL:

```powershell
usbipd attach --wsl --auto-attach --busid <id>
```

Leave that window open: it re-attaches the board after a reset or replug. Run it again after you restart Windows or close the window. The BUSID belongs to the USB port, so keep using the same port.

### If an upload fails

| Problem | Fix |
|---|---|
| No port found | Check that the attach window from step 5 is still open, and that `usbipd list` shows the board as "Attached". If the board isn't listed at all, try another USB cable: some only carry power |
| "Permission denied" on `/dev/ttyUSB0` | Redo step 1, including the restart |
| "Port is busy" | Close any open serial monitor, then upload again |
| Stuck on "Connecting…" | Hold the board's BOOT button until the upload starts |
