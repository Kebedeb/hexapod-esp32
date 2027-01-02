/**
 * @file servo_out.h  (env: robot)
 * @brief The only code that touches servo hardware: PCA9685 (16 servos) + 2 direct GPIO servos.
 *
 * Owns:       the PCA9685, its OE pin, the I2C bus, the direct servo pins, and the last commanded
 *             angle of every joint.
 * Depends on: config.h, calibration.h, servo_math, Adafruit PWM Servo Driver, ESP32Servo.
 * Replaces:   the UART output to the USC-1 controller in legacy/robot_py/esp_legmover.py.
 *
 * Order of use: servoBegin(), softStart(), then writeJoint(). Nothing drives a servo before
 * softStart(). None of these functions is thread or ISR safe: call them from one task only.
 */
#pragma once

/**
 * Switch every output off and set up the PCA9685. Call this first thing in setup(). The PCA9685
 * keeps driving its last pulses when only the ESP32 resets, so "all off" is the first I2C command.
 * @return false if the PCA9685 doesn't answer or wasn't configured correctly. All outputs then stay
 *         off, and softStart() and writeJoint() refuse to run.
 */
bool servoBegin();

/**
 * Move all joints to the reference pose, one every SOFT_START_STEP_MS, the two direct servos last.
 * Also used to go back to the reference pose later. Blocks for about 1.5 s.
 * @return false if servoBegin() failed or a write to the PCA9685 failed.
 */
bool softStart();

/**
 * Move one joint. The angle is clamped to the joint's limits. Turns the joint on if it was off.
 * @param leg       Leg number, 0..5.
 * @param joint     COXA, FEMUR or TIBIA.
 * @param angle_deg Joint angle in degrees.
 * @return false, with nothing sent, if softStart() hasn't run or an argument is invalid (including
 *         NaN). Also false if the PCA9685 didn't accept the write.
 */
bool writeJoint(int leg, int joint, float angle_deg);

/** Switch all 18 servo outputs off: the servos go limp. @return false if the PCA9685 didn't answer. */
bool servoAllOff();

/**
 * Last angle sent to a joint.
 * @param leg   Leg number, 0..5. Not checked.
 * @param joint COXA, FEMUR or TIBIA. Not checked.
 * @return Angle in degrees, after clamping. The reference angle if nothing was sent yet.
 */
float jointAngleDeg(int leg, int joint);
