/**
 * @file servo_out.cpp  (env: robot)
 * @brief PCA9685 + direct servo output, with a safe start-up.
 *
 * Owns:       see servo_out.h.
 * Depends on: see servo_out.h.
 * Replaces:   the UART output to the USC-1 controller in legacy/robot_py/esp_legmover.py.
 */
#include "servo_out.h"

#include <Adafruit_PWMServoDriver.h>
#include <Arduino.h>
#include <ESP32Servo.h>
#include <Wire.h>

#include <cmath>

#include "calibration.h"
#include "config.h"
#include "servo_math.h"

namespace {

constexpr uint8_t FULL_OFF_BIT = 0x10;  // bit 4 of ALL_LED_OFF_H switches every channel off
constexpr int PCA_TICKS = 4096;         // ticks per PWM period
constexpr int PCA_TRIES = 10;           // it may still be powering up
constexpr uint32_t PCA_RETRY_MS = 50;

// Divider that gives SERVO_FREQ_HZ, and the pulse length of one tick that follows from it.
constexpr int PCA_PRESCALE = static_cast<int>(
    static_cast<float>(PCA_OSC_HZ) / (PCA_TICKS * SERVO_FREQ_HZ) + 0.5f) - 1;
constexpr float PCA_US_PER_TICK = (PCA_PRESCALE + 1) * 1.0e6f / static_cast<float>(PCA_OSC_HZ);

Adafruit_PWMServoDriver pca(PCA_I2C_ADDRESS);

// Left at ESP32Servo's default 10-bit resolution, like servo_center: the trims were measured that
// way. One step is about 20 us (1.8 deg), so small jogs may not move these two.
Servo leg5_femur;
Servo leg5_tibia;

float angles_deg[LEG_COUNT][JOINT_COUNT];
bool ready = false;    // servoBegin() succeeded
bool started = false;  // softStart() has begun: servos may be driven

/** Send ALL_LED_OFF directly, so it works before the driver library is set up. */
bool pcaAllOff() {
  Wire.beginTransmission(PCA_I2C_ADDRESS);
  Wire.write(PCA9685_ALLLED_OFF_H);
  Wire.write(FULL_OFF_BIT);
  return Wire.endTransmission() == 0;
}

/** Send a pulse to one joint. The pulse must already be clamped. */
bool writePulse(int leg, int joint, int pulse_us) {
  const int channel = PCA_CHANNEL[leg][joint];
  if (channel != DIRECT) {
    // Not writeMicroseconds(): that reads the prescaler back each time, so a failed read would
    // send a wrong pulse.
    const uint16_t ticks = static_cast<uint16_t>(lroundf(pulse_us / PCA_US_PER_TICK));
    return pca.setPWM(static_cast<uint8_t>(channel), 0, ticks) == 0;
  }

  Servo& servo = (joint == FEMUR) ? leg5_femur : leg5_tibia;
  if (!servo.attached()) {
    servo.setPeriodHertz(SERVO_FREQ_HZ);
    servo.attach((joint == FEMUR) ? PIN_LEG5_FEMUR : PIN_LEG5_TIBIA, PULSE_MIN_US, PULSE_MAX_US);
  }
  servo.writeMicroseconds(pulse_us);
  return true;
}

}  // namespace

bool servoBegin() {
  // 1. All PCA9685 outputs off, before anything else.
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
  bool found = pcaAllOff();

  // 2. Second safeguard: OE high, and the direct servo pins held low (no pulses).
  digitalWrite(PIN_PCA_OE, HIGH);
  pinMode(PIN_PCA_OE, OUTPUT);
  for (int pin : {PIN_LEG5_FEMUR, PIN_LEG5_TIBIA}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }

  for (int leg = 0; leg < LEG_COUNT; ++leg) {
    for (int joint = 0; joint < JOINT_COUNT; ++joint) angles_deg[leg][joint] = REF_DEG[joint];
  }

  for (int i = 1; i < PCA_TRIES && !found; ++i) {
    delay(PCA_RETRY_MS);
    found = pcaAllOff();
  }
  if (!found || !pca.begin()) return false;

  // 3. 50 Hz. Read it back, because a wrong prescaler would make every pulse wrong.
  pca.setOscillatorFrequency(PCA_OSC_HZ);
  pca.setPWMFreq(SERVO_FREQ_HZ);
  if (pca.readPrescale() != PCA_PRESCALE) return false;

  ESP32PWM::allocateTimer(0);
  ready = pcaAllOff();
  return ready;
}

bool softStart() {
  if (!ready) return false;
  started = true;
  digitalWrite(PIN_PCA_OE, LOW);  // safe: every channel is still off on the first run

  // Leg 5 femur and tibia come last in this order: those are the two direct servos.
  bool ok = true;
  for (int leg = 0; leg < LEG_COUNT; ++leg) {
    for (int joint = 0; joint < JOINT_COUNT; ++joint) {
      ok = writeJoint(leg, joint, REF_DEG[joint]) && ok;
      delay(SOFT_START_STEP_MS);
    }
  }
  return ok;
}

bool writeJoint(int leg, int joint, float angle_deg) {
  if (!started || std::isnan(angle_deg)) return false;
  if (leg < 0 || leg >= LEG_COUNT || joint < 0 || joint >= JOINT_COUNT) return false;

  const JointCalibration cal = jointCalibration(leg, joint);
  if (!writePulse(leg, joint, angleToPulseUs(cal, angle_deg))) return false;
  angles_deg[leg][joint] = clampAngleDeg(cal, angle_deg);
  return true;
}

bool servoAllOff() {
  leg5_femur.release();
  leg5_tibia.release();
  return pcaAllOff();
}

float jointAngleDeg(int leg, int joint) { return angles_deg[leg][joint]; }
