#include <DU_UI.h>

DU_UI du;

void setup() {
  Serial.begin(115200);
  du.setName("sensor-node");
  du.begin("YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
}

void loop() {
  du.loop();
  du.sendTelemetry("temp", 24.5f, "C", "Temperature");
  du.sendTelemetry("rssi", static_cast<float>(WiFi.RSSI()), "dBm", "RSSI");
}

