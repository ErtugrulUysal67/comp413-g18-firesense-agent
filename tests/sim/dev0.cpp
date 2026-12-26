#define DEVICE 0
#define BENCH_MODE 0
#define fs device0  // keeps the three programs apart inside one test
#include "device.h"
#include "../../firmware/firesense/gateway.h"
namespace { struct A : App { fs::Gateway x; void begin() override { x.begin(); } void loop() override { x.loop(); } }; }
App* makeGateway() { return new A; }
