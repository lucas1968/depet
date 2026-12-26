// DEPET · uno-r4-genesis configuration
// Everything optional is compiled out by default; enable one sensor at a time
// after wiring it according to E:\depet\docs\hardware\.
#pragma once

#define DEPET_FW_VERSION "0.1.0"
#define DEPET_NAME "Hotaru"
#define DEPET_SPECIES "hotaru"
#define DEPET_BOARD "uno-r4-wifi"
#define DEPET_PROTOCOL 1
#define DEPET_SERIAL_BAUD 115200

#define DEPET_TELEMETRY_MS 1000
#define DEPET_RENDER_MS 33
#define DEPET_MAX_LINE 384

// ---- sensor switches -------------------------------------------------------
// Onboard LOVE pad (back of the UNO R4 WiFi) — always available.
#define DEPET_ENABLE_TOUCH 1
// Optional external capacitive pads: left = D9, right = D6 (one wire / foil each).
#define DEPET_ENABLE_SIDE_TOUCH 1
// Optional light sensor on A0: phototransistor/LDR to 5V, 10k to GND (or module AO).
#define DEPET_ENABLE_LIGHT 1
// Optional knock/sound sensor on A1: piezo to GND with 1M in parallel (or module AO).
#define DEPET_ENABLE_SOUND 1
// Optional motion sensor on D2: tilt switch to GND (pull-up) or PIR OUT.
#define DEPET_ENABLE_MOTION 1
// Optional HC-SR04: Trig = D4, Echo = D5.
#define DEPET_ENABLE_DISTANCE 1
// Optional I2C LCD1602 (16x2, PCF8574 backpack) on SDA=A4, SCL=A5. Address auto-scan 0x27/0x3F.
#define DEPET_ENABLE_LCD 1
// Optional generative ambient audio on a passive buzzer / speaker (PWM tone pin).
#define DEPET_ENABLE_AUDIO 1
#define DEPET_AUDIO_PIN 3
// Optional MAKEROBO I2C 16x16 LED matrix (two HT16K33: 0x70 + 0x71) on SDA=A4, SCL=A5.
#define DEPET_ENABLE_MX16 1

// ---- calibration -----------------------------------------------------------
#define DEPET_TOUCH_THRESHOLD 500
#define DEPET_SIDE_TOUCH_THRESHOLD 1500
// A0 mapping: raw value at darkness / at bright light (0..1023).
#define DEPET_LIGHT_DARK 60
#define DEPET_LIGHT_BRIGHT 850
// A1 piezo peak above this triggers a knock (0..1023).
#define DEPET_KNOCK_THRESHOLD 120
// 0 = tilt switch (active LOW), 1 = PIR module (active HIGH).
#define DEPET_MOTION_IS_PIR 1

#define DEPET_NIGHT_START_HOUR 22
#define DEPET_NIGHT_END_HOUR 7
#define DEPET_MX_BRIGHT_DAY 4
#define DEPET_MX_BRIGHT_NIGHT 2
