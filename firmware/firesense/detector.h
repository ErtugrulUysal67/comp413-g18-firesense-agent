// Local detection rules and siren behaviour. Plain C++ so it can be tested on a PC.
// These rules never use the radio, the gateway or the LLM.
#pragma once
#include "protocol.h"

namespace fs {

struct DetectorConfig {
  // STARTING VALUES ONLY: replace after measuring your own MQ-2 sensors.
  uint16_t smokeUnclear = 250;    // rise above clean air (ADC steps) that is suspicious
  uint16_t smokeAlarm = 900;      // rise above clean air that is clearly smoke
  float tempAlarmC = 60;          // air inside the case this hot is an alarm on its own
  float tempRiseC = 8;            // rise within tempWindowMs that is suspicious
  uint32_t tempWindowMs = 60000;
  uint32_t confirmMs = 3000;      // a signal must last this long before it counts
  uint32_t clearMs = 30000;       // all signals must be gone this long before "clear"
  uint32_t warmupMs = 180000;     // MQ-2 heater needs time before its values mean anything
};

struct Sample {
  uint16_t smoke;
  bool flame;
  float tempC, humidity;
};

class Detector {
 public:
  explicit Detector(DetectorConfig c = DetectorConfig()) : cfg(c) {}

  State update(const Sample& s, uint32_t now) {
    if (!started) { started = true; startMs = refMs = now; baseline = s.smoke; refTemp = s.tempC; }
    bool warm = now - startMs >= cfg.warmupMs;
    fault = s.smoke < 5 || isnan(s.tempC);

    float rise = warm ? s.smoke - baseline : 0;
    int smokeLevel = rise >= cfg.smokeAlarm ? 2 : rise >= cfg.smokeUnclear ? 1 : 0;
    // Learn "clean air" slowly, and only while nothing suspicious is happening.
    if (!warm) baseline += (s.smoke - baseline) * 0.02f;
    else if (smokeLevel == 0 && st == ST_CLEAR) baseline += (s.smoke - baseline) * 0.0005f;

    bool heating = false, hot = false;
    if (!isnan(s.tempC)) {
      hot = s.tempC >= cfg.tempAlarmC;
      if (isnan(refTemp) || s.tempC < refTemp) { refTemp = s.tempC; refMs = now; }
      heating = s.tempC - refTemp >= cfg.tempRiseC;
      if (!heating && now - refMs >= cfg.tempWindowMs) { refTemp = s.tempC; refMs = now; }
    }

    // One strong sign, or two different weak signs together, is an alarm.
    int weak = (smokeLevel >= 1) + (s.flame ? 1 : 0) + (heating ? 1 : 0);
    int level = (smokeLevel == 2 || hot || weak >= 2) ? 2 : weak ? 1 : 0;

    if (level >= 1) { if (!on1) { on1 = true; t1 = now; } } else on1 = false;
    if (level >= 2) { if (!on2) { on2 = true; t2 = now; } } else on2 = false;
    if (level >= 1) quietSince = now;

    if (on2 && now - t2 >= cfg.confirmMs) st = ST_ALARM;
    else if (on1 && now - t1 >= cfg.confirmMs && st != ST_ALARM) st = ST_UNCLEAR;
    else if (st != ST_CLEAR && now - quietSince >= cfg.clearMs) st = ST_CLEAR;
    return state(warm);
  }

  bool hasFault() const { return fault; }
  float cleanAir() const { return baseline; }

 private:
  State state(bool warm) const { return st == ST_CLEAR && !warm ? ST_WARMUP : st; }
  DetectorConfig cfg;
  State st = ST_CLEAR;
  bool started = false, fault = false, on1 = false, on2 = false;
  uint32_t startMs = 0, t1 = 0, t2 = 0, quietSince = 0, refMs = 0;
  float baseline = 0, refTemp = NAN;
};

// The siren starts by itself and stays on, even if the smoke goes away.
// Only silence() stops it. If the alarm is still active, it starts again later.
class SirenLatch {
 public:
  explicit SirenLatch(uint32_t rearm = 300000) : rearmMs(rearm) {}
  void update(bool alarm, uint32_t now) {
    if (alarm && (!wasAlarm || (silenced && now - silencedAt >= rearmMs))) { on = true; silenced = false; }
    wasAlarm = alarm;
  }
  void force() { on = true; silenced = false; }
  void silence(uint32_t now) { on = false; silenced = true; silencedAt = now; }
  bool isOn() const { return on; }

 private:
  uint32_t rearmMs, silencedAt = 0;
  bool on = false, wasAlarm = false, silenced = false;
};

}  // namespace fs
