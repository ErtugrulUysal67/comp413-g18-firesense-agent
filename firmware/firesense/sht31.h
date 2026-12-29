// Minimal SHT31 temperature/humidity reader. Returns NAN if the sensor is missing.
#pragma once
#include <Wire.h>
#include <math.h>

// Check byte used by both Sensirion sensors (SHT31 and SCD30).
inline int sensirionCrc(const uint8_t b[2]) {
  uint8_t crc = 0xFF;
  for (int i = 0; i < 2; i++) {
    crc ^= b[i];
    for (int n = 0; n < 8; n++) crc = crc & 0x80 ? crc << 1 ^ 0x31 : crc << 1;
  }
  return crc;
}

inline bool readSht31(float& tempC, float& hum) {
  tempC = hum = NAN;
  for (uint8_t address : {0x44, 0x45}) {
    Wire.beginTransmission(address);
    Wire.write(0x24);
    Wire.write(0x0B);  // medium accuracy, 6 ms
    if (Wire.endTransmission() != 0) continue;
    delay(8);
    if (Wire.requestFrom(address, (uint8_t)6) != 6) continue;
    uint8_t b[6];
    for (uint8_t& x : b) x = Wire.read();
    if (sensirionCrc(b) != b[2] || sensirionCrc(b + 3) != b[5]) return false;
    tempC = -45 + 175 * ((b[0] << 8 | b[1]) / 65535.0f);
    hum = 100 * ((b[3] << 8 | b[4]) / 65535.0f);
    return true;
  }
  return false;
}
