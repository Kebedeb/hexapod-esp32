/**
 * @file config.h  (env: robot)
 * @brief Robot pins, servo channel map and hardware timing (PLAN.md section 3).
 *
 * Owns:       every pin and channel number on the robot. hw_exp.md is written from this file, so
 *             update both together.
 * Depends on: nothing.
 * Replaces:   the pin lists in legacy/robot_py/esp_legs_setup.py.
 */
#pragma once

#include <cstdint>

// ---- Legs ----
constexpr int LEG_COUNT = 6;
constexpr int JOINT_COUNT = 3;
enum Joint { COXA = 0, FEMUR = 1, TIBIA = 2 };

// ---- PCA9685 ----
constexpr uint8_t PCA_I2C_ADDRESS = 0x40;
constexpr int PIN_I2C_SDA = 21;
constexpr int PIN_I2C_SCL = 22;
constexpr uint32_t I2C_FREQ_HZ = 400000;
constexpr int PIN_PCA_OE = 27;  ///< active low: HIGH = all 16 outputs off
/// UNCALIBRATED DEFAULT. The real oscillator differs per chip (roughly 23..27 MHz), and every PCA
/// pulse is off by the same percentage. Replace with this chip's value once it is measured.
constexpr uint32_t PCA_OSC_HZ = 27000000;

// ---- Servo channel map ----
constexpr int DIRECT = -1;  ///< not on the PCA9685: see DIRECT_SERVO_PIN

/// PCA9685 channel of each joint, [leg][coxa, femur, tibia].
constexpr int PCA_CHANNEL[LEG_COUNT][JOINT_COUNT] = {
    {0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {9, 10, 11}, {12, 13, 14}, {15, DIRECT, DIRECT},
};

// The two servos driven straight from the ESP32.
constexpr int PIN_LEG5_FEMUR = 25;
constexpr int PIN_LEG5_TIBIA = 26;

// ---- Status LED ----
constexpr int PIN_LED = 2;

// ---- Timing ----
constexpr int SERVO_FREQ_HZ = 50;
constexpr uint32_t SOFT_START_STEP_MS = 80;  ///< gap between servos, to limit inrush current
constexpr uint32_t SERIAL_BAUD = 115200;
