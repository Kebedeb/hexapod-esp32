/**
 * @file main.cpp  (env: remote)
 * @brief Remote firmware entry point. Phase 0 stub: prints a banner and the Wi-Fi STA MAC, then idles.
 *
 * Owns:       the USB serial port (for now).
 * Depends on: Arduino core, esp_read_mac() from ESP-IDF.
 * Replaces:   legacy/remote_py/boot.py and legacy/remote_py/sender.py (Phase 6).
 *
 * Sends nothing over the radio yet.
 */
#include <Arduino.h>
#include <esp_system.h>

static const char* const FIRMWARE_NAME = "hexapod_esp32 / remote (phase 0 stub)";
static const uint32_t SERIAL_BAUD = 115200;
static const uint32_t SERIAL_SETTLE_MS = 500;   // lets the serial monitor catch the banner
static const uint32_t IDLE_MS = 1000;

/** Arduino entry point: print the banner, firmware name and MAC. */
void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(SERIAL_SETTLE_MS);

  // Reads the factory MAC directly, so the radio stays off.
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);

  Serial.println();
  Serial.println("==== KULYA remote ====");
  Serial.printf("Firmware: %s\n", FIRMWARE_NAME);
  Serial.printf("Wi-Fi STA MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  Serial.println("Idle. Nothing is sent yet.");
}

/** Arduino loop: idle, yielding to the RTOS. */
void loop() {
  delay(IDLE_MS);
}
