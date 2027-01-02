/**
 * @file servo_math.cpp
 * @brief Implementation of the angle to pulse conversion.
 *
 * Owns:       nothing.
 * Depends on: servo_math.h, <cmath>.
 * Replaces:   deg2pulse() in legacy/robot_py/esp_legmover.py.
 */
#include "servo_math.h"

#include <cmath>

float clampAngleDeg(const JointCalibration& cal, float angle_deg) {
  if (std::isnan(angle_deg)) return cal.ref_deg;
  if (angle_deg < cal.min_deg) return cal.min_deg;
  if (angle_deg > cal.max_deg) return cal.max_deg;
  return angle_deg;
}

// CHANGE vs legacy: one formula with measured trims and a reference pose replaces the per-joint
// offsets, and the result is clamped (legacy had no limits).
int angleToPulseUs(const JointCalibration& cal, float angle_deg) {
  const float offset_deg = clampAngleDeg(cal, angle_deg) - cal.ref_deg;
  const float pulse_us = static_cast<float>(PULSE_CENTER_US + cal.trim_us) +
                         static_cast<float>(cal.dir) * offset_deg * US_PER_DEG;
  const int rounded_us = static_cast<int>(lroundf(pulse_us));
  if (rounded_us < PULSE_MIN_US) return PULSE_MIN_US;
  if (rounded_us > PULSE_MAX_US) return PULSE_MAX_US;
  return rounded_us;
}
