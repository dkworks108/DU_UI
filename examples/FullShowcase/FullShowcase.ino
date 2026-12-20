// SPDX-License-Identifier: Apache-2.0
// FullShowcase.ino — Compilable reference sketch exercising DU_UI v1.2 APIs.
#include <DU_UI.h>

DU_UI du("showcase-bot", 81);

static const char* DRIVE_MODES[] = {"Normal", "Sport", "Crawler"};

void onLeftMotor(float v) { (void)v; }
void onRightMotor(float v) { (void)v; }
void onArm(bool armed) { du.logInfo(armed ? "Armed" : "Disarmed"); }
void onSpeed(float v) { du.setSpeedCap(v / 100.0f); }
void onGain(float v) { (void)v; }
void onMode(int idx) { (void)idx; }
void onDpad(int dx, int dy) { (void)dx; (void)dy; }
void onColor(uint8_t r, uint8_t g, uint8_t b) { (void)r; (void)g; (void)b; }
void onNote(const char* txt) { du.logInfo(txt); }
void onHorn() { du.notify("Horn", "Beep!", "info"); }
void onFailsafe() { du.driveStop(); du.logWarn("Failsafe triggered"); }
void onEstopCb() { du.driveStop(); du.logError("E-STOP latched"); }
void onClientConnect(uint8_t num) { (void)num; du.logInfo("Client connected"); }
void onClientDisconnect(uint8_t num) { (void)num; }

void setup() {
  Serial.begin(115200);
  du.safeBegin({2, 4, 12, 13}, LOW);
  du.setAuthToken("482913");
  du.setFailsafeTimeout(400);
  du.setSpeedCap(0.6f);
  du.setRamp(120);
  du.setMotorTrim(1.0f, 0.98f);
  du.setIdentifyPin(2, true);

  du.onFailsafeStop(onFailsafe);
  du.onEstop(onEstopCb);
  du.onConnect(onClientConnect);
  du.onDisconnect(onClientDisconnect);

  du.addTab("drive", "Drive", 0);
  du.addTab("tune", "Tuning", 1);
  du.addGroup("motion", "Motion", "drive", 0);
  du.addGroup("diag", "Diagnostics", "tune", 0);

  du.addArmSwitch("arm", "Master Arm", onArm).tab("drive").group("motion").order(0);
  du.addDriveBase("chassis", "Drive Base", onLeftMotor, onRightMotor, 0.08f)
    .tab("drive").group("motion").arm(true).size(2, 2).order(1);
  du.addSlider("speed_cap", "Speed Cap", 10, 100, 60, onSpeed, 5.0f)
    .unit("%").tab("drive").group("motion").persist(true);
  du.addButton("horn", "Horn", onHorn).tab("drive").key("H").confirm(false);
  du.addDPad("turret", "Turret", onDpad).tab("drive");

  du.addNumber("kp", "PID Kp", 0.0f, 10.0f, 1.2f, onGain, 0.1f).tab("tune").group("diag").persist(true);
  du.addDropdown("mode", "Drive Mode", DRIVE_MODES, 3, 0, onMode).tab("tune").group("diag");
  du.addColorPicker("led_rgb", "Under-glow", 0, 245, 255, onColor).tab("tune");
  du.addTextInput("tag", "Mission Note", "Bench test", onNote).tab("tune");

  du.addBattery("batt", "Battery", 9.0f, 12.6f).tab("tune").group("diag");
  du.addGauge("cpu_temp", "Temp", 0.0f, 100.0f, "C").tab("tune").group("diag");
  du.addGraph("loop_hz", "Loop Rate", 0.0f, 100.0f, "Hz").tab("tune").group("diag");
  du.addLED("link_led", "Link OK", false).tab("drive");
  du.addLabel("fw_lbl", "Firmware", "v1.2.0").tab("tune");
  du.addStatus("sys_status", "System", "Ready", "ok").tab("drive");

  // NOTE: ESP32 only supports 2.4 GHz Wi-Fi (not 5 GHz).
  // Keep strapping pins (GPIO 0, 2, 12) and UART0 (GPIO 1 TX, GPIO 3 RX) clear while flashing.
  du.begin("YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
}

void loop() {
  du.loop();
  static uint32_t lastUpdate = 0;
  if (millis() - lastUpdate >= 1000) {
    lastUpdate = millis();
    du.setValue("batt", 11.9f);
    du.setValue("link_led", du.isConnected());
    du.setStatus("sys_status", du.isArmed() ? "Armed" : "Safe", du.isArmed() ? "warn" : "ok");
    du.sendTelemetry("heap", "Free Heap", static_cast<float>(du.getFreeHeap()), "B");
  }
}

