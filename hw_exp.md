# Hardware wiring

**What changed (newest first)**
- 2027-01-01, Phase 1: full wiring guide for the servos. Pins and channels match `src/robot/config.h`.
- 2026-12-31, Phase 0.1: the ESP32 5V feed has its own plug.
- 2026-12-25, Phase 0: first version.

Status: the robot wiring below is for Phase 1 and **not yet verified on hardware**. Do all of it with the battery disconnected.

---

# Robot

## 1. Number the legs

- **If you numbered the legs when you measured the trims, keep those numbers.** Each trim belongs to one physical leg.
- Otherwise, pick any leg as leg 0.
- Count **counterclockwise, seen from above**: 0, 1, 2, 3, 4, 5. Mark the numbers on the body.

## 2. Power

```
battery (2S) ─► 8.4 V charge board ─► switch ─┬─► Mini560 #1 (5 V) ─► PCA9685 V+ terminal (16 servos)
                                              │
                                              └─► Mini560 #2 (5 V) ─┬─► 2 direct servos (leg 5 femur, tibia)
                                                                    └─► own plug ─► ESP32 5V/VIN pin
```

- [ ] Battery → charge board → switch → inputs of both Mini560s.
- [ ] Mini560 #1 output → PCA9685 **V+ screw terminal**.
- [ ] Mini560 #2 output → red wires of the 2 direct servos.
- [ ] Mini560 #2 output → ESP32 **5V/VIN** pin, **through its own plug**. Unplug it whenever USB is connected.
- [ ] One 1000 µF capacitor across each Mini560's 5 V output. The striped leg goes to ground.
- [ ] All grounds joined: both Mini560s, PCA9685, ESP32 and the 2 direct servos.

## 3. PCA9685 to ESP32

| PCA9685 pin | ESP32 |
|---|---|
| VCC | **3.3V** (never 5 V) |
| GND | GND |
| SDA | GPIO21 |
| SCL | GPIO22 |
| OE | GPIO27 |

VCC powers the chip. V+ powers the servos. They are different pins.

## 4. Servos

| Leg | Coxa | Femur | Tibia |
|---|---|---|---|
| 0 | PCA 0 | PCA 1 | PCA 2 |
| 1 | PCA 3 | PCA 4 | PCA 5 |
| 2 | PCA 6 | PCA 7 | PCA 8 |
| 3 | PCA 9 | PCA 10 | PCA 11 |
| 4 | PCA 12 | PCA 13 | PCA 14 |
| 5 | PCA 15 | **GPIO25** | **GPIO26** |

- **On the PCA9685:** brown wire on GND, red on V+, orange on PWM. Check the labels on the board.
- **The 2 direct servos:** orange to the GPIO, red to Mini560 #2, brown to ground. Don't power them from an ESP32 pin.

## 5. Before you power on

- [ ] With the PCA9685, servos and ESP32 **not yet connected to the Mini560 outputs**, switch on. Both outputs read about 5 V. Switch off, then connect them.
- [ ] Plus and minus are right at the battery, both Mini560s, V+, the ESP32 plug and both capacitors.
- [ ] The horns are on.
- [ ] **The robot is lifted**, with its feet off the table and the legs free to move. Hands clear: each servo can jump as it turns on.
- [ ] You can reach the switch.

## 6. Power-on order

| | Order |
|---|---|
| **With USB** (uploading) | ESP32 5V plug **out** → battery switch **on** → USB in → upload |
| **On battery** | USB **out** → battery switch off → ESP32 5V plug in → battery switch on |

The battery always goes on **before** USB, because the program starts as soon as USB is in. If the battery comes on later, all the servos start at once instead of one at a time. To finish, unplug USB first, then switch the battery off.

## Status LED (GPIO2)

| LED | Meaning in Phase 1 |
|---|---|
| On | Holding the pose |
| Fast blink | The PCA9685 doesn't answer, so the servos stay off. Check VCC, GND, SDA and SCL |
| Off | Starting up, or switched off with the `off` command |

From Phase 3 on: blinking = no remote link, on = linked.

---

# Remote — planned (Phase 4)

1 × 18500 cell → 5 V charge/boost module → ESP32 **5V/VIN** pin. Disconnect that 5 V feed before plugging in USB.

Buttons connect their pin to ground when pressed.

| Input | GPIO | Function |
|---|---|---|
| Joystick X | 35 | |
| Joystick Y | 34 | |
| b0 (stick click) | 32 | collapse / expand |
| b1 | 14 | tilt / shift |
| b2 | 27 | wave right leg |
| b3 | 26 | wave left leg |
| b4 | 25 | steer / sides, and walk |
| b5 | 33 | body height, and walk |

One of the 6 ring buttons is unwired. Which one is still to be confirmed.
