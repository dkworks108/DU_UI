#include <DU_UI.h>

DU_UI du;

void setup() {
  Serial.begin(115200);
  du.safeBegin({2, 4, 12, 13});
  du.setName("multi-bot");
  du.addJoystick("drive", "Drive", [](float x, float y) { (void)x; (void)y; });
  du.addJoystick("turret", "Turret", [](float x, float y) { (void)x; (void)y; });
  du.addSlider("kp", "Kp", 0.0f, 10.0f, 1.2f, [](float v) { (void)v; }, 0.05f);
  du.addSlider("ki", "Ki", 0.0f, 2.0f, 0.05f, [](float v) { (void)v; }, 0.01f);
  du.addButton("fire", "Trigger", []() { du.log("Action!"); });
  du.addToggle("arm", "Arm System", false, [](bool on) { du.log(on ? "Armed" : "Disarmed"); });
  du.onFailsafeStop([]() { du.log("MultiControl failsafe", "warn"); });
  du.begin("YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
}

void loop() {
  du.loop();
}

