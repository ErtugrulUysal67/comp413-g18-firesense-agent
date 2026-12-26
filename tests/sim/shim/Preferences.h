#pragma once
#include "Arduino.h"
struct Preferences {
  bool begin(const char*, bool) { return true; }
  uint32_t getUInt(const char* k, uint32_t d) { auto& b = W.cur->nvs[k]; if (b.size() != 4) return d; uint32_t v; memcpy(&v, b.data(), 4); return v; }
  void putUInt(const char* k, uint32_t v) { putBytes(k, &v, 4); }
  size_t getBytes(const char* k, void* p, size_t n) { auto& b = W.cur->nvs[k]; if (b.size() != n) return 0; memcpy(p, b.data(), n); return n; }
  void putBytes(const char* k, const void* p, size_t n) { W.cur->nvs[k] = Bytes((const uint8_t*)p, (const uint8_t*)p + n); }
};
