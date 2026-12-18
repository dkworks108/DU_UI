#include "DU_UI.h"

DU_UI::DU_UI(uint16_t wsPort) : _port(wsPort), _ws(wsPort) {}

void DU_UI::safeBegin(std::initializer_list<uint8_t> safePins, uint8_t safeLevel) {
  for (uint8_t pin : safePins) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, safeLevel);
  }
}

void DU_UI::setName(const char* name) {
  if (!name) return;
  std::strncpy(_name, name, sizeof(_name) - 1);
  _name[sizeof(_name) - 1] = '\0';
}

void DU_UI::setAuthToken(const char* token) {
  if (!token) {
    _authToken[0] = '\0';
    return;
  }
  if (std::strlen(token) > 0 && std::strlen(token) < 6) {
    Serial.println("[DU] WARNING: PIN shorter than 6 characters is weak.");
  }
  std::strncpy(_authToken, token, sizeof(_authToken) - 1);
  _authToken[sizeof(_authToken) - 1] = '\0';
}

void DU_UI::setFailsafeTimeout(uint32_t ms) {
  _safety.setTimeoutMs(ms);
}

void DU_UI::setLowPower(bool lowPower) {
  _lowPower = lowPower;
}

void DU_UI::setCountryCode(const char* cc) {
  if (!cc || std::strlen(cc) < 2) return;
  _countryCode[0] = cc[0];
  _countryCode[1] = cc[1];
  _countryCode[2] = '\0';
}

void DU_UI::onFailsafeStop(std::function<void()> cb) {
  _safety.onFailsafeStop(cb);
}

bool DU_UI::addJoystick(const char* id, const char* label,
                        std::function<void(float, float)> cb, float deadzone) {
  bool ok = _registry.addJoystick(id, label, cb, deadzone);
  if (!ok) Serial.println("[DU] ERROR: DU_MAX_CONTROLS exceeded on addJoystick.");
  return ok;
}

bool DU_UI::addSlider(const char* id, const char* label, float minV, float maxV,
                      float defV, std::function<void(float)> cb, float step) {
  bool ok = _registry.addSlider(id, label, minV, maxV, defV, cb, step);
  if (!ok) Serial.println("[DU] ERROR: DU_MAX_CONTROLS exceeded on addSlider.");
  return ok;
}

bool DU_UI::addButton(const char* id, const char* label, std::function<void()> cb, bool momentary) {
  bool ok = _registry.addButton(id, label, cb, momentary);
  if (!ok) Serial.println("[DU] ERROR: DU_MAX_CONTROLS exceeded on addButton.");
  return ok;
}

bool DU_UI::addToggle(const char* id, const char* label, bool defState, std::function<void(bool)> cb) {
  bool ok = _registry.addToggle(id, label, defState, cb);
  if (!ok) Serial.println("[DU] ERROR: DU_MAX_CONTROLS exceeded on addToggle.");
  return ok;
}

void DU_UI::initDeviceIdentity() {
  uint64_t mac = ESP.getEfuseMac();
  uint16_t suffix = static_cast<uint16_t>((mac >> 32) ^ (mac & 0xFFFF));
  std::snprintf(_deviceId, sizeof(_deviceId), "%04x", suffix);
  if (_name[0] == '\0') {
    std::snprintf(_name, sizeof(_name), "du-%s", _deviceId);
  }
}

void DU_UI::begin(const char* ssid, const char* pass) {
  initDeviceIdentity();
  WiFi.mode(WIFI_STA);
  esp_wifi_set_country_code(_countryCode, true);
  WiFi.setSleep(_lowPower);
  WiFi.begin(ssid, pass);
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
  }
  Serial.printf("[DU] Wi-Fi connected %s\n", WiFi.localIP().toString().c_str());
  startServices();
}

void DU_UI::beginSoftAP(const char* apSsid, const char* apPass) {
  initDeviceIdentity();
  WiFi.mode(WIFI_AP);
  esp_wifi_set_country_code(_countryCode, true);
  WiFi.setSleep(_lowPower);
  WiFi.softAP(apSsid, apPass);
  Serial.printf("[DU] SoftAP started %s (%s)\n", apSsid, WiFi.softAPIP().toString().c_str());
  startServices();
}

void DU_UI::safetyTaskEntry(void* param) {
  DU_UI* self = static_cast<DU_UI*>(param);
  for (;;) {
    self->_safety.checkWatchdog(millis());
    vTaskDelay(pdMS_TO_TICKS(25));
  }
}

void DU_UI::startServices() {
  if (MDNS.begin(_name)) {
    MDNS.addService("duui", "tcp", _port);
    MDNS.addServiceTxt("duui", "tcp", "proto", du_ui::PROTO_VERSION);
    MDNS.addServiceTxt("duui", "tcp", "id", static_cast<const char*>(_deviceId));
    MDNS.addServiceTxt("duui", "tcp", "name", static_cast<const char*>(_name));
    MDNS.addServiceTxt("duui", "tcp", "auth", (_authToken[0] != '\0') ? "1" : "0");
    MDNS.addServiceTxt("duui", "tcp", "fw", du_ui::FW_VERSION);
    MDNS.addServiceTxt("duui", "tcp", "caps", "estop,lease,ping");
    Serial.printf("[DU] mDNS: %s.local (proto %s)\n", _name, du_ui::PROTO_VERSION);
  }

  _ws.begin();
  _ws.onEvent([this](uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
    (void)length;
    if (type == WStype_CONNECTED) {
      _clientAuthed[num] = (_authToken[0] == '\0');
      sendHello(num);
      if (_clientAuthed[num]) {
        sendManifest(num);
      }
    } else if (type == WStype_TEXT) {
      if (length > DU_MAX_FRAME_BYTES) {
        _safety.recordOversizeDrop();
        sendError(num, "FRAME_TOO_LARGE", "Incoming frame exceeds DU_MAX_FRAME_BYTES.");
        return;
      }
      handleIncoming(num, payload);
    } else if (type == WStype_DISCONNECTED) {
      _clientAuthed[num] = false;
      if (_leaseHolder == static_cast<int8_t>(num)) {
        _leaseHolder = -1;
        _safety.triggerFailsafeEdge();
      }
    }
  });

  if (_safetyTaskHandle == nullptr) {
    xTaskCreatePinnedToCore(safetyTaskEntry, "du_safety", 2048, this, 3, &_safetyTaskHandle, 1);
  }
}

void DU_UI::sendHello(uint8_t num) {
  JsonDocument doc;
  doc["type"] = "hello";
  doc["proto"] = du_ui::PROTO_VERSION;
  doc["id"] = _deviceId;
  doc["name"] = _name;
  doc["fw"] = du_ui::FW_VERSION;
  JsonArray caps = doc["caps"].to<JsonArray>();
  caps.add("estop");
  caps.add("lease");
  caps.add("ping");
  bool hasAuth = (_authToken[0] != '\0');
  doc["auth"] = hasAuth;
  if (hasAuth) {
    static constexpr char hex[] = "0123456789abcdef";
    for (int i = 0; i < 32; ++i) {
      _clientNonces[num][i] = hex[esp_random() & 0x0f];
    }
    _clientNonces[num][32] = '\0';
    doc["nonce"] = _clientNonces[num];
  }
  String out;
  serializeJson(doc, out);
  _ws.sendTXT(num, out);
}

void DU_UI::sendManifest(uint8_t num) {
  JsonDocument doc;
  doc["type"] = "manifest";
  doc["proto"] = du_ui::PROTO_VERSION;
  JsonArray arr = doc["controls"].to<JsonArray>();
  for (int i = 0; i < _registry.count(); ++i) {
    const du_ui::ControlEntry* c = _registry.get(i);
    JsonObject o = arr.add<JsonObject>();
    o["id"] = c->id;
    o["label"] = c->label;
    if (c->type == du_ui::ControlType::Joystick) {
      o["type"] = "joystick";
      o["deadzone"] = c->deadzone;
    } else if (c->type == du_ui::ControlType::Slider) {
      o["type"] = "slider";
      o["min"] = c->minVal;
      o["max"] = c->maxVal;
      o["default"] = c->defaultVal;
      o["step"] = c->step;
    } else if (c->type == du_ui::ControlType::Button) {
      o["type"] = "button";
      o["momentary"] = c->momentary;
    } else if (c->type == du_ui::ControlType::Toggle) {
      o["type"] = "toggle";
      o["default"] = c->boolDefault;
    }
  }
  String out;
  serializeJson(doc, out);
  _ws.sendTXT(num, out);
}

void DU_UI::sendError(uint8_t num, const char* code, const char* message) {
  JsonDocument doc;
  doc["type"] = "error";
  doc["code"] = code;
  doc["message"] = message;
  String out;
  serializeJson(doc, out);
  _ws.sendTXT(num, out);
}

void DU_UI::handleIncoming(uint8_t num, uint8_t* payload) {
  JsonDocument doc;
  if (deserializeJson(doc, payload)) {
    _safety.recordMalformedDrop();
    sendError(num, "BAD_JSON", "Malformed JSON frame");
    return;
  }
  const char* type = doc["type"];
  if (!type) return;

  if (std::strcmp(type, "auth") == 0) {
    if (_authToken[0] == '\0') {
      _clientAuthed[num] = true;
      _ws.sendTXT(num, "{\"type\":\"auth_ok\"}");
      sendManifest(num);
      return;
    }
    uint32_t retryMs = 0;
    if (_lockout.isLocked(millis(), retryMs)) {
      JsonDocument r;
      r["type"] = "auth_fail";
      r["attempts_left"] = 0;
      r["retry_in_ms"] = retryMs;
      String out;
      serializeJson(r, out);
      _ws.sendTXT(num, out);
      return;
    }
    const char* clientNonce = doc["client_nonce"] | "";
    const char* candHmac = doc["hmac"] | "";
    char expected[65];
    du_ui::hmacSha256Hex(_authToken, _clientNonces[num], clientNonce, expected);
    if (clientNonce[0] != '\0' && du_ui::constantTimeHexEquals(expected, candHmac)) {
      _lockout.recordSuccess();
      _clientAuthed[num] = true;
      _ws.sendTXT(num, "{\"type\":\"auth_ok\"}");
      sendManifest(num);
    } else {
      uint8_t left = 0;
      _lockout.recordFailure(millis(), left, retryMs);
      JsonDocument r;
      r["type"] = "auth_fail";
      r["attempts_left"] = left;
      r["retry_in_ms"] = retryMs;
      String out;
      serializeJson(r, out);
      _ws.sendTXT(num, out);
    }
    return;
  }

  if (!_clientAuthed[num]) {
    sendError(num, "AUTH_REQUIRED", "Authenticate before sending commands.");
    return;
  }

  if (std::strcmp(type, "ping") == 0) {
    if (_leaseHolder == static_cast<int8_t>(num)) {
      _safety.notifyHeartbeat(millis());
    }
    JsonDocument pong;
    pong["type"] = "pong";
    pong["seq"] = doc["seq"] | 0;
    pong["t_ms"] = doc["t_ms"] | 0;
    String out;
    serializeJson(pong, out);
    _ws.sendTXT(num, out);
    return;
  }

  if (std::strcmp(type, "lease_request") == 0) {
    bool takeOver = doc["take_over"] | false;
    if (_leaseHolder < 0 || _leaseHolder == static_cast<int8_t>(num)) {
      _leaseHolder = static_cast<int8_t>(num);
      _safety.resetSeq();
      _safety.notifyHeartbeat(millis());
      _ws.sendTXT(num, "{\"type\":\"lease_ok\"}");
    } else if (takeOver) {
      int8_t old = _leaseHolder;
      _safety.triggerFailsafeEdge();
      _leaseHolder = static_cast<int8_t>(num);
      _safety.resetSeq();
      _safety.notifyHeartbeat(millis());
      _ws.sendTXT(static_cast<uint8_t>(old), "{\"type\":\"lease_released\"}");
      _ws.sendTXT(num, "{\"type\":\"lease_ok\"}");
    } else {
      _ws.sendTXT(num, "{\"type\":\"lease_denied\",\"reason\":\"Controller lease held by another client\"}");
    }
    return;
  }

  if (std::strcmp(type, "estop") == 0) {
    _safety.triggerEstop();
    log("E-STOP latched", "warn");
    return;
  }

  if (std::strcmp(type, "clear_estop") == 0) {
    _safety.clearEstop();
    log("E-STOP cleared", "info");
    return;
  }

  if (std::strcmp(type, "cmd") == 0) {
    if (_leaseHolder != static_cast<int8_t>(num)) {
      sendError(num, "NO_LEASE", "Client does not hold controller lease.");
      return;
    }
    if (doc["seq"].is<uint32_t>()) {
      if (!_safety.acceptSeq(doc["seq"].as<uint32_t>())) {
        return;
      }
    }
    _safety.notifyHeartbeat(millis());

    const char* id = doc["id"];
    if (!id) return;
    const du_ui::ControlEntry* c = _registry.find(id);
    if (!c) return;

    if (c->type == du_ui::ControlType::Joystick && c->joyCb) {
      float x = du_ui::ControlRegistry::applyDeadzone(doc["x"] | 0.0f, c->deadzone);
      float y = du_ui::ControlRegistry::applyDeadzone(doc["y"] | 0.0f, c->deadzone);
      bool isNeutral = (x == 0.0f && y == 0.0f);
      if (_safety.canDrive(isNeutral, millis())) {
        c->joyCb(x, y);
      }
    } else if (c->type == du_ui::ControlType::Slider && c->sliderCb) {
      float v = du_ui::ControlRegistry::clampFloat(doc["val"] | c->defaultVal, c->minVal, c->maxVal);
      if (!_safety.isEstopLatched()) c->sliderCb(v);
    } else if (c->type == du_ui::ControlType::Button && c->btnCb) {
      if (!_safety.isEstopLatched()) c->btnCb();
    } else if (c->type == du_ui::ControlType::Toggle && c->toggleCb) {
      bool st = doc["val"] | false;
      if (!_safety.isEstopLatched()) c->toggleCb(st);
    }
  }
}

void DU_UI::loop() {
  _ws.loop();
  uint32_t now = millis();
  if (now - _lastSysTelemMs >= 5000) {
    _lastSysTelemMs = now;
    sendTelemetry("free_heap", static_cast<float>(ESP.getFreeHeap()), "B", "Free Heap");
    sendTelemetry("reset_reason", static_cast<float>(esp_reset_reason()), "", "Reset Reason");
  }
}

void DU_UI::sendTelemetry(const char* id, float value, const char* unit, const char* label) {
  uint32_t now = millis();
  if (now - _lastTelemMs < 50) return; // max 20 Hz
  _lastTelemMs = now;
  JsonDocument doc;
  doc["type"] = "telemetry";
  doc["id"] = id;
  doc["label"] = label ? label : id;
  doc["val"] = value;
  doc["unit"] = unit ? unit : "";
  String out;
  serializeJson(doc, out);
  _ws.broadcastTXT(out);
}

void DU_UI::log(const char* msg, const char* level) {
  JsonDocument doc;
  doc["type"] = "log";
  doc["level"] = level ? level : "info";
  doc["msg"] = msg ? msg : "";
  String out;
  serializeJson(doc, out);
  _ws.broadcastTXT(out);
}

