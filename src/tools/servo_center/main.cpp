/**
 * @file main.cpp  (env: servo_center)
 * @brief Bench tool: center one servo and find its trim / direction from the serial monitor.
 *
 * Owns:       one servo signal pin (SERVO_PIN) and the USB serial port.
 * Depends on: Arduino core, ESP32Servo.
 * Replaces:   nothing in legacy/. This is the original src/main.cpp of this repo, moved here.
 *
 * The PLAN.md section 4 trims were measured with this sketch, so keep its pulse behavior as is.
 * It drives the servo to CENTER_US as soon as it boots: plug in only the servo being centered.
 */
#include <Arduino.h>
#include <ESP32Servo.h>

// ======== CHANGE THIS to the GPIO the servo signal wire is plugged into ========
const int SERVO_PIN = 13;      // default GPIO13 (board label D13 / G13 / 13)
// ===============================================================================

// ---- CHANGE THIS to match the servo you plugged in (only changes the printed guide) ----
enum Joint { COXA, FEMUR, TIBIA };
const Joint JOINT = COXA;      // COXA, FEMUR or TIBIA

// ---- Pulse settings ----
const int CENTER_US   = 1500;
const int STEP_US     = 5;
const int DIR_TEST_US = 150;
const int MAX_TRIM_US = 300;   // never trim more than ~27 deg away from center
const float US_PER_DEG = 2000.0f / 180.0f;   // 11.11 us per degree

Servo servo;
int pulse = CENTER_US;

/** Print the centering instructions for JOINT and the key list. Call from setup()/loop() only. */
void printGuide() {
  Serial.println();
  Serial.println("==== Servo centering ====");
  switch (JOINT) {
    case COXA:
      Serial.println("Joint: COXA");
      Serial.println("At 1500 us the coxa should point STRAIGHT OUT from the body center.");
      break;
    case FEMUR:
      Serial.println("Joint: FEMUR (center this leg's coxa first)");
      Serial.println("At 1500 us the femur should be ~7 deg ABOVE horizontal.");
      break;
    case TIBIA:
      Serial.println("Joint: TIBIA (center this leg's femur first)");
      Serial.println("At 1500 us the knee angle (femur-to-tibia) should be ~67 deg,");
      Serial.println("i.e. tibia rotated ~23 deg toward the body from perpendicular.");
      break;
  }
  Serial.println("Keys: c=center  +/-=nudge 5us  d=direction test  p=print");
  Serial.println();
}

/** Print the current pulse (us) and its trim from CENTER_US (us and degrees). Call from setup()/loop() only. */
void printStatus() {
  int trim = pulse - CENTER_US;
  Serial.printf("pulse = %d us   trim = %+d us  (%+.1f deg)\n",
                pulse, trim, trim / US_PER_DEG);
}

/** Arduino entry point: start serial, attach the servo and drive it to CENTER_US. */
void setup() {
  Serial.begin(115200);
  delay(500);

  ESP32PWM::allocateTimer(0);
  servo.setPeriodHertz(50);                 // standard servo frame rate
  servo.attach(SERVO_PIN, 500, 2500);       // full MG90S pulse range
  servo.writeMicroseconds(CENTER_US);       // snaps to center immediately

  printGuide();
  printStatus();
}

/** Arduino loop: handle one key press (c, +, -, d, p) per call. */
void loop() {
  if (!Serial.available()) return;
  char k = Serial.read();

  switch (k) {
    case 'c': case 'C':
      pulse = CENTER_US;
      break;
    case '+': case '=':
      pulse += STEP_US;
      break;
    case '-': case '_':
      pulse -= STEP_US;
      break;
    case 'd': case 'D':
      Serial.println("Direction test: watch which way it moves...");
      servo.writeMicroseconds(pulse + DIR_TEST_US);
      delay(1000);
      servo.writeMicroseconds(pulse);
      Serial.println("Back. Write down which way it moved for a HIGHER pulse.");
      return;
    case 'p': case 'P':
      break;
    default:
      return;                               // ignore Enter / other characters
  }

  pulse = constrain(pulse, CENTER_US - MAX_TRIM_US, CENTER_US + MAX_TRIM_US);
  servo.writeMicroseconds(pulse);
  printStatus();
}
