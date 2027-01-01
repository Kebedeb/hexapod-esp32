/**
 * @file message_builder.h
 * @brief Formats single "key:value" protocol messages into a caller-provided buffer.
 *
 * Owns:       nothing; every function writes only to the buffer it is given. No heap.
 * Depends on: protocol.h.
 * Replaces:   the message literals and f-strings passed to send_msg() in
 *             legacy/remote_py/sender.py.
 *
 * Common contract:
 *  - `buffer_size` counts the terminating null, so a message of length N needs N + 1 bytes.
 *  - Return value: message length without the null, or -1 on failure.
 *  - Failure means the message does not fit, `buffer` is null, `buffer_size` is 0, `key` is null
 *    or empty, or the value can't be sent. If there is a buffer it then holds an empty string, so
 *    a truncated message can never be sent by accident.
 *  - Thread safe as long as callers don't share a buffer. Not meant for ISRs (uses snprintf).
 */
#pragma once

#include <cstddef>

#include "protocol.h"

namespace protocol {

/** Largest magnitude buildFloatMessage() accepts. */
constexpr float FLOAT_VALUE_LIMIT = 1000000.0f;

/**
 * Build "key:value" with an integer value, e.g. "height:120".
 * @param buffer      Destination.
 * @param buffer_size Size of buffer in bytes.
 * @param key         Protocol key, normally one of the KEY_* constants.
 * @param value       Value, in the unit of that key (docs/protocol.md).
 * @return Length, or -1 on failure (see the file header).
 */
int buildIntMessage(char* buffer, size_t buffer_size, const char* key, int value);

/**
 * Build "key:value" with a fixed two-decimal value, e.g. "dx:-12.50".
 * WARNING: only for the new robot firmware. The legacy Python robot crashes a thread on decimals.
 * @param buffer      Destination.
 * @param buffer_size Size of buffer in bytes.
 * @param key         Protocol key, normally one of the KEY_* constants.
 * @param value       Value, in the unit of that key. NaN, infinity and magnitudes above
 *                    FLOAT_VALUE_LIMIT are rejected.
 * @return Length, or -1 on failure (see the file header).
 */
int buildFloatMessage(char* buffer, size_t buffer_size, const char* key, float value);

/**
 * Build a gait message, e.g. "gait:WALK".
 * @param buffer      Destination.
 * @param buffer_size Size of buffer in bytes.
 * @param gait        Gait to send. UNKNOWN is rejected.
 * @return Length, or -1 on failure (see the file header).
 */
int buildGaitMessage(char* buffer, size_t buffer_size, Gait gait);

/**
 * Build a joystick-mode message, e.g. "J_mode:steer".
 * @param buffer      Destination.
 * @param buffer_size Size of buffer in bytes.
 * @param mode        Mode to send. UNKNOWN is rejected.
 * @return Length, or -1 on failure (see the file header).
 */
int buildJModeMessage(char* buffer, size_t buffer_size, JMode mode);

/**
 * Build a joystick position message, e.g. "J_XY:30|-80".
 * @param buffer      Destination.
 * @param buffer_size Size of buffer in bytes.
 * @param x           Joystick x, nominally -100..100 (right is positive).
 * @param y           Joystick y, nominally -100..100 (forward is positive).
 * @return Length, or -1 on failure (see the file header).
 */
int buildJoystickMessage(char* buffer, size_t buffer_size, int x, int y);

}  // namespace protocol
