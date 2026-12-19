#include <WiFi.h>
#include <DU_UI.h>

const char* WIFI_SSID = "Airtel_yolabs_apr";
const char* WIFI_PASS = "yolabs4321";

DU_UI du("basic-rover");  // v1.0.0 takes (robotName, wsPort = 81)

void onDrive(float x, float y) {
  (void)x;
  (void)y;
  // Drive motors with x, y in [-1.0, 1.0]
}

void onSpeed(float v) { (void)v; }
void onHorn() { du.log("Beep!"); }
void onLights(bool on) { du.log(on ? "Lights ON" : "Lights OFF"); }
void onFailsafe() { du.log("WARN: Failsafe: motors stopped"); }  // 1 arg in v1.0.0

void setup() {
  Serial.begin(115200);

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.print("\nConnected! IP: ");
  Serial.println(WiFi.localIP());

  du.setAuthToken("482913");
  du.addJoystick("drive", "Drive", onDrive, 0.08f);
  du.addSlider("speed", "Max Speed", 0, 100, 50, onSpeed);
  du.addButton("horn", "Horn", onHorn);
  du.addToggle("lights", "Lights", false, onLights);
  du.onFailsafeStop(onFailsafe);
  du.begin();  // 0 args in v1.0.0
}

void loop() {
  du.loop();
  du.sendTelemetry("battery", "Battery", 11.8f, "V");  // (id, label, value, unit)
}