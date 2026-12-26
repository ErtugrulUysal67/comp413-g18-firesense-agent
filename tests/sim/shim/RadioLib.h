#pragma once
#include "Arduino.h"
#define RADIOLIB_NC 0xFFFFFFFF
#define RADIOLIB_ERR_NONE 0
#define RADIOLIB_LORA_DETECTED -702
struct ConfigLoRa_t { uint32_t frequency; uint8_t spreadingFactor, codingRate; int8_t power; };
struct Module { Module(uint32_t, uint32_t, uint32_t, uint32_t) {} };
struct SX1278 {
  SX1278(Module* m) { delete m; }
  int16_t begin(const ConfigLoRa_t&) { return W.cur->radioWorks ? 0 : -2; }
  void setIrqAction(void (*f)()) { W.cur->irq = f; }
  int16_t startReceive() { return 0; }
  int16_t startChannelScan() { return 0; }
  int16_t getChannelScanResult() { return 0; }
  uint32_t getTimeOnAir(size_t) { return 144000; }
  size_t getPacketLength() { return W.cur->rx.empty() ? 0 : W.cur->rx.front().size(); }
  int16_t readData(uint8_t* d, size_t n) { if (W.cur->rx.empty()) return -1; memcpy(d, W.cur->rx.front().data(), n); W.cur->rx.pop_front(); return 0; }
  float getRSSI() { return -80; }
  float getSNR() { return 7; }
  int16_t transmit(const uint8_t* d, size_t n) {
    W.now += 145; W.sent++;
    Bytes b(d, d + n);
    for (Device* x : W.devices) if (x != W.cur && x->on && x->irq && W.deliver(W.cur, x, b)) { x->rx.assign(1, b); x->irq(); }
    return 0;
  }
};
