#include <DU_UI.h>

DU_UI du;

void setup() {
  Serial.begin(115200);
  du.safeBegin({14, 15});
  du.setName("servo-arm");
  du.addSlider("base", "Base Yaw", 0, 180, 90, [](float v) { (void)v; });
  du.addSlider("shoulder", "Shoulder", 15, 165, 90, [](float v) { (void)v; });
  du.addSlider("elbow", "Elbow", 15, 165, 90, [](float v) { (void)v; });
  du.addToggle("grip", "Gripper", false, [](bool c) { du.log(c ? "Closed" : "Open"); });
  du.onFailsafeStop([]() { du.log("Arm failsafe hold", "warn"); });
  du.begin("YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
}

void loop() {
  du.loop();
}

