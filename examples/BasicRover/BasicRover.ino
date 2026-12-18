#include <DU_UI.h>

DU_UI du;

void onDrive(float x, float y) {
  (void)x;
  (void)y;
  // Drive motors with x, y in [-1.0, 1.0]
}

void onSpeed(float v) { (void)v; }
void onHorn() { du.log("Beep!"); }
void onLights(bool on) { du.log(on ? "Lights ON" : "Lights OFF"); }
void onFailsafe() { du.log("Failsafe: motors stopped", "warn"); }

void setup() {
  Serial.begin(115200);
  du.safeBegin({2, 4, 12, 13});
  du.setName("basic-rover");
  du.setAuthToken("482913");
  du.addJoystick("drive", "Drive", onDrive, 0.08f);
  du.addSlider("speed", "Max Speed", 0, 100, 50, onSpeed);
  du.addButton("horn", "Horn", onHorn);
  du.addToggle("lights", "Lights", false, onLights);
  du.onFailsafeStop(onFailsafe);
  du.begin("YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
}

void loop() {
  du.loop();
  du.sendTelemetry("battery", 11.8f, "V", "Battery");
}

