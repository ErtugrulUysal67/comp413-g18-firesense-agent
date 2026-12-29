# FireSense

Early forest-fire detection with two ESP32 nodes, LoRa and an investigating agent. COMP413, Group 18.

**Start here:** [docs/first-tests.md](docs/first-tests.md)

| Folder | Contents |
|---|---|
| `firmware/firesense` | One Arduino program for the gateway and both nodes. Settings are in `config.h` |
| `enclosures` | 3D-printed boxes: STL to print, STEP for SolidWorks. `print_3` in a name means print it 3 times. Sizes are standard ones, not measured: try one set first, and water-test each box while empty |
| `tools` | Range test and data recording on the PC (needs `python -m pip install pyserial`) |
| `tests` | Tests that run without hardware. See `tests/README.txt` |
| `data` | Your recordings and range results (created when needed) |

## Status

- [x] Node: sensors, local alarm rules, siren, fan, barrier
- [x] Gateway: encrypted LoRa, resending, missing-node warning, output to the PC over USB
- [ ] Tested on real hardware
- [ ] Alarm limits set from real measurements
- [ ] Gateway over Wi-Fi/MQTT, with a direct Telegram alert if the agent fails
- [ ] Agent, database, Telegram bot, dashboard
- [ ] Edge Impulse model on both nodes
- [ ] Comparison of the four detection methods

## Fixed rules

- The siren is started by the node itself. It never waits for the gateway or the LLM.
- Silencing the siren and opening the barrier need approval from a person. The gateway passes on any command it is given, so the Telegram bot and agent must enforce this.
- Fire and smoke tests only with permission.
