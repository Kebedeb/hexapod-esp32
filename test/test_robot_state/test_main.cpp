/**
 * @file test_main.cpp  (env: native)
 * @brief Unit test for lib/hexa_core/robot_state.h: the power-on defaults.
 *
 * Owns:       nothing.
 * Depends on: Unity, lib/hexa_core, lib/protocol.
 * Replaces:   nothing in legacy/ (it had no tests).
 */
#include <unity.h>

#include "robot_state.h"

void setUp() {}
void tearDown() {}

/** The robot must power up stopped, with no motion or tilt requested. */
static void test_starts_stopped() {
  const RobotState state;
  TEST_ASSERT_TRUE(state.gait == protocol::Gait::STOP);
  TEST_ASSERT_EQUAL_INT(0, state.speed_pct);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, state.turn_angle_deg);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, state.dx_mm);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, state.dy_mm);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, state.rx_pct);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, state.ry_pct);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, state.rz_deg);
}

/** Defaults from PLAN.md section 9 and legacy esp_context.py. */
static void test_plan_defaults() {
  const RobotState state;
  TEST_ASSERT_EQUAL_INT(115, state.spread_mm);
  TEST_ASSERT_EQUAL_INT(120, state.height_mm);
  TEST_ASSERT_EQUAL_INT(55, state.raise_mm);
  TEST_ASSERT_EQUAL_INT(90, state.espi_ms);
  TEST_ASSERT_EQUAL_INT(150, state.servoi_ms);
  TEST_ASSERT_EQUAL_INT(100, state.ce_value_pct);
  TEST_ASSERT_TRUE(state.j_mode == protocol::JMode::STEER);
  TEST_ASSERT_EQUAL_FLOAT(0.25f, state.motion_smooth_rate);
  TEST_ASSERT_EQUAL_INT(0, state.leg_num);
  TEST_ASSERT_EQUAL_INT(0, state.coxa_deg);
  TEST_ASSERT_EQUAL_INT(0, state.femur_deg);
  TEST_ASSERT_EQUAL_INT(0, state.tibia_deg);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starts_stopped);
  RUN_TEST(test_plan_defaults);
  return UNITY_END();
}
