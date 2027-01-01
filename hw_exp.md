# Hardware wiring

**What changed (newest first)**
- 2026-12-31, Phase 0.1: the ESP32 5V feed has its own JST connector. The remote's 5 V goes to VIN. Outputs are also switched off over I2C at boot.
- 2026-12-25, Phase 0: first version, copied from `PLAN.md` section 3.

> **Nothing here has been verified on hardware yet, except the `servo_center` pin.** Each section says "verified in phase N" or "planned". From Phase 1 on, this file is generated from the constants in `src/robot/config.h`, `src/robot/calibration.h` and `src/remote/config.h`, which don't exist yet.

## Safety checklist (before every first power-on)

- [ ] Horns are on.
- [ ] The robot is lifted: body on a stand, feet off the table.
- [ ] Both buck outputs have been measured **with no load**, and read 5.0–5.3 V.
- [ ] Polarity has been checked at every connection: battery, both bucks, PCA9685 V+, ESP32 5V/VIN, both capacitors.
- [ ] All grounds are connected together.
- [ ] USB is unplugged before the ESP32's 5V connector goes in.
- [ ] You can reach the power switch.

---

# Robot

## Power wiring — planned (Phase 1)

```
2S 18500 pack ─► 8.4 V USB-C charger / protection ─► switch ─┬─► Buck #1 (5 V) ─► PCA9685 V+ terminal ─► 16 servos
(7.4 V nominal,                                              │
 8.4 V full)                                                 └─► Buck #2 (5 V) ─┬─► JST connector ─► ESP32 5V/VIN pin
                                                                                └─► 2 direct servos (leg 5 femur, tibia)
ESP32 3.3 V pin ─► PCA9685 VCC (logic)
```

- **Never connect USB and the ESP32's 5V connector at the same time.** Unplug the JST before plugging in USB. This applies until we confirm the board has a USB diode.
- The direct servos have their own connection to buck #2, so they stay powered when the JST is unplugged.
- Both bucks are Mini560 5 V modules: about 3 A continuous without a heatsink, 5 A peak.
- **Low battery:** the Mini560 needs about 2 V of headroom. Below about 7 V at the pack, the 5 V rails sag.
- **PCA9685 VCC and V+ are different pins.** VCC is 3.3 V logic. V+ is the 5 V servo supply.

## Ground and capacitors — planned (Phase 1)

- Connect all grounds together: both bucks, the PCA9685, the ESP32 and the direct servos.
- Put one 1000 µF capacitor across each 5 V servo rail. Watch the polarity.

## PCA9685 — planned (Phase 1)

I2C address 0x40, 400 kHz.

| PCA9685 pin | Connects to |
|---|---|
| VCC | ESP32 3.3 V |
| V+ | Buck #1, 5 V |
| GND | common ground |
| SDA | GPIO21 |
| SCL | GPIO22 |
| OE | GPIO27, active low. Held HIGH until the firmware is ready, so the outputs stay off |

**Two things keep the servos off at boot.** The firmware first sends "all outputs off" (ALL_LED_OFF) over I2C, because the PCA9685 keeps driving its last pulses if only the ESP32 resets. OE is the second safeguard.

Still to measure: the resistance from OE to GND on the PCA9685 board, with the power off (`PLAN.md` section 14).

## Servo channel map — planned (Phase 1)

| Leg | Coxa | Femur | Tibia |
|---|---|---|---|
| 0 | PCA 0 | PCA 1 | PCA 2 |
| 1 | PCA 3 | PCA 4 | PCA 5 |
| 2 | PCA 6 | PCA 7 | PCA 8 |
| 3 | PCA 9 | PCA 10 | PCA 11 |
| 4 | PCA 12 | PCA 13 | PCA 14 |
| 5 | PCA 15 | **GPIO25** | **GPIO26** |

Legs are numbered counterclockwise seen from above, 60° apart. Which physical leg is leg 0 is still open (`PLAN.md` section 14).

## Direct servo pins — planned (Phase 1)

| Servo | Signal | Power |
|---|---|---|
| Leg 5 femur | GPIO25 | Buck #2, 5 V |
| Leg 5 tibia | GPIO26 | Buck #2, 5 V |

Don't use GPIO14 for a servo: it emits PWM at boot.

## Status LED — planned (Phase 3)

GPIO2. Blinking = no remote link. Solid = linked.

## Bench tools

| Tool | Wiring | Status |
|---|---|---|
| `servo_center` | One servo's signal on GPIO13, with ground shared between the servo supply and the ESP32 | In use before Phase 0; recheck in Phase 0 |
| `pca_cal` | Jumper from the PCA9685 channel 0 signal pin to GPIO34 | planned (Phase 1) |

---

# Remote

## Power wiring — planned (Phase 4)

```
1 × 18500 cell ─► 1S charge / boost module (USB-C, 5 V 2 A) ─► ESP32 5V/VIN pin
```

The same USB rule applies: disconnect the 5 V feed before plugging USB into the ESP32.

## Joystick and buttons — planned (Phase 4)

These pins come from `legacy/remote_py/sender.py`. Buttons use the internal pull-up and connect to ground when pressed.

| Input | GPIO | Function |
|---|---|---|
| Joystick X | 35 | ADC1, 11 dB attenuation |
| Joystick Y | 34 | ADC1, 11 dB attenuation |
| b0 (stick click) | 32 | collapse / expand |
| b1 | 14 | tilt / shift |
| b2 | 27 | wave right leg |
| b3 | 26 | wave left leg |
| b4 | 25 | steer / sides, and walk |
| b5 | 33 | body height, and walk |

**Which physical button is which:** not known yet. There are 6 ring buttons plus the stick click, but only 6 inputs are used, so one ring button is unwired (`PLAN.md` section 14).
