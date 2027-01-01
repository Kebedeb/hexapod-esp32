/**
 * @file robot_state.h
 * @brief RobotState: everything the remote can set, with power-on defaults.
 *
 * Owns:       the struct definition and its defaults (PLAN.md section 9). Holds no instance and no
 *             lock; the shared instance and its mutex will live in src/robot/state.
 * Depends on: lib/protocol (Gait, JMode).
 * Replaces:   RC_data and motion_smooth_rate in legacy/robot_py/esp_context.py.
 *
 * Legacy RC_data also had J_x and J_y. Nothing ever read them, so they are not carried over.
 */
#pragma once

#include "protocol.h"

/** Robot command state. A plain value type: copy it to take a snapshot. */
struct RobotState {
  // ---- Modes ----
  protocol::Gait gait = protocol::Gait::STOP;
  protocol::JMode j_mode = protocol::JMode::STEER;

  // ---- Stance ----
  int spread_mm = 115;  ///< foot distance from the body center
  int height_mm = 120;  ///< body height above the feet
  int raise_mm = 55;    ///< how high a foot lifts during a step

  // ---- Motion ----
  int speed_pct = 0;            ///< 0..100; 0 means stand and follow smoothly
  float turn_angle_deg = 0.0f;  ///< turn per step
  float dx_mm = 0.0f;           ///< stride (walking) or body shift (standing), x
  float dy_mm = 0.0f;           ///< stride (walking) or body shift (standing), y

  // ---- Body rotation ----
  float rx_pct = 0.0f;  ///< tilt along x as a slope in percent: foot z changes by rx/100 per mm of x
  float ry_pct = 0.0f;  ///< tilt along y as a slope in percent: foot z changes by ry/100 per mm of y
  float rz_deg = 0.0f;  ///< body yaw

  // ---- Timing and smoothing ----
  int espi_ms = 90;     ///< duration of one interpolation substep
  int servoi_ms = 150;  ///< obsolete USC-1 move time; accepted and ignored (PLAN.md section 7)
  /// Low-pass share kept from the previous angle every 90 ms, 0..1. Higher is smoother and slower.
  /// 0.25 is the effective legacy start value: esp_context.py says .2, but the wave gait modules
  /// overwrite it when they are imported.
  float motion_smooth_rate = 0.25f;

  // ---- CE gait ----
  int ce_value_pct = 100;  ///< 0 = collapsed, 100 = expanded

  // ---- LEG gait ----
  int leg_num = 0;  ///< 0..5
  int coxa_deg = 0;
  int femur_deg = 0;
  int tibia_deg = 0;
};
