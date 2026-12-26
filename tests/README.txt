test_tools.py    PC tools and encryption example:  python -m pytest tests
test_logic.cpp   message format, detection rules, siren
sim/             the real node and gateway code talking over a simulated radio

The C++ tests need a C++17 compiler. One that installs with pip:  python -m pip install ziglang
  mkdir build
  python -m ziglang c++ -std=c++17 -o build/logic.exe tests/test_logic.cpp
  cd tests/sim
  python -m ziglang c++ -std=c++17 -w -Ishim -o ../../build/sim.exe sim_test.cpp dev0.cpp dev1.cpp dev2.cpp
