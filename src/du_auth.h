// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <cstring>

namespace du_ui {

// Compact standalone SHA-256 & HMAC-SHA256 (zero heap allocation)
class Sha256 {
public:
  Sha256() { reset(); }

  void reset() {
    _state[0] = 0x6a09e667U; _state[1] = 0xbb67ae85U;
    _state[2] = 0x3c6ef372U; _state[3] = 0xa54ff53aU;
    _state[4] = 0x510e527fU; _state[5] = 0x9b05688cU;
    _state[6] = 0x1f83d9abU; _state[7] = 0x5be0cd19U;
    _bitlen = 0;
    _datalen = 0;
  }

  void update(const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; ++i) {
      _data[_datalen++] = data[i];
      if (_datalen == 64) {
        transform();
        _bitlen += 512;
        _datalen = 0;
      }
    }
  }

  void finish(uint8_t hash[32]) {
    size_t i = _datalen;
    if (_datalen < 56) {
      _data[i++] = 0x80;
      while (i < 56) _data[i++] = 0x00;
    } else {
      _data[i++] = 0x80;
      while (i < 64) _data[i++] = 0x00;
      transform();
      std::memset(_data, 0, 56);
    }
    _bitlen += static_cast<uint64_t>(_datalen) * 8ULL;
    _data[63] = static_cast<uint8_t>(_bitlen);
    _data[62] = static_cast<uint8_t>(_bitlen >> 8);
    _data[61] = static_cast<uint8_t>(_bitlen >> 16);
    _data[60] = static_cast<uint8_t>(_bitlen >> 24);
    _data[59] = static_cast<uint8_t>(_bitlen >> 32);
    _data[58] = static_cast<uint8_t>(_bitlen >> 40);
    _data[57] = static_cast<uint8_t>(_bitlen >> 48);
    _data[56] = static_cast<uint8_t>(_bitlen >> 56);
    transform();
    for (i = 0; i < 4; ++i) {
      for (size_t j = 0; j < 8; ++j) {
        hash[j * 4 + i] = static_cast<uint8_t>((_state[j] >> (24 - i * 8)) & 0xff);
      }
    }
  }

private:
  uint8_t _data[64] = {0};
  uint32_t _datalen = 0;
  uint64_t _bitlen = 0;
  uint32_t _state[8] = {0};

  static inline uint32_t rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); }

  void transform() {
    static constexpr uint32_t k[64] = {
      0x428a2f98U,0x71374491U,0xb5c0fbcfU,0xe9b5dba5U,0x3956c25bU,0x59f111f1U,0x923f82a4U,0xab1c5ed5U,
      0xd807aa98U,0x12835b01U,0x243185beU,0x550c7dc3U,0x72be5d74U,0x80deb1feU,0x9bdc06a7U,0xc19bf174U,
      0xe49b69c1U,0xefbe4786U,0x0fc19dc6U,0x240ca1ccU,0x2de92c6fU,0x4a7484aaU,0x5cb0a9dcU,0x76f988daU,
      0x983e5152U,0xa831c66dU,0xb00327c8U,0xbf597fc7U,0xc6e00bf3U,0xd5a79147U,0x06ca6351U,0x14292967U,
      0x27b70a85U,0x2e1b2138U,0x4d2c6dfcU,0x53380d13U,0x650a7354U,0x766a0abbU,0x81c2c92eU,0x92722c85U,
      0xa2bfe8a1U,0xa81a664bU,0xc24b8b70U,0xc76c51a3U,0xd192e819U,0xd6990624U,0xf40e3585U,0x106aa070U,
      0x19a4c116U,0x1e376c08U,0x2748774cU,0x34b0bcb5U,0x391c0cb3U,0x4ed8aa4aU,0x5b9cca4fU,0x682e6ff3U,
      0x748f82eeU,0x78a5636fU,0x84c87814U,0x8cc70208U,0x90befffaU,0xa4506cebU,0xbef9a3f7U,0xc67178f2U
    };
    uint32_t m[64];
    for (int i = 0, j = 0; i < 16; ++i, j += 4) {
      m[i] = (uint32_t(_data[j]) << 24) | (uint32_t(_data[j + 1]) << 16) |
             (uint32_t(_data[j + 2]) << 8) | uint32_t(_data[j + 3]);
    }
    for (int i = 16; i < 64; ++i) {
      uint32_t s0 = rotr(m[i - 15], 7) ^ rotr(m[i - 15], 18) ^ (m[i - 15] >> 3);
      uint32_t s1 = rotr(m[i - 2], 17) ^ rotr(m[i - 2], 19) ^ (m[i - 2] >> 10);
      m[i] = m[i - 16] + s0 + m[i - 7] + s1;
    }
    uint32_t a = _state[0], b = _state[1], c = _state[2], d = _state[3];
    uint32_t e = _state[4], f = _state[5], g = _state[6], h = _state[7];
    for (int i = 0; i < 64; ++i) {
      uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
      uint32_t ch = (e & f) ^ ((~e) & g);
      uint32_t temp1 = h + S1 + ch + k[i] + m[i];
      uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
      uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
      uint32_t temp2 = S0 + maj;
      h = g; g = f; f = e; e = d + temp1;
      d = c; c = b; b = a; a = temp1 + temp2;
    }
    _state[0] += a; _state[1] += b; _state[2] += c; _state[3] += d;
    _state[4] += e; _state[5] += f; _state[6] += g; _state[7] += h;
  }
};

inline void hmacSha256Hex(const char* key, const char* msg1, const char* msg2, char outHex[65]) {
  uint8_t kPad[64];
  std::memset(kPad, 0, sizeof(kPad));
  size_t kLen = std::strlen(key);
  if (kLen > 64) {
    Sha256 s;
    s.update(reinterpret_cast<const uint8_t*>(key), kLen);
    s.finish(kPad);
  } else {
    std::memcpy(kPad, key, kLen);
  }

  uint8_t ipad[64], opad[64];
  for (int i = 0; i < 64; ++i) {
    ipad[i] = kPad[i] ^ 0x36;
    opad[i] = kPad[i] ^ 0x5c;
  }

  uint8_t inner[32];
  Sha256 s1;
  s1.update(ipad, 64);
  if (msg1) s1.update(reinterpret_cast<const uint8_t*>(msg1), std::strlen(msg1));
  if (msg2) s1.update(reinterpret_cast<const uint8_t*>(msg2), std::strlen(msg2));
  s1.finish(inner);

  uint8_t outer[32];
  Sha256 s2;
  s2.update(opad, 64);
  s2.update(inner, 32);
  s2.finish(outer);

  static constexpr char hexChars[] = "0123456789abcdef";
  for (int i = 0; i < 32; ++i) {
    outHex[i * 2] = hexChars[(outer[i] >> 4) & 0x0f];
    outHex[i * 2 + 1] = hexChars[outer[i] & 0x0f];
  }
  outHex[64] = '\0';
}

inline bool constantTimeHexEquals(const char* a, const char* b) {
  if (!a || !b) return false;
  if (std::strlen(a) != 64 || std::strlen(b) != 64) return false;
  uint8_t diff = 0;
  for (int i = 0; i < 64; ++i) {
    char ca = (a[i] >= 'A' && a[i] <= 'F') ? (a[i] + 32) : a[i];
    char cb = (b[i] >= 'A' && b[i] <= 'F') ? (b[i] + 32) : b[i];
    diff |= static_cast<uint8_t>(ca ^ cb);
  }
  return diff == 0;
}

class GlobalLockout {
public:
  explicit GlobalLockout(uint8_t maxAttempts = 5, uint32_t baseMs = 30000, uint32_t maxMs = 300000)
      : _maxAttempts(maxAttempts), _baseMs(baseMs), _maxMs(maxMs) {}

  bool isLocked(uint32_t nowMs, uint32_t& retryInMs) const {
    if (_lockedUntilMs > nowMs) {
      retryInMs = _lockedUntilMs - nowMs;
      return true;
    }
    retryInMs = 0;
    return false;
  }

  void recordSuccess() {
    _failures = 0;
    _level = 0;
    _lockedUntilMs = 0;
  }

  void recordFailure(uint32_t nowMs, uint8_t& attemptsLeft, uint32_t& retryInMs) {
    if (isLocked(nowMs, retryInMs)) {
      attemptsLeft = 0;
      return;
    }
    _failures++;
    if (_failures >= _maxAttempts) {
      uint32_t dur = _baseMs;
      for (uint8_t i = 0; i < _level && dur < _maxMs; ++i) {
        dur = (dur > _maxMs / 2) ? _maxMs : (dur * 2);
      }
      if (dur > _maxMs) dur = _maxMs;
      _lockedUntilMs = nowMs + dur;
      _level++;
      _failures = 0;
      attemptsLeft = 0;
      retryInMs = dur;
    } else {
      attemptsLeft = _maxAttempts - _failures;
      retryInMs = 0;
    }
  }

private:
  uint8_t _maxAttempts;
  uint32_t _baseMs;
  uint32_t _maxMs;
  uint8_t _failures = 0;
  uint8_t _level = 0;
  uint32_t _lockedUntilMs = 0;
};

// ADR-0003 Press-to-Pair window & paired secret lifecycle
class PairingManager {
public:
  static constexpr uint32_t WINDOW_MS = 30000;
  static constexpr uint32_t ERASE_HOLD_MS = 5000;

  void startWindow(uint32_t nowMs) {
    _windowOpen = true;
    _windowStartMs = nowMs;
  }

  void checkWindow(uint32_t nowMs) {
    if (_windowOpen && static_cast<uint32_t>(nowMs - _windowStartMs) >= WINDOW_MS) {
      _windowOpen = false;
    }
  }

  bool isWindowOpen(uint32_t nowMs) {
    checkWindow(nowMs);
    return _windowOpen;
  }

  bool ledBlinking(uint32_t nowMs) {
    return isWindowOpen(nowMs);
  }

  bool completePairing(const char* secretHex, uint32_t nowMs) {
    if (!isWindowOpen(nowMs) || !secretHex || std::strlen(secretHex) < 16) return false;
    std::strncpy(_pairedSecret, secretHex, sizeof(_pairedSecret) - 1);
    _pairedSecret[sizeof(_pairedSecret) - 1] = '\0';
    _hasSecret = true;
    _windowOpen = false;
    return true;
  }

  bool handleButtonHold(uint32_t holdMs) {
    if (holdMs >= ERASE_HOLD_MS) {
      erasePaired();
      return true;
    }
    return false;
  }

  void erasePaired() {
    std::memset(_pairedSecret, 0, sizeof(_pairedSecret));
    _hasSecret = false;
    _windowOpen = false;
  }

  bool hasPairedSecret() const { return _hasSecret; }
  const char* pairedSecret() const { return _pairedSecret; }

private:
  bool _windowOpen = false;
  uint32_t _windowStartMs = 0;
  bool _hasSecret = false;
  char _pairedSecret[65] = {0};
};

} // namespace du_ui_ui

