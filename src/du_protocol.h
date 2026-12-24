// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef DU_MAX_CONTROLS
#define DU_MAX_CONTROLS 16
#endif

#ifndef DU_MAX_TABS
#define DU_MAX_TABS 8
#endif

#ifndef DU_MAX_GROUPS
#define DU_MAX_GROUPS 8
#endif

#ifndef DU_MAX_DROPDOWN_OPTIONS
#define DU_MAX_DROPDOWN_OPTIONS 12
#endif

#ifndef DU_MAX_TELEMETRY_KEYS
#define DU_MAX_TELEMETRY_KEYS 16
#endif

#ifndef DU_MAX_FRAME_BYTES
#define DU_MAX_FRAME_BYTES 1024
#endif

#ifndef DU_MAX_LOG_BYTES
#define DU_MAX_LOG_BYTES 192
#endif

namespace du_ui {

static constexpr const char* PROTO_VERSION = "1.2";
static constexpr int PROTO_MAJOR = 1;
static constexpr int PROTO_MINOR = 2;
static constexpr const char* FW_VERSION = "1.2.0";

using VoidCb = void (*)();
using VoidCtxCb = void (*)(void*);
using BoolCb = void (*)(bool);
using BoolCtxCb = void (*)(bool, void*);
using FloatCb = void (*)(float);
using FloatCtxCb = void (*)(float, void*);
using JoyCb = void (*)(float, float);
using JoyCtxCb = void (*)(float, float, void*);
using IntCb = void (*)(int);
using IntCtxCb = void (*)(int, void*);
using DPadCb = void (*)(int, int);
using DPadCtxCb = void (*)(int, int, void*);
using StrCb = void (*)(const char*);
using StrCtxCb = void (*)(const char*, void*);
using ColorCb = void (*)(uint8_t, uint8_t, uint8_t);
using ColorCtxCb = void (*)(uint8_t, uint8_t, uint8_t, void*);
using ClientCb = void (*)(uint8_t);
using ClientCtxCb = void (*)(uint8_t, void*);

struct DuStats {
  uint32_t rxFrames = 0;
  uint32_t txFrames = 0;
  uint32_t droppedSeq = 0;
  uint32_t droppedOversize = 0;
  uint32_t droppedMalformed = 0;
  uint32_t failsafeEdges = 0;
  uint32_t reconnects = 0;
  uint32_t uptimeMs = 0;
};

enum class ControlType : uint8_t {
  Joystick = 0,
  Slider,
  Button,
  Toggle,
  ArmSwitch,
  Number,
  Dropdown,
  Gauge,
  LED,
  Label,
  Graph,
  Battery,
  Status,
  DPad,
  ColorPicker,
  TextInput,
  DriveBase
};

struct GroupEntry {
  char id[25] = {0};
  char label[32] = {0};
  char tab[25] = {0};
  int16_t order = 0;
};

struct TabEntry {
  char id[25] = {0};
  char label[32] = {0};
  int16_t order = 0;
};

struct TelemetrySlot {
  char id[25] = {0};
  uint32_t lastSentMs = 0;
  bool used = false;
};

struct ControlEntry {
  char id[25] = {0};
  char label[32] = {0};
  char unit[12] = {0};
  char group[25] = {0};
  char tab[25] = {0};
  char hint[48] = {0};
  char key[16] = {0};
  char text[64] = {0};
  char statusLevel[12] = "info";
  char options[DU_MAX_DROPDOWN_OPTIONS][24] = {{0}};
  uint8_t optionCount = 0;

  ControlType type = ControlType::Button;
  float minVal = 0.0f;
  float maxVal = 100.0f;
  float defaultVal = 0.0f;
  float currentVal = 0.0f;
  float deadzone = 0.08f;
  float step = 1.0f;
  bool boolDefault = false;
  bool boolVal = false;
  bool momentary = true;
  bool confirm = false;
  bool requiresArm = false;
  bool disabled = false;
  bool hidden = false;
  bool persist = false;
  bool invert = false;
  int16_t order = 0;
  uint8_t width = 1;
  uint8_t height = 1;
  uint32_t rampMs = 0;
  uint8_t colorR = 0;
  uint8_t colorG = 245;
  uint8_t colorB = 255;

  void* cbCtx = nullptr;
  JoyCb joyCb = nullptr;
  JoyCtxCb joyCtxCb = nullptr;
  FloatCb floatCb = nullptr;
  FloatCtxCb floatCtxCb = nullptr;
  FloatCb commitFloatCb = nullptr;
  FloatCtxCb commitFloatCtxCb = nullptr;
  void* commitCtx = nullptr;
  FloatCb driveLeftCb = nullptr;
  FloatCb driveRightCb = nullptr;
  FloatCtxCb driveLeftCtxCb = nullptr;
  FloatCtxCb driveRightCtxCb = nullptr;
  VoidCb voidCb = nullptr;
  VoidCtxCb voidCtxCb = nullptr;
  BoolCb boolCb = nullptr;
  BoolCtxCb boolCtxCb = nullptr;
  IntCb intCb = nullptr;
  IntCtxCb intCtxCb = nullptr;
  DPadCb dpadCb = nullptr;
  DPadCtxCb dpadCtxCb = nullptr;
  StrCb strCb = nullptr;
  StrCtxCb strCtxCb = nullptr;
  ColorCb colorCb = nullptr;
  ColorCtxCb colorCtxCb = nullptr;
};

class ControlRegistry;

class DuControl {
public:
  uint8_t index = 0;
  bool valid = false;

  DuControl() = default;
  DuControl(ControlRegistry* reg, uint8_t idx, bool ok) : index(idx), valid(ok), _reg(reg) {}
  explicit operator bool() const { return valid; }

  DuControl& unit(const char* u);
  DuControl& group(const char* g);
  DuControl& tab(const char* t);
  DuControl& hint(const char* h);
  DuControl& confirm(bool c = true);
  DuControl& arm(bool a = true);
  DuControl& disabled(bool d = true);
  DuControl& hidden(bool h = true);
  DuControl& order(int16_t o);
  DuControl& key(const char* k);
  DuControl& size(uint8_t w, uint8_t h = 1);
  DuControl& persist(bool p = true);
  DuControl& invert(bool inv = true);
  DuControl& ramp(uint32_t ms);
  DuControl& onCommit(FloatCb cb);
  DuControl& onCommit(FloatCtxCb cb, void* ctx);

private:
  ControlRegistry* _reg = nullptr;
};

class ControlRegistry {
public:
  static bool isValidControlId(const char* id) {
    if (!id) return false;
    size_t len = std::strlen(id);
    if (len < 1 || len > 24) return false;
    for (size_t i = 0; i < len; ++i) {
      char c = id[i];
      bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c == '_');
      if (!ok) return false;
    }
    return true;
  }

  static void copyUtf8(char* dst, size_t dstSize, const char* src) {
    if (dstSize == 0) return;
    if (!src) {
      dst[0] = '\0';
      return;
    }
    size_t maxBytes = dstSize - 1;
    size_t i = 0;
    while (src[i] != '\0' && i < maxBytes) {
      dst[i] = src[i];
      ++i;
    }
    while (i > 0 && (static_cast<uint8_t>(dst[i - 1]) & 0xC0) == 0x80 && src[i] != '\0') {
      --i;
    }
    if (i > 0 && (static_cast<uint8_t>(dst[i - 1]) & 0xC0) == 0xC0 && src[i] != '\0') {
      --i;
    }
    dst[i] = '\0';
  }

  bool addTab(const char* id, const char* label, int16_t order = 0) {
    if (_tabCount >= DU_MAX_TABS || !isValidControlId(id) || !label) return false;
    for (int i = 0; i < _tabCount; ++i) {
      if (std::strcmp(_tabs[i].id, id) == 0) return false;
    }
    TabEntry& t = _tabs[_tabCount++];
    copyUtf8(t.id, sizeof(t.id), id);
    copyUtf8(t.label, sizeof(t.label), label);
    t.order = order;
    return true;
  }

  bool addGroup(const char* id, const char* label, const char* tab = "", int16_t order = 0) {
    if (_groupCount >= DU_MAX_GROUPS || !isValidControlId(id) || !label) return false;
    for (int i = 0; i < _groupCount; ++i) {
      if (std::strcmp(_groups[i].id, id) == 0) return false;
    }
    GroupEntry& g = _groups[_groupCount++];
    copyUtf8(g.id, sizeof(g.id), id);
    copyUtf8(g.label, sizeof(g.label), label);
    copyUtf8(g.tab, sizeof(g.tab), tab);
    g.order = order;
    return true;
  }

  DuControl addControlBase(const char* id, const char* label, ControlType type) {
    if (_count >= DU_MAX_CONTROLS || !isValidControlId(id) || !label || find(id)) {
      return DuControl(this, 0, false);
    }
    uint8_t idx = static_cast<uint8_t>(_count++);
    ControlEntry& c = _controls[idx];
    c = ControlEntry{};
    copyUtf8(c.id, sizeof(c.id), id);
    copyUtf8(c.label, sizeof(c.label), label);
    c.type = type;
    c.order = static_cast<int16_t>(idx);
    return DuControl(this, idx, true);
  }

  DuControl addJoystick(const char* id, const char* label, JoyCb cb, float deadzone = 0.08f) {
    DuControl h = addControlBase(id, label, ControlType::Joystick);
    if (!h.valid) return h;
    _controls[h.index].deadzone = clampFloat(deadzone, 0.0f, 0.95f);
    _controls[h.index].joyCb = cb;
    return h;
  }

  DuControl addJoystick(const char* id, const char* label, JoyCtxCb cb, void* ctx, float deadzone = 0.08f) {
    DuControl h = addControlBase(id, label, ControlType::Joystick);
    if (!h.valid) return h;
    _controls[h.index].deadzone = clampFloat(deadzone, 0.0f, 0.95f);
    _controls[h.index].joyCtxCb = cb;
    _controls[h.index].cbCtx = ctx;
    return h;
  }

  DuControl addSlider(const char* id, const char* label, float minV, float maxV,
                      float defV, FloatCb cb, float step = 1.0f) {
    if (minV > maxV) return DuControl(this, 0, false);
    DuControl h = addControlBase(id, label, ControlType::Slider);
    if (!h.valid) return h;
    ControlEntry& c = _controls[h.index];
    c.minVal = minV;
    c.maxVal = maxV;
    c.defaultVal = clampFloat(defV, minV, maxV);
    c.currentVal = c.defaultVal;
    c.step = (step > 0.0f) ? step : 1.0f;
    c.floatCb = cb;
    return h;
  }

  DuControl addSlider(const char* id, const char* label, float minV, float maxV,
                      float defV, FloatCtxCb cb, void* ctx, float step = 1.0f) {
    if (minV > maxV) return DuControl(this, 0, false);
    DuControl h = addControlBase(id, label, ControlType::Slider);
    if (!h.valid) return h;
    ControlEntry& c = _controls[h.index];
    c.minVal = minV;
    c.maxVal = maxV;
    c.defaultVal = clampFloat(defV, minV, maxV);
    c.currentVal = c.defaultVal;
    c.step = (step > 0.0f) ? step : 1.0f;
    c.floatCtxCb = cb;
    c.cbCtx = ctx;
    return h;
  }

  DuControl addButton(const char* id, const char* label, VoidCb cb,
                      bool momentary = true, bool confirm = false) {
    DuControl h = addControlBase(id, label, ControlType::Button);
    if (!h.valid) return h;
    ControlEntry& c = _controls[h.index];
    c.momentary = momentary;
    c.confirm = confirm;
    c.voidCb = cb;
    return h;
  }

  DuControl addButton(const char* id, const char* label, VoidCtxCb cb, void* ctx,
                      bool momentary = true, bool confirm = false) {
    DuControl h = addControlBase(id, label, ControlType::Button);
    if (!h.valid) return h;
    ControlEntry& c = _controls[h.index];
    c.momentary = momentary;
    c.confirm = confirm;
    c.voidCtxCb = cb;
    c.cbCtx = ctx;
    return h;
  }

  DuControl addToggle(const char* id, const char* label, bool defState, BoolCb cb) {
    DuControl h = addControlBase(id, label, ControlType::Toggle);
    if (!h.valid) return h;
    ControlEntry& c = _controls[h.index];
    c.boolDefault = defState;
    c.boolVal = defState;
    c.boolCb = cb;
    return h;
  }

  DuControl addToggle(const char* id, const char* label, bool defState, BoolCtxCb cb, void* ctx) {
    DuControl h = addControlBase(id, label, ControlType::Toggle);
    if (!h.valid) return h;
    ControlEntry& c = _controls[h.index];
    c.boolDefault = defState;
    c.boolVal = defState;
    c.boolCtxCb = cb;
    c.cbCtx = ctx;
    return h;
  }

  int count() const { return _count; }
  int tabCount() const { return _tabCount; }
  int groupCount() const { return _groupCount; }

  const TabEntry* getTab(int idx) const {
    return (idx >= 0 && idx < _tabCount) ? &_tabs[idx] : nullptr;
  }
  const GroupEntry* getGroup(int idx) const {
    return (idx >= 0 && idx < _groupCount) ? &_groups[idx] : nullptr;
  }

  ControlEntry* getMutable(int idx) {
    return (idx >= 0 && idx < _count) ? &_controls[idx] : nullptr;
  }
  const ControlEntry* get(int idx) const {
    return (idx >= 0 && idx < _count) ? &_controls[idx] : nullptr;
  }

  ControlEntry* findMutable(const char* id) {
    if (!id) return nullptr;
    for (int i = 0; i < _count; ++i) {
      if (std::strcmp(_controls[i].id, id) == 0) return &_controls[i];
    }
    return nullptr;
  }
  const ControlEntry* find(const char* id) const {
    if (!id) return nullptr;
    for (int i = 0; i < _count; ++i) {
      if (std::strcmp(_controls[i].id, id) == 0) return &_controls[i];
    }
    return nullptr;
  }

  static float clampFloat(float v, float lo, float hi) {
    if (std::isnan(v)) return lo;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
  }

  static float applyDeadzone(float v, float dz) {
    float clamped = clampFloat(v, -1.0f, 1.0f);
    return (clamped > -dz && clamped < dz) ? 0.0f : clamped;
  }

  // Locale-independent 3-decimal formatter (never emits ',' regardless of LC_NUMERIC)
  static void formatFloat3(float v, char* out, size_t outSize) {
    if (outSize == 0) return;
    if (std::isnan(v) || std::isinf(v)) {
      std::snprintf(out, outSize, "0.000");
      return;
    }
    bool neg = v < 0.0f;
    double absVal = neg ? -static_cast<double>(v) : static_cast<double>(v);
    long long scaled = static_cast<long long>(absVal * 1000.0 + 0.5);
    long long whole = scaled / 1000;
    long long frac = scaled % 1000;
    std::snprintf(out, outSize, "%s%lld.%03lld", (neg && scaled > 0) ? "-" : "", whole, frac);
  }

private:
  ControlEntry _controls[DU_MAX_CONTROLS];
  int _count = 0;
  TabEntry _tabs[DU_MAX_TABS];
  int _tabCount = 0;
  GroupEntry _groups[DU_MAX_GROUPS];
  int _groupCount = 0;
};

inline DuControl& DuControl::unit(const char* u) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) ControlRegistry::copyUtf8(c->unit, sizeof(c->unit), u);
  return *this;
}
inline DuControl& DuControl::group(const char* g) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) ControlRegistry::copyUtf8(c->group, sizeof(c->group), g);
  return *this;
}
inline DuControl& DuControl::tab(const char* t) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) ControlRegistry::copyUtf8(c->tab, sizeof(c->tab), t);
  return *this;
}
inline DuControl& DuControl::hint(const char* h) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) ControlRegistry::copyUtf8(c->hint, sizeof(c->hint), h);
  return *this;
}
inline DuControl& DuControl::confirm(bool conf) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) c->confirm = conf;
  return *this;
}
inline DuControl& DuControl::arm(bool a) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) c->requiresArm = a;
  return *this;
}
inline DuControl& DuControl::disabled(bool d) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) c->disabled = d;
  return *this;
}
inline DuControl& DuControl::hidden(bool h) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) c->hidden = h;
  return *this;
}
inline DuControl& DuControl::order(int16_t o) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) c->order = o;
  return *this;
}
inline DuControl& DuControl::key(const char* k) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) ControlRegistry::copyUtf8(c->key, sizeof(c->key), k);
  return *this;
}
inline DuControl& DuControl::size(uint8_t w, uint8_t h) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) {
    c->width = w;
    c->height = h;
  }
  return *this;
}
inline DuControl& DuControl::persist(bool p) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) c->persist = p;
  return *this;
}
inline DuControl& DuControl::invert(bool inv) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) c->invert = inv;
  return *this;
}
inline DuControl& DuControl::ramp(uint32_t ms) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) c->rampMs = ms;
  return *this;
}
inline DuControl& DuControl::onCommit(FloatCb cb) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) {
    c->commitFloatCb = cb;
    c->commitFloatCtxCb = nullptr;
    c->commitCtx = nullptr;
  }
  return *this;
}
inline DuControl& DuControl::onCommit(FloatCtxCb cb, void* ctx) {
  if (!valid || !_reg) return *this;
  if (auto* c = _reg->getMutable(index)) {
    c->commitFloatCb = nullptr;
    c->commitFloatCtxCb = cb;
    c->commitCtx = ctx;
  }
  return *this;
}

class LogCoalescer {
public:
  void setWindowMs(uint32_t ms) { _windowMs = ms; }
  uint32_t windowMs() const { return _windowMs; }

  // Returns true if this log should be emitted now; suppressedOut receives the
  // count of prior identical messages suppressed during the previous window.
  bool shouldSend(const char* msg, const char* level, uint32_t nowMs, uint32_t& suppressedOut) {
    suppressedOut = 0;
    const char* m = msg ? msg : "";
    const char* lvl = level ? level : "info";
    bool sameMsg = _hasLast && (std::strncmp(_lastMsg, m, sizeof(_lastMsg) - 1) == 0) &&
                   (std::strncmp(_lastLevel, lvl, sizeof(_lastLevel) - 1) == 0);
    if (sameMsg && _windowMs > 0 && static_cast<uint32_t>(nowMs - _lastSentMs) < _windowMs) {
      _suppressedCount++;
      return false;
    }
    suppressedOut = _suppressedCount;
    _suppressedCount = 0;
    ControlRegistry::copyUtf8(_lastMsg, sizeof(_lastMsg), m);
    ControlRegistry::copyUtf8(_lastLevel, sizeof(_lastLevel), lvl);
    _lastSentMs = nowMs;
    _hasLast = true;
    return true;
  }

  uint32_t suppressedCount() const { return _suppressedCount; }

private:
  char _lastMsg[DU_MAX_LOG_BYTES] = {0};
  char _lastLevel[12] = {0};
  uint32_t _lastSentMs = 0;
  uint32_t _windowMs = 300;
  uint32_t _suppressedCount = 0;
  bool _hasLast = false;
};

struct TelemetryBatchItem {
  char id[25] = {0};
  char label[32] = {0};
  char unit[12] = {0};
  float val = 0.0f;
  bool used = false;
};

class TelemetryBatcher {
public:
  void begin() {
    _count = 0;
    for (int i = 0; i < DU_MAX_TELEMETRY_KEYS; ++i) {
      _items[i].used = false;
    }
  }

  bool add(const char* id, const char* label, float value, const char* unit = "") {
    if (!id || id[0] == '\0') return false;
    for (int i = 0; i < _count; ++i) {
      if (_items[i].used && std::strcmp(_items[i].id, id) == 0) {
        _items[i].val = value;
        if (label) ControlRegistry::copyUtf8(_items[i].label, sizeof(_items[i].label), label);
        if (unit) ControlRegistry::copyUtf8(_items[i].unit, sizeof(_items[i].unit), unit);
        return true;
      }
    }
    if (_count >= DU_MAX_TELEMETRY_KEYS) return false;
    TelemetryBatchItem& it = _items[_count++];
    it.used = true;
    ControlRegistry::copyUtf8(it.id, sizeof(it.id), id);
    ControlRegistry::copyUtf8(it.label, sizeof(it.label), label ? label : id);
    ControlRegistry::copyUtf8(it.unit, sizeof(it.unit), unit ? unit : "");
    it.val = value;
    return true;
  }

  int count() const { return _count; }
  const TelemetryBatchItem* item(int idx) const {
    return (idx >= 0 && idx < _count && _items[idx].used) ? &_items[idx] : nullptr;
  }
  void clear() { begin(); }

private:
  TelemetryBatchItem _items[DU_MAX_TELEMETRY_KEYS];
  int _count = 0;
};

class DifferentialDriveMixer {
public:
  void setMaxSpeed(float maxSpeed) {
    _maxSpeed = ControlRegistry::clampFloat(maxSpeed, 0.0f, 1.0f);
  }
  float maxSpeed() const { return _maxSpeed; }

  void mix(float x, float y, float& leftOut, float& rightOut, float scale = 1.0f) const {
    float s = ControlRegistry::clampFloat(scale, 0.0f, 1.0f) * _maxSpeed;
    leftOut = ControlRegistry::clampFloat(y + x, -1.0f, 1.0f) * s;
    rightOut = ControlRegistry::clampFloat(y - x, -1.0f, 1.0f) * s;
  }

  static void stop(float& leftOut, float& rightOut) {
    leftOut = 0.0f;
    rightOut = 0.0f;
  }

private:
  float _maxSpeed = 0.5f; // Conservative default
};

} // namespace du_ui
