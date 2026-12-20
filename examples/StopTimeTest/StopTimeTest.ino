// SPDX-License-Identifier: Apache-2.0
// StopTimeTest.ino — Hardware-in-the-loop failsafe stop-time measurement sketch.
// Connect a logic analyzer to DU_PWM_PIN (motor PWM) and DU_MARKER_PIN (goes LOW on failsafe).

#include <DU_UI.h>

static constexpr uint8_t DU_PWM_PIN = 25;
static constexpr uint8_t DU_MARKER_PIN = 26;

DU_UI du;

void onDrive(float x, float y) {
  (void)x;
  int duty = static_cast<int>(fabsf(y) * 255.0f);
  analogWrite(DU_PWM_PIN, duty);
  digitalWrite(DU_MARKER_PIN, (duty > 0) ? HIGH : LOW);
}

void onFailsafe() {
  analogWrite(DU_PWM_PIN, 0);
  digitalWrite(DU_MARKER_PIN, LOW);
  du.log("STOP_TEST_FAILSAFE", "warn");
}

void setup() {
  Serial.begin(115200);
  du.safeBegin({DU_PWM_PIN, DU_MARKER_PIN}, LOW);
  du.setName("stop-test");
  du.setFailsafeTimeout(400);
  du.addJoystick("drive", "Drive", onDrive, 0.05f);
  du.onFailsafeStop(onFailsafe);
  // NOTE: ESP32 only supports 2.4 GHz Wi-Fi (not 5 GHz).
  // Keep strapping pins (GPIO 0, 2, 12) and UART0 (GPIO 1 TX, GPIO 3 RX) clear while flashing.
  du.begin("YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
}

void loop() {
  du.loop();
}

