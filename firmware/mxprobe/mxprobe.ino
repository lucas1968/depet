// MAKEROBO 16x16 I2C LED matrix mapping probe (two HT16K33: 0x70 & 0x71).
#include <Wire.h>

const uint8_t ADDR0 = 0x70;
const uint8_t ADDR1 = 0x71;

void htInit(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(0x21);  // oscillator on
  Wire.endTransmission();
  Wire.beginTransmission(addr);
  Wire.write(0x81);  // display on, blink off
  Wire.endTransmission();
  Wire.beginTransmission(addr);
  Wire.write(0xE4);  // brightness (0..15 -> 0xE0|level)
  Wire.endTransmission();
  htClear(addr);
}

void htClear(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(0x00);
  for (int i = 0; i < 16; i++) Wire.write(0x00);
  Wire.endTransmission();
}

void htRows(uint8_t addr, uint8_t b) {
  Wire.beginTransmission(addr);
  Wire.write(0x00);
  for (int i = 0; i < 16; i++) Wire.write(b);
  Wire.endTransmission();
}

void htSingle(uint8_t addr, uint8_t row, uint8_t bits) {
  Wire.beginTransmission(addr);
  Wire.write(0x00);
  for (int i = 0; i < 16; i++) Wire.write(i == row ? bits : 0);
  Wire.endTransmission();
}

void show(const char *msg) {
  Serial.println(msg);
}

void setup() {
  Serial.begin(115200);
  delay(150);
  Wire.begin();
  Wire.setClock(100000);
  htInit(ADDR0);
  htInit(ADDR1);
  Serial.println();
  Serial.println("MXPROBE v1 (0x70 + 0x71 HT16K33)");
}

void loop() {
  htClear(ADDR0);
  htClear(ADDR1);
  show("P1: 0x70 ALL ON  (3s)");
  htRows(ADDR0, 0xFF);
  delay(3000);

  htClear(ADDR0);
  show("P2: 0x71 ALL ON  (3s)");
  htRows(ADDR1, 0xFF);
  delay(3000);

  htClear(ADDR1);
  show("P3: 0x70 row0=FF  (3s)");
  htSingle(ADDR0, 0, 0xFF);
  delay(3000);

  show("P4: 0x70 row0 bit0 (3s)");
  htSingle(ADDR0, 0, 0x01);
  delay(3000);

  htClear(ADDR0);
  show("P5: 0x71 row0=FF  (3s)");
  htSingle(ADDR1, 0, 0xFF);
  delay(3000);

  show("P6: 0x71 row0 bit0 (3s)");
  htSingle(ADDR1, 0, 0x01);
  delay(3000);

  htClear(ADDR0);
  htClear(ADDR1);
  show("P7: dark (1s)");
  delay(1000);
}
