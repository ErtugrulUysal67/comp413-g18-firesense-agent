# Wiring and first tests

Do the steps in order. Each one checks a single thing, so a fault is easy to find.

## Before you connect anything

- **Connect the antenna before powering a LoRa module.** Sending without one can damage it.
- **LoRa runs on 3.3 V only.** 5 V destroys it.
- **The MQ-2 output can reach 5 V, but ESP32 pins accept 3.3 V.** Always use the 10k + 20k divider.
- Disconnect USB before changing wires. Join all GNDs together.
- The MQ-2 gets hot. Keep it away from loose wires and give it air holes in the case.
- Smoke or flame tests: only at the approved place and time, with supervision.

## Wiring

### LoRa (all three boards)

| LoRa pin | ESP32 pin |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCK | 18 |
| MISO | 19 |
| MOSI | 23 |
| NSS / CS | 5 |
| RST | 14 |
| DIO0 | 26 |

Put a 100 nF and a 100 µF capacitor between VCC and GND, close to the module.
The gateway needs only this table.

### Sensors and outputs (forest nodes)

| Part | Connection |
|---|---|
| MQ-2 VCC, GND | VIN (5 V), GND |
| MQ-2 AO | AO → 10k → GPIO 34, and GPIO 34 → 20k → GND |
| SHT31 VCC, GND, SDA, SCL | 3V3, GND, 21, 22 |
| or SCD30 VDD, GND, RX/SDA, TX/SCL | 3V3, GND, 21, 22. Leave RDY, PWM and SEL empty |
| Flame sensor VCC, GND, AO, DO | **3V3**, GND, 35, 32 |
| Button | GPIO 13 and GND |
| RGB LED (common cathode) | GPIO 27 red, 16 green, 17 blue, each through 220 Ω; long leg to GND |
| Buzzer | + to VIN (5 V), − to transistor collector; emitter to GND; GPIO 25 → 1k → base |

Light: **green** = all fine, **blue** = air not good, **blinking red** = fire, **blinking yellow** = warming up (3 minutes) or a sensor fault.

No 20k resistor? Use two 10k in series. The transistor must be NPN; check the pin order in its datasheet.

### Fan (node 1 only)

| Part | Connection |
|---|---|
| Relay VCC, GND, IN | VIN (5 V), GND, GPIO 4 |
| Power bank, USB cable with bare ends and a 2-pin plug | 5 V → breadboard 5 V rail; GND → GND rail |
| ESP32 VIN, GND | 5 V rail, GND rail. Its USB socket stays empty |
| Boost IN+, IN− | 5 V rail, GND rail |
| Boost converter (red XL6019 board, 5 V → 12 V) | **Set the output to 12.0 V with a multimeter before connecting the relay or fan** |
| Fan | boost OUT+ → relay COM; relay NO → fan +; fan − → boost OUT− |

**Before you plug the laptop into this ESP32, pull the 2-pin plug apart to disconnect the power bank.** Never use both at once, and do not run the fan from the laptop.
The converter's OUT− goes only to the fan. Do not join it to GND or IN−: its current limiter may sit in that wire.
The fan's power must come from the rails, not from the ESP32's VIN pin while it runs on USB. Never connect 12 V to the ESP32.
The boost converter takes more current at 5 V than the fan uses at 12 V, about 3 times (fan DA04010S12H: 0.15 A at 12 V, so about 0.45 A at 5 V). Use a power bank output marked 5 V, 2 A or more. With the fan running, OUT should still read about 12 V.
The 100 µF capacitors are rated 10 V: never put them on the 12 V side.

If the fan runs when it should be off, set `FAN_ACTIVE_LOW` to 0 in `config.h`. If it then never switches off, the relay module does not accept the ESP32's 3.3 V signal: look up the module's datasheet before changing the wiring.

## Uploading

1. In Arduino IDE open `firmware/firesense/firesense.ino`. Board: **ESP32 Dev Module**. Library: **RadioLib 8.0.0** (already installed on Abdullah's PC).
2. `secrets.h` holds the radio key. It is already created on Abdullah's PC. On another PC, copy that same file privately; do not make a new one and do not put it on GitHub.
3. In `config.h` set `DEVICE`: 0 = gateway, 1 = node 1, 2 = node 2. Upload, then change it for the next board. Label the boards.
4. Open the Serial Monitor at **115200**.

## Test 1: board only (no wires)

Upload `DEVICE 1` to an empty board. The first upload can take about 10 minutes to compile; that is normal.

**Pass:** `encryption self-test: ok`. "LoRa module not found" is expected here.

## Test 2: LoRa link

Wire LoRa on the gateway and node 1, at least 1 m apart.

**Pass:** both print `# LoRa ready`, and within 5 s of starting node 1 the gateway prints a line with `"ev":"reading","node":1`. Type `cmd 1 read` in the gateway's Serial Monitor (line ending: New Line). You should get `cmd_done`.

## Test 3: sensors

Wire the sensors. Type `status` in the node's Serial Monitor.

**Pass:** temperature and humidity are realistic, `smoke` is between about 50 and 3500, and `flame=0`. Breathe on the SHT31: humidity rises. After 3 minutes the LED turns from blinking yellow to green.
With no flame sensor connected the node still works. With an SCD30 instead of an SHT31, `status` shows `climate=SCD30` and the CO2 value; the change is automatic. With neither it works, but reports `"fault":true`.

**Flame sensor:** it also reacts to sunlight. Turn its small screw until it stays off in normal light.

## Test 4: siren without fire

Unplug the wire at GPIO 34 and connect GPIO 34 to **3V3** (never 5 V) for 5 seconds, after the warm-up.

**Pass:** the buzzer starts after about 3 s, the gateway prints `"state":"alarm"`, and node 2, if it is on, turns blue ("watching"). Reconnect the sensor: the siren must keep going until you type `cmd 1 silence`, or hold the button for 3 s in bench mode.

## Test 5: faults

| Do this | Expected |
|---|---|
| Switch the gateway off, then trigger test 4 | Siren still sounds. The gateway gets the alarm after it is switched on again |
| Switch node 2 off | Gateway prints `lost` after 17.5 minutes (35 s when `HEARTBEAT_S` is 10) |
| `cmd 1 fan 5` | Fan runs 5 s; one reading when it stops, another 20 s later |

## Test 6: range

Gateway on the laptop; node 1 on the power bank. Hold the node's button while switching it on: the LED flashes white with each message.

```
python tools/range_test.py --place "forest path" --distance 100
```

Repeat at 50, 100, 200, 400, 800 m and so on, with the node at tree height, until fewer than 90% arrive. Test open ground and forest separately. If you change `LORA_SF`, change it on all boards. Results go to `data/range_results.csv`, ready for the report.

## Test 7: record data for Edge Impulse

Connect the node by USB and close the Serial Monitor.

```
python tools/record.py --label clean --session campus1 --seconds 300 --note "sunny, light wind"
```

- Use the SHT31, not the SCD30: they react differently, so mixing them would confuse the model.
- Connect the MQ-2, SHT31 **and flame sensor** first. Without the flame sensor its column is random noise, so do not train on those files.
- Start with `clean` and `fog` (a humidifier or steam at a distance). No permission needed.
- `exhaust`: outdoors only, from a distance. `smoulder` and `flame`: approved site only.
- Record each label on several days and places. Keep whole sessions for testing, never mixed with training.
- Use `clean` values and later approved smoke recordings to replace the starting limits in `detector.h`. **Until then the alarm limits are guesses.**
