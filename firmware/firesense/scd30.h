// SCD30 CO2, temperature and humidity reader. Used when no SHT31 is found (same two wires).
// It warms itself a little, so its temperature can read slightly high.
#pragma once
#include "sht31.h"

class Scd30 {
 public:
  float co2 = NAN;  // ppm

  // Safe to call often: the sensor has a new value every 2 s and the last one is kept.
  // Returns false and NAN when there has been no value for 10 s (sensor missing).
  bool read(float& tempC, float& hum) {
    uint32_t now = millis();
    if (!asked || now - askedAt >= 500) {
      asked = true;
      askedAt = now;
      if (!started || now - startedAt >= 10000) start(now);
      float v[3];
      if (started && measure(v)) {
        co2 = v[0]; t = v[1]; h = v[2];
        goodAt = startedAt = now;
      }
    }
    if (now - goodAt >= 10000) co2 = t = h = NAN;
    tempC = t;
    hum = h;
    return !isnan(t);
  }

 private:
  static const uint8_t ADDRESS = 0x61;

  bool command(uint16_t code) {
    Wire.beginTransmission(ADDRESS);
    Wire.write((uint8_t)(code >> 8));
    Wire.write((uint8_t)code);
    return Wire.endTransmission() == 0;
  }
  bool command(uint16_t code, uint16_t value) {
    uint8_t v[2] = {(uint8_t)(value >> 8), (uint8_t)value};
    Wire.beginTransmission(ADDRESS);
    Wire.write((uint8_t)(code >> 8));
    Wire.write((uint8_t)code);
    Wire.write(v[0]);
    Wire.write(v[1]);
    Wire.write(sensirionCrc(v));
    return Wire.endTransmission() == 0;
  }
  void start(uint32_t now) {
    startedAt = now;
    started = command(0x4600, 2);              // one value every 2 s
    delay(5);
    started = started && command(0x0010, 0);   // measure continuously
    delay(5);
  }
  // Every 2 data bytes are followed by a check byte.
  bool receive(uint8_t* out, uint8_t pairs) {
    delay(4);
    if (Wire.requestFrom(ADDRESS, (uint8_t)(pairs * 3)) != pairs * 3) return false;
    bool ok = true;
    for (int i = 0; i < pairs; i++) {
      out[2 * i] = Wire.read();
      out[2 * i + 1] = Wire.read();
      if (Wire.read() != sensirionCrc(out + 2 * i)) ok = false;
    }
    return ok;
  }
  bool measure(float v[3]) {
    uint8_t b[12];
    if (!command(0x0202) || !receive(b, 1) || b[1] != 1) return false;  // new value ready?
    if (!command(0x0300) || !receive(b, 6)) return false;
    for (int i = 0; i < 3; i++) {
      uint32_t bits = (uint32_t)b[4 * i] << 24 | (uint32_t)b[4 * i + 1] << 16 | (uint32_t)b[4 * i + 2] << 8 | b[4 * i + 3];
      memcpy(&v[i], &bits, 4);
    }
    return !isnan(v[1]) && !isnan(v[2]) && v[2] >= 0 && v[2] <= 100;
  }

  bool asked = false, started = false;
  uint32_t askedAt = 0, startedAt = 0, goodAt = 0;
  float t = NAN, h = NAN;
};
