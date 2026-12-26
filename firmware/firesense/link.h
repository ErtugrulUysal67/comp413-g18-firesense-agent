// LoRa radio link: listen before sending, resend until confirmed, reject replays.
#pragma once
#include <Preferences.h>
#include <RadioLib.h>
#include <SPI.h>
#include "config.h"
#include "crypto.h"
#include "secrets.h"

namespace fs {

struct Received {
  uint8_t src, dst;
  uint32_t counter;
  Payload p;
  float rssi, snr;
};

static volatile bool radioFlag = false;
static void IRAM_ATTR onRadio() { radioFlag = true; }

class Link {
 public:
  void begin(uint8_t myAddr) {
    addr = myAddr;
    const uint8_t key[16] = LORA_KEY;
    uint8_t any = 0;
    for (uint8_t b : key) any |= b;
    if (!any) Serial.println("# WARNING: secrets.h still has the example key. Run tools/make_key.py");
    crypto.begin(key);
    nvs.begin("fslink", false);
    // Skip ahead after every restart so a counter value is never used twice.
    txCounter = nvs.getUInt("tx", 0);
    reserveCounters();
    nvs.getBytes("rx", last, sizeof(last));
    memcpy(saved, last, sizeof(last));
    SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
    startRadio();
  }

  bool radioOk() const { return ready; }
  uint32_t airtimeMs() { return ready ? radio.getTimeOnAir(FRAME_LEN) / 1000 + 1 : 200; }

  // Queue a message. confirm = resend until the gateway confirms it.
  // forever = never give up (alarms).
  void send(uint8_t dst, const Payload& p, bool confirm = false, bool forever = false) {
    Slot* s = nullptr;
    for (Slot& x : slots) if (!x.used) { s = &x; break; }
    if (!s) for (Slot& x : slots) if (!x.forever) { s = &x; break; }  // full: drop something less important
    if (!s) s = &slots[0];                                            // all alarms: keep the newest
    *s = Slot();
    s->used = true; s->dst = dst; s->p = p; s->confirm = confirm; s->forever = forever;
    s->nextAt = millis();
  }
  // Forget older unsent reports of this type. Unconfirmed alarms are kept,
  // unless a newer alarm replaces them.
  void dropPending(uint8_t type, bool alarmsToo) {
    for (Slot& x : slots) if (x.used && x.p.type == type && (alarmsToo || !x.forever)) x.used = false;
  }
  bool confirmPending() const {
    for (const Slot& x : slots) if (x.used && x.confirm) return true;
    return false;
  }

  // Call often. Returns true when a valid message for this device (or an alarm
  // from a neighbour) has arrived.
  bool poll(Received& r) {
    if (!ready) {
      if (millis() - triedAt > 10000) startRadio();
      return false;
    }
    if (radioFlag) {
      radioFlag = false;
      if (receive(r)) return true;
    }
    transmitNext();
    return false;
  }

  void acknowledge(const Received& r, uint8_t reqId = 0, uint8_t result = RES_OK) {
    Payload a;
    a.type = MSG_ACK;
    a.d[0] = r.counter; a.d[1] = r.counter >> 8; a.d[2] = reqId; a.d[3] = result;
    send(r.src, a);
  }

  void forgetPeers() {
    memset(last, 0, sizeof(last));
    memset(saved, 0, sizeof(saved));
    nvs.putBytes("rx", last, sizeof(last));
  }

 private:
  struct Slot {
    bool used = false, confirm = false, forever = false;
    uint8_t dst = 0, tries = 0, busy = 0;
    uint16_t sentId = 0;
    uint32_t nextAt = 0;
    Payload p;
  };

  void startRadio() {
    triedAt = millis();
    ConfigLoRa_t c;
    c.frequency = LORA_FREQ_HZ;
    c.spreadingFactor = LORA_SF;
    c.codingRate = 5;
    c.power = LORA_POWER_DBM;
    int16_t err = radio.begin(c);
    ready = err == RADIOLIB_ERR_NONE;
    if (!ready) { Serial.printf("# LoRa module not found (error %d). Check wiring. Detection still works.\n", err); return; }
    radio.setIrqAction(onRadio);
    listen();
    Serial.println("# LoRa ready");
  }

  void listen() { radioFlag = false; if (radio.startReceive() != RADIOLIB_ERR_NONE) ready = false; }

  bool receive(Received& r) {
    uint8_t f[FRAME_LEN];
    size_t len = radio.getPacketLength();
    bool ok = len == FRAME_LEN && radio.readData(f, FRAME_LEN) == RADIOLIB_ERR_NONE;
    r.rssi = radio.getRSSI();
    r.snr = radio.getSNR();
    listen();
    if (!ok) return false;
    r.src = f[0] >> 4;
    r.dst = f[0] & 0x0F;
    if (r.src == addr) return false;
    r.counter = fullCounter(last[r.src], (uint16_t)(f[1] << 8 | f[2]));
    uint8_t plain[PAYLOAD_LEN];
    if (!crypto.open(f, r.counter, plain)) return false;  // wrong key, damaged or replayed
    last[r.src] = r.counter;
    if (r.counter - saved[r.src] >= 32) {                 // limit flash wear
      memcpy(saved, last, sizeof(last));
      nvs.putBytes("rx", last, sizeof(last));
    }
    r.p = unpackPayload(plain);
    if (r.dst == addr && r.p.type == MSG_ACK) {
      uint16_t id = r.p.d[0] | r.p.d[1] << 8;
      for (Slot& s : slots) if (s.used && s.confirm && s.tries && s.sentId == id && s.dst == r.src) s.used = false;
    }
    return r.dst == addr || r.dst == ADDR_BROADCAST || r.p.type == MSG_EVENT;
  }

  void transmitNext() {
    uint32_t now = millis();
    Slot* s = nullptr;
    bool alarmWaiting = false;
    for (Slot& x : slots) if (x.used && x.forever) alarmWaiting = true;
    for (Slot& x : slots) {
      if (!x.used || (int32_t)(now - x.nextAt) < 0) continue;
      if (alarmWaiting && x.p.type == MSG_EVENT && !x.forever) continue;  // "clear" must not overtake the alarm
      if (!s || (x.forever && !s->forever) || (x.p.type == MSG_ACK && !s->forever)) s = &x;
    }
    if (!s) return;

    if (channelBusy() && s->busy < 10) {
      s->busy++;
      s->nextAt = now + random(30, 200);
      listen();
      return;
    }
    uint8_t plain[PAYLOAD_LEN], f[FRAME_LEN];
    packPayload(s->p, plain);
    if (++txCounter >= txReserved) reserveCounters();
    crypto.seal(addr, s->dst, txCounter, plain, f);
    radio.transmit(f, FRAME_LEN);
    listen();

    s->busy = 0;
    s->tries++;
    s->sentId = txCounter;
    if (!s->confirm || (!s->forever && s->tries >= 6)) { s->used = false; return; }
    uint32_t wait = (airtimeMs() * 4) << (s->tries < 5 ? s->tries - 1 : 4);
    if (wait > 15000) wait = 15000;
    s->nextAt = millis() + wait + random(0, wait / 2 + 1);  // random part keeps two nodes from colliding again
  }

  bool channelBusy() {
    if (radio.startChannelScan() != RADIOLIB_ERR_NONE) return false;
    uint32_t t = millis();
    while (!digitalRead(PIN_LORA_DIO0)) if (millis() - t > 150) return false;
    return radio.getChannelScanResult() == RADIOLIB_LORA_DETECTED;
  }

  void reserveCounters() {
    txReserved = txCounter + 64;
    nvs.putUInt("tx", txReserved);
  }

  SX1278 radio = new Module(PIN_LORA_NSS, PIN_LORA_DIO0, PIN_LORA_RST, RADIOLIB_NC);
  Crypto crypto;
  Preferences nvs;
  Slot slots[6];
  uint8_t addr = 0;
  bool ready = false;
  uint32_t triedAt = 0, txCounter = 0, txReserved = 0;
  uint32_t last[MAX_ADDR] = {0}, saved[MAX_ADDR] = {0};
};

}  // namespace fs
