#pragma once

#if !defined(ESP32)
  #error "DU UI supports ESP32 boards only."
#endif

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebSocketsServer.h>
#include <ArduinoJson.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <initializer_list>

#include "du_protocol.h"
#include "du_auth.h"
#include "du_safety.h"

class DU_UI {
public:
  explicit DU_UI(uint16_t wsPort = 81);

  void safeBegin(std::initializer_list<uint8_t> safePins, uint8_t safeLevel = LOW);
  void setName(const char* name);
  void setAuthToken(const char* token);
  void setFailsafeTimeout(uint32_t ms);
  void setLowPower(bool lowPower);
  void setCountryCode(const char* cc);
  void onFailsafeStop(std::function<void()> cb);

  bool addJoystick(const char* id, const char* label,
                   std::function<void(float, float)> cb, float deadzone = 0.08f);
  bool addSlider(const char* id, const char* label, float minV, float maxV,
                 float defV, std::function<void(float)> cb, float step = 1.0f);
  bool addButton(const char* id, const char* label,
                 std::function<void()> cb, bool momentary = true);
  bool addToggle(const char* id, const char* label, bool defState,
                 std::function<void(bool)> cb);

  void begin(const char* ssid, const char* pass);
  void beginSoftAP(const char* apSsid, const char* apPass = nullptr);
  void loop();

  void sendTelemetry(const char* id, float value, const char* unit = "", const char* label = nullptr);
  void log(const char* msg, const char* level = "info");

private:
  uint16_t _port;
  char _name[32] = {0};
  char _deviceId[8] = {0};
  char _authToken[32] = {0};
  char _countryCode[3] = "00";
  bool _lowPower = false;

  WebSocketsServer _ws;
  du_ui::ControlRegistry _registry;
  du_ui::GlobalLockout _lockout;
  du_ui::SafetyController _safety;

  bool _clientAuthed[WEBSOCKETS_SERVER_CLIENT_MAX] = {false};
  char _clientNonces[WEBSOCKETS_SERVER_CLIENT_MAX][33] = {{0}};
  int8_t _leaseHolder = -1;

  uint32_t _lastTelemMs = 0;
  uint32_t _lastSysTelemMs = 0;
  TaskHandle_t _safetyTaskHandle = nullptr;

  void initDeviceIdentity();
  void startServices();
  void sendHello(uint8_t num);
  void sendManifest(uint8_t num);
  void sendError(uint8_t num, const char* code, const char* message);
  void handleIncoming(uint8_t num, uint8_t* payload);
  static void safetyTaskEntry(void* param);
};

