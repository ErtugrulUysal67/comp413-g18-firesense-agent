// Runs the real gateway and two real nodes together on a simulated radio.
#include "device.h"
#include "Wire.h"
World W;
SerialClass Serial;
static int fails = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Net {
  Device d[3]; App* a[3];
  Net() {
    W = World();
    for (int i = 0; i < 3; i++) W.devices.push_back(&d[i]);
    for (int i = 0; i < 3; i++) boot(i);
  }
  void boot(int i) { W.cur = &d[i]; a[i] = i == 0 ? makeGateway() : i == 1 ? makeNode1() : makeNode2(); a[i]->begin(); }
  void run(float sec) {
    uint32_t end = W.now + (uint32_t)(sec * 1000);
    while ((int32_t)(end - W.now) > 0) { for (int i = 0; i < 3; i++) if (d[i].on) { W.cur = &d[i]; a[i]->loop(); } W.now += 5; }
  }
  bool gw(const char* s) { return d[0].out.find(s) != std::string::npos; }
  int count(const char* s) { int n = 0; for (size_t p = 0; (p = d[0].out.find(s, p)) != std::string::npos; p++) n++; return n; }
  void clear() { for (auto& x : d) x.out.clear(); }
};
const int BUZZER = 25, FAN = 4;
static bool siren(Net& n, int i) { for (int k = 0; k < 20; k++) { n.run(0.1f); if (n.d[i].pin[BUZZER]) return true; } return false; }

int main() {
  { Net n; n.run(200);  // normal start
    CHECK(n.gw("\"ev\":\"reading\",\"node\":1") && n.gw("\"ev\":\"reading\",\"node\":2") && !n.gw("alarm"));
    // smoke at node 1: siren, gateway told, neighbour watches
    n.clear(); n.d[1].pin[34] = 1800; n.run(6);
    CHECK(siren(n, 1)); CHECK(n.gw("\"ev\":\"event\",\"node\":1") && n.gw("\"state\":\"alarm\""));
    CHECK(n.d[2].out.find("watching closely") != std::string::npos); CHECK(!siren(n, 2));
    n.run(15); CHECK(n.gw("\"ev\":\"reading\",\"node\":2") || n.gw("\"watch\":true"));
    int before = W.sent; n.d[2].on = false; n.run(20); CHECK(W.sent - before < 4);  // confirmed alarm is not repeated
    // smoke gone: siren stays on until an approved silence
    n.d[1].pin[34] = 400; n.run(60); CHECK(siren(n, 1));
    n.d[0].in = "cmd 1 silence\n"; n.run(3); CHECK(!siren(n, 1)); CHECK(n.gw("\"result\":\"ok\"")); }

  { Net n; n.run(200); n.clear();  // gateway off: siren and neighbour still work, alarm arrives when it returns
    n.d[0].on = false; n.d[1].pin[34] = 1800; n.run(10); CHECK(siren(n, 1)); CHECK(n.d[2].out.find("watching closely") != std::string::npos);
    n.d[1].pin[34] = 400; n.run(60);  // smoke has already cleared again
    n.d[0].on = true; n.run(30);
    size_t al = n.d[0].out.find("\"state\":\"alarm\""), cl = n.d[0].out.find("\"state\":\"clear\",\"smoke\":400");
    CHECK(al != std::string::npos); CHECK(n.d[0].out.rfind("\"ev\":\"event\"") > al && cl != std::string::npos); }

  { Net n; srand(3); n.run(200); n.clear();  // half of all messages lost, both nodes alarm together
    W.deliver = [](Device*, Device*, const Bytes&) { return rand() % 2 == 0; };
    n.d[1].pin[34] = n.d[2].pin[34] = 1800; n.run(60);
    CHECK(n.gw("\"ev\":\"event\",\"node\":1") && n.gw("\"ev\":\"event\",\"node\":2"));
    n.clear(); n.d[0].in = "cmd 1 close\n"; n.run(35);  // every command ends with a clear answer, and repeats run only once
    CHECK(n.count("cmd_done") + n.count("cmd_unconfirmed") == 1);
    int ran = 0; for (size_t p = 0; (p = n.d[1].out.find("# Command", p)) != std::string::npos; p++) ran++; CHECK(ran <= 1); }

  { Net n; n.run(200); n.d[0].in = "cmd 1 close\n"; n.run(0.6f); n.run(3); CHECK(n.gw("unsupported") && n.d[1].pin[33] == 1); }  // no barrier fitted: refused, nothing moves

  { Net n; n.d[2].on = false; n.boot(0); n.run(1200); CHECK(n.gw("\"ev\":\"lost\",\"node\":2")); }  // node that never came up

  { Net n; n.run(1000); CHECK(n.count("\"ev\":\"heartbeat\",\"node\":1") >= 2); }

  { Net n; n.run(200); n.clear();  // commands
    n.d[0].in = "cmd 1 fan 5\n"; n.run(2); CHECK(n.d[1].pin[FAN] == 0); n.run(6); CHECK(n.d[1].pin[FAN] == 1);
    CHECK(n.count("\"ev\":\"reading\",\"node\":1") == 1); n.run(22); CHECK(n.count("\"ev\":\"reading\",\"node\":1") == 2);
    n.clear(); n.d[0].in = "cmd 2 fan 5\n"; n.run(3); CHECK(n.gw("unsupported"));
    n.clear(); n.d[0].in = "cmd 2 read\n"; n.run(3); CHECK(n.gw("\"ev\":\"reading\",\"node\":2"));
    n.clear(); n.d[0].in = "cmd 9 read\nhello\n"; n.run(40); CHECK(n.gw("cmd_unconfirmed") && n.gw("error"));
    n.d[1].pin[34] = 1800; n.run(6); n.clear(); n.d[0].in = "cmd 1 fan 5\n"; n.run(3); CHECK(n.gw("refused") && n.d[1].pin[FAN] == 1); }

  { Net n; n.run(5); n.d[2].on = false; n.run(900); CHECK(!n.gw("lost")); n.run(300);  // node dies
    CHECK(n.gw("\"ev\":\"lost\",\"node\":2") && !n.gw("\"ev\":\"lost\",\"node\":1"));
    n.boot(2); n.d[2].on = true; n.run(5); CHECK(n.gw("\"ev\":\"back\",\"node\":2")); }  // restart keeps its counter

  { Net n; Bytes old;  // a recorded message played back later is ignored
    W.deliver = [&](Device* f, Device*, const Bytes& b) { if (f == &n.d[1] && old.empty()) old = b; return true; };
    n.run(5); CHECK(!old.empty() && n.gw("\"node\":1")); n.clear(); n.d[0].rx.assign(1, old); n.d[0].irq(); n.run(1); CHECK(!n.gw("\"node\":1"));
    Bytes bad = old; bad[4] ^= 1; n.d[0].rx.assign(1, bad); n.d[0].irq(); n.run(1); CHECK(!n.gw("\"node\"")); }

  { Net n; n.d[1].radioWorks = false; n.boot(1); n.d[1].hasSht = false; n.run(200);  // broken radio and SHT31
    n.d[1].pin[34] = 1800; n.run(6); CHECK(siren(n, 1)); }

  { Net n; auto light = [&] {  // colours seen within 1 s: 4 = red, 2 = green, 1 = blue
      int seen = 0; for (int k = 0; k < 20; k++) { n.run(0.05f); auto& p = n.d[1].pin; seen |= 1 << (p[27] * 4 + p[16] * 2 + p[17]); } return seen; };
    n.run(5); CHECK(light() == (1 | 1 << 6));                      // warming up: blinking yellow
    n.run(195); CHECK(light() == 1 << 2);                          // all fine: steady green
    n.d[1].pin[34] = 850; n.run(8); CHECK(light() == 1 << 1);      // some smoke or gas: steady blue
    n.d[1].pin[34] = 1800; n.run(8); CHECK(light() == (1 | 1 << 4)); }  // fire: blinking red
  { Net n; n.d[1].hasSht = false; n.run(200); int seen = 0;        // no climate sensor: never green
    for (int k = 0; k < 20; k++) { n.run(0.05f); auto& p = n.d[1].pin; seen |= 1 << (p[27] * 4 + p[16] * 2 + p[17]); }
    CHECK(seen == (1 | 1 << 6)); }

  CHECK(WireClass::crc(0xBE, 0xEF) == 0x92);  // example from the Sensirion datasheet
  { Net n; n.d[1].hasSht = false; n.d[1].hasScd = true; n.d[1].temp = 23; n.d[1].hum = 47; n.run(200);  // SCD30 instead of SHT31
    auto read = [&] { n.clear(); n.d[0].in = "cmd 1 read\n"; n.run(3); };
    read(); CHECK(n.gw("\"temp\":23.0,\"hum\":47") && n.gw("\"fault\":false"));
    n.d[1].in = "status\n"; n.run(1); CHECK(n.d[1].out.find("climate=SCD30 co2=612") != std::string::npos);
    n.d[1].temp = 40; n.run(20); read(); CHECK(n.gw("unclear"));  // fast heating is noticed
    n.d[1].hasScd = false; n.run(15); read(); CHECK(n.gw("\"temp\":null") && n.gw("\"fault\":true"));  // unplugged: reported, not frozen
    n.d[1].hasScd = true; n.d[1].scdStarted = false; n.run(15); read(); CHECK(n.gw("\"temp\":40.0"));  // plugged back in
    n.d[1].hasSht = true; n.d[1].temp = 21; n.run(3); n.d[1].in = "status\n"; n.run(1); CHECK(n.d[1].out.find("climate=SHT31") != std::string::npos); }

  printf("%d checks, %d failed\n", checks, fails);
  return fails != 0;
}
