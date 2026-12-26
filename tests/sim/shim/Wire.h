#pragma once
#include "Arduino.h"
struct WireClass {  // simulated SHT31 at address 0x44
  uint8_t b[6]; int i = 0;
  void begin(int, int) {}
  void setTimeOut(int) {}
  void beginTransmission(uint8_t a) { addr = a; }
  void write(uint8_t) {}
  int endTransmission() { return addr == 0x44 && W.cur->hasSht ? 0 : 2; }
  int requestFrom(uint8_t, uint8_t) {
    put(0, (uint16_t)((W.cur->temp + 45) / 175 * 65535)); put(3, (uint16_t)(W.cur->hum / 100 * 65535)); i = 0; return 6;
  }
  int read() { return b[i++]; }
  void put(int k, uint16_t v) {
    b[k] = v >> 8; b[k + 1] = (uint8_t)v; uint8_t c = 0xFF;
    for (int j = k; j < k + 2; j++) { c ^= b[j]; for (int n = 0; n < 8; n++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 0x31 : c << 1); }
    b[k + 2] = c;
  }
  uint8_t addr = 0;
};
inline WireClass Wire;
