// SPDX-License-Identifier: Apache-2.0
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
  DU_UI(const char* name, uint16_t wsPort = 81);

  // Setup & configuration (before begin)
  void safeBegin(std::initializer_list<uint8_t> safePins, uint8_t safeLevel = LOW);
  void setName(const char* name);
  void setAuthToken(const char* token);
  void setFailsafeTimeout(uint32_t ms);
  void setLowPower(bool lowPower);
  void setCountryCode(const char* cc);
  void setSpeedCap(float cap);
  float getSpeedCap() const;
  void setRamp(uint32_t ms);
  void setMotorTrim(float leftTrim, float rightTrim);
  void setIdentifyPin(int8_t pin, bool activeHigh = true);

  // Lifecycle
  void begin();
  void begin(const char* ssid, const char* pass);
  void beginSoftAP(const char* apSsid, const char* apPass = nullptr);
  void loop();
  void end();

  // Event callbacks (plain function pointers + optional void* ctx)
  void onFailsafeStop(du_ui::VoidCb cb);
  void onFailsafeStop(du_ui::VoidCtxCb cb, void* ctx);
  void onEstop(du_ui::VoidCb cb);
  void onEstop(du_ui::VoidCtxCb cb, void* ctx);
  void onConnect(du_ui::ClientCb cb);
  void onConnect(du_ui::ClientCtxCb cb, void* ctx);
  void onDisconnect(du_ui::VoidCb cb);
  void onDisconnect(du_ui::ClientCb cb);
  void onDisconnect(du_ui::ClientCtxCb cb, void* ctx);
  void onIdentify(du_ui::VoidCb cb);
  void onIdentify(du_ui::VoidCtxCb cb, void* ctx);

  // Safety & state
  void estop();
  void clearEstop();
  void driveStop();
  void identify();
  bool isFailsafeActive() const;
  bool isEstopped() const;
  bool isArmed() const;
  bool isConnected() const;
  du_ui::RobotState getState() const;

  // Diagnostics
  uint32_t getRtt() const;
  uint32_t getFreeHeap() const;
  esp_reset_reason_t getResetReason() const;
  du_ui::DuStats stats() const;

  // Phase 1 (P0) Inputs
  du_ui::DuControl addJoystick(const char* id, const char* label,
                               du_ui::JoyCb cb, float deadzone = 0.08f);
  du_ui::DuControl addJoystick(const char* id, const char* label,
                               du_ui::JoyCtxCb cb, void* ctx, float deadzone = 0.08f);

  du_ui::DuControl addSlider(const char* id, const char* label, float minV, float maxV,
                             float defV, du_ui::FloatCb cb, float step = 1.0f);
  du_ui::DuControl addSlider(const char* id, const char* label, float minV, float maxV,
                             float defV, du_ui::FloatCtxCb cb, void* ctx, float step = 1.0f);

  du_ui::DuControl addButton(const char* id, const char* label,
                             du_ui::VoidCb cb, bool momentary = true);
  du_ui::DuControl addButton(const char* id, const char* label,
                             du_ui::VoidCtxCb cb, void* ctx, bool momentary = true);

  du_ui::DuControl addToggle(const char* id, const char* label, bool defState,
                             du_ui::BoolCb cb);
  du_ui::DuControl addToggle(const char* id, const char* label, bool defState,
                             du_ui::BoolCtxCb cb, void* ctx);

  // Phase 2 (P1) Structure & Widgets
  bool addTab(const char* id, const char* label, int16_t order = 0);
  bool addGroup(const char* id, const char* label, const char* tab = "", int16_t order = 0);

  du_ui::DuControl addArmSwitch(const char* id, const char* label, du_ui::BoolCb cb = nullptr);
  du_ui::DuControl addArmSwitch(const char* id, const char* label, du_ui::BoolCtxCb cb, void* ctx);

  du_ui::DuControl addNumber(const char* id, const char* label, float minV, float maxV,
                             float defV, du_ui::FloatCb cb, float step = 1.0f);
  du_ui::DuControl addNumber(const char* id, const char* label, float minV, float maxV,
                             float defV, du_ui::FloatCtxCb cb, void* ctx, float step = 1.0f);

  du_ui::DuControl addDropdown(const char* id, const char* label,
                               const char* const* options, uint8_t optionCount,
                               int defIdx, du_ui::IntCb cb);
  du_ui::DuControl addDropdown(const char* id, const char* label,
                               const char* const* options, uint8_t optionCount,
                               int defIdx, du_ui::IntCtxCb cb, void* ctx);

  du_ui::DuControl addGauge(const char* id, const char* label, float minV, float maxV,
                            const char* unit = "");
  du_ui::DuControl addLED(const char* id, const char* label, bool defState = false);
  du_ui::DuControl addLabel(const char* id, const char* label, const char* initialText = "");

  // Phase 3 (P2) Widgets & Drive Helpers
  du_ui::DuControl addGraph(const char* id, const char* label, float minV, float maxV,
                            const char* unit = "");
  du_ui::DuControl addBattery(const char* id, const char* label, float minV = 3.0f, float maxV = 4.2f);
  du_ui::DuControl addStatus(const char* id, const char* label,
                             const char* initialText = "OK", const char* level = "info");

  du_ui::DuControl addDPad(const char* id, const char* label, du_ui::DPadCb cb);
  du_ui::DuControl addDPad(const char* id, const char* label, du_ui::DPadCtxCb cb, void* ctx);

  du_ui::DuControl addColorPicker(const char* id, const char* label,
                                  uint8_t r, uint8_t g, uint8_t b, du_ui::ColorCb cb);
  du_ui::DuControl addColorPicker(const char* id, const char* label,
                                  uint8_t r, uint8_t g, uint8_t b, du_ui::ColorCtxCb cb, void* ctx);

  du_ui::DuControl addTextInput(const char* id, const char* label,
                                const char* initialText, du_ui::StrCb cb);
  du_ui::DuControl addTextInput(const char* id, const char* label,
                                const char* initialText, du_ui::StrCtxCb cb, void* ctx);

  du_ui::DuControl addDriveBase(const char* id, const char* label,
                                du_ui::FloatCb leftCb, du_ui::FloatCb rightCb,
                                float deadzone = 0.08f);
  du_ui::DuControl addDriveBase(const char* id, const char* label,
                                du_ui::FloatCtxCb leftCb, du_ui::FloatCtxCb rightCb, void* ctx,
                                float deadzone = 0.08f);

  // Runtime property updates (safe after begin())
  void setValue(const char* id, float value);
  void setValue(const char* id, bool value);
  void setEnabled(const char* id, bool enabled);
  void setVisible(const char* id, bool visible);
  void setText(const char* id, const char* text);
  void setStatus(const char* id, const char* text, const char* level = "info");

  // Telemetry, logging & notifications
  void setLogCoalesceMs(uint32_t ms);
  void setTelemetryBatchInterval(uint32_t ms);
  void beginTelemetryBatch();
  void addTelemetry(const char* id, float value, const char* unit = "", const char* label = nullptr);
  void addTelemetry(const char* id, const char* label, float value, const char* unit = "");
  void sendTelemetryBatch();
  void sendTelemetry(const char* id, float value, const char* unit = "", const char* label = nullptr);
  void sendTelemetry(const char* id, const char* label, float value, const char* unit = "");
  void log(const char* msg, const char* level = "info");
  void logInfo(const char* msg);
  void logWarn(const char* msg);
  void logError(const char* msg);
  void notify(const char* title, const char* body, const char* level = "info");

private:
  uint16_t _port;
  char _name[32] = {0};
  char _deviceId[8] = {0};
  char _authToken[32] = {0};
  char _countryCode[3] = "00";
  bool _lowPower = false;
  bool _begun = false;
  bool _mdnsStarted = false;

  float _leftTrim = 1.0f;
  float _rightTrim = 1.0f;
  int8_t _identifyPin = -1;
  bool _identifyActiveHigh = true;
  uint32_t _identifyUntilMs = 0;

  WebSocketsServer _ws;
  du_ui::ControlRegistry _registry;
  du_ui::GlobalLockout _lockout;
  du_ui::SafetyController _safety;
  du_ui::DifferentialDriveMixer _mixer;

  du_ui::TelemetrySlot _telemSlots[DU_MAX_TELEMETRY_KEYS];
  du_ui::TelemetryBatcher _telemBatcher;
  du_ui::LogCoalescer _logCoalescer;
  uint32_t _telemBatchIntervalMs = 250;
  uint32_t _lastBatchFlushMs = 0;
  bool _clientAuthed[WEBSOCKETS_SERVER_CLIENT_MAX] = {false};
  char _clientNonces[WEBSOCKETS_SERVER_CLIENT_MAX][33] = {{0}};
  int8_t _leaseHolder = -1;

  uint32_t _bootMs = 0;
  uint32_t _lastSysTelemMs = 0;
  uint32_t _lastRttMs = 0;
  uint32_t _rxFrames = 0;
  uint32_t _txFrames = 0;
  uint32_t _reconnects = 0;
  TaskHandle_t _safetyTaskHandle = nullptr;

  du_ui::ClientCb _onConnectCb = nullptr;
  du_ui::ClientCtxCb _onConnectCtxCb = nullptr;
  void* _onConnectCtx = nullptr;

  du_ui::VoidCb _onDisconnectVoidCb = nullptr;
  du_ui::ClientCb _onDisconnectCb = nullptr;
  du_ui::ClientCtxCb _onDisconnectCtxCb = nullptr;
  void* _onDisconnectCtx = nullptr;

  du_ui::VoidCb _onIdentifyCb = nullptr;
  du_ui::VoidCtxCb _onIdentifyCtxCb = nullptr;
  void* _onIdentifyCtx = nullptr;

  void initDeviceIdentity();
  void startServices();
  void sendHello(uint8_t num);
  void sendManifest(uint8_t num);
  void sendState(uint8_t num);
  void broadcastState(const char* reason = nullptr);
  void sendError(uint8_t num, const char* code, const char* message);
  void sendDocTo(uint8_t num, const JsonDocument& doc);
  void broadcastDoc(const JsonDocument& doc);
  void handleIncoming(uint8_t num, uint8_t* payload);
  bool checkCanRegister(const char* fnName, const char* id) const;
  void serializeControl(JsonObject& o, const du_ui::ControlEntry* c) const;
  const char* controlTypeName(du_ui::ControlType t) const;
  const char* robotStateName(du_ui::RobotState s) const;
  du_ui::TelemetrySlot* findOrAllocTelemSlot(const char* id);
  static void safetyTaskEntry(void* param);
};
