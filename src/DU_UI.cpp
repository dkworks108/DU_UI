// SPDX-License-Identifier: Apache-2.0
#include "DU_UI.h"

DU_UI::DU_UI(uint16_t wsPort) : _port(wsPort), _ws(wsPort) {
  _mixer.setMaxSpeed(1.0f);
}

DU_UI::DU_UI(const char* name, uint16_t wsPort) : _port(wsPort), _ws(wsPort) {
  _mixer.setMaxSpeed(1.0f);
  setName(name);
}

void DU_UI::safeBegin(std::initializer_list<uint8_t> safePins, uint8_t safeLevel) {
  for (uint8_t pin : safePins) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, safeLevel);
  }
#if defined(ESP32) || defined(ARDUINO_ARCH_ESP32)
  WiFi.setSleep(_lowPower);
#endif
}

void DU_UI::setName(const char* name) {
  if (!name) return;
  du_ui::ControlRegistry::copyUtf8(_name, sizeof(_name), name);
}

void DU_UI::setAuthToken(const char* token) {
  if (!token) {
    _authToken[0] = '\0';
    return;
  }
  if (std::strlen(token) > 0 && std::strlen(token) < 6) {
    Serial.println("[DU] WARNING: PIN shorter than 6 characters is weak.");
  }
  du_ui::ControlRegistry::copyUtf8(_authToken, sizeof(_authToken), token);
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

void DU_UI::setSpeedCap(float cap) {
  _safety.setSpeedCap(cap);
  _mixer.setMaxSpeed(_safety.speedCap());
}

float DU_UI::getSpeedCap() const {
  return _safety.speedCap();
}

void DU_UI::setRamp(uint32_t ms) {
  _safety.setRampMs(ms);
}

void DU_UI::setMotorTrim(float leftTrim, float rightTrim) {
  _leftTrim = du_ui::ControlRegistry::clampFloat(leftTrim, 0.0f, 1.5f);
  _rightTrim = du_ui::ControlRegistry::clampFloat(rightTrim, 0.0f, 1.5f);
}

void DU_UI::setIdentifyPin(int8_t pin, bool activeHigh) {
  _identifyPin = pin;
  _identifyActiveHigh = activeHigh;
  if (_identifyPin >= 0) {
    pinMode(static_cast<uint8_t>(_identifyPin), OUTPUT);
    digitalWrite(static_cast<uint8_t>(_identifyPin), _identifyActiveHigh ? LOW : HIGH);
  }
}

void DU_UI::onFailsafeStop(du_ui::VoidCb cb) { _safety.onFailsafeStop(cb); }
void DU_UI::onFailsafeStop(du_ui::VoidCtxCb cb, void* ctx) { _safety.onFailsafeStop(cb, ctx); }
void DU_UI::onEstop(du_ui::VoidCb cb) { _safety.onEstop(cb); }
void DU_UI::onEstop(du_ui::VoidCtxCb cb, void* ctx) { _safety.onEstop(cb, ctx); }

void DU_UI::onConnect(du_ui::ClientCb cb) {
  _onConnectCb = cb;
  _onConnectCtxCb = nullptr;
  _onConnectCtx = nullptr;
}
void DU_UI::onConnect(du_ui::ClientCtxCb cb, void* ctx) {
  _onConnectCb = nullptr;
  _onConnectCtxCb = cb;
  _onConnectCtx = ctx;
}

void DU_UI::onDisconnect(du_ui::VoidCb cb) {
  _onDisconnectVoidCb = cb;
  _onDisconnectCb = nullptr;
  _onDisconnectCtxCb = nullptr;
  _onDisconnectCtx = nullptr;
}
void DU_UI::onDisconnect(du_ui::ClientCb cb) {
  _onDisconnectVoidCb = nullptr;
  _onDisconnectCb = cb;
  _onDisconnectCtxCb = nullptr;
  _onDisconnectCtx = nullptr;
}
void DU_UI::onDisconnect(du_ui::ClientCtxCb cb, void* ctx) {
  _onDisconnectVoidCb = nullptr;
  _onDisconnectCb = nullptr;
  _onDisconnectCtxCb = cb;
  _onDisconnectCtx = ctx;
}

void DU_UI::onIdentify(du_ui::VoidCb cb) {
  _onIdentifyCb = cb;
  _onIdentifyCtxCb = nullptr;
  _onIdentifyCtx = nullptr;
}
void DU_UI::onIdentify(du_ui::VoidCtxCb cb, void* ctx) {
  _onIdentifyCb = nullptr;
  _onIdentifyCtxCb = cb;
  _onIdentifyCtx = ctx;
}

void DU_UI::estop() {
  _safety.triggerEstop();
  driveStop();
  broadcastState("estop");
  logWarn("E-STOP latched");
}

void DU_UI::clearEstop() {
  _safety.clearEstop();
  broadcastState("clear_estop");
  logInfo("E-STOP cleared");
}

void DU_UI::driveStop() {
  for (int i = 0; i < _registry.count(); ++i) {
    const du_ui::ControlEntry* c = _registry.get(i);
    if (!c) continue;
    if (c->type == du_ui::ControlType::DriveBase) {
      if (c->driveLeftCb) c->driveLeftCb(0.0f);
      else if (c->driveLeftCtxCb) c->driveLeftCtxCb(0.0f, c->cbCtx);
      if (c->driveRightCb) c->driveRightCb(0.0f);
      else if (c->driveRightCtxCb) c->driveRightCtxCb(0.0f, c->cbCtx);
    } else if (c->type == du_ui::ControlType::Joystick) {
      if (c->joyCb) c->joyCb(0.0f, 0.0f);
      else if (c->joyCtxCb) c->joyCtxCb(0.0f, 0.0f, c->cbCtx);
    }
  }
}

void DU_UI::identify() {
  _identifyUntilMs = millis() + 2000U;
  if (_onIdentifyCb) _onIdentifyCb();
  else if (_onIdentifyCtxCb) _onIdentifyCtxCb(_onIdentifyCtx);
  logInfo("Identify triggered");
}

bool DU_UI::isFailsafeActive() const { return _safety.isFailsafeActive(); }
bool DU_UI::isEstopped() const { return _safety.isEstopLatched(); }
bool DU_UI::isArmed() const { return _safety.isArmed(); }
bool DU_UI::isConnected() const { return _leaseHolder >= 0; }
du_ui::RobotState DU_UI::getState() const { return _safety.state(); }

uint32_t DU_UI::getRtt() const { return _lastRttMs; }
uint32_t DU_UI::getFreeHeap() const { return ESP.getFreeHeap(); }
esp_reset_reason_t DU_UI::getResetReason() const { return esp_reset_reason(); }

du_ui::DuStats DU_UI::stats() const {
  du_ui::DuStats s;
  s.rxFrames = _rxFrames;
  s.txFrames = _txFrames;
  s.droppedSeq = _safety.droppedSeqCount();
  s.droppedOversize = _safety.droppedOversizeCount();
  s.droppedMalformed = _safety.droppedMalformedCount();
  s.failsafeEdges = _safety.failsafeEdges();
  s.reconnects = _reconnects;
  s.uptimeMs = millis() - _bootMs;
  return s;
}

bool DU_UI::checkCanRegister(const char* fnName, const char* id) const {
  if (_begun) {
    Serial.printf("[DU] ERROR: %s('%s') called after begin().\n", fnName, id ? id : "");
    return false;
  }
  if (!du_ui::ControlRegistry::isValidControlId(id)) {
    Serial.printf("[DU] ERROR: %s invalid id '%s' (must match [a-z0-9_]{1,24}).\n",
                  fnName, id ? id : "");
    return false;
  }
  if (_registry.find(id) != nullptr) {
    Serial.printf("[DU] ERROR: %s duplicate id '%s'.\n", fnName, id);
    return false;
  }
  if (_registry.count() >= DU_MAX_CONTROLS) {
    Serial.printf("[DU] ERROR: DU_MAX_CONTROLS (%d) exceeded in %s('%s').\n",
                  DU_MAX_CONTROLS, fnName, id);
    return false;
  }
  return true;
}

// --- Phase 1 (P0) Inputs ---
du_ui::DuControl DU_UI::addJoystick(const char* id, const char* label,
                                    du_ui::JoyCb cb, float deadzone) {
  if (!checkCanRegister("addJoystick", id)) return du_ui::DuControl();
  return _registry.addJoystick(id, label, cb, deadzone);
}

du_ui::DuControl DU_UI::addJoystick(const char* id, const char* label,
                                    du_ui::JoyCtxCb cb, void* ctx, float deadzone) {
  if (!checkCanRegister("addJoystick", id)) return du_ui::DuControl();
  return _registry.addJoystick(id, label, cb, ctx, deadzone);
}

du_ui::DuControl DU_UI::addSlider(const char* id, const char* label, float minV, float maxV,
                                  float defV, du_ui::FloatCb cb, float step) {
  if (!checkCanRegister("addSlider", id)) return du_ui::DuControl();
  return _registry.addSlider(id, label, minV, maxV, defV, cb, step);
}

du_ui::DuControl DU_UI::addSlider(const char* id, const char* label, float minV, float maxV,
                                  float defV, du_ui::FloatCtxCb cb, void* ctx, float step) {
  if (!checkCanRegister("addSlider", id)) return du_ui::DuControl();
  return _registry.addSlider(id, label, minV, maxV, defV, cb, ctx, step);
}

du_ui::DuControl DU_UI::addButton(const char* id, const char* label,
                                  du_ui::VoidCb cb, bool momentary) {
  if (!checkCanRegister("addButton", id)) return du_ui::DuControl();
  return _registry.addButton(id, label, cb, momentary);
}

du_ui::DuControl DU_UI::addButton(const char* id, const char* label,
                                  du_ui::VoidCtxCb cb, void* ctx, bool momentary) {
  if (!checkCanRegister("addButton", id)) return du_ui::DuControl();
  return _registry.addButton(id, label, cb, ctx, momentary);
}

du_ui::DuControl DU_UI::addToggle(const char* id, const char* label, bool defState,
                                  du_ui::BoolCb cb) {
  if (!checkCanRegister("addToggle", id)) return du_ui::DuControl();
  return _registry.addToggle(id, label, defState, cb);
}

du_ui::DuControl DU_UI::addToggle(const char* id, const char* label, bool defState,
                                  du_ui::BoolCtxCb cb, void* ctx) {
  if (!checkCanRegister("addToggle", id)) return du_ui::DuControl();
  return _registry.addToggle(id, label, defState, cb, ctx);
}

// --- Phase 2 (P1) Structure & Widgets ---
bool DU_UI::addTab(const char* id, const char* label, int16_t order) {
  if (_begun) {
    Serial.printf("[DU] ERROR: addTab('%s') called after begin().\n", id ? id : "");
    return false;
  }
  bool ok = _registry.addTab(id, label, order);
  if (!ok) Serial.printf("[DU] ERROR: addTab('%s') failed (invalid, duplicate, or full).\n", id ? id : "");
  return ok;
}

bool DU_UI::addGroup(const char* id, const char* label, const char* tab, int16_t order) {
  if (_begun) {
    Serial.printf("[DU] ERROR: addGroup('%s') called after begin().\n", id ? id : "");
    return false;
  }
  bool ok = _registry.addGroup(id, label, tab, order);
  if (!ok) Serial.printf("[DU] ERROR: addGroup('%s') failed (invalid, duplicate, or full).\n", id ? id : "");
  return ok;
}

du_ui::DuControl DU_UI::addArmSwitch(const char* id, const char* label, du_ui::BoolCb cb) {
  if (!checkCanRegister("addArmSwitch", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::ArmSwitch);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->boolDefault = false;
    c->boolVal = false;
    c->boolCb = cb;
  }
  return h;
}

du_ui::DuControl DU_UI::addArmSwitch(const char* id, const char* label, du_ui::BoolCtxCb cb, void* ctx) {
  if (!checkCanRegister("addArmSwitch", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::ArmSwitch);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->boolDefault = false;
    c->boolVal = false;
    c->boolCtxCb = cb;
    c->cbCtx = ctx;
  }
  return h;
}

du_ui::DuControl DU_UI::addNumber(const char* id, const char* label, float minV, float maxV,
                                  float defV, du_ui::FloatCb cb, float step) {
  if (!checkCanRegister("addNumber", id) || minV > maxV) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::Number);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->minVal = minV;
    c->maxVal = maxV;
    c->defaultVal = du_ui::ControlRegistry::clampFloat(defV, minV, maxV);
    c->currentVal = c->defaultVal;
    c->step = (step > 0.0f) ? step : 1.0f;
    c->floatCb = cb;
  }
  return h;
}

du_ui::DuControl DU_UI::addNumber(const char* id, const char* label, float minV, float maxV,
                                  float defV, du_ui::FloatCtxCb cb, void* ctx, float step) {
  if (!checkCanRegister("addNumber", id) || minV > maxV) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::Number);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->minVal = minV;
    c->maxVal = maxV;
    c->defaultVal = du_ui::ControlRegistry::clampFloat(defV, minV, maxV);
    c->currentVal = c->defaultVal;
    c->step = (step > 0.0f) ? step : 1.0f;
    c->floatCtxCb = cb;
    c->cbCtx = ctx;
  }
  return h;
}

du_ui::DuControl DU_UI::addDropdown(const char* id, const char* label,
                                    const char* const* options, uint8_t optionCount,
                                    int defIdx, du_ui::IntCb cb) {
  if (!checkCanRegister("addDropdown", id) || !options || optionCount == 0) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::Dropdown);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    uint8_t n = (optionCount > DU_MAX_DROPDOWN_OPTIONS) ? DU_MAX_DROPDOWN_OPTIONS : optionCount;
    c->optionCount = n;
    for (uint8_t i = 0; i < n; ++i) {
      du_ui::ControlRegistry::copyUtf8(c->options[i], sizeof(c->options[i]), options[i]);
    }
    int clamped = (defIdx < 0) ? 0 : (defIdx >= n ? n - 1 : defIdx);
    c->defaultVal = static_cast<float>(clamped);
    c->currentVal = c->defaultVal;
    c->intCb = cb;
  }
  return h;
}

du_ui::DuControl DU_UI::addDropdown(const char* id, const char* label,
                                    const char* const* options, uint8_t optionCount,
                                    int defIdx, du_ui::IntCtxCb cb, void* ctx) {
  du_ui::DuControl h = addDropdown(id, label, options, optionCount, defIdx, static_cast<du_ui::IntCb>(nullptr));
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->intCtxCb = cb;
    c->cbCtx = ctx;
  }
  return h;
}

du_ui::DuControl DU_UI::addGauge(const char* id, const char* label, float minV, float maxV,
                                 const char* unit) {
  if (!checkCanRegister("addGauge", id) || minV > maxV) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::Gauge);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->minVal = minV;
    c->maxVal = maxV;
    c->defaultVal = minV;
    c->currentVal = minV;
    du_ui::ControlRegistry::copyUtf8(c->unit, sizeof(c->unit), unit);
  }
  return h;
}

du_ui::DuControl DU_UI::addLED(const char* id, const char* label, bool defState) {
  if (!checkCanRegister("addLED", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::LED);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->boolDefault = defState;
    c->boolVal = defState;
  }
  return h;
}

du_ui::DuControl DU_UI::addLabel(const char* id, const char* label, const char* initialText) {
  if (!checkCanRegister("addLabel", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::Label);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    du_ui::ControlRegistry::copyUtf8(c->text, sizeof(c->text), initialText);
  }
  return h;
}

// --- Phase 3 (P2) Widgets & Drive Helpers ---
du_ui::DuControl DU_UI::addGraph(const char* id, const char* label, float minV, float maxV,
                                 const char* unit) {
  if (!checkCanRegister("addGraph", id) || minV > maxV) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::Graph);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->minVal = minV;
    c->maxVal = maxV;
    c->defaultVal = minV;
    c->currentVal = minV;
    du_ui::ControlRegistry::copyUtf8(c->unit, sizeof(c->unit), unit);
  }
  return h;
}

du_ui::DuControl DU_UI::addBattery(const char* id, const char* label, float minV, float maxV) {
  if (!checkCanRegister("addBattery", id) || minV > maxV) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::Battery);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->minVal = minV;
    c->maxVal = maxV;
    c->defaultVal = maxV;
    c->currentVal = maxV;
    du_ui::ControlRegistry::copyUtf8(c->unit, sizeof(c->unit), "V");
  }
  return h;
}

du_ui::DuControl DU_UI::addStatus(const char* id, const char* label,
                                  const char* initialText, const char* level) {
  if (!checkCanRegister("addStatus", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::Status);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    du_ui::ControlRegistry::copyUtf8(c->text, sizeof(c->text), initialText);
    du_ui::ControlRegistry::copyUtf8(c->statusLevel, sizeof(c->statusLevel), level ? level : "info");
  }
  return h;
}

du_ui::DuControl DU_UI::addDPad(const char* id, const char* label, du_ui::DPadCb cb) {
  if (!checkCanRegister("addDPad", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::DPad);
  if (h.valid) _registry.getMutable(h.index)->dpadCb = cb;
  return h;
}

du_ui::DuControl DU_UI::addDPad(const char* id, const char* label, du_ui::DPadCtxCb cb, void* ctx) {
  if (!checkCanRegister("addDPad", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::DPad);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->dpadCtxCb = cb;
    c->cbCtx = ctx;
  }
  return h;
}

du_ui::DuControl DU_UI::addColorPicker(const char* id, const char* label,
                                       uint8_t r, uint8_t g, uint8_t b, du_ui::ColorCb cb) {
  if (!checkCanRegister("addColorPicker", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::ColorPicker);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->colorR = r;
    c->colorG = g;
    c->colorB = b;
    c->colorCb = cb;
  }
  return h;
}

du_ui::DuControl DU_UI::addColorPicker(const char* id, const char* label,
                                       uint8_t r, uint8_t g, uint8_t b,
                                       du_ui::ColorCtxCb cb, void* ctx) {
  if (!checkCanRegister("addColorPicker", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::ColorPicker);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->colorR = r;
    c->colorG = g;
    c->colorB = b;
    c->colorCtxCb = cb;
    c->cbCtx = ctx;
  }
  return h;
}

du_ui::DuControl DU_UI::addTextInput(const char* id, const char* label,
                                     const char* initialText, du_ui::StrCb cb) {
  if (!checkCanRegister("addTextInput", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::TextInput);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    du_ui::ControlRegistry::copyUtf8(c->text, sizeof(c->text), initialText);
    c->strCb = cb;
  }
  return h;
}

du_ui::DuControl DU_UI::addTextInput(const char* id, const char* label,
                                     const char* initialText, du_ui::StrCtxCb cb, void* ctx) {
  if (!checkCanRegister("addTextInput", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::TextInput);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    du_ui::ControlRegistry::copyUtf8(c->text, sizeof(c->text), initialText);
    c->strCtxCb = cb;
    c->cbCtx = ctx;
  }
  return h;
}

du_ui::DuControl DU_UI::addDriveBase(const char* id, const char* label,
                                     du_ui::FloatCb leftCb, du_ui::FloatCb rightCb,
                                     float deadzone) {
  if (!checkCanRegister("addDriveBase", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::DriveBase);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->deadzone = du_ui::ControlRegistry::clampFloat(deadzone, 0.0f, 0.95f);
    c->driveLeftCb = leftCb;
    c->driveRightCb = rightCb;
  }
  return h;
}

du_ui::DuControl DU_UI::addDriveBase(const char* id, const char* label,
                                     du_ui::FloatCtxCb leftCb, du_ui::FloatCtxCb rightCb,
                                     void* ctx, float deadzone) {
  if (!checkCanRegister("addDriveBase", id)) return du_ui::DuControl();
  du_ui::DuControl h = _registry.addControlBase(id, label, du_ui::ControlType::DriveBase);
  if (h.valid) {
    auto* c = _registry.getMutable(h.index);
    c->deadzone = du_ui::ControlRegistry::clampFloat(deadzone, 0.0f, 0.95f);
    c->driveLeftCtxCb = leftCb;
    c->driveRightCtxCb = rightCb;
    c->cbCtx = ctx;
  }
  return h;
}

// --- Runtime Property Updates ---
void DU_UI::setValue(const char* id, float value) {
  if (auto* c = _registry.findMutable(id)) c->currentVal = value;
  if (!_begun) return;
  JsonDocument doc;
  doc["type"] = "update";
  doc["id"] = id;
  doc["val"] = value;
  broadcastDoc(doc);
}

void DU_UI::setValue(const char* id, bool value) {
  if (auto* c = _registry.findMutable(id)) c->boolVal = value;
  if (!_begun) return;
  JsonDocument doc;
  doc["type"] = "update";
  doc["id"] = id;
  doc["val"] = value;
  broadcastDoc(doc);
}

void DU_UI::setEnabled(const char* id, bool enabled) {
  if (auto* c = _registry.findMutable(id)) c->disabled = !enabled;
  if (!_begun) return;
  JsonDocument doc;
  doc["type"] = "update";
  doc["id"] = id;
  doc["disabled"] = !enabled;
  broadcastDoc(doc);
}

void DU_UI::setVisible(const char* id, bool visible) {
  if (auto* c = _registry.findMutable(id)) c->hidden = !visible;
  if (!_begun) return;
  JsonDocument doc;
  doc["type"] = "update";
  doc["id"] = id;
  doc["hidden"] = !visible;
  broadcastDoc(doc);
}

void DU_UI::setText(const char* id, const char* text) {
  if (auto* c = _registry.findMutable(id)) {
    du_ui::ControlRegistry::copyUtf8(c->text, sizeof(c->text), text);
  }
  if (!_begun) return;
  JsonDocument doc;
  doc["type"] = "update";
  doc["id"] = id;
  doc["text"] = text ? text : "";
  broadcastDoc(doc);
}

void DU_UI::setStatus(const char* id, const char* text, const char* level) {
  if (auto* c = _registry.findMutable(id)) {
    du_ui::ControlRegistry::copyUtf8(c->text, sizeof(c->text), text);
    du_ui::ControlRegistry::copyUtf8(c->statusLevel, sizeof(c->statusLevel), level ? level : "info");
  }
  if (!_begun) return;
  JsonDocument doc;
  doc["type"] = "update";
  doc["id"] = id;
  doc["text"] = text ? text : "";
  doc["level"] = level ? level : "info";
  broadcastDoc(doc);
}

// --- Lifecycle ---
void DU_UI::initDeviceIdentity() {
  uint64_t mac = ESP.getEfuseMac();
  uint16_t suffix = static_cast<uint16_t>((mac >> 32) ^ (mac & 0xFFFF));
  std::snprintf(_deviceId, sizeof(_deviceId), "%04x", suffix);
  if (_name[0] == '\0') {
    std::snprintf(_name, sizeof(_name), "du-%s", _deviceId);
  }
}

void DU_UI::begin() {
  _bootMs = millis();
  initDeviceIdentity();
#if defined(ESP32) || defined(ARDUINO_ARCH_ESP32)
  WiFi.setSleep(_lowPower);
#endif
  Serial.printf("[DU] Ready %s\n", WiFi.localIP().toString().c_str());
  startServices();
}

void DU_UI::begin(const char* ssid, const char* pass) {
  _bootMs = millis();
  initDeviceIdentity();
  WiFi.mode(WIFI_STA);
  esp_wifi_set_country_code(_countryCode, true);
  WiFi.setSleep(_lowPower);
  WiFi.begin(ssid, pass);

  static constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000U;
  uint32_t startMs = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (static_cast<uint32_t>(millis() - startMs) >= WIFI_CONNECT_TIMEOUT_MS) {
      Serial.println("[DU] ERROR: Wi-Fi connection timed out after 15s.");
      Serial.println("[DU] Check: (1) ESP32 only supports 2.4 GHz Wi-Fi (not 5 GHz),");
      Serial.println("[DU]        (2) SSID/password are exact, (3) router signal is in range.");
      return;
    }
    delay(250);
  }
  Serial.printf("[DU] Wi-Fi connected %s\n", WiFi.localIP().toString().c_str());
  startServices();
}

void DU_UI::beginSoftAP(const char* apSsid, const char* apPass) {
  _bootMs = millis();
  initDeviceIdentity();
  WiFi.mode(WIFI_AP);
  esp_wifi_set_country_code(_countryCode, true);
  WiFi.setSleep(_lowPower);
  WiFi.softAP(apSsid, apPass);
  Serial.printf("[DU] SoftAP started %s (%s)\n", apSsid, WiFi.softAPIP().toString().c_str());
  startServices();
}

void DU_UI::end() {
  if (!_begun) return;
  _safety.triggerFailsafeEdge();
  driveStop();
  _ws.close();
  if (_mdnsStarted) {
    MDNS.end();
    _mdnsStarted = false;
  }
  if (_safetyTaskHandle != nullptr) {
    vTaskDelete(_safetyTaskHandle);
    _safetyTaskHandle = nullptr;
  }
  _leaseHolder = -1;
  _begun = false;
}

void DU_UI::safetyTaskEntry(void* param) {
  DU_UI* self = static_cast<DU_UI*>(param);
  for (;;) {
    self->_safety.checkWatchdog(millis());
    self->_safety.checkIdleDisarm(millis());
    vTaskDelay(pdMS_TO_TICKS(25));
  }
}

void DU_UI::startServices() {
  _begun = true;
  _safety.finishBoot();
  if (MDNS.begin(_name)) {
    _mdnsStarted = true;
    MDNS.addService("duui", "tcp", _port);
    MDNS.addServiceTxt("duui", "tcp", "proto", du_ui::PROTO_VERSION);
    MDNS.addServiceTxt("duui", "tcp", "id", static_cast<const char*>(_deviceId));
    MDNS.addServiceTxt("duui", "tcp", "name", static_cast<const char*>(_name));
    MDNS.addServiceTxt("duui", "tcp", "auth", (_authToken[0] != '\0') ? "1" : "0");
    MDNS.addServiceTxt("duui", "tcp", "fw", du_ui::FW_VERSION);
    MDNS.addServiceTxt("duui", "tcp", "caps", "estop,lease,ping,arm,identify");
    Serial.printf("[DU] mDNS: %s.local (proto %s)\n", _name, du_ui::PROTO_VERSION);
  }

  _ws.begin();
  _ws.onEvent([this](uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
    if (type == WStype_CONNECTED) {
      _clientAuthed[num] = (_authToken[0] == '\0');
      sendHello(num);
      if (_clientAuthed[num]) {
        _safety.onAuthenticated();
        sendManifest(num);
        sendState(num);
      } else {
        _ws.sendTXT(num, "{\"type\":\"auth_required\"}");
      }
      if (_onConnectCb) _onConnectCb(num);
      else if (_onConnectCtxCb) _onConnectCtxCb(num, _onConnectCtx);
    } else if (type == WStype_TEXT) {
      _rxFrames++;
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
        _safety.onLastClientDisconnected();
        driveStop();
        _reconnects++;
      }
      if (_onDisconnectVoidCb) _onDisconnectVoidCb();
      else if (_onDisconnectCb) _onDisconnectCb(num);
      else if (_onDisconnectCtxCb) _onDisconnectCtxCb(num, _onDisconnectCtx);
    }
  });

  if (_safetyTaskHandle == nullptr) {
    xTaskCreatePinnedToCore(safetyTaskEntry, "du_safety", 2048, this, 3, &_safetyTaskHandle, 1);
  }
}

void DU_UI::sendDocTo(uint8_t num, const JsonDocument& doc) {
  char buf[DU_MAX_FRAME_BYTES + 256];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  if (n > 0 && n < sizeof(buf)) {
    _ws.sendTXT(num, buf, n);
    _txFrames++;
  }
}

void DU_UI::broadcastDoc(const JsonDocument& doc) {
  char buf[DU_MAX_FRAME_BYTES + 256];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  if (n > 0 && n < sizeof(buf)) {
    _ws.broadcastTXT(buf, n);
    _txFrames++;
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
  caps.add("arm");
  caps.add("identify");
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
  sendDocTo(num, doc);
}

const char* DU_UI::controlTypeName(du_ui::ControlType t) const {
  switch (t) {
    case du_ui::ControlType::Joystick:    return "joystick";
    case du_ui::ControlType::Slider:      return "slider";
    case du_ui::ControlType::Button:      return "button";
    case du_ui::ControlType::Toggle:      return "toggle";
    case du_ui::ControlType::ArmSwitch:   return "arm_switch";
    case du_ui::ControlType::Number:      return "number";
    case du_ui::ControlType::Dropdown:    return "select";
    case du_ui::ControlType::Gauge:       return "gauge";
    case du_ui::ControlType::LED:         return "led";
    case du_ui::ControlType::Label:       return "label";
    case du_ui::ControlType::Graph:       return "chart";
    case du_ui::ControlType::Battery:     return "battery";
    case du_ui::ControlType::Status:      return "status";
    case du_ui::ControlType::DPad:        return "dpad";
    case du_ui::ControlType::ColorPicker: return "color";
    case du_ui::ControlType::TextInput:   return "text_input";
    case du_ui::ControlType::DriveBase:   return "joystick";
  }
  return "unknown";
}

const char* DU_UI::robotStateName(du_ui::RobotState s) const {
  switch (s) {
    case du_ui::RobotState::Boot:      return "boot";
    case du_ui::RobotState::Idle:      return "idle";
    case du_ui::RobotState::Connected: return "connected";
    case du_ui::RobotState::Armed:     return "armed";
    case du_ui::RobotState::Driving:   return "driving";
    case du_ui::RobotState::Failsafe:  return "failsafe";
    case du_ui::RobotState::Estop:     return "estop";
  }
  return "idle";
}

void DU_UI::serializeControl(JsonObject& o, const du_ui::ControlEntry* c) const {
  o["id"] = c->id;
  o["label"] = c->label;
  o["type"] = controlTypeName(c->type);
  if (c->unit[0] != '\0') o["unit"] = c->unit;
  if (c->group[0] != '\0') o["group"] = c->group;
  if (c->tab[0] != '\0') o["tab"] = c->tab;
  if (c->hint[0] != '\0') o["hint"] = c->hint;
  if (c->key[0] != '\0') o["key"] = c->key;
  if (c->confirm) o["confirm"] = true;
  if (c->requiresArm) o["arm"] = true;
  if (c->disabled) o["disabled"] = true;
  if (c->hidden) o["hidden"] = true;
  if (c->persist) o["persist"] = true;
  if (c->invert) o["invert"] = true;
  if (c->rampMs > 0) o["ramp"] = c->rampMs;
  if (c->width != 1 || c->height != 1) {
    o["w"] = c->width;
    o["h"] = c->height;
  }
  o["order"] = c->order;

  switch (c->type) {
    case du_ui::ControlType::Joystick:
    case du_ui::ControlType::DriveBase:
      o["deadzone"] = c->deadzone;
      break;
    case du_ui::ControlType::Slider:
    case du_ui::ControlType::Number:
      o["min"] = c->minVal;
      o["max"] = c->maxVal;
      o["default"] = c->defaultVal;
      o["step"] = c->step;
      break;
    case du_ui::ControlType::Button:
      o["momentary"] = c->momentary;
      break;
    case du_ui::ControlType::Toggle:
    case du_ui::ControlType::ArmSwitch:
    case du_ui::ControlType::LED:
      o["default"] = c->boolVal;
      break;
    case du_ui::ControlType::Dropdown: {
      o["default"] = static_cast<int>(c->defaultVal);
      JsonArray opts = o["options"].to<JsonArray>();
      for (uint8_t i = 0; i < c->optionCount; ++i) {
        opts.add(c->options[i]);
      }
      break;
    }
    case du_ui::ControlType::Gauge:
    case du_ui::ControlType::Graph:
    case du_ui::ControlType::Battery:
      o["min"] = c->minVal;
      o["max"] = c->maxVal;
      o["default"] = c->currentVal;
      break;
    case du_ui::ControlType::Label:
    case du_ui::ControlType::TextInput:
      o["text"] = c->text;
      break;
    case du_ui::ControlType::Status:
      o["text"] = c->text;
      o["level"] = c->statusLevel;
      break;
    case du_ui::ControlType::ColorPicker: {
      char hex[8];
      std::snprintf(hex, sizeof(hex), "#%02x%02x%02x", c->colorR, c->colorG, c->colorB);
      o["default"] = hex;
      break;
    }
    case du_ui::ControlType::DPad:
      break;
  }
}

void DU_UI::sendManifest(uint8_t num) {
  JsonDocument doc;
  doc["type"] = "manifest";
  doc["proto"] = du_ui::PROTO_VERSION;
  if (_registry.tabCount() > 0) {
    JsonArray tabs = doc["tabs"].to<JsonArray>();
    for (int i = 0; i < _registry.tabCount(); ++i) {
      const auto* t = _registry.getTab(i);
      JsonObject to = tabs.add<JsonObject>();
      to["id"] = t->id;
      to["label"] = t->label;
      to["order"] = t->order;
    }
  }
  if (_registry.groupCount() > 0) {
    JsonArray grps = doc["groups"].to<JsonArray>();
    for (int i = 0; i < _registry.groupCount(); ++i) {
      const auto* g = _registry.getGroup(i);
      JsonObject go = grps.add<JsonObject>();
      go["id"] = g->id;
      go["label"] = g->label;
      if (g->tab[0] != '\0') go["tab"] = g->tab;
      go["order"] = g->order;
    }
  }
  JsonArray arr = doc["controls"].to<JsonArray>();
  for (int i = 0; i < _registry.count(); ++i) {
    JsonObject o = arr.add<JsonObject>();
    serializeControl(o, _registry.get(i));
  }

  // Fast path: fits in one WebSocket frame
  if (measureJson(doc) <= DU_MAX_FRAME_BYTES) {
    sendDocTo(num, doc);
    return;
  }

  // Chunked manifest fallback (4 controls per chunk)
  static constexpr int CHUNK_SIZE = 4;
  int total = _registry.count();
  int totalChunks = (total + CHUNK_SIZE - 1) / CHUNK_SIZE;
  if (totalChunks < 1) totalChunks = 1;

  for (int chunkIdx = 0; chunkIdx < totalChunks; ++chunkIdx) {
    JsonDocument cdoc;
    cdoc["type"] = "manifest_chunk";
    cdoc["proto"] = du_ui::PROTO_VERSION;
    cdoc["chunk_idx"] = chunkIdx;
    cdoc["total_chunks"] = totalChunks;
    if (chunkIdx == 0) {
      if (_registry.tabCount() > 0) cdoc["tabs"] = doc["tabs"];
      if (_registry.groupCount() > 0) cdoc["groups"] = doc["groups"];
    }
    JsonArray carr = cdoc["controls"].to<JsonArray>();
    int start = chunkIdx * CHUNK_SIZE;
    int end = start + CHUNK_SIZE;
    if (end > total) end = total;
    for (int i = start; i < end; ++i) {
      JsonObject o = carr.add<JsonObject>();
      serializeControl(o, _registry.get(i));
    }
    sendDocTo(num, cdoc);
  }
}

void DU_UI::sendState(uint8_t num) {
  JsonDocument doc;
  doc["type"] = "state";
  doc["state"] = robotStateName(_safety.state());
  sendDocTo(num, doc);
}

void DU_UI::broadcastState(const char* reason) {
  JsonDocument doc;
  doc["type"] = "state";
  doc["state"] = robotStateName(_safety.state());
  if (reason) doc["reason"] = reason;
  broadcastDoc(doc);
}

void DU_UI::sendError(uint8_t num, const char* code, const char* message) {
  JsonDocument doc;
  doc["type"] = "error";
  doc["code"] = code;
  doc["message"] = message;
  sendDocTo(num, doc);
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
      _safety.onAuthenticated();
      _ws.sendTXT(num, "{\"type\":\"auth_ok\"}");
      sendManifest(num);
      sendState(num);
      return;
    }
    uint32_t retryMs = 0;
    if (_lockout.isLocked(millis(), retryMs)) {
      JsonDocument r;
      r["type"] = "auth_fail";
      r["attempts_left"] = 0;
      r["retry_in_ms"] = retryMs;
      sendDocTo(num, r);
      return;
    }
    const char* clientNonce = doc["client_nonce"] | "";
    const char* candHmac = doc["hmac"] | "";
    char expected[65];
    du_ui::hmacSha256Hex(_authToken, _clientNonces[num], clientNonce, expected);
    if (clientNonce[0] != '\0' && du_ui::constantTimeHexEquals(expected, candHmac)) {
      _lockout.recordSuccess();
      _clientAuthed[num] = true;
      _safety.onAuthenticated();
      _ws.sendTXT(num, "{\"type\":\"auth_ok\"}");
      sendManifest(num);
      sendState(num);
    } else {
      uint8_t left = 0;
      _lockout.recordFailure(millis(), left, retryMs);
      JsonDocument r;
      r["type"] = "auth_fail";
      r["attempts_left"] = left;
      r["retry_in_ms"] = retryMs;
      sendDocTo(num, r);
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
    sendDocTo(num, pong);
    return;
  }

  if (std::strcmp(type, "pong") == 0) {
    uint32_t tMs = doc["t_ms"] | 0U;
    uint32_t now = millis();
    if (tMs > 0 && now >= tMs) _lastRttMs = now - tMs;
    return;
  }

  if (std::strcmp(type, "identify") == 0) {
    identify();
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
      driveStop();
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
    estop();
    return;
  }

  if (std::strcmp(type, "clear_estop") == 0) {
    if (_leaseHolder == static_cast<int8_t>(num) || _leaseHolder < 0) {
      clearEstop();
    } else {
      sendError(num, "NO_LEASE", "Only controller can clear E-STOP.");
    }
    return;
  }

  if (std::strcmp(type, "arm") == 0) {
    if (_leaseHolder != static_cast<int8_t>(num)) {
      sendError(num, "NO_LEASE", "Client does not hold controller lease.");
      return;
    }
    if (_safety.arm(true, millis())) {
      broadcastState("armed");
    } else {
      sendError(num, "ARM_REFUSED", "Cannot arm in current state.");
    }
    return;
  }

  if (std::strcmp(type, "disarm") == 0) {
    if (_leaseHolder == static_cast<int8_t>(num)) {
      _safety.disarm();
      driveStop();
      broadcastState("disarmed");
    }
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
    uint32_t now = millis();
    _safety.notifyHeartbeat(now);

    const char* id = doc["id"];
    if (!id) return;
    du_ui::ControlEntry* c = _registry.findMutable(id);
    if (!c || c->disabled) return;

    if (c->requiresArm && !_safety.isArmed()) {
      sendError(num, "NOT_ARMED", "Control requires robot to be armed.");
      return;
    }

    switch (c->type) {
      case du_ui::ControlType::Joystick: {
        float x = du_ui::ControlRegistry::applyDeadzone(doc["x"] | 0.0f, c->deadzone);
        float y = du_ui::ControlRegistry::applyDeadzone(doc["y"] | 0.0f, c->deadzone);
        if (c->invert) y = -y;
        bool isNeutral = (x == 0.0f && y == 0.0f);
        if (_safety.canDrive(isNeutral, now)) {
          float scale = _safety.motionScale(now) * _safety.speedCap();
          x *= scale;
          y *= scale;
          if (c->joyCb) c->joyCb(x, y);
          else if (c->joyCtxCb) c->joyCtxCb(x, y, c->cbCtx);
        }
        break;
      }
      case du_ui::ControlType::DriveBase: {
        float x = du_ui::ControlRegistry::applyDeadzone(doc["x"] | 0.0f, c->deadzone);
        float y = du_ui::ControlRegistry::applyDeadzone(doc["y"] | 0.0f, c->deadzone);
        if (c->invert) y = -y;
        bool isNeutral = (x == 0.0f && y == 0.0f);
        if (_safety.canDrive(isNeutral, now)) {
          float left = 0.0f, right = 0.0f;
          _mixer.mix(x, y, left, right, _safety.motionScale(now));
          left = du_ui::ControlRegistry::clampFloat(left * _leftTrim, -1.0f, 1.0f);
          right = du_ui::ControlRegistry::clampFloat(right * _rightTrim, -1.0f, 1.0f);
          if (c->driveLeftCb) c->driveLeftCb(left);
          else if (c->driveLeftCtxCb) c->driveLeftCtxCb(left, c->cbCtx);
          if (c->driveRightCb) c->driveRightCb(right);
          else if (c->driveRightCtxCb) c->driveRightCtxCb(right, c->cbCtx);
        }
        break;
      }
      case du_ui::ControlType::Slider:
      case du_ui::ControlType::Number: {
        if (_safety.isEstopLatched()) break;
        float v = du_ui::ControlRegistry::clampFloat(doc["val"] | c->defaultVal, c->minVal, c->maxVal);
        c->currentVal = v;
        bool isCommit = doc["commit"] | false;
        if (isCommit && (c->commitFloatCb || c->commitFloatCtxCb)) {
          if (c->commitFloatCb) c->commitFloatCb(v);
          else if (c->commitFloatCtxCb) c->commitFloatCtxCb(v, c->commitCtx);
        } else {
          if (c->floatCb) c->floatCb(v);
          else if (c->floatCtxCb) c->floatCtxCb(v, c->cbCtx);
        }
        break;
      }
      case du_ui::ControlType::Button: {
        if (_safety.isEstopLatched()) break;
        if (c->voidCb) c->voidCb();
        else if (c->voidCtxCb) c->voidCtxCb(c->cbCtx);
        break;
      }
      case du_ui::ControlType::Toggle: {
        if (_safety.isEstopLatched()) break;
        bool st = doc["val"] | false;
        c->boolVal = st;
        if (c->boolCb) c->boolCb(st);
        else if (c->boolCtxCb) c->boolCtxCb(st, c->cbCtx);
        break;
      }
      case du_ui::ControlType::ArmSwitch: {
        if (_safety.isEstopLatched()) break;
        bool st = doc["val"] | false;
        bool changed = st ? _safety.arm(true, now) : (_safety.disarm(), true);
        if (changed) {
          c->boolVal = st;
          broadcastState(st ? "armed" : "disarmed");
          if (c->boolCb) c->boolCb(st);
          else if (c->boolCtxCb) c->boolCtxCb(st, c->cbCtx);
        }
        break;
      }
      case du_ui::ControlType::Dropdown: {
        if (_safety.isEstopLatched()) break;
        int idx = doc["val"] | 0;
        if (idx < 0) idx = 0;
        if (idx >= static_cast<int>(c->optionCount)) idx = static_cast<int>(c->optionCount) - 1;
        c->currentVal = static_cast<float>(idx);
        if (c->intCb) c->intCb(idx);
        else if (c->intCtxCb) c->intCtxCb(idx, c->cbCtx);
        break;
      }
      case du_ui::ControlType::DPad: {
        int dx = doc["x"] | 0;
        int dy = doc["y"] | 0;
        bool isNeutral = (dx == 0 && dy == 0);
        if (_safety.canDrive(isNeutral, now)) {
          if (c->dpadCb) c->dpadCb(dx, dy);
          else if (c->dpadCtxCb) c->dpadCtxCb(dx, dy, c->cbCtx);
        }
        break;
      }
      case du_ui::ControlType::ColorPicker: {
        if (_safety.isEstopLatched()) break;
        c->colorR = static_cast<uint8_t>(doc["r"] | c->colorR);
        c->colorG = static_cast<uint8_t>(doc["g"] | c->colorG);
        c->colorB = static_cast<uint8_t>(doc["b"] | c->colorB);
        if (c->colorCb) c->colorCb(c->colorR, c->colorG, c->colorB);
        else if (c->colorCtxCb) c->colorCtxCb(c->colorR, c->colorG, c->colorB, c->cbCtx);
        break;
      }
      case du_ui::ControlType::TextInput: {
        if (_safety.isEstopLatched()) break;
        const char* txt = doc["val"] | "";
        du_ui::ControlRegistry::copyUtf8(c->text, sizeof(c->text), txt);
        if (c->strCb) c->strCb(c->text);
        else if (c->strCtxCb) c->strCtxCb(c->text, c->cbCtx);
        break;
      }
      default:
        break;
    }
  }
}

void DU_UI::loop() {
  _ws.loop();
  uint32_t now = millis();
  if (_identifyPin >= 0) {
    if (static_cast<int32_t>(_identifyUntilMs - now) > 0) {
      bool on = ((now / 100U) % 2U) == 0U;
      digitalWrite(static_cast<uint8_t>(_identifyPin),
                   (on == _identifyActiveHigh) ? HIGH : LOW);
    } else {
      digitalWrite(static_cast<uint8_t>(_identifyPin),
                   _identifyActiveHigh ? LOW : HIGH);
    }
  }
  if (_telemBatcher.count() > 0 && _telemBatchIntervalMs > 0 &&
      static_cast<uint32_t>(now - _lastBatchFlushMs) >= _telemBatchIntervalMs) {
    _lastBatchFlushMs = now;
    sendTelemetryBatch();
  }
  if (now - _lastSysTelemMs >= 5000U) {
    _lastSysTelemMs = now;
    sendTelemetry("free_heap", static_cast<float>(ESP.getFreeHeap()), "B", "Free Heap");
    sendTelemetry("reset_reason", static_cast<float>(esp_reset_reason()), "", "Reset Reason");
  }
}

du_ui::TelemetrySlot* DU_UI::findOrAllocTelemSlot(const char* id) {
  if (!id) return nullptr;
  for (int i = 0; i < DU_MAX_TELEMETRY_KEYS; ++i) {
    if (_telemSlots[i].used && std::strcmp(_telemSlots[i].id, id) == 0) {
      return &_telemSlots[i];
    }
  }
  for (int i = 0; i < DU_MAX_TELEMETRY_KEYS; ++i) {
    if (!_telemSlots[i].used) {
      _telemSlots[i].used = true;
      du_ui::ControlRegistry::copyUtf8(_telemSlots[i].id, sizeof(_telemSlots[i].id), id);
      _telemSlots[i].lastSentMs = 0;
      return &_telemSlots[i];
    }
  }
  return nullptr;
}

void DU_UI::setLogCoalesceMs(uint32_t ms) {
  _logCoalescer.setWindowMs(ms);
}

void DU_UI::setTelemetryBatchInterval(uint32_t ms) {
  _telemBatchIntervalMs = ms;
}

void DU_UI::beginTelemetryBatch() {
  _telemBatcher.begin();
}

void DU_UI::addTelemetry(const char* id, float value, const char* unit, const char* label) {
  _telemBatcher.add(id, label, value, unit);
}

void DU_UI::addTelemetry(const char* id, const char* label, float value, const char* unit) {
  _telemBatcher.add(id, label, value, unit);
}

void DU_UI::sendTelemetryBatch() {
  if (_telemBatcher.count() == 0) return;
  JsonDocument doc;
  doc["type"] = "telemetry_batch";
  JsonArray items = doc["items"].to<JsonArray>();
  for (int i = 0; i < _telemBatcher.count(); ++i) {
    const auto* it = _telemBatcher.item(i);
    if (!it) continue;
    JsonObject o = items.add<JsonObject>();
    o["id"] = it->id;
    o["label"] = it->label;
    o["val"] = it->val;
    o["unit"] = it->unit;
  }
  broadcastDoc(doc);
  _telemBatcher.clear();
  _lastBatchFlushMs = millis();
}

void DU_UI::sendTelemetry(const char* id, float value, const char* unit, const char* label) {
  if (!id) return;
  uint32_t now = millis();
  if (du_ui::TelemetrySlot* slot = findOrAllocTelemSlot(id)) {
    if (slot->lastSentMs != 0 && static_cast<uint32_t>(now - slot->lastSentMs) < 50U) {
      return; // max 20 Hz per key
    }
    slot->lastSentMs = now;
  }
  JsonDocument doc;
  doc["type"] = "telemetry";
  doc["id"] = id;
  doc["label"] = label ? label : id;
  doc["val"] = value;
  doc["unit"] = unit ? unit : "";
  broadcastDoc(doc);
}

void DU_UI::sendTelemetry(const char* id, const char* label, float value, const char* unit) {
  sendTelemetry(id, value, unit, label);
}

void DU_UI::log(const char* msg, const char* level) {
  uint32_t suppressed = 0;
  const char* m = msg ? msg : "";
  const char* lvl = level ? level : "info";
  if (!_logCoalescer.shouldSend(m, lvl, millis(), suppressed)) {
    return;
  }
  JsonDocument doc;
  doc["type"] = "log";
  doc["level"] = lvl;
  doc["msg"] = m;
  if (suppressed > 0) doc["suppressed"] = suppressed;
  broadcastDoc(doc);
}

void DU_UI::logInfo(const char* msg) { log(msg, "info"); }
void DU_UI::logWarn(const char* msg) { log(msg, "warn"); }
void DU_UI::logError(const char* msg) { log(msg, "error"); }

void DU_UI::notify(const char* title, const char* body, const char* level) {
  JsonDocument doc;
  doc["type"] = "notify";
  doc["title"] = title ? title : "";
  doc["body"] = body ? body : "";
  doc["level"] = level ? level : "info";
  broadcastDoc(doc);
}
