// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>

namespace du_ui {

enum class RobotState : uint8_t {
  Boot = 0,
  Idle,
  Connected,
  Armed,
  Driving,
  Failsafe,
  Estop
};

using SafetyCb = void (*)();
using SafetyCtxCb = void (*)(void*);

// Safety & Arming state machine:
// - Boot -> Idle -> Connected -> Armed -> Driving
// - Latched Failsafe and E-stop never transition directly to Driving
// - Fires onFailsafeStop once per edge
// - Handles millis() 32-bit rollover via unsigned subtraction
// - Handles uint32_t seq wraparound via RFC 1982 serial-number arithmetic
class SafetyController {
public:
  void setTimeoutMs(uint32_t ms) { _timeoutMs = ms; }
  uint32_t timeoutMs() const { return _timeoutMs; }
  void setIdleDisarmMs(uint32_t ms) { _idleDisarmMs = ms; }

  void onFailsafeStop(SafetyCb cb) {
    _failsafeCb = cb;
    _failsafeCtxCb = nullptr;
    _failsafeCtx = nullptr;
  }
  void onFailsafeStop(SafetyCtxCb cb, void* ctx) {
    _failsafeCb = nullptr;
    _failsafeCtxCb = cb;
    _failsafeCtx = ctx;
  }

  void onEstop(SafetyCb cb) {
    _estopCb = cb;
    _estopCtxCb = nullptr;
    _estopCtx = nullptr;
  }
  void onEstop(SafetyCtxCb cb, void* ctx) {
    _estopCb = nullptr;
    _estopCtxCb = cb;
    _estopCtx = ctx;
  }

  void setSpeedCap(float cap) {
    if (cap < 0.0f) cap = 0.0f;
    if (cap > 1.0f) cap = 1.0f;
    _speedCap = cap;
  }
  float speedCap() const { return _speedCap; }

  void setRampMs(uint32_t ms) { _rampMs = ms; }
  uint32_t rampMs() const { return _rampMs; }

  RobotState state() const { return _state; }
  bool isFailsafeActive() const {
    return _state == RobotState::Failsafe || _state == RobotState::Estop || _failsafeLatched;
  }
  bool isEstopLatched() const { return _state == RobotState::Estop; }
  bool isArmed() const { return _state == RobotState::Armed || _state == RobotState::Driving; }
  uint32_t failsafeEdges() const { return _failsafeEdges; }
  uint32_t droppedSeqCount() const { return _droppedSeq; }
  uint32_t droppedOversizeCount() const { return _droppedOversize; }
  uint32_t droppedMalformedCount() const { return _droppedMalformed; }

  void recordOversizeDrop() { _droppedOversize++; }
  void recordMalformedDrop() { _droppedMalformed++; }

  void finishBoot() {
    if (_state == RobotState::Boot) {
      _state = RobotState::Idle;
    }
  }

  void onAuthenticated() {
    if (_state == RobotState::Idle || _state == RobotState::Boot) {
      _state = RobotState::Connected;
    }
  }

  void onLastClientDisconnected() {
    _hasActiveController = false;
    if (_state != RobotState::Estop) {
      triggerFailsafeEdge();
      _state = RobotState::Idle;
    }
  }

  bool arm(bool allControlsNeutral, uint32_t nowMs) {
    if (_state != RobotState::Connected) return false;
    if (!allControlsNeutral) return false;
    _failsafeLatched = false;
    _state = RobotState::Armed;
    _lastActivityMs = nowMs;
    _lastHeartbeatMs = nowMs;
    _hasActiveController = true;
    return true;
  }

  void disarm() {
    if (_state == RobotState::Armed || _state == RobotState::Driving) {
      _state = RobotState::Connected;
    }
  }

  bool checkIdleDisarm(uint32_t nowMs) {
    if (_state == RobotState::Armed &&
        static_cast<uint32_t>(nowMs - _lastActivityMs) >= _idleDisarmMs) {
      _state = RobotState::Connected;
      return true;
    }
    return false;
  }

  void triggerFailsafeEdge() {
    _hasActiveController = false;
    if (_state != RobotState::Estop) {
      _state = RobotState::Failsafe;
    }
    if (!_failsafeLatched) {
      _failsafeLatched = true;
      _failsafeEdges++;
      invokeFailsafe();
    }
  }

  void triggerEstop() {
    bool wasEstop = (_state == RobotState::Estop);
    _state = RobotState::Estop;
    _hasActiveController = false;
    if (!_failsafeLatched) {
      _failsafeLatched = true;
      _failsafeEdges++;
      invokeFailsafe();
    }
    if (!wasEstop) {
      invokeEstop();
    }
  }

  void clearEstop() {
    if (_state == RobotState::Estop) {
      _state = RobotState::Connected;
      _failsafeLatched = false;
    }
  }

  void onLinkRestoredNeutral() {
    if (_state == RobotState::Failsafe) {
      _state = RobotState::Connected;
      _failsafeLatched = false;
    }
  }

  void notifyHeartbeat(uint32_t nowMs) {
    _lastHeartbeatMs = nowMs;
    _hasActiveController = true;
  }

  void checkWatchdog(uint32_t nowMs) {
    if (_hasActiveController && static_cast<uint32_t>(nowMs - _lastHeartbeatMs) > _timeoutMs) {
      triggerFailsafeEdge();
    }
  }

  // Graceful degradation: 0..200ms -> 1.0, 200..400ms -> linear 1.0..0.4, >=timeout -> 0.0
  float motionScale(uint32_t nowMs) const {
    if (_state == RobotState::Estop || _state == RobotState::Failsafe || _failsafeLatched) return 0.0f;
    if (!_hasActiveController) return 0.0f;
    uint32_t elapsed = static_cast<uint32_t>(nowMs - _lastHeartbeatMs);
    if (elapsed <= 200U) return 1.0f;
    if (elapsed >= _timeoutMs) return 0.0f;
    uint32_t span = (_timeoutMs > 200U) ? (_timeoutMs - 200U) : 1U;
    float t = static_cast<float>(elapsed - 200U) / static_cast<float>(span);
    return 1.0f - (0.6f * t);
  }

  bool acceptSeq(uint32_t seq) {
    if (!_hasSeq) {
      _hasSeq = true;
      _lastSeq = seq;
      return true;
    }
    int32_t diff = static_cast<int32_t>(seq - _lastSeq);
    if (diff <= 0) {
      _droppedSeq++;
      return false;
    }
    _lastSeq = seq;
    return true;
  }

  void resetSeq() {
    _hasSeq = false;
    _lastSeq = 0;
  }

  // Motor output can be non-zero ONLY in Armed/Driving (transitions Armed <-> Driving).
  bool canDrive(bool isNeutral, uint32_t nowMs = 0) {
    if (_state == RobotState::Estop || _state == RobotState::Failsafe) return false;
    if (_state == RobotState::Connected) return false;
    if (_state == RobotState::Idle || _state == RobotState::Boot) return false;

    if (isNeutral) {
      if (_state == RobotState::Driving) {
        _state = RobotState::Armed;
      }
      _lastActivityMs = nowMs;
      return true;
    }
    _state = RobotState::Driving;
    _lastActivityMs = nowMs;
    return true;
  }

private:
  void invokeFailsafe() {
    if (_failsafeCb) _failsafeCb();
    else if (_failsafeCtxCb) _failsafeCtxCb(_failsafeCtx);
  }

  void invokeEstop() {
    if (_estopCb) _estopCb();
    else if (_estopCtxCb) _estopCtxCb(_estopCtx);
  }

  RobotState _state = RobotState::Boot;
  uint32_t _timeoutMs = 400;
  uint32_t _idleDisarmMs = 60000;
  uint32_t _lastHeartbeatMs = 0;
  uint32_t _lastActivityMs = 0;
  float _speedCap = 1.0f;
  uint32_t _rampMs = 0;
  bool _hasActiveController = false;
  bool _failsafeLatched = true;
  uint32_t _failsafeEdges = 1;
  bool _hasSeq = false;
  uint32_t _lastSeq = 0;
  uint32_t _droppedSeq = 0;
  uint32_t _droppedOversize = 0;
  uint32_t _droppedMalformed = 0;
  SafetyCb _failsafeCb = nullptr;
  SafetyCtxCb _failsafeCtxCb = nullptr;
  void* _failsafeCtx = nullptr;
  SafetyCb _estopCb = nullptr;
  SafetyCtxCb _estopCtxCb = nullptr;
  void* _estopCtx = nullptr;
};

} // namespace du_ui
