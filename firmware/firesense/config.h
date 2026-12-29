// FireSense settings. Change DEVICE before uploading to each board.
#pragma once

#ifndef DEVICE
#define DEVICE 1   // 0 = gateway, 1 = forest node 1, 2 = forest node 2
#endif

// 1 while testing on your desk: holding the button for 3 s silences the siren.
// 0 for the demo and field trial: only an approved command can silence it.
#ifndef BENCH_MODE
#define BENCH_MODE 1
#endif

// --- Timing ---
#define HEARTBEAT_S 300          // use 10 for the demo (upload to all three boards)
#define SAMPLE_MS 200            // 5 sensor samples per second; the ML model depends on this
#define WATCH_REPORT_S 10        // extra reports while watching closely
#define FAN_SETTLE_S 20          // wait after the fan stops before the second reading

#define NODE_COUNT 2             // the gateway expects nodes 1..NODE_COUNT and reports missing ones

// --- LoRa (must be identical on all boards) ---
#define LORA_FREQ_HZ 434000000UL
#define LORA_SF 9                // 7 = fast and short, 12 = slow and long
#define LORA_POWER_DBM 10        // keep at 10 or lower: licence-free band limit

// --- What is connected ---
#define HAS_FAN (DEVICE == 1)
#define HAS_BARRIER 0             // model road barrier (servo on GPIO 33): not used
#define FAN_ACTIVE_LOW 1         // most relay modules switch on when the pin is LOW
#define RGB_COMMON_ANODE 0

// --- Pins (30-pin ESP32 DevKit) ---
#define PIN_LORA_SCK 18
#define PIN_LORA_MISO 19
#define PIN_LORA_MOSI 23
#define PIN_LORA_NSS 5
#define PIN_LORA_RST 14
#define PIN_LORA_DIO0 26
#define PIN_SDA 21
#define PIN_SCL 22
#define PIN_MQ2 34               // through the 10k + 20k voltage divider
#define PIN_FLAME_AO 35
#define PIN_FLAME_DO 32          // LOW = flame seen
#define PIN_BUZZER 25            // through a transistor
#define PIN_LED_R 27
#define PIN_LED_G 16
#define PIN_LED_B 17
#define PIN_BUTTON 13            // to GND
#define PIN_FAN 4
#define PIN_SERVO 33
