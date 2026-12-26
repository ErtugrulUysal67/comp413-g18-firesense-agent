#define DEVICE 1
#define BENCH_MODE 0
#define fs device1  // keeps the three programs apart inside one test
#include "device.h"
#include "../../firmware/firesense/node.h"
namespace { struct A : App { fs::Node x; void begin() override { x.begin(); } void loop() override { x.loop(); } }; }
App* makeNode1() { return new A; }
