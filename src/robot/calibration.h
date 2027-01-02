/**
 * @file calibration.h  (env: robot)
 * @brief Measured servo calibration: trims, directions, reference pose and joint limits.
 *
 * Owns:       all per-servo numbers (PLAN.md section 4). Don't change the trims unless asked to.
 * Depends on: config.h, lib/hexa_core/servo_math.h.
 * Replaces:   the calibration lists in legacy/robot_py/esp_legs_setup.py (now obsolete).
 */
#pragma once

#include "config.h"
#include "servo_math.h"

/// Trims in us, measured 2026-12-25. They belong to the physical legs they were measured on.
constexpr int TRIM_US[LEG_COUNT][JOINT_COUNT] = {
    // coxa, femur, tibia
    {60, 90, 0},     // leg 0
    {60, -110, 0},   // leg 1
    {60, 90, -50},   // leg 2
    {70, 0, 0},      // leg 3
    {30, 0, -40},    // leg 4
    {0, 0, 0},       // leg 5
};

/// Which way a longer pulse moves each joint: coxa, femur, tibia.
constexpr int DIR[JOINT_COUNT] = {+1, +1, -1};

/// Joint angles in the reference pose: coxa, femur, tibia.
constexpr float REF_DEG[JOINT_COUNT] = {0.0f, 7.0f, -23.0f};

/** Allowed angle range of one joint, in degrees. */
struct AngleRange {
  float min_deg;
  float max_deg;
};

/// Allowed range of every joint. PLACEHOLDERS: these are the IK limits from PLAN.md section 5, not
/// measured ones, so a joint may hit the body before it reaches them. To be measured later.
constexpr AngleRange LIMITS_DEG[LEG_COUNT][JOINT_COUNT] = {
    // coxa, femur, tibia
    {{-29, 29}, {-70, 90}, {-90, 36}},  // leg 0
    {{-29, 29}, {-70, 90}, {-90, 36}},  // leg 1
    {{-29, 29}, {-70, 90}, {-90, 36}},  // leg 2
    {{-29, 29}, {-70, 90}, {-90, 36}},  // leg 3
    {{-29, 29}, {-70, 90}, {-90, 36}},  // leg 4
    {{-29, 29}, {-70, 90}, {-90, 36}},  // leg 5
};

/**
 * Collect the calibration of one joint.
 * @param leg   Leg number, 0..5. Not checked.
 * @param joint COXA, FEMUR or TIBIA. Not checked.
 * @return Calibration for angleToPulseUs().
 * Thread and ISR safe (constant data).
 */
inline JointCalibration jointCalibration(int leg, int joint) {
  const AngleRange& range = LIMITS_DEG[leg][joint];
  return {TRIM_US[leg][joint], DIR[joint], REF_DEG[joint], range.min_deg, range.max_deg};
}
