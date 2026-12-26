// PC tests for protocol.h and detector.h
#include <stdio.h>
#include "../firmware/firesense/detector.h"
using namespace fs;
static int fails = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Sim {
  Detector d; uint32_t t; State s = ST_WARMUP; uint32_t firstAlarm = 0;
  explicit Sim(uint32_t start = 0) : t(start) {}
  void run(float sec, uint16_t smoke, bool flame = false, float temp = 15, float dT = 0) {
    for (int i = 0; i < sec * 5; i++) {
      s = d.update({smoke, flame, temp, 50}, t);
      if (s == ST_ALARM && !firstAlarm) firstAlarm = t;
      t += 200; temp += dT / 5;
    }
  }
};

int main() {
  // --- messages ---
  Reading r; r.smoke = 1234; r.tempC = -7.5f; r.humidity = 88; r.flame = true; r.state = ST_ALARM; r.label = LB_SMOULDER; r.confidence = 6;
  uint8_t d[4]; packReading(r, d); Reading q = unpackReading(d);
  CHECK(q.smoke == 1232 && q.tempC == -7.5f && q.humidity == 88 && q.flame && q.state == ST_ALARM && q.label == LB_SMOULDER && q.confidence == 6);
  r = Reading(); packReading(r, d); q = unpackReading(d); CHECK(isnan(q.tempC) && isnan(q.humidity) && !q.flame && q.label == LB_NONE);
  r.tempC = 200; r.humidity = 130; r.smoke = 9999; packReading(r, d); q = unpackReading(d); CHECK(q.tempC == 87 && q.humidity == 100 && q.smoke == 4080);
  Payload p; p.type = MSG_CMD; p.flags = 5; p.d[3] = 9; uint8_t b[5]; packPayload(p, b); Payload u = unpackPayload(b);
  CHECK(u.type == MSG_CMD && u.flags == 5 && u.d[3] == 9);
  CHECK(fullCounter(0, 1) == 1); CHECK(fullCounter(5, 5) == 0x10005); CHECK(fullCounter(0x1FFFF, 3) == 0x20003); CHECK(fullCounter(0x10010, 0x20) == 0x10020);

  // --- detection ---
  { Sim s; s.run(170, 400); CHECK(s.s == ST_WARMUP); s.run(20, 400); CHECK(s.s == ST_CLEAR); }
  { Sim s; s.run(200, 400); uint32_t t0 = s.t; s.run(10, 1500); CHECK(s.s == ST_ALARM && s.firstAlarm - t0 <= 3200); s.run(60, 400); CHECK(s.s == ST_CLEAR); }
  { Sim s; s.run(200, 400); s.run(10, 750); CHECK(s.s == ST_UNCLEAR); s.run(5, 750, true); CHECK(s.s == ST_ALARM); }        // weak smoke + flame
  { Sim s; s.run(200, 400); s.run(2, 1500); s.run(2, 400); CHECK(s.s == ST_CLEAR); }                                         // 2 s spike is ignored
  { Sim s; s.run(200, 400); s.run(30, 400, true); CHECK(s.s == ST_UNCLEAR); }                                                // sunlight on flame sensor: no siren
  { Sim s; s.run(200, 400); s.run(600, 750); CHECK(s.s == ST_UNCLEAR); }                                                     // smouldering is not learned as clean air
  { Sim s; s.run(200, 400); s.run(30, 400, false, 15, 0.5f); CHECK(s.s == ST_UNCLEAR); }                                     // fast heating
  { Sim s; s.run(200, 400); s.run(3000, 400, false, 5, 0.004f); CHECK(s.s == ST_CLEAR); }                                    // normal morning warming
  { Sim s; s.run(10, 400, true, 70); CHECK(s.s == ST_ALARM); }                                                               // heat works during warm-up
  { Sim s; s.run(200, 400, false, NAN); CHECK(s.d.hasFault()); s.run(10, 1500, false, NAN); CHECK(s.s == ST_ALARM); }        // missing SHT31 does not disable smoke
  { Sim s(0xFFFFFFFFu - 100000); s.run(200, 400); s.run(10, 1500); CHECK(s.s == ST_ALARM); }                                 // clock wrap after 49 days

  // --- siren ---
  { SirenLatch a(1000); a.update(true, 0); CHECK(a.isOn()); a.update(false, 100); CHECK(a.isOn());   // stays on after smoke clears
    a.silence(200); CHECK(!a.isOn()); a.update(false, 5000); CHECK(!a.isOn()); a.update(true, 5100); CHECK(a.isOn()); }
  { SirenLatch a(1000); a.update(true, 0); a.silence(10); a.update(true, 500); CHECK(!a.isOn()); a.update(true, 1100); CHECK(a.isOn()); }
  printf("%d checks, %d failed\n", checks, fails);
  return fails != 0;
}
