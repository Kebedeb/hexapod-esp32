/**
 * @file servo_math.h
 * @brief Converts a joint angle to a servo pulse (PLAN.md section 4).
 *
 * Owns:       the formula and the absolute 500..2500 us pulse limits.
 * Depends on: nothing (pure logic). The calibration values are passed in.
 * Replaces:   deg2pulse() and the "3000 - ..." / T2..T4offset logic in
 *             legacy/robot_py/esp_legmover.py.
 */
#pragma once

constexpr int PULSE_MIN_US = 500;      ///< no servo may ever get a shorter pulse
constexpr int PULSE_MAX_US = 2500;     ///< no servo may ever get a longer pulse
constexpr int PULSE_CENTER_US = 1500;
constexpr float US_PER_DEG = 2000.0f / 180.0f;

/** Calibration of one joint. */
struct JointCalibration {
  int trim_us;    ///< added to 1500 us to reach the reference pose exactly
  int dir;        ///< +1 or -1: which way a longer pulse moves the angle
  float ref_deg;  ///< joint angle in the reference pose
  float min_deg;  ///< lowest allowed angle
  float max_deg;  ///< highest allowed angle
};

/**
 * Limit an angle to the joint's allowed range.
 * @param cal       Calibration of the joint.
 * @param angle_deg Requested angle, in degrees.
 * @return Angle within min_deg..max_deg. NaN gives ref_deg, so it can never reach a servo.
 * Thread and ISR safe (no shared state).
 */
float clampAngleDeg(const JointCalibration& cal, float angle_deg);

/**
 * Convert a joint angle to a servo pulse.
 * @param cal       Calibration of the joint.
 * @param angle_deg Joint angle in degrees. Clamped to the joint's range first.
 * @return Pulse in microseconds, always within PULSE_MIN_US..PULSE_MAX_US.
 * Thread and ISR safe (no shared state).
 */
int angleToPulseUs(const JointCalibration& cal, float angle_deg);
