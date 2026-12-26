// FireSense message format. Plain C++ so it can be tested on a PC.
//
// Every radio message is exactly 12 bytes:
//   byte 0      sender (high 4 bits) and receiver (low 4 bits)
//   bytes 1-2   low 16 bits of the sender's message counter
//   bytes 3-7   encrypted: type + flags (1 byte), data (4 bytes)
//   bytes 8-11  authentication tag (a wrong key or changed message is rejected)
#pragma once
#include <math.h>
#include <stdint.h>

namespace fs {

const uint8_t FRAME_LEN = 12, HEADER_LEN = 3, PAYLOAD_LEN = 5, TAG_LEN = 4;
const uint8_t ADDR_GATEWAY = 0, ADDR_BROADCAST = 15, MAX_ADDR = 16;

enum MsgType : uint8_t { MSG_HEARTBEAT = 1, MSG_EVENT, MSG_READING, MSG_ACK, MSG_CMD, MSG_RANGE };
enum State : uint8_t { ST_CLEAR = 0, ST_UNCLEAR, ST_ALARM, ST_WARMUP };
enum Label : uint8_t { LB_CLEAN = 0, LB_FOG, LB_EXHAUST, LB_SMOULDER, LB_FLAME, LB_NONE = 7 };
enum Command : uint8_t { CMD_READ = 1, CMD_WATCH, CMD_FAN, CMD_SIREN_ON, CMD_SILENCE, CMD_BARRIER_CLOSE, CMD_BARRIER_OPEN };
enum Result : uint8_t { RES_OK = 0, RES_UNSUPPORTED, RES_REFUSED };
enum Flag : uint8_t { FL_SIREN = 1, FL_WATCH = 2, FL_BARRIER_CLOSED = 4, FL_FAULT = 8 };

struct Payload {
  uint8_t type = 0, flags = 0, d[4] = {0, 0, 0, 0};
};

inline void packPayload(const Payload& p, uint8_t out[PAYLOAD_LEN]) {
  out[0] = (uint8_t)((p.type << 4) | (p.flags & 0x0F));
  for (int i = 0; i < 4; i++) out[1 + i] = p.d[i];
}
inline Payload unpackPayload(const uint8_t in[PAYLOAD_LEN]) {
  Payload p;
  p.type = in[0] >> 4;
  p.flags = in[0] & 0x0F;
  for (int i = 0; i < 4; i++) p.d[i] = in[1 + i];
  return p;
}

struct Reading {
  uint16_t smoke = 0;                // raw 12-bit ADC value (sent in steps of 16)
  float tempC = NAN, humidity = NAN; // NAN when the SHT31 is missing (sent in steps of 0.5 / 1)
  bool flame = false;
  State state = ST_CLEAR;
  Label label = LB_NONE;             // filled in once the Edge Impulse model is added
  uint8_t confidence = 0;            // 0..7
};

inline void packReading(const Reading& r, uint8_t d[4]) {
  d[0] = (uint8_t)((r.smoke > 4095 ? 4095 : r.smoke) >> 4);
  if (isnan(r.tempC)) d[1] = 255;
  else {
    float t = (r.tempC + 40.0f) * 2.0f + 0.5f;
    d[1] = t < 0 ? 0 : t > 254 ? 254 : (uint8_t)t;
  }
  uint8_t h = 127;
  if (!isnan(r.humidity)) h = r.humidity < 0 ? 0 : r.humidity > 100 ? 100 : (uint8_t)(r.humidity + 0.5f);
  d[2] = (uint8_t)((r.flame ? 0x80 : 0) | h);
  d[3] = (uint8_t)((r.state << 6) | ((r.label & 7) << 3) | (r.confidence & 7));
}
inline Reading unpackReading(const uint8_t d[4]) {
  Reading r;
  r.smoke = (uint16_t)d[0] << 4;
  r.tempC = d[1] == 255 ? NAN : d[1] / 2.0f - 40.0f;
  r.flame = d[2] & 0x80;
  r.humidity = (d[2] & 0x7F) == 127 ? NAN : (float)(d[2] & 0x7F);
  r.state = (State)(d[3] >> 6);
  r.label = (Label)((d[3] >> 3) & 7);
  r.confidence = d[3] & 7;
  return r;
}

// Only 16 bits of the counter are sent. The receiver works out the rest: the next
// value after the last accepted one with the same low 16 bits. A replayed old
// message therefore maps to a counter that fails authentication.
inline uint32_t fullCounter(uint32_t last, uint16_t low) {
  uint32_t c = (last & 0xFFFF0000UL) | low;
  return c > last ? c : c + 0x10000UL;
}

}  // namespace fs
