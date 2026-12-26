/**
 * @file main.cpp  (env: pca_cal)
 * @brief Bench tool to find the PCA9685 oscillator frequency. Phase 0 stub: prints a banner only.
 *
 * Owns:       the USB serial port (for now).
 * Depends on: Arduino core. Phase 1 adds the Adafruit PWM Servo Driver library.
 * Replaces:   nothing in legacy/ (the old robot used a USC-1 serial servo controller).
 */
#include <Arduino.h>

static const uint32_t SERIAL_BAUD = 115200;
static const uint32_t SERIAL_SETTLE_MS = 500;   // lets the serial monitor catch the banner
static const uint32_t IDLE_MS = 1000;

// TODO(Phase 1): output 1500 us on PCA channel 0, measure it with pulseIn on GPIO34, sweep
// setOscillatorFrequency() until it reads 1500 +/- 2 us, then print the value for
// src/robot/config.h. See PLAN.md section 7, "src/tools".

/** Arduino entry point: print the banner. Touches no I2C or servo hardware. */
void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(SERIAL_SETTLE_MS);
  Serial.println();
  Serial.println("==== PCA9685 calibration (pca_cal) ====");
  Serial.println("Phase 0 stub: not implemented yet, see PLAN.md Phase 1.");
}

/** Arduino loop: idle, yielding to the RTOS. */
void loop() {
  delay(IDLE_MS);
}
