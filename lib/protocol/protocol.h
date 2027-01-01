/**
 * @file protocol.h
 * @brief Robot<->remote text protocol: key names, Gait / JMode enums and string<->enum helpers.
 *
 * Owns:       the exact, case-sensitive wire strings. No other file should spell them out.
 * Depends on: nothing (pure logic, builds on native). Shared by the robot and the remote.
 * Replaces:   the string literals in legacy/robot_py/esp_context.py,
 *             legacy/robot_py/esp_parse_update.py, legacy/robot_py/esp_gait_selector.py and
 *             legacy/remote_py/sender.py.
 *
 * A message is one or more "key:value" pairs joined with ';'. See docs/protocol.md.
 */
#pragma once

#include <cstdint>

namespace protocol {

// ---- Separators ----
constexpr char PAIR_SEPARATOR = ';';       ///< between pairs: "gait:WALK;speed:50"
constexpr char KEY_VALUE_SEPARATOR = ':';  ///< between a key and its value
constexpr char XY_SEPARATOR = '|';         ///< between x and y in a J_XY value

// ---- Keys (PLAN.md section 7) ----
constexpr char KEY_GAIT[] = "gait";
constexpr char KEY_J_XY[] = "J_XY";
constexpr char KEY_J_MODE[] = "J_mode";
constexpr char KEY_SPEED[] = "speed";
constexpr char KEY_SPREAD[] = "spread";
constexpr char KEY_HEIGHT[] = "height";
constexpr char KEY_RAISE[] = "raise";
constexpr char KEY_CE_VALUE[] = "ce_value";
constexpr char KEY_RZ[] = "rz";
constexpr char KEY_ESPI[] = "espi";
constexpr char KEY_SERVOI[] = "servoi";
constexpr char KEY_LEG_NUM[] = "leg_num";
constexpr char KEY_COXA[] = "coxa";
constexpr char KEY_FEMUR[] = "femur";
constexpr char KEY_TIBIA[] = "tibia";
constexpr char KEY_DX[] = "dx";
constexpr char KEY_DY[] = "dy";
constexpr char KEY_RX[] = "rx";
constexpr char KEY_RY[] = "ry";
constexpr char KEY_TURN_ANGLE[] = "turn_angle";

/** Robot gait, the value of the "gait" key. */
enum class Gait : uint8_t {
  STOP,
  WALK,
  CE,       ///< collapse / expand
  LEG,      ///< single-leg joint control
  ROLL,     ///< accepted on the wire but not ported (PLAN.md section 7)
  WAVL,     ///< wave left leg, "wavl" on the wire
  WAVR,     ///< wave right leg, "wavr" on the wire
  UNKNOWN,  ///< result of parsing an unrecognized string; never sent
};

/** Joystick mode, the value of the "J_mode" key. Selects how J_XY is interpreted. */
enum class JMode : uint8_t {
  STEER,
  SIDES,
  SHIFT,
  TILT,
  UNKNOWN,  ///< result of parsing an unrecognized string; never sent
};

/**
 * Convert a gait to its wire string.
 * @param gait Gait to convert.
 * @return Static string such as "WALK" or "wavl"; "UNKNOWN" (not a wire string) for UNKNOWN or an
 *         out-of-range value. Never null.
 * Thread and ISR safe (no shared state).
 */
const char* gaitToString(Gait gait);

/**
 * Convert a wire string to a gait. The match is exact and case-sensitive, with no trimming.
 * @param text Null-terminated string; may be null.
 * @return The gait, or Gait::UNKNOWN if text is null or not a known wire string.
 * Thread and ISR safe (no shared state).
 */
Gait gaitFromString(const char* text);

/**
 * Convert a joystick mode to its wire string.
 * @param mode Mode to convert.
 * @return Static string such as "steer"; "UNKNOWN" (not a wire string) for UNKNOWN or an
 *         out-of-range value. Never null.
 * Thread and ISR safe (no shared state).
 */
const char* jModeToString(JMode mode);

/**
 * Convert a wire string to a joystick mode. The match is exact and case-sensitive, with no trimming.
 * @param text Null-terminated string; may be null.
 * @return The mode, or JMode::UNKNOWN if text is null or not a known wire string.
 * Thread and ISR safe (no shared state).
 */
JMode jModeFromString(const char* text);

}  // namespace protocol
