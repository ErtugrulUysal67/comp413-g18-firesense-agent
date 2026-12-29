// Forest node: reads the sensors, decides locally, sounds the siren, reports by LoRa.
//
// Serial commands (115200 baud): stream on | stream off | status | forget
// Hold the button while switching on: range test mode.
#pragma once
#include "detector.h"
#include "link.h"
#include "scd30.h"

namespace fs {

class Node {
 public:
  void begin() {
    pinMode(PIN_BUZZER, OUTPUT);
    pinMode(PIN_LED_R, OUTPUT); pinMode(PIN_LED_G, OUTPUT); pinMode(PIN_LED_B, OUTPUT);
    pinMode(PIN_BUTTON, INPUT_PULLUP);
    pinMode(PIN_FLAME_DO, INPUT_PULLUP);
    analogSetPinAttenuation(PIN_MQ2, ADC_11db);
    analogSetPinAttenuation(PIN_FLAME_AO, ADC_11db);
#if HAS_FAN
    digitalWrite(PIN_FAN, FAN_ACTIVE_LOW);
    pinMode(PIN_FAN, OUTPUT);
    fan(false);
#endif
    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(50000);  // the SCD30 needs a slow bus and may pause it for up to 150 ms
    Wire.setTimeOut(200);
    rangeMode = digitalRead(PIN_BUTTON) == LOW;
    link.begin(DEVICE);
    nextSample = millis();
    nextBeat = millis() + HEARTBEAT_S * 1000UL;
    helloAt = millis() + random(0, 3000);  // random: nodes switched on together must not collide
    Serial.printf("# Node %d%s. MQ-2 warm-up takes 3 minutes.\n", DEVICE, rangeMode ? ", RANGE TEST MODE" : "");
  }

  void loop() {
    Received r;
    if (link.poll(r)) handle(r);
    readSerial();
    uint32_t now = millis();
    if ((int32_t)(now - nextSample) >= 0) {
      nextSample += SAMPLE_MS;
      if ((int32_t)(now - nextSample) > 1000) nextSample = now + SAMPLE_MS;  // fell behind: do not try to catch up
      sample(now);
    }
    if (rangeMode) range(now);
    else reports(now);
    if (fanOn && now - fanSince >= fanMs) { fan(false); sendReading(); settleAt = now + FAN_SETTLE_S * 1000UL; settling = true; }
    if (settling && (int32_t)(now - settleAt) >= 0) { settling = false; sendReading(); }
#if HAS_BARRIER
    if (servoOn && now - servoSince > 1000) { ledcWrite(PIN_SERVO, 0); servoOn = false; }
#endif
    button(now);
    outputs(now);
  }

 private:
  void sample(uint32_t now) {
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) sum += analogRead(PIN_MQ2);
    Sample s;
    s.smoke = sum / 8;
    s.flame = digitalRead(PIN_FLAME_DO) == LOW;
    climate = readSht31(s.tempC, s.humidity) ? "SHT31" : scd30.read(s.tempC, s.humidity) ? "SCD30" : "none";
    uint16_t flameRaw = analogRead(PIN_FLAME_AO);
    if (streaming) Serial.printf("D,%lu,%u,%u,%.2f,%.1f\n", (unsigned long)now, s.smoke, flameRaw, s.tempC, s.humidity);

    State was = state;
    state = detector.update(s, now);
    latest.smoke = s.smoke; latest.flame = s.flame; latest.tempC = s.tempC; latest.humidity = s.humidity; latest.state = state;
    siren.update(state == ST_ALARM, now);
    if (state != was && !rangeMode) {
      Serial.printf("# State %d -> %d (smoke %u, clean air %.0f)\n", was, state, s.smoke, detector.cleanAir());
      link.dropPending(MSG_EVENT, state == ST_ALARM);
      link.send(ADDR_GATEWAY, message(MSG_EVENT), true, state == ST_ALARM);
    }
  }

  void reports(uint32_t now) {
    if (!helloSent && (int32_t)(now - helloAt) >= 0) { helloSent = true; sendReading(); }  // confirmed first message
    if ((int32_t)(now - nextBeat) >= 0) {
      link.send(ADDR_GATEWAY, message(MSG_HEARTBEAT));
      nextBeat = now + HEARTBEAT_S * 1000UL + random(0, HEARTBEAT_S * 100UL + 1);  // up to 10% random delay
    }
    if (watching && (int32_t)(now - watchUntil) >= 0) watching = false;
    if (watching && now - lastWatch >= WATCH_REPORT_S * 1000UL) { lastWatch = now; sendReading(false); }
  }

  void range(uint32_t now) {
    uint32_t gap = link.airtimeMs() * 12;  // stay below 10% transmit time
    if (gap < 2000) gap = 2000;
    if (now - lastRange < gap) return;
    lastRange = now;
    Payload p;
    p.type = MSG_RANGE;
    p.d[0] = ++rangeSeq; p.d[1] = rangeSeq >> 8; p.d[2] = LORA_SF; p.d[3] = gap / 100;
    link.send(ADDR_GATEWAY, p);
  }

  Payload message(uint8_t type) {
    Payload p;
    p.type = type;
    p.flags = (siren.isOn() ? FL_SIREN : 0) | (watching ? FL_WATCH : 0) | (barrierClosed ? FL_BARRIER_CLOSED : 0) | (detector.hasFault() ? FL_FAULT : 0);
    packReading(latest, p.d);
    return p;
  }
  void sendReading(bool confirm = true) { link.send(ADDR_GATEWAY, message(MSG_READING), confirm); }

  void watch(uint32_t seconds) { watching = true; watchUntil = millis() + seconds * 1000; lastWatch = millis(); }

  void handle(const Received& r) {
    if (r.dst != DEVICE && r.p.type == MSG_EVENT) {  // overheard a neighbour, works without the gateway
      if (unpackReading(r.p.d).state == ST_ALARM) {
        if (!watching) Serial.printf("# Node %d raised an alarm: watching closely\n", r.src);
        watch(600);
      }
      return;
    }
    if (r.src != ADDR_GATEWAY || r.p.type != MSG_CMD) return;
    uint8_t cmd = r.p.d[0], arg = r.p.d[1], req = r.p.d[2];
    if (req == lastReq && seenReq) { link.acknowledge(r, req, lastResult); return; }  // repeated request: do not run twice
    lastResult = run(cmd, arg);
    lastReq = req;
    seenReq = true;
    Serial.printf("# Command %u (%u): result %u\n", cmd, arg, lastResult);
    link.acknowledge(r, req, lastResult);
  }

  uint8_t run(uint8_t cmd, uint8_t arg) {
    switch (cmd) {
      case CMD_READ: sendReading(); return RES_OK;
      case CMD_WATCH: watch((arg ? arg : 10) * 60UL); return RES_OK;
      case CMD_SIREN_ON: siren.force(); return RES_OK;
      case CMD_SILENCE: siren.silence(millis()); return RES_OK;  // approval is checked before the command is sent
#if HAS_FAN
      case CMD_FAN:
        if (state == ST_ALARM) return RES_REFUSED;  // never blow air at a clear fire
        fanMs = constrain(arg ? arg : 10, 1, 30) * 1000UL;
        fan(true);
        return RES_OK;
#endif
#if HAS_BARRIER
      case CMD_BARRIER_CLOSE: barrier(true); return RES_OK;
      case CMD_BARRIER_OPEN: barrier(false); return RES_OK;
#endif
    }
    return RES_UNSUPPORTED;
  }

  void fan(bool on) {
#if HAS_FAN
    digitalWrite(PIN_FAN, on != (bool)FAN_ACTIVE_LOW);
#endif
    fanOn = on;
    fanSince = millis();
  }
  void barrier(bool close) {
#if HAS_BARRIER
    if (!servoReady) servoReady = ledcAttach(PIN_SERVO, 50, 14);
    uint32_t us = close ? 1000 : 2000;
    ledcWrite(PIN_SERVO, us * 16384 / 20000);
    servoOn = true;
    servoSince = millis();
#endif
    barrierClosed = close;
  }

  void button(uint32_t now) {
    bool down = digitalRead(PIN_BUTTON) == LOW;
    if (down && !wasDown) downAt = now;
    if (!down && wasDown && now - downAt > 50 && now - downAt < 1000) beepUntil = now + 200;  // short press: buzzer test
#if BENCH_MODE
    if (down && wasDown && now - downAt >= 3000 && siren.isOn()) siren.silence(now);
#endif
    wasDown = down;
  }

  void led(bool r, bool g, bool b) {
    digitalWrite(PIN_LED_R, r != (bool)RGB_COMMON_ANODE);
    digitalWrite(PIN_LED_G, g != (bool)RGB_COMMON_ANODE);
    digitalWrite(PIN_LED_B, b != (bool)RGB_COMMON_ANODE);
  }
  void outputs(uint32_t now) {
    bool blink = now / 400 % 2;
    digitalWrite(PIN_BUZZER, (siren.isOn() && blink) || (int32_t)(beepUntil - now) > 0);
    if (siren.isOn() || state == ST_ALARM) led(blink, 0, 0);  // blinking red: fire
    else if (rangeMode) { bool on = now - lastRange < 200; led(on, on, on); }  // white flash for every message
    else if (state == ST_UNCLEAR) led(0, 0, 1);               // blue: the air is not good
    else if (state == ST_WARMUP || detector.hasFault()) led(blink, blink, 0);  // blinking yellow: warming up or sensor fault
    else led(0, 1, 0);                                        // green: everything is fine
  }

  void readSerial() {
    while (Serial.available()) {
      char c = Serial.read();
      if (c != '\n' && c != '\r') { if (line.length() < 40) line += c; continue; }
      if (line == "stream on") streaming = true;
      else if (line == "stream off") streaming = false;
      else if (line == "forget") { link.forgetPeers(); Serial.println("# Message counters of other boards cleared"); }
      else if (line == "status")
        Serial.printf("# node=%d state=%d smoke=%u clean=%.0f temp=%.1f hum=%.0f flame=%d climate=%s co2=%.0f siren=%d radio=%d unconfirmed=%d\n", DEVICE, state, latest.smoke,
                      detector.cleanAir(), latest.tempC, latest.humidity, latest.flame, climate, scd30.co2, siren.isOn(), link.radioOk(), link.confirmPending());
      line = "";
    }
  }

  Link link;
  Detector detector;
  Scd30 scd30;
  const char* climate = "none";
  SirenLatch siren;
  Reading latest;
  State state = ST_WARMUP;
  String line;
  bool rangeMode = false, streaming = false, watching = false, fanOn = false, settling = false, barrierClosed = false;
  bool servoReady = false, servoOn = false, wasDown = false, seenReq = false, helloSent = false;
  uint8_t lastReq = 0, lastResult = 0;
  uint16_t rangeSeq = 0;
  uint32_t nextSample = 0, nextBeat = 0, helloAt = 0, watchUntil = 0, lastWatch = 0, lastRange = 0, fanSince = 0, fanMs = 0, settleAt = 0, servoSince = 0, downAt = 0, beepUntil = 0;
};

}  // namespace fs
