#define DEVICE 2
#define BENCH_MODE 0
#define fs device2  // keeps the three programs apart inside one test
#include "device.h"
#include "../../firmware/firesense/node.h"
namespace { struct A : App { fs::Node x; void begin() override { x.begin(); } void loop() override { x.loop(); } }; }
App* makeNode2() { return new A; }
