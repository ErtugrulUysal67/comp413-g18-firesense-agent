// FireSense: one program for all three boards. Set DEVICE in config.h.
#include "config.h"
#if DEVICE == 0
#include "gateway.h"
fs::Gateway app;
#else
#include "node.h"
fs::Node app;
#endif

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("\n# FireSense, device %d, encryption self-test: %s\n", DEVICE, fs::Crypto::selfTest() ? "ok" : "FAILED");
  app.begin();
  enableLoopWDT();  // restart automatically if the program ever hangs
}

void loop() {
  app.loop();
  delay(1);
}
