// Tiny stand-in for the Arduino core so the real node and gateway code runs on a PC.
// Several simulated devices share one clock and one simulated radio channel.
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define ADC_11db 3
#define IRAM_ATTR
#define constrain(x, a, b) ((x) < (a) ? (a) : (x) > (b) ? (b) : (x))

typedef std::vector<uint8_t> Bytes;
struct Device {
  int pin[40];
  float temp = 15, hum = 50;
  bool hasSht = true, hasScd = false, scdStarted = false, radioWorks = true, on = true;
  std::string in, out;
  std::map<std::string, Bytes> nvs;
  std::deque<Bytes> rx;
  void (*irq)() = nullptr;
  Device() { for (int& p : pin) p = 1; pin[34] = 400; }
};
struct World {
  uint32_t now = 0;
  std::vector<Device*> devices;
  Device* cur = nullptr;
  std::function<bool(Device* from, Device* to, const Bytes&)> deliver = [](Device*, Device*, const Bytes&) { return true; };
  int sent = 0;
};
extern World W;

inline uint32_t millis() { return W.now; }
inline void delay(uint32_t ms) { W.now += ms; }
inline long random(long a, long b) { return b > a ? a + rand() % (b - a) : a; }
inline uint32_t esp_random() { return rand(); }
inline void pinMode(int, int) {}
inline void analogSetPinAttenuation(int, int) {}
inline int digitalRead(int p) { return W.cur->pin[p]; }
inline void digitalWrite(int p, int v) { W.cur->pin[p] = v; }
inline int analogRead(int p) { return W.cur->pin[p]; }
inline bool ledcAttach(int, int, int) { return true; }
inline void ledcWrite(int p, int v) { W.cur->pin[p] = v; }

struct String : std::string {
  using std::string::string;
  String& operator=(const char* s) { std::string::operator=(s); return *this; }
};
struct SerialClass {
  int available() { return (int)W.cur->in.size(); }
  int read() { char c = W.cur->in[0]; W.cur->in.erase(0, 1); return c; }
  void println(const char* s) { W.cur->out += s; W.cur->out += "\n"; }
  void printf(const char* f, ...) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); W.cur->out += b; }
};
extern SerialClass Serial;
