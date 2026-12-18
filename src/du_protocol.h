// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>

#ifndef DU_MAX_CONTROLS
#define DU_MAX_CONTROLS 16
#endif

#ifndef DU_MAX_FRAME_BYTES
#define DU_MAX_FRAME_BYTES 1024
#endif

#ifndef DU_MAX_LOG_BYTES
#define DU_MAX_LOG_BYTES 192
#endif

namespace du_ui {

static constexpr const char* PROTO_VERSION = "1.1";
static constexpr int PROTO_MAJOR = 1;
static constexpr int PROTO_MINOR = 1;
static constexpr const char* FW_VERSION = "1.1.0";

enum class ControlType : uint8_t {
  Joystick = 0,
  Slider,
  Button,
  Toggle
};

struct ControlEntry {
  char id[25] = {0};     // [a-z0-9_]{1,24} + NUL
  char label[32] = {0};  // UTF-8 up to 31 bytes + NUL
  ControlType type = ControlType::Button;
  float minVal = 0.0f;
  float maxVal = 100.0f;
  float defaultVal = 0.0f;
  float deadzone = 0.05f;
  float step = 1.0f;
  bool boolDefault = false;
  bool momentary = true;
  bool confirm = false;
  std::function<void(float, float)> joyCb = nullptr;
  std::function<void(float)> sliderCb = nullptr;
  std::function<void()> btnCb = nullptr;
  std::function<void(bool)> toggleCb = nullptr;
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

  bool addJoystick(const char* id, const char* label,
                   std::function<void(float, float)> cb, float deadzone = 0.08f) {
    if (_count >= DU_MAX_CONTROLS || !isValidControlId(id) || !label || find(id)) return false;
    ControlEntry& c = _controls[_count++];
    copyUtf8(c.id, sizeof(c.id), id);
    copyUtf8(c.label, sizeof(c.label), label);
    c.type = ControlType::Joystick;
    c.deadzone = clampFloat(deadzone, 0.0f, 0.95f);
    c.joyCb = cb;
    return true;
  }

  bool addSlider(const char* id, const char* label, float minV, float maxV,
                 float defV, std::function<void(float)> cb, float step = 1.0f) {
    if (_count >= DU_MAX_CONTROLS || !isValidControlId(id) || !label || find(id)) return false;
    if (minV > maxV) return false;
    ControlEntry& c = _controls[_count++];
    copyUtf8(c.id, sizeof(c.id), id);
    copyUtf8(c.label, sizeof(c.label), label);
    c.type = ControlType::Slider;
    c.minVal = minV;
    c.maxVal = maxV;
    c.defaultVal = clampFloat(defV, minV, maxV);
    c.step = (step > 0.0f) ? step : 1.0f;
    c.sliderCb = cb;
    return true;
  }

  bool addButton(const char* id, const char* label, std::function<void()> cb,
                 bool momentary = true, bool confirm = false) {
    if (_count >= DU_MAX_CONTROLS || !isValidControlId(id) || !label || find(id)) return false;
    ControlEntry& c = _controls[_count++];
    copyUtf8(c.id, sizeof(c.id), id);
    copyUtf8(c.label, sizeof(c.label), label);
    c.type = ControlType::Button;
    c.momentary = momentary;
    c.confirm = confirm;
    c.btnCb = cb;
    return true;
  }

  bool addToggle(const char* id, const char* label, bool defState, std::function<void(bool)> cb) {
    if (_count >= DU_MAX_CONTROLS || !isValidControlId(id) || !label || find(id)) return false;
    ControlEntry& c = _controls[_count++];
    copyUtf8(c.id, sizeof(c.id), id);
    copyUtf8(c.label, sizeof(c.label), label);
    c.type = ControlType::Toggle;
    c.boolDefault = defState;
    c.toggleCb = cb;
    return true;
  }

  int count() const { return _count; }
  const ControlEntry* get(int idx) const {
    return (idx >= 0 && idx < _count) ? &_controls[idx] : nullptr;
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

  static void copyUtf8(char* dst, size_t dstSize, const char* src) {
    if (dstSize == 0) return;
    size_t maxBytes = dstSize - 1;
    size_t i = 0;
    while (src[i] != '\0' && i < maxBytes) {
      dst[i] = src[i];
      ++i;
    }
    // Avoid splitting a multi-byte UTF-8 sequence at the boundary
    while (i > 0 && (static_cast<uint8_t>(dst[i - 1]) & 0xC0) == 0x80 && src[i] != '\0') {
      --i;
    }
    if (i > 0 && (static_cast<uint8_t>(dst[i - 1]) & 0xC0) == 0xC0 && src[i] != '\0') {
      --i;
    }
    dst[i] = '\0';
  }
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

} // namespace du_ui_ui
