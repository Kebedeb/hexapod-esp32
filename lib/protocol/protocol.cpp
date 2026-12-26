/**
 * @file protocol.cpp
 * @brief String<->enum tables for the robot<->remote protocol.
 *
 * Owns:       the Gait and JMode wire-string tables.
 * Depends on: protocol.h, <cstring>.
 * Replaces:   the gait / J_mode string comparisons in legacy/robot_py/esp_gait_selector.py and
 *             legacy/robot_py/esp_parse_update.py.
 */
#include "protocol.h"

#include <cstring>

namespace protocol {
namespace {

constexpr char UNKNOWN_TEXT[] = "UNKNOWN";

struct GaitName {
  Gait gait;
  const char* text;
};

struct JModeName {
  JMode mode;
  const char* text;
};

// Mixed case is intentional: these are the strings the legacy firmware uses.
constexpr GaitName GAIT_NAMES[] = {
    {Gait::STOP, "STOP"}, {Gait::WALK, "WALK"}, {Gait::CE, "CE"},     {Gait::LEG, "LEG"},
    {Gait::ROLL, "ROLL"}, {Gait::WAVL, "wavl"}, {Gait::WAVR, "wavr"},
};

constexpr JModeName J_MODE_NAMES[] = {
    {JMode::STEER, "steer"},
    {JMode::SIDES, "sides"},
    {JMode::SHIFT, "shift"},
    {JMode::TILT, "tilt"},
};

}  // namespace

const char* gaitToString(Gait gait) {
  for (const GaitName& entry : GAIT_NAMES) {
    if (entry.gait == gait) return entry.text;
  }
  return UNKNOWN_TEXT;
}

Gait gaitFromString(const char* text) {
  if (text == nullptr) return Gait::UNKNOWN;
  for (const GaitName& entry : GAIT_NAMES) {
    if (strcmp(entry.text, text) == 0) return entry.gait;
  }
  return Gait::UNKNOWN;
}

const char* jModeToString(JMode mode) {
  for (const JModeName& entry : J_MODE_NAMES) {
    if (entry.mode == mode) return entry.text;
  }
  return UNKNOWN_TEXT;
}

JMode jModeFromString(const char* text) {
  if (text == nullptr) return JMode::UNKNOWN;
  for (const JModeName& entry : J_MODE_NAMES) {
    if (strcmp(entry.text, text) == 0) return entry.mode;
  }
  return JMode::UNKNOWN;
}

}  // namespace protocol
