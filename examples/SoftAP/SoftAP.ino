#include <DU_UI.h>

DU_UI du;

void setup() {
  Serial.begin(115200);
  du.safeBegin({2, 4});
  du.setName("comp-rover");
  du.setAuthToken("482913");
  du.addJoystick("drive", "Drive", [](float x, float y) { (void)x; (void)y; });
  du.onFailsafeStop([]() { du.log("SoftAP failsafe stop", "warn"); });
  du.beginSoftAP("Rover-AP", "pass1234");
}

void loop() {
  du.loop();
}

