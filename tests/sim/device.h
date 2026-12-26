#pragma once
#include "Arduino.h"
struct App { virtual void begin() = 0; virtual void loop() = 0; virtual ~App() {} };
App* makeGateway();
App* makeNode1();
App* makeNode2();
