/**
 * @file test_main.cpp  (env: native)
 * @brief Unit tests for lib/protocol: enum<->string conversion and the message builders.
 *
 * Owns:       nothing.
 * Depends on: Unity, lib/protocol.
 * Replaces:   nothing in legacy/ (it had no tests).
 */
#include <unity.h>

#include <climits>
#include <cmath>
#include <cstring>

#include "message_builder.h"
#include "protocol.h"

using namespace protocol;

void setUp() {}
void tearDown() {}

// ---- Enum <-> string ----

static void test_gait_round_trip() {
  const struct { Gait gait; const char* text; } cases[] = {
      {Gait::STOP, "STOP"}, {Gait::WALK, "WALK"}, {Gait::CE, "CE"},     {Gait::LEG, "LEG"},
      {Gait::ROLL, "ROLL"}, {Gait::WAVL, "wavl"}, {Gait::WAVR, "wavr"},
  };
  // Fails if a gait is added to the enum without a case here.
  TEST_ASSERT_EQUAL_size_t(static_cast<size_t>(Gait::UNKNOWN), sizeof(cases) / sizeof(cases[0]));
  for (const auto& c : cases) {
    TEST_ASSERT_EQUAL_STRING(c.text, gaitToString(c.gait));
    TEST_ASSERT_TRUE(gaitFromString(c.text) == c.gait);
  }
}

static void test_jmode_round_trip() {
  const struct { JMode mode; const char* text; } cases[] = {
      {JMode::STEER, "steer"}, {JMode::SIDES, "sides"}, {JMode::SHIFT, "shift"}, {JMode::TILT, "tilt"},
  };
  TEST_ASSERT_EQUAL_size_t(static_cast<size_t>(JMode::UNKNOWN), sizeof(cases) / sizeof(cases[0]));
  for (const auto& c : cases) {
    TEST_ASSERT_EQUAL_STRING(c.text, jModeToString(c.mode));
    TEST_ASSERT_TRUE(jModeFromString(c.text) == c.mode);
  }
}

static void test_gait_unknown_strings() {
  const char* const bad[] = {"", "walk", "Walk", "WAVL", "Wavr", "WAL", "WALKS", " WALK", "WALK ", "steer", "UNKNOWN"};
  for (const char* text : bad) {
    TEST_ASSERT_TRUE_MESSAGE(gaitFromString(text) == Gait::UNKNOWN, text);
  }
  TEST_ASSERT_TRUE(gaitFromString(nullptr) == Gait::UNKNOWN);
}

static void test_jmode_unknown_strings() {
  const char* const bad[] = {"", "STEER", "Steer", "side", "sidess", " tilt", "tilt ", "combo", "WALK", "UNKNOWN"};
  for (const char* text : bad) {
    TEST_ASSERT_TRUE_MESSAGE(jModeFromString(text) == JMode::UNKNOWN, text);
  }
  TEST_ASSERT_TRUE(jModeFromString(nullptr) == JMode::UNKNOWN);
}

static void test_out_of_range_enum_to_string() {
  TEST_ASSERT_EQUAL_STRING("UNKNOWN", gaitToString(Gait::UNKNOWN));
  TEST_ASSERT_EQUAL_STRING("UNKNOWN", gaitToString(static_cast<Gait>(200)));
  TEST_ASSERT_EQUAL_STRING("UNKNOWN", jModeToString(JMode::UNKNOWN));
  TEST_ASSERT_EQUAL_STRING("UNKNOWN", jModeToString(static_cast<JMode>(200)));
}

static void test_key_strings() {
  // Typed out separately from protocol.h so an accidental edit there is caught.
  TEST_ASSERT_EQUAL_STRING("gait", KEY_GAIT);
  TEST_ASSERT_EQUAL_STRING("J_XY", KEY_J_XY);
  TEST_ASSERT_EQUAL_STRING("J_mode", KEY_J_MODE);
  TEST_ASSERT_EQUAL_STRING("speed", KEY_SPEED);
  TEST_ASSERT_EQUAL_STRING("spread", KEY_SPREAD);
  TEST_ASSERT_EQUAL_STRING("height", KEY_HEIGHT);
  TEST_ASSERT_EQUAL_STRING("raise", KEY_RAISE);
  TEST_ASSERT_EQUAL_STRING("ce_value", KEY_CE_VALUE);
  TEST_ASSERT_EQUAL_STRING("rz", KEY_RZ);
  TEST_ASSERT_EQUAL_STRING("espi", KEY_ESPI);
  TEST_ASSERT_EQUAL_STRING("servoi", KEY_SERVOI);
  TEST_ASSERT_EQUAL_STRING("leg_num", KEY_LEG_NUM);
  TEST_ASSERT_EQUAL_STRING("coxa", KEY_COXA);
  TEST_ASSERT_EQUAL_STRING("femur", KEY_FEMUR);
  TEST_ASSERT_EQUAL_STRING("tibia", KEY_TIBIA);
  TEST_ASSERT_EQUAL_STRING("dx", KEY_DX);
  TEST_ASSERT_EQUAL_STRING("dy", KEY_DY);
  TEST_ASSERT_EQUAL_STRING("rx", KEY_RX);
  TEST_ASSERT_EQUAL_STRING("ry", KEY_RY);
  TEST_ASSERT_EQUAL_STRING("turn_angle", KEY_TURN_ANGLE);
}

// ---- Message builders ----

/** Check a builder's return value and output together. */
static void expectMessage(const char* expected, int length, const char* buffer) {
  TEST_ASSERT_EQUAL_STRING(expected, buffer);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(strlen(expected)), length);
}

static void test_build_int() {
  char buf[32];
  expectMessage("height:120", buildIntMessage(buf, sizeof(buf), KEY_HEIGHT, 120), buf);
  expectMessage("speed:0", buildIntMessage(buf, sizeof(buf), KEY_SPEED, 0), buf);
  expectMessage("coxa:-20", buildIntMessage(buf, sizeof(buf), KEY_COXA, -20), buf);
  expectMessage("rz:-2147483648", buildIntMessage(buf, sizeof(buf), KEY_RZ, INT_MIN), buf);
}

static void test_build_float() {
  char buf[32];
  expectMessage("dx:12.50", buildFloatMessage(buf, sizeof(buf), KEY_DX, 12.5f), buf);
  expectMessage("dx:-12.50", buildFloatMessage(buf, sizeof(buf), KEY_DX, -12.5f), buf);
  expectMessage("dx:-0.25", buildFloatMessage(buf, sizeof(buf), KEY_DX, -0.25f), buf);
  expectMessage("dx:0.05", buildFloatMessage(buf, sizeof(buf), KEY_DX, 0.05f), buf);
  expectMessage("dx:2.00", buildFloatMessage(buf, sizeof(buf), KEY_DX, 1.999f), buf);
  // Rounds to zero, so there must be no "-0.00".
  expectMessage("dx:0.00", buildFloatMessage(buf, sizeof(buf), KEY_DX, -0.001f), buf);
  expectMessage("dx:1000000.00", buildFloatMessage(buf, sizeof(buf), KEY_DX, FLOAT_VALUE_LIMIT), buf);
}

static void test_build_float_rejects_unsendable() {
  char buf[32];
  const float bad[] = {NAN, INFINITY, -INFINITY, 2.0f * FLOAT_VALUE_LIMIT, -2.0f * FLOAT_VALUE_LIMIT};
  for (float value : bad) {
    strcpy(buf, "junk");
    TEST_ASSERT_EQUAL_INT(-1, buildFloatMessage(buf, sizeof(buf), KEY_DX, value));
    TEST_ASSERT_EQUAL_STRING("", buf);
  }
}

static void test_build_enums() {
  char buf[32];
  expectMessage("gait:WALK", buildGaitMessage(buf, sizeof(buf), Gait::WALK), buf);
  expectMessage("gait:wavr", buildGaitMessage(buf, sizeof(buf), Gait::WAVR), buf);
  expectMessage("J_mode:steer", buildJModeMessage(buf, sizeof(buf), JMode::STEER), buf);
  expectMessage("J_mode:tilt", buildJModeMessage(buf, sizeof(buf), JMode::TILT), buf);
}

static void test_build_enums_reject_unknown() {
  char buf[32] = "junk";
  TEST_ASSERT_EQUAL_INT(-1, buildGaitMessage(buf, sizeof(buf), Gait::UNKNOWN));
  TEST_ASSERT_EQUAL_STRING("", buf);
  strcpy(buf, "junk");
  TEST_ASSERT_EQUAL_INT(-1, buildJModeMessage(buf, sizeof(buf), JMode::UNKNOWN));
  TEST_ASSERT_EQUAL_STRING("", buf);
}

static void test_build_joystick() {
  char buf[32];
  expectMessage("J_XY:30|-80", buildJoystickMessage(buf, sizeof(buf), 30, -80), buf);
  expectMessage("J_XY:0|0", buildJoystickMessage(buf, sizeof(buf), 0, 0), buf);
  expectMessage("J_XY:-100|100", buildJoystickMessage(buf, sizeof(buf), -100, 100), buf);
}

/**
 * Run a builder at every buffer size up to one more than it needs. It must fail with an empty
 * string until the null fits, and never write past the size it was given.
 */
template <typename Build>
static void checkBufferSizes(const char* expected, Build build) {
  const char GUARD = '#';
  const size_t needed = strlen(expected) + 1;
  char buf[64];
  TEST_ASSERT_TRUE(needed + 1 < sizeof(buf));

  for (size_t size = 0; size <= needed + 1; ++size) {
    memset(buf, GUARD, sizeof(buf));
    const int result = build(buf, size);
    if (size >= needed) {
      expectMessage(expected, result, buf);
    } else {
      TEST_ASSERT_EQUAL_INT(-1, result);
      if (size > 0) TEST_ASSERT_EQUAL_STRING("", buf);
    }
    for (size_t i = size; i < sizeof(buf); ++i) TEST_ASSERT_EQUAL_CHAR(GUARD, buf[i]);
  }
}

static void test_buffer_overflow() {
  checkBufferSizes("height:120", [](char* b, size_t n) { return buildIntMessage(b, n, KEY_HEIGHT, 120); });
  checkBufferSizes("dx:-12.50", [](char* b, size_t n) { return buildFloatMessage(b, n, KEY_DX, -12.5f); });
  checkBufferSizes("gait:WALK", [](char* b, size_t n) { return buildGaitMessage(b, n, Gait::WALK); });
  checkBufferSizes("J_mode:sides", [](char* b, size_t n) { return buildJModeMessage(b, n, JMode::SIDES); });
  checkBufferSizes("J_XY:30|-80", [](char* b, size_t n) { return buildJoystickMessage(b, n, 30, -80); });
}

static void test_null_arguments() {
  char buf[32];
  TEST_ASSERT_EQUAL_INT(-1, buildIntMessage(nullptr, 32, KEY_HEIGHT, 1));
  TEST_ASSERT_EQUAL_INT(-1, buildFloatMessage(nullptr, 32, KEY_DX, 1.0f));
  TEST_ASSERT_EQUAL_INT(-1, buildGaitMessage(nullptr, 32, Gait::WALK));
  TEST_ASSERT_EQUAL_INT(-1, buildJModeMessage(nullptr, 32, JMode::TILT));
  TEST_ASSERT_EQUAL_INT(-1, buildJoystickMessage(nullptr, 32, 1, 1));
  TEST_ASSERT_EQUAL_INT(-1, buildIntMessage(buf, sizeof(buf), nullptr, 1));
  TEST_ASSERT_EQUAL_INT(-1, buildIntMessage(buf, sizeof(buf), "", 1));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_gait_round_trip);
  RUN_TEST(test_jmode_round_trip);
  RUN_TEST(test_gait_unknown_strings);
  RUN_TEST(test_jmode_unknown_strings);
  RUN_TEST(test_out_of_range_enum_to_string);
  RUN_TEST(test_key_strings);
  RUN_TEST(test_build_int);
  RUN_TEST(test_build_float);
  RUN_TEST(test_build_float_rejects_unsendable);
  RUN_TEST(test_build_enums);
  RUN_TEST(test_build_enums_reject_unknown);
  RUN_TEST(test_build_joystick);
  RUN_TEST(test_buffer_overflow);
  RUN_TEST(test_null_arguments);
  return UNITY_END();
}
