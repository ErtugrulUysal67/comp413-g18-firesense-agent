#pragma once
#include "Arduino.h"
struct WireClass {  // simulated SHT31 (0x44) and SCD30 (0x61)
  uint8_t addr = 0; Bytes tx, rx; size_t i = 0;
  void begin(int, int) {}
  void setTimeOut(int) {}
  void setClock(int) {}
  void beginTransmission(uint8_t a) { addr = a; tx.clear(); }
  void write(uint8_t b) { tx.push_back(b); }
  bool present(uint8_t a) { return a == 0x44 ? W.cur->hasSht : a == 0x61 && W.cur->hasScd; }
  int endTransmission() {
    if (!present(addr)) return 2;
    if (addr == 0x61 && tx.size() == 5) {
      if (tx[4] != crc(tx[2], tx[3])) return 3;
      if (tx[0] == 0x00 && tx[1] == 0x10) W.cur->scdStarted = true;
    }
    return 0;
  }
  int requestFrom(uint8_t a, uint8_t n) {
    rx.clear(); i = 0;
    if (!present(a)) return 0;
    if (a == 0x44) { put((uint16_t)((W.cur->temp + 45) / 175 * 65535)); put((uint16_t)(W.cur->hum / 100 * 65535)); }
    else if (tx[0] == 0x02) put(W.cur->scdStarted ? 1 : 0);
    else for (float f : {612.0f, W.cur->temp, W.cur->hum}) { uint32_t b; memcpy(&b, &f, 4); put(b >> 16); put((uint16_t)b); }
    return rx.size() == n ? n : 0;
  }
  int read() { return i < rx.size() ? rx[i++] : -1; }
  static uint8_t crc(uint8_t a, uint8_t b) {
    uint8_t c = 0xFF;
    for (uint8_t x : {a, b}) { c ^= x; for (int n = 0; n < 8; n++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 0x31 : c << 1); }
    return c;
  }
  void put(uint16_t v) { rx.push_back(v >> 8); rx.push_back((uint8_t)v); rx.push_back(crc(v >> 8, (uint8_t)v)); }
};
inline WireClass Wire;
