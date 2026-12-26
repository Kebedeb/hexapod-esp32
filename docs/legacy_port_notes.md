> **Pre-plan analysis, kept for reference. Where it differs from [`PLAN.md`](../PLAN.md), PLAN.md supersedes it.**

# Porting the KULYA hexapod firmware from MicroPython to C++ (PlatformIO)

*Written 2026-11-28 · No source files were changed. This document is the only new file.*

---

## 1. Short answer

**Yes, this is possible, and it's a reasonable size of job.** The codebase is small: 17 Python files, about 50 KB, roughly 1,000 lines once comments and dead code are removed. Every MicroPython feature it uses has a direct C++ counterpart on the ESP32:

| What the Python uses | C++ / PlatformIO equivalent |
|---|---|
| `machine.UART(2, 9600)` | `HardwareSerial Serial2` (Arduino) or the `uart_driver` (ESP-IDF) |
| `ubluetooth` BLE peripheral with the Nordic UART Service | **NimBLE-Arduino** library (or Bluedroid `BLEDevice`) |
| `network` + `espnow` | `WiFi.h` + `esp_now.h` (built into the ESP32 core) |
| `_thread.start_new_thread` | FreeRTOS `xTaskCreatePinnedToCore` |
| `machine.Timer` | FreeRTOS software timer, `esp_timer`, or a periodic task |
| `machine.Pin(2)` LED | `pinMode` / `digitalWrite` |
| `math` (sin, cos, atan2, acos …) | `<cmath>` (`sinf`, `cosf`, `atan2f`, `acosf` …) |
| `dict` RC_data with mixed types | a typed `struct` plus an `enum` for the gait |
| `print` | `Serial.printf` |

I suggest **PlatformIO + the Arduino framework** (ESP-IDF is still available underneath when you need it). The rest of this document explains how the port would work. It also lists the **Python behaviours that a line-by-line translation would silently change**. Section 5 is the most important part.

---

## 2. What the current program does (architecture as found)

```
boot.py ── 3 s delay ──► run.py
                          │
                          ├─ esp_context        global RC_data dict + tuning globals
                          ├─ esp_legs_setup     builds 6 Leg objects, applies calibration
                          │
                          ├─ ESP32_BLE(...)     BLE peripheral "KULYA v4 OpenSource DIY"
                          │     └─ IRQ on write ─► esp_parse_update.parse_and_update()
                          │     └─ Timer(0): blinks LED (GPIO2) while disconnected
                          │
                          ├─ Timer(-1) 50 ms ─► espnow_receive() ─► parse_and_update()
                          │
                          ├─ _thread: legmover()          ◄── "servo output" loop
                          │     every espi ms (default 90):
                          │       interpolate current_angles toward target_angles
                          │       build "#<ch>P<pulse>...T<ms>\r\n" string
                          │       write to UART2 @ 9600 → 24-ch servo controller
                          │
                          └─ main thread: gait_selector()  ◄── "planner" loop
                                looks at RC_data["gait"] every 0.5 s and calls:
                                WALK → gait_walk   (tripod gait, IK every loop)
                                CE   → gait_ce     (collapse/expand)
                                LEG  → gait_leg    (single-leg joint control)
                                ROLL → gait_roll   (marked "DOESN'T WORK")
                                wavl / wavr → wave left/right leg, then back to WALK
                                STOP / anything else → idle
```

**Data flow:** the RC (phone app over BLE, or a physical remote over ESP-NOW) sends text such as `gait:WALK;speed:50;J_XY:30|-80`. The parser writes those values into `RC_data`. The active gait reads `RC_data`, runs inverse kinematics (`esp_inverse_kinematics.IK`) and writes each leg's `target_angles`. `legmover` then smooths `current_angles` toward the targets and streams pulse widths to the servo controller over UART.

Modules and what they become:

| Python file | Role | Proposed C++ file(s) |
|---|---|---|
| `boot.py`, `run.py` | startup, spawning tasks | `main.cpp` (`setup()` / `loop()`) |
| `esp_context.py` | shared state | `context.h/.cpp` |
| `esp_Leg_class.py` | Leg data + `is_on_target` | `leg.h/.cpp` |
| `esp_legs_setup.py` | 6 legs, pins, calibration | `legs_setup.cpp` (a `constexpr` table) |
| `esp_inverse_kinematics.py` | `IK`, `getSpread_xyz` | `kinematics.h/.cpp` |
| `esp_legmover.py` | interpolation + UART output | `legmover.h/.cpp` (FreeRTOS task) |
| `esp_parse_update.py` | text protocol parser, joystick mapping | `parser.h/.cpp` |
| `esp_ble.py` | BLE NUS peripheral + LED | `ble_rc.h/.cpp` |
| `esp_now_rx.py` | ESP-NOW receiver | `espnow_rx.h/.cpp` |
| `esp_gait_*.py` (6) | gaits | `gaits/gait_walk.cpp`, `gait_ce.cpp`, … |
| `esp_gait_selector.py` | dispatcher | `gait_selector.cpp` |

---

## 3. How the PlatformIO project would be laid out

PlatformIO expects `platformio.ini` at the project root and the sources in `src/`. This folder (`Robot/src`) currently holds the Python files, so **don't create the C++ project inside it**. Two clean options:

1. Create a sibling folder, e.g. `Robot/firmware_cpp/`, as the PlatformIO project. This keeps the MicroPython version runnable as a reference, which I recommend.
2. Or move the Python to `Robot/micropython/` and make `Robot/` the PlatformIO project root.

Suggested structure:

```
firmware_cpp/
├── platformio.ini
├── include/
│   └── config.h            # pins, link lengths, limits, UUIDs, default RC values
├── src/
│   ├── main.cpp
│   ├── context.h / .cpp
│   ├── leg.h / .cpp
│   ├── legs_setup.cpp
│   ├── kinematics.h / .cpp
│   ├── legmover.h / .cpp
│   ├── parser.h / .cpp
│   ├── ble_rc.h / .cpp
│   ├── espnow_rx.h / .cpp
│   ├── gait_selector.h / .cpp
│   └── gaits/
│       ├── gait_walk.cpp
│       ├── gait_ce.cpp
│       ├── gait_leg.cpp
│       ├── gait_roll.cpp
│       ├── gait_wavl.cpp
│       └── gait_wavr.cpp
└── test/
    └── test_native/        # unit tests for IK, parser, legmover math (run on the PC)
```

Example `platformio.ini`:

```ini
[env:esp32dev]
platform      = espressif32
board         = esp32dev            ; change to match your exact board
framework     = arduino
monitor_speed = 115200
lib_deps      =
    h2zero/NimBLE-Arduino@^1.4.2    ; pin a major version, the API changed in 2.x
build_flags   = -O2

; Host-side tests of the pure-math modules (IK, parser, legmover interpolation)
[env:native]
platform   = native
test_build_src = yes
build_src_filter = -<*> +<kinematics.cpp> +<parser.cpp> +<leg.cpp> +<context.cpp>
```

Notes on toolchain versions:
- The official PlatformIO `espressif32` platform has historically shipped **Arduino-ESP32 core 2.x**. Core 3.x is available through the community **pioarduino** platform fork. Either works for this project. A few APIs differ between them, notably the ESP-NOW receive-callback signature and the hardware-timer API, so pick one and stick with it.
- NimBLE-Arduino is lighter than the default Bluedroid stack. That matters because BLE and Wi-Fi (for ESP-NOW) run **at the same time** here.

---

## 4. Translation plan, module by module

### 4.1 Shared state (`esp_context.py` → `context.h`)

The Python `RC_data` dict holds mixed types: strings, ints, floats, and sometimes numbers stored as strings (see 5.4). In C++, replace it with a typed struct and an enum:

```cpp
enum class Gait : uint8_t { STOP, WALK, CE, LEG, ROLL, WAVL, WAVR };
enum class JMode : uint8_t { STEER, SIDES, SHIFT, TILT };

struct RcData {
    Gait  gait       = Gait::STOP;
    int   spread     = 115;
    int   height     = 120;
    int   raise      = 55;
    float turn_angle = 0;
    int   speed      = 0;
    float dx = 0, dy = 0;
    float rx = 0, ry = 0, rz = 0;
    int   espi       = 90;   // ms
    int   servoi     = 150;  // ms
    int   ce_value   = 100;
    int   leg_num = 0, coxa = 0, femur = 0, tibia = 0;
    JMode j_mode     = JMode::STEER;
    int   j_x = 0, j_y = 0;
};

extern RcData       rc;
extern volatile bool legmover_on;
extern float        motion_smooth_rate;   // written by gaits AND by the parser
extern SemaphoreHandle_t stateMutex;      // see §5.2
```

`last_comandStr`, `in_transition` and `motor_max_speed` are never used and can be dropped.

### 4.2 Leg (`esp_Leg_class.py` → `leg.h`)

```cpp
struct Leg {
    uint8_t number;
    float   leg_angle;                 // 0, 60, 120 … 300
    float   origin_distance = 41, coxa_length = 10,
            femur_length = 81, tibia_length = 134;
    float   T2offset = 0, T3offset = -7, T4offset = 23;
    uint8_t pins[3];
    int     coxa_limits[2]  = {-29, 29};
    int     femur_limits[2] = {-70, 90};
    int     tibia_limits[2] = {-90, 36};
    int     calibration[3]  = {0, 0, 0};
    std::array<float,3> past{}, current{}, target{};
    bool    on_target = false;

    bool isOnTarget();                 // see §5.1 – aliasing semantics!
};
extern Leg legs[6];
```

`esp_legs_setup.py` becomes a constant table holding the channel numbers `{1,2,3}, {6,7,8}, …` and the calibration offsets `{3,9,7}, {-5,7,3}, …`.

### 4.3 Inverse kinematics (`esp_inverse_kinematics.py` → `kinematics.cpp`)

This is pure math and translates almost one-to-one: `IK(const Leg&, float x, float y, float z) -> std::array<int,3>` and `getSpread_xyz(...)`. Points to watch:

- The Python wraps everything in `try/except` and returns `leg.current_angles` on any error. In practice that error is `acos` getting an argument outside [-1, 1] (an unreachable point), which raises `ValueError: math domain error`. **C++ `acosf` does not throw; it returns NaN.** You must check explicitly, either by testing `std::isnan` on the result or by clamping/rejecting the argument, and return the current angles. Otherwise NaN reaches the servo pulses.
- Use `float`, not `double`. The ESP32 FPU is single precision only, and MicroPython on ESP32 also uses single-precision floats, so `float` matches the current numeric behaviour and is fast. `double` is software-emulated and slow.
- `round()` in Python 3 rounds halves to even (`round(2.5) == 2`), but `std::round` rounds halves away from zero. To match exactly, use `std::nearbyint` / `lrintf`, which use the default round-to-nearest-even mode. The difference only appears on exact .5 values, which are rare but possible.
- Lines 13–15 contain a bug that a faithful port would carry over: `if y==0: x+=...` and `if z==0: x+=...` both nudge `x`, not `y`/`z`. Also, adding `0.0000001` to a number like 41.0 has no effect in single precision. Neither causes a crash because no division uses those variables directly, but it's worth knowing.

### 4.4 Leg mover (`esp_legmover.py` → `legmover.cpp`)

This becomes a FreeRTOS task:

```cpp
void legmoverTask(void*) {
    TickType_t last = xTaskGetTickCount();
    int substep = 0;
    for (;;) {
        if (legmover_on) {
            // 1. read rc.espi / rc.servoi / rc.speed  (under mutex)
            // 2. interpolate or low-pass current toward target  (§5.1)
            // 3. build "#1P1523#2P...T150\r\n" into a fixed char buffer (snprintf)
            Serial2.write(buf, len);
        }
        vTaskDelayUntil(&last, pdMS_TO_TICKS(rc.espi));   // drift-free period
    }
}
```

- `uart = machine.UART(2, 9600)` → `Serial2.begin(9600, SERIAL_8N1, RX=16, TX=17)`. MicroPython's UART2 defaults are TX=GPIO17 and RX=GPIO16, the same as Arduino's `Serial2`, so the wiring doesn't change. State the pins explicitly anyway.
- Build the command string with `snprintf` into a stack buffer (about 6 legs × 3 joints × 10 chars + `T…` ≈ 200 bytes) rather than repeated `String +=`, to avoid heap fragmentation.
- At 9600 baud, ~190 characters take about **200 ms** to transmit, longer than the 90 ms loop period. MicroPython's `uart.write` returns once the bytes are queued in the TX buffer. With Arduino, size the TX buffer (`Serial2.setTxBufferSize(512)` before `begin`) or `write` will block. The same issue exists in the current code; C++ only makes it more visible. Raising the controller baud rate, if it supports that, would help both versions.
- `deg2pulse` uses `int(...)`, which truncates toward zero, the same as a C++ `(int)` cast. Good.

### 4.5 Parser (`esp_parse_update.py` → `parser.cpp`)

Split on `;`, then on the first `:`, then dispatch by key. Use `strtok_r`, or `std::string_view` and `strtol`/`strtof`, with no heap allocation. Keep the special case for `J_XY:x|y` and the four joystick modes. `log_scale_map` is never called and can be skipped. Section 5 covers several subtle behaviours you need to decide on.

### 4.6 BLE (`esp_ble.py` → `ble_rc.cpp`, NimBLE-Arduino)

- Create a server and a service `6E400001-…` with RX characteristic `6E400002-…` (WRITE) and TX characteristic `6E400003-…` (NOTIFY). Advertise the name `"KULYA v4 OpenSource DIY"`.
- `onConnect` turns the LED on and stops blinking. `onDisconnect` sets `rc.gait = Gait::STOP`, restarts advertising and starts blinking again.
- `onWrite` on RX: take the value, trim it, and **pass it to the parser through a FreeRTOS queue**. Don't parse inside the BLE callback, which runs on the BLE host task on core 0 (see §5.2).
- The LED blink (`Timer(0)` at 100 ms) becomes a FreeRTOS software timer (`xTimerCreate`) that toggles GPIO2.
- `send()` is never used, but it's easy to keep through `txChar->notify()`.
- Side note: `gap_advertise(100, …)` asks MicroPython for a 100 **µs** interval, which the stack clamps to the BLE minimum. In NimBLE you'd set the interval in 0.625 ms units, e.g. 100 ms.
- MicroPython characteristics default to a 20-byte buffer. NimBLE accepts writes up to the negotiated MTU, so if the phone app ever sends longer strings, the C++ version will receive them whole where Python might have truncated them. That's a harmless improvement.

### 4.7 ESP-NOW (`esp_now_rx.py` → `espnow_rx.cpp`)

- Python **polls** `e.recv(0)` from a 50 ms software timer. In C++, register a callback with `esp_now_register_recv_cb`. It runs in the Wi-Fi task, so copy the payload into the **same queue** the BLE callback uses. This removes the 50 ms polling latency.
- `WiFi.mode(WIFI_STA); esp_now_init();` and print `WiFi.macAddress()`. The physical remote needs this address, so keep the print.
- The callback signature differs between core 2.x `(const uint8_t* mac, const uint8_t* data, int len)` and core 3.x `(const esp_now_recv_info_t* info, const uint8_t* data, int len)`.
- Both sides must use the same Wi-Fi channel. The default is the same as today, so no change is needed unless you later connect to an access point.

### 4.8 Gaits and selector

- `gait_selector()` becomes a loop in its own task, or simply in Arduino's `loop()`, that switches on `rc.gait`.
- Each gait becomes a function `void gaitWalk()`, etc., with the same `while (rc.gait == Gait::WALK) { … }` structure. **Every one of those loops needs a `vTaskDelay(1)` or similar yield** (§5.3).
- Python module-level variables in `esp_gait_wavl.py` / `wavr.py` (frame, spread_radius, …) become `static` variables in their `.cpp` files.
- `gait_walk`'s inner `move_to_frame` closure reads the loop's current `turn_angle`, `dx`, … In C++, make it a lambda capturing by reference (`[&]`) or pass the values explicitly.
- `gait_roll` reads `RC_data["roll_range"]` and `RC_data["roll_turn"]`, which **don't exist** in `esp_context.RC_data` (they're commented out). In Python this raises `KeyError`, which kills the main thread and with it `gait_selector`. After that the robot stops responding to gait changes while legmover keeps running. A typed C++ struct won't compile against those fields, so you must decide: add `roll_range`/`roll_turn` to the struct, or leave ROLL unimplemented and have it fall back to STOP.

---

## 5. Things a straight translation would get wrong

These are places where Python semantics differ from C++ semantics. A "looks the same" translation would compile, run, and **move the robot differently**. Decide on each one deliberately.

### 5.1 List aliasing changes the leg motion (most important)

In Python, `a = b` for lists makes both names point to **the same list**. The code does this in several places:

- `esp_Leg_class.is_on_target`: `self.past_angles = self.target_angles`
- `esp_legmover.py:77`: `leg.current_angles = leg.target_angles`
- `esp_gait_ce.py:43-44`: `target = current; past = current` (all three become one list)
- `esp_gait_roll.py`, `esp_gait_leg.py:41`: similar

After those lines, writing `leg.current_angles[i] = …` **also changes** `target_angles` and/or `past_angles`. In C++ with `std::array` (value semantics), assignment copies, so the lists stay independent.

Concrete effect in **WALK at speed ≥ 1**:
1. `legmover` reaches the end of a step and runs `current = target`. Now current **is** target.
2. `gait_walk` calls `is_on_target()`, which is true (same object). It sets `past = target`, so all three names point at one list.
3. `gait_walk` assigns a **new** list from `IK()` to `target`. Now `current` and `past` are still the **same list**, and `target` is separate.
4. `legmover` computes `current[i] = past[i] + substep*(target[i]-past[i])/n`. Because `current` *is* `past`, each update also moves `past`. The motion is then **not** a linear interpolation from the old pose. It's a compounding approach: each step covers `substep/n` of the *remaining* distance, with `substep` growing 1, 2, 3, … until it snaps to the target.

A C++ port with copies gives true linear interpolation instead. The gait timing and feel will change, possibly for the better, but it won't match what you tuned on the robot. Options:

- **(a) Reproduce exactly:** write the interpolation as `current[i] = current[i] + substep*(target[i]-current[i])/n` whenever the Python would have had `past` aliased to `current`. In practice that's always after the first step, so you can simply use that formula and drop `past` from the update.
- **(b) Use proper linear interpolation** (`past` kept as a real copy, `substep` reset when a new target arrives) and re-tune `espi`/`servoi`/speed on the robot.

I recommend (a) for the first port so you can validate against the Python behaviour, then switch to (b) as a deliberate improvement if you want it.

In the **speed == 0 low-pass** branch, aliasing makes the filter a no-op when `current` is `target`, and C++ copies give the same result. For `gait_ce`, the three angles being one list just means "set the pose immediately", which in C++ means assigning all three arrays.

Related point: `is_on_target()` uses **exact equality** of float lists. It only becomes true because legmover snaps `current` to `target`, either through aliasing or when the difference is under 0.5°. Keep the snap logic in C++ and compare with `==` exactly as the Python does. If you switch to option (b), make sure the snap still happens, or gaits will never advance frames.

### 5.2 Real concurrency: MicroPython's GIL is hiding race conditions

MicroPython on ESP32 has a **global interpreter lock**, so only one piece of Python runs at a time, even with `_thread`, timer callbacks and BLE IRQs. That accidentally makes `RC_data` and the leg lists safe to share.

In C++ on FreeRTOS, the BLE stack and Wi-Fi run on core 0, your tasks run on core 1, and **everything really runs in parallel**. Shared data then needs protection:

- Have BLE and ESP-NOW callbacks only push the raw message into a `QueueHandle_t`. A single consumer task parses it and updates `rc`. Only one writer means far fewer races.
- Protect `rc`, `motion_smooth_rate` and the legs' `target/current/past` arrays with a mutex (`xSemaphoreCreateMutex`), or copy a snapshot under a short `portENTER_CRITICAL` section.
- Keep `legmover` and the gait task **pinned to the same core** (core 1), which also simplifies things.
- **Don't use `std::string` for shared fields** like the gait name. Concurrent reads and writes are undefined behaviour. The `enum` from §4.1 solves this.

### 5.3 Busy loops would trigger the watchdog

`gait_walk`, `gait_ce`, `gait_leg`, `gait_wavl` and `gait_wavr` all spin in `while` loops **with no sleep**. MicroPython gets away with this because the GIL is released periodically. In C++ a tight loop never yields, which starves lower-priority tasks on that core, including the IDLE task, and the **task watchdog resets the chip** after about 5 s. Each loop iteration needs `vTaskDelay(1)` (or `pdMS_TO_TICKS(5)`). This also stops the gait from recomputing IK hundreds of thousands of times per second for no benefit.

### 5.4 Operator precedence in `gait_walk` (lines 129 and 133)

```python
if (speed <= 0) & (frame == 0 | frame == 2):
if (speed <= 0) & (frame == 1 | frame == 3):
```

In **Python**, `|` binds tighter than `==`, and comparisons chain. So `frame == 0 | frame == 2` means `frame == (0|frame) == 2`, which is effectively **`frame == 2`**. The second condition is effectively **`frame == 3`**.

In **C++**, `==` binds tighter than `|`, so the same text means `(frame==0) || (frame==2)`. A copy-paste translation therefore **changes which frames trigger the "standing still" logic**.

Also, the first `if` sets `speed = 25`, so the second `if` (evaluated right after) is false in that case and falls into `else`. To reproduce the current behaviour exactly:

```cpp
if (speed <= 0 && frame == 2) speed = 25;
if (speed <= 0 && frame == 3) { raise_h = 0; shift_dx = -dx; shift_dy = -dy; }
else { /* advance frames */ }
```

The intended logic was probably `frame == 0 || frame == 2` and `frame == 1 || frame == 3`. Fixing it is a behaviour change, so decide separately.

### 5.5 Joystick angle is rounded to whole radians

`esp_parse_update.py:61`: `theta = round(atan2(J_y, J_x))` rounds the **radian** angle to an integer. The joystick direction is therefore snapped to one of 7 values (-3 … 3 rad, about 57° apart) before `J_x`/`J_y` are rebuilt. That's almost certainly unintended, but it's what the robot does today. Reproduce it (`lrintf(atan2f(...))`) for a faithful port, or remove the rounding as a deliberate fix.

### 5.6 Dynamic typing in the parser

- `value.isdigit()` is false for **negative numbers** ("-20") and decimals ("12.5"), so those values are stored as **strings** in `RC_data`. Later code calls `int(RC_data[...])`. `int("-20")` works, but `int("12.5")` raises `ValueError` **inside the gait or legmover thread**, which kills it silently (legmover runs in a `_thread`). A typed C++ parser using `strtol`/`strtof` handles both formats. That's a behaviour difference in your favour, but note that decimals will now be accepted rather than crashing.
- A non-numeric value sent for a numeric key (e.g. `speed:abc`) is accepted by Python and crashes later. In C++, reject it at parse time.
- Joystick modes write **floats** (`J_x * .45`) into fields that other code passes through `int()`, which truncates toward zero. Keep `dx`, `dy`, `rx`, `ry` as `float` in the struct and cast with `(int)` at the same places the Python uses `int()`, so truncation matches.
- `rx`/`ry` go through `int(rx)/100` in `gait_walk`: integer truncation first, then true division, which gives a float. In C++ that's `(int)rc.rx / 100.0f`. Note the **`.0f`**: `(int)rc.rx / 100` would do integer division and give 0 for most values.
- `turn_angle` in "steer" mode is `round(J_x * .10)`. Python rounds halves to even, so use `lrintf` to match.

### 5.7 Other small things noticed

- `motion_smooth_rate` is a single global written by the parser (shift/tilt modes), by several gaits, and at import time by `wavl`/`wavr`/`legmover`. Import order sets the initial value. In C++, initialise it explicitly to the value it effectively has at startup. `esp_legmover` sets `.2` first, then `esp_gait_selector` imports `wavr` and `wavl`, which both set `.25`, so it starts at `.25`.
- `esp_gait_walk.py` defines module-level copies of `turn_angle`, `speed`, … that are never used, because the function uses locals. The `I2C`/`mpu6050` imports and the gyro variables are unused. These can be dropped.
- `boot.py`'s 3-second "press Ctrl-C to update" delay isn't needed in C++. Flashing goes through the ROM bootloader. You can keep a short delay so the serial monitor catches the startup prints.
- `esp_gait_leg.py` indexes `legs[leg_num]` with no bounds check. Python would raise `IndexError` for `leg_num ≥ 6`; C++ would read or write random memory. Add a range check.

---

## 6. Suggested migration process

1. **Set up the PlatformIO project** in a separate folder (§3). Get a "hello" build to flash and print on the serial monitor.
2. **Port the pure logic first**: `Leg`, the legs table, `IK`, `getSpread_xyz`, the parser and the legmover math. Build them for the `native` environment and **unit-test them on your PC**.
3. **Create a golden reference from the Python.** Run `esp_inverse_kinematics.py` and `esp_parse_update.py` under desktop CPython (stub out `machine`), feed in a set of inputs, and save the outputs. Feed the same inputs to the C++ functions and compare. This catches the issues in §5 mechanically instead of on the robot.
4. **Add the hardware layers** one at a time: UART output (check the command string on a logic analyser or a USB-serial adapter, which should be byte-identical to the Python output), then ESP-NOW, then BLE with the phone app.
5. **Add the gaits.** Start with CE and LEG (simple), then WALK, then wavl/wavr.
6. **Test with the robot lifted off the ground** before letting it stand.
7. Only after it matches the Python behaviour, decide which of the bugs in §5 to fix, one at a time.

Rough size: about **1,200–1,800 lines of C++**. For someone comfortable with C++ and the ESP32, expect a few focused days for the port and another day or two for testing and tuning.

---

## 7. Is it worth it? Trade-offs

**What you gain**
- **Speed and timing:** IK in compiled single-precision float is 10–100× faster than interpolated MicroPython. `vTaskDelayUntil` gives a jitter-free legmover period, and there are no garbage-collector pauses.
- **Robustness:** type checking catches errors like the `roll_range` KeyError, the string-vs-int confusion and missing fields at compile time instead of killing a thread at runtime.
- **True dual-core use:** radio stacks on core 0, motion on core 1.
- **Ecosystem:** OTA updates, ESP-IDF features, an easier path to adding the MPU6050 / sensor fusion that's sketched in `esp_gait_walk.py`, plus debugging with a JTAG probe in PlatformIO.
- **Faster boot and lower RAM use.**

**What you give up**
- **The REPL and live editing.** Today you can change a `.py` file and re-run in seconds. With C++, every change is compile + flash (typically 10–30 s with PlatformIO).
- **Concurrency safety is now your job** (§5.2). The GIL was quietly protecting you.
- Python-style "just change a value at runtime" tweaking needs to be replaced, for example by adding more RC parameters or a serial command console.

**Bottom line:** the port is feasible and fairly mechanical for most files. The real work is in §5: the aliasing in the leg motion, concurrency, watchdog yields, operator precedence and parser typing. Decide those deliberately, compare against the Python output, and the C++ version can behave the same as today, or better if you choose to fix the bugs listed.
