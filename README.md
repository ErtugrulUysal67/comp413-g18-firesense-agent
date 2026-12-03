# FireSense: A Long-Range Agentic Fire Alarm

**COMP413 · IoAT Project · Group 18**<br>
Ertuğrul UYSAL (2111011001) · Abdullah RIHAWI (2211011093)

FireSense detects fires in remote rooms (barns, hay stores, warehouses) with on-device TinyML, sends compact events over a 3–5 km LoRa link, and lets an LLM agent decide, act and explain each decision to the owner's phone.

> Status: early development. The proposal is in [`docs/`](docs/).

## Overview

Classic smoke detectors use a single threshold, so steam or cooking smoke causes false alarms, and a local beeper helps no one when the site is empty. FireSense closes the full Internet of Agentic Things loop:

**sensors → TinyML on the edge → LoRa → LLM agent with tools → actions, alerts and dashboard**

- **Field node:** ESP32 reads smoke, flame and temperature/humidity, classifies the situation with a TinyML model, and sounds a local siren on its own if needed.
- **LoRa link:** 12-byte encrypted events go up, agent commands come back down (433 MHz, point to point).
- **Base station:** an ESP32 gateway forwards events to MQTT; the LLM agent reasons over them, calls tools and logs every decision with its reason.
- **Owner:** gets a plain-language alert on the phone and approves critical actions with one tap.

## Architecture

![FireSense architecture](docs/architecture.png)

## Repository structure

```
firmware/
  field/       ESP32 field node: sensors, TinyML inference, LoRa, local safety rules
  gateway/     ESP32 base gateway: LoRa <-> MQTT
tinyml/        data collection scripts, Edge Impulse project notes, exported model
agent/         LLM agent: prompt, tool definitions, safety checks, memory (SQLite)
app/           Android phone app (alerts, one-tap approval)
dashboard/     Node-RED flows for the live dashboard and decision log
docs/          proposal, report, figures
```

## Hardware

| Component | Qty | Node |
| --- | --- | --- |
| ESP32 Dev Module | 2 (+1 spare) | Field, base |
| Ra-02 SX1278 LoRa module, 433 MHz, with antenna | 2 (+1 spare) | Field, base |
| MQ-2 smoke / gas sensor | 1 | Field |
| IR flame sensor | 1 | Field |
| SHT31 temperature / humidity sensor (I2C) | 1 | Field |
| Active buzzer + RGB LED | 2 | Field, base |
| 5 V relay + 12 V fan | 1 | Field |
| SG90 servo (gas valve model) | 1 | Field |
| Push button | 2 | Field, base |
| 12 V adapter, LM2596 step-down, breadboards, jumpers | 1 set | Both |

No real gas line or mains wiring is used; the valve and fan are lab models.

### Field node wiring (ESP32)

| Device | Interface | ESP32 pins |
| --- | --- | --- |
| Ra-02 LoRa | SPI | SCK 18, MISO 19, MOSI 23, NSS 5, RST 14, DIO0 26 |
| SHT31 | I2C | SDA 21, SCL 22 |
| MQ-2 (via 10k/20k divider) | ADC | GPIO 34 |
| Flame sensor | Digital | GPIO 35 |
| Buzzer, fan relay, servo, LED | Outputs | GPIO 25, 27, 13, 33 |
| Button | Input | GPIO 32 |

## Setup

> These steps will be filled in as each part is built.

1. **Firmware:** open `firmware/field` and `firmware/gateway` in Arduino IDE (ESP32 board package, `LoRa` or `RadioLib` library) and flash each board.
2. **TinyML:** collect data with the field node, train in Edge Impulse, export as an Arduino library into `firmware/field`.
3. **Broker:** run Mosquitto on the base laptop.
4. **Agent:** install Ollama and a tool-calling model, then `pip install -r agent/requirements.txt` and copy `agent/.env.example` to `agent/.env`.
5. **Dashboard:** import the flows from `dashboard/` into Node-RED.
6. **App:** build `app/` with Flutter and install on an Android phone.

**Never commit API keys.** Keep secrets in `.env`, which is ignored by Git.

## Safety design

- The field siren never depends on the LLM or the network; a local rule sounds it at once.
- The agent may always raise an alarm or close gas. Silencing an alarm or reopening gas needs the owner's approval.
- A lost heartbeat is treated as an alarm; if the agent fails, the field node falls back to classic detector mode.

This is a lab prototype and does not replace certified fire alarm systems.

## Evaluation

FireSense is compared with a fixed MQ-2 threshold detector on false alarms (steam, cooking, incense), detection time, missed events, TinyML accuracy and inference time, end-to-end latency, cost per agent decision and LoRa range (0.5–5 km).
