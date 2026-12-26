// Gateway: confirms messages, notices missing nodes, passes everything to the PC.
//
// Output: one JSON object per line. Lines starting with # are for people.
// Input:  cmd <node> read | watch <min> | fan <s> | siren | silence | close | open
//         forget
#pragma once
#include "link.h"

namespace fs {

class Gateway {
 public:
  void begin() {
    link.begin(ADDR_GATEWAY);
    reqId = esp_random();
    // Expect every node from the start, so one that never answers is reported too.
    for (int i = 1; i <= NODE_COUNT; i++) { peers[i].seen = true; peers[i].at = millis(); }
    Serial.println("# Gateway ready");
  }

  void loop() {
    Received r;
    if (link.poll(r)) handle(r);
    uint32_t now = millis();
    for (int i = 1; i < ADDR_BROADCAST; i++) {
      // Three missed heartbeats, each up to 10% late, plus some margin.
      if (peers[i].seen && !peers[i].lost && now - peers[i].at > HEARTBEAT_S * 3500UL) {
        peers[i].lost = true;
        Serial.printf("{\"ev\":\"lost\",\"node\":%d,\"silent_s\":%lu}\n", i, (unsigned long)((now - peers[i].at) / 1000));
      }
    }
    // No answer does not prove the node ignored the command: only that it was not confirmed.
    if (waiting && now - cmdAt > 30000) { waiting = false; Serial.printf("{\"ev\":\"cmd_unconfirmed\",\"node\":%d,\"req\":%u}\n", cmdNode, reqId); }
    readSerial();
  }

 private:
  void handle(const Received& r) {
    if (r.src >= ADDR_BROADCAST) return;
    Peer& p = peers[r.src];
    if (p.lost) Serial.printf("{\"ev\":\"back\",\"node\":%d}\n", r.src);
    p.seen = true; p.lost = false; p.at = millis();

    if (r.p.type == MSG_ACK) {
      if (waiting && r.src == cmdNode && r.p.d[2] == reqId) {
        waiting = false;
        const char* res[] = {"ok", "unsupported", "refused"};
        Serial.printf("{\"ev\":\"cmd_done\",\"node\":%d,\"req\":%u,\"result\":\"%s\"}\n", r.src, reqId, res[r.p.d[3] % 3]);
      }
      return;
    }
    if (r.p.type == MSG_RANGE) {
      Serial.printf("{\"ev\":\"range\",\"node\":%d,\"seq\":%u,\"sf\":%u,\"gap_ms\":%u,\"rssi\":%.1f,\"snr\":%.1f}\n", r.src, r.p.d[0] | r.p.d[1] << 8, r.p.d[2], r.p.d[3] * 100, r.rssi, r.snr);
      return;
    }
    if (r.p.type != MSG_EVENT && r.p.type != MSG_READING && r.p.type != MSG_HEARTBEAT) return;
    if (r.p.type != MSG_HEARTBEAT) link.acknowledge(r);

    static const char* states[] = {"clear", "unclear", "alarm", "warmup"};
    static const char* labels[] = {"clean", "fog", "exhaust", "smoulder", "flame", "?", "?", "none"};
    Reading v = unpackReading(r.p.d);
    char temp[8] = "null", hum[8] = "null";
    if (!isnan(v.tempC)) snprintf(temp, sizeof temp, "%.1f", v.tempC);
    if (!isnan(v.humidity)) snprintf(hum, sizeof hum, "%.0f", v.humidity);
    Serial.printf("{\"ev\":\"%s\",\"node\":%d,\"n\":%lu,\"state\":\"%s\",\"smoke\":%u,\"temp\":%s,\"hum\":%s,\"flame\":%s,\"label\":\"%s\",\"conf\":%u,"
                  "\"siren\":%s,\"watch\":%s,\"barrier_closed\":%s,\"fault\":%s,\"rssi\":%.1f,\"snr\":%.1f}\n",
                  r.p.type == MSG_EVENT ? "event" : r.p.type == MSG_READING ? "reading" : "heartbeat", r.src, (unsigned long)r.counter, states[v.state], v.smoke,
                  temp, hum, yes(v.flame), labels[v.label], v.confidence, yes(r.p.flags & FL_SIREN), yes(r.p.flags & FL_WATCH),
                  yes(r.p.flags & FL_BARRIER_CLOSED), yes(r.p.flags & FL_FAULT), r.rssi, r.snr);
  }
  static const char* yes(bool b) { return b ? "true" : "false"; }

  void readSerial() {
    while (Serial.available()) {
      char c = Serial.read();
      if (c != '\n' && c != '\r') { if (line.length() < 60) line += c; continue; }
      if (line.length()) command();
      line = "";
    }
  }
  void command() {
    if (line == "forget") { link.forgetPeers(); Serial.println("# Message counters of other boards cleared"); return; }
    int node = 0, arg = 0;
    char name[12] = "";
    uint8_t code = 0;
    if (sscanf(line.c_str(), "cmd %d %11s %d", &node, name, &arg) >= 2) {
      static const struct { const char* n; uint8_t c; } table[] = {{"read", CMD_READ}, {"watch", CMD_WATCH}, {"fan", CMD_FAN}, {"siren", CMD_SIREN_ON},
                                                                   {"silence", CMD_SILENCE}, {"close", CMD_BARRIER_CLOSE}, {"open", CMD_BARRIER_OPEN}};
      for (auto& t : table) if (!strcmp(t.n, name)) code = t.c;
    }
    if (!code || node < 1 || node >= ADDR_BROADCAST) { Serial.println("{\"ev\":\"error\",\"msg\":\"unknown command\"}"); return; }
    if (waiting) { Serial.println("{\"ev\":\"error\",\"msg\":\"busy, previous command not finished\"}"); return; }
    Payload p;
    p.type = MSG_CMD;
    p.d[0] = code; p.d[1] = constrain(arg, 0, 255); p.d[2] = ++reqId;
    link.send(node, p, true);
    waiting = true; cmdNode = node; cmdAt = millis();
    Serial.printf("{\"ev\":\"cmd_sent\",\"node\":%d,\"cmd\":\"%s\",\"req\":%u}\n", node, name, reqId);
  }

  struct Peer { bool seen = false, lost = false; uint32_t at = 0; };
  Link link;
  Peer peers[MAX_ADDR];
  String line;
  bool waiting = false;
  uint8_t reqId = 0;
  int cmdNode = 0;
  uint32_t cmdAt = 0;
};

}  // namespace fs
