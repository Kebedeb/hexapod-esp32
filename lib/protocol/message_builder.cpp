/**
 * @file message_builder.cpp
 * @brief Implementation of the "key:value" message formatters.
 *
 * Owns:       nothing.
 * Depends on: message_builder.h, <cmath>, <cstdio>.
 * Replaces:   the message literals and f-strings passed to send_msg() in
 *             legacy/remote_py/sender.py.
 */
#include "message_builder.h"

#include <cmath>
#include <cstdio>

namespace protocol {
namespace {

constexpr long FLOAT_SCALE = 100;  // two decimals

/** Empty the buffer (if there is one) and return the failure code. */
int fail(char* buffer, size_t buffer_size) {
  if (buffer != nullptr && buffer_size > 0) buffer[0] = '\0';
  return -1;
}

/** True if there is somewhere to write and a key to write. */
bool argumentsValid(const char* buffer, size_t buffer_size, const char* key) {
  return buffer != nullptr && buffer_size > 0 && key != nullptr && key[0] != '\0';
}

/** Turn an snprintf result into "length, or -1 if it was truncated or failed". */
int finish(char* buffer, size_t buffer_size, int written) {
  if (written < 0 || static_cast<size_t>(written) >= buffer_size) return fail(buffer, buffer_size);
  return written;
}

/** Build "key:text". */
int buildTextMessage(char* buffer, size_t buffer_size, const char* key, const char* text) {
  if (!argumentsValid(buffer, buffer_size, key)) return fail(buffer, buffer_size);
  return finish(buffer, buffer_size,
                snprintf(buffer, buffer_size, "%s%c%s", key, KEY_VALUE_SEPARATOR, text));
}

}  // namespace

int buildIntMessage(char* buffer, size_t buffer_size, const char* key, int value) {
  if (!argumentsValid(buffer, buffer_size, key)) return fail(buffer, buffer_size);
  return finish(buffer, buffer_size,
                snprintf(buffer, buffer_size, "%s%c%d", key, KEY_VALUE_SEPARATOR, value));
}

int buildFloatMessage(char* buffer, size_t buffer_size, const char* key, float value) {
  if (!argumentsValid(buffer, buffer_size, key)) return fail(buffer, buffer_size);
  // Written this way round so that NaN fails the test too.
  if (!(fabsf(value) <= FLOAT_VALUE_LIMIT)) return fail(buffer, buffer_size);

  // Formatted as integers on purpose: "%f" promotes to double and can allocate heap in newlib.
  const long scaled = lroundf(value * static_cast<float>(FLOAT_SCALE));
  const long magnitude = scaled < 0 ? -scaled : scaled;
  return finish(buffer, buffer_size,
                snprintf(buffer, buffer_size, "%s%c%s%ld.%02ld", key, KEY_VALUE_SEPARATOR,
                         scaled < 0 ? "-" : "", magnitude / FLOAT_SCALE, magnitude % FLOAT_SCALE));
}

int buildGaitMessage(char* buffer, size_t buffer_size, Gait gait) {
  const char* text = gaitToString(gait);
  if (gaitFromString(text) == Gait::UNKNOWN) return fail(buffer, buffer_size);
  return buildTextMessage(buffer, buffer_size, KEY_GAIT, text);
}

int buildJModeMessage(char* buffer, size_t buffer_size, JMode mode) {
  const char* text = jModeToString(mode);
  if (jModeFromString(text) == JMode::UNKNOWN) return fail(buffer, buffer_size);
  return buildTextMessage(buffer, buffer_size, KEY_J_MODE, text);
}

int buildJoystickMessage(char* buffer, size_t buffer_size, int x, int y) {
  if (!argumentsValid(buffer, buffer_size, KEY_J_XY)) return fail(buffer, buffer_size);
  return finish(buffer, buffer_size,
                snprintf(buffer, buffer_size, "%s%c%d%c%d", KEY_J_XY, KEY_VALUE_SEPARATOR, x,
                         XY_SEPARATOR, y));
}

}  // namespace protocol
