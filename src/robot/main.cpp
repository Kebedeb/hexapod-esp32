/**
 * @file main.cpp  (env: robot)
 * @brief Robot firmware entry point. Phase 1: soft-start all servos into the reference pose, hold.
 *
 * Owns:       the USB serial port, the status LED and the serial debug commands.
 * Depends on: Arduino core, config.h, calibration.h, servo_out, esp_read_mac() from ESP-IDF.
 * Replaces:   legacy/robot_py/boot.py and legacy/robot_py/run.py (as later phases land).
 *
 * Serial commands (115200), joint = coxa | femur | tibia (or c | f | t):
 *   servo <leg> <joint> <deg>    move a joint to an angle
 *   jog <leg> <joint> <+-deg>    move a joint by an angle
 *   ref                          all joints back to the reference pose
 *   off                          all servo outputs off
 *
 * Status LED: on = holding the pose, fast blink = PCA9685 problem, servos are off.
 */
#include <Arduino.h>
#include <esp_system.h>

#include <cstdlib>
#include <cstring>

#include "calibration.h"
#include "config.h"
#include "servo_out.h"

static const uint32_t SERIAL_SETTLE_MS = 300;  // lets the serial monitor catch the banner
static const uint32_t LOOP_MS = 10;
static const uint32_t ERROR_BLINK_MS = 100;
static const size_t LINE_SIZE = 48;
static const char* const JOINT_NAMES[JOINT_COUNT] = {"coxa", "femur", "tibia"};

static bool servos_ok = false;

/** Print the banner, the Wi-Fi STA MAC and the command list. */
static void printBanner() {
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  Serial.println();
  Serial.println("==== KULYA hexapod ====");
  Serial.println("Firmware: hexapod_esp32 / robot (phase 1: hold reference pose)");
  Serial.printf("Wi-Fi STA MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  Serial.println("Commands: servo <leg> <joint> <deg> | jog <leg> <joint> <+-deg> | ref | off");
}

/** Print the last commanded angle and pulse of one joint. */
static void printJoint(int leg, int joint) {
  const float angle_deg = jointAngleDeg(leg, joint);
  Serial.printf("leg %d %-5s  %6.1f deg  %4d us\n", leg, JOINT_NAMES[joint], angle_deg,
                angleToPulseUs(jointCalibration(leg, joint), angle_deg));
}

/** Print every joint. */
static void printAllJoints() {
  for (int leg = 0; leg < LEG_COUNT; ++leg) {
    for (int joint = 0; joint < JOINT_COUNT; ++joint) printJoint(leg, joint);
  }
}

/** Parse a leg number. @return 0..5, or -1 if invalid. */
static int parseLeg(const char* text) {
  if (text == nullptr || text[0] < '0' || text[0] >= '0' + LEG_COUNT || text[1] != '\0') return -1;
  return text[0] - '0';
}

/** Parse a joint given by its full name or first letter. @return COXA..TIBIA, or -1 if invalid. */
static int parseJoint(const char* text) {
  if (text == nullptr) return -1;
  for (int joint = 0; joint < JOINT_COUNT; ++joint) {
    const char* name = JOINT_NAMES[joint];
    if (strcmp(text, name) == 0 || (text[0] == name[0] && text[1] == '\0')) return joint;
  }
  return -1;
}

/** Parse a finite number of degrees. @return false if the text isn't exactly one. */
static bool parseDeg(const char* text, float& value_deg) {
  if (text == nullptr) return false;
  char* end = nullptr;
  value_deg = strtof(text, &end);
  return end != text && *end == '\0' && isfinite(value_deg);
}

/** Run one command line. Modifies the line while splitting it. */
static void runCommand(char* line) {
  const char* command = strtok(line, " \t");
  if (command == nullptr) return;
  if (!servos_ok) {
    Serial.println("Servos are off: PCA9685 problem at start-up. Check the wiring, then reset.");
    return;
  }

  if (strcmp(command, "ref") == 0) {
    if (!softStart()) Serial.println("Error: PCA9685 write failed");
    printAllJoints();
  } else if (strcmp(command, "off") == 0) {
    Serial.println(servoAllOff() ? "All servo outputs off. 'ref' turns them on again."
                                 : "Error: PCA9685 didn't answer, switch the battery off!");
    digitalWrite(PIN_LED, LOW);
    return;
  } else if (strcmp(command, "servo") == 0 || strcmp(command, "jog") == 0) {
    const int leg = parseLeg(strtok(nullptr, " \t"));
    const int joint = parseJoint(strtok(nullptr, " \t"));
    float value_deg = 0.0f;
    if (leg < 0 || joint < 0 || !parseDeg(strtok(nullptr, " \t"), value_deg)) {
      Serial.println("Usage: servo|jog <leg 0-5> <coxa|femur|tibia> <deg>");
      return;
    }
    const float target_deg =
        (command[0] == 'j') ? jointAngleDeg(leg, joint) + value_deg : value_deg;
    if (!writeJoint(leg, joint, target_deg)) Serial.println("Error: PCA9685 write failed");
    printJoint(leg, joint);
    if (jointAngleDeg(leg, joint) != target_deg) Serial.println("(stopped at the joint limit)");
  } else {
    Serial.println("Commands: servo <leg> <joint> <deg> | jog <leg> <joint> <+-deg> | ref | off");
    return;
  }
  digitalWrite(PIN_LED, HIGH);
}

/** Collect serial characters without blocking, and run each finished line. */
static void readSerial() {
  static char line[LINE_SIZE];
  static size_t length = 0;
  static bool too_long = false;

  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      line[length] = '\0';
      if (too_long) {
        Serial.println("Line too long, ignored");
      } else {
        runCommand(line);
      }
      length = 0;
      too_long = false;
    } else if (length < LINE_SIZE - 1) {
      line[length++] = c;
    } else {
      too_long = true;
    }
  }
}

/** Arduino entry point: outputs off first, then the banner, then the soft start. */
void setup() {
  servos_ok = servoBegin();

  pinMode(PIN_LED, OUTPUT);
  Serial.begin(SERIAL_BAUD);
  delay(SERIAL_SETTLE_MS);
  printBanner();

  if (!servos_ok) {
    Serial.println("ERROR: PCA9685 not found or not configured. Servos stay off.");
    return;
  }
  Serial.println("Soft start...");
  if (!softStart()) Serial.println("Error: PCA9685 write failed");
  printAllJoints();
  digitalWrite(PIN_LED, HIGH);
  Serial.println("Holding the reference pose.");
}

/** Arduino loop: hold the pose, handle serial commands, blink the LED on error. */
void loop() {
  readSerial();
  if (!servos_ok) digitalWrite(PIN_LED, (millis() / ERROR_BLINK_MS) % 2);
  delay(LOOP_MS);
}
