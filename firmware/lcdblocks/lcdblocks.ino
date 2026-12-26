// LCD1602 contrast/blocks probe: repeatedly fills the display with solid blocks (0xFF)
// alternating with plain text, so the contrast trimmer can be swept while something
// easy to see is on screen. Standard PCF8574 mapping (RS=0,RW=1,E=2,BL=3,D4..D7=4..7).
#include <Wire.h>

uint8_t addr = 0;
const uint8_t RS = 0, RW = 1, E = 2, BL = 3;

void pcf(uint8_t v) {
  Wire.beginTransmission(addr);
  Wire.write(v);
  Wire.endTransmission();
  delayMicroseconds(80);
}

uint8_t packNib(uint8_t nib, bool rs) {
  uint8_t v = (uint8_t)(1u << BL);
  if (rs) v |= (uint8_t)(1u << RS);
  if (nib & 1) v |= (1u << 4);
  if (nib & 2) v |= (1u << 5);
  if (nib & 4) v |= (1u << 6);
  if (nib & 8) v |= (1u << 7);
  return v;
}

void sendNib(uint8_t nib, bool rs) {
  uint8_t v = packNib(nib, rs);
  pcf((uint8_t)(v | (1u << E)));
  pcf(v);
  delayMicroseconds(80);
}

void sendByte(uint8_t b, bool rs) {
  sendNib((uint8_t)(b >> 4), rs);
  sendNib((uint8_t)(b & 0x0F), rs);
}

void lcdInit() {
  delay(80);
  pcf(0);
  delay(80);
  sendNib(0x3, false);
  delay(6);
  sendNib(0x3, false);
  delay(6);
  sendNib(0x3, false);
  delayMicroseconds(300);
  sendNib(0x2, false);
  delayMicroseconds(300);
  sendByte(0x28, false);
  delayMicroseconds(200);
  sendByte(0x0C, false);
  delayMicroseconds(200);
  sendByte(0x06, false);
  delayMicroseconds(200);
  sendByte(0x01, false);
  delay(5);
}

void fillBlocks() {
  sendByte(0x80, false);
  for (int i = 0; i < 16; i++) sendByte(0xFF, true);
  sendByte(0xC0, false);
  for (int i = 0; i < 16; i++) sendByte(0xFF, true);
}

void writeText(const char *s1, const char *s2) {
  sendByte(0x80, false);
  for (const char *p = s1; *p; p++) sendByte((uint8_t)*p, true);
  sendByte(0xC0, false);
  for (const char *p = s2; *p; p++) sendByte((uint8_t)*p, true);
}

void setup() {
  Serial.begin(115200);
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 1000) {
  }
  Wire.begin();
  Wire.setClock(100000);
  const uint8_t cands[2] = {0x27, 0x3F};
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(cands[i]);
    if (Wire.endTransmission() == 0) {
      addr = cands[i];
      break;
    }
  }
  Serial.println();
  Serial.println("LCDBLOCKS v1");
  Serial.print("addr=0x");
  Serial.println(addr, HEX);
}

void loop() {
  if (!addr) {
    delay(1000);
    return;
  }
  Serial.println("STAGE blocks 5s  (turn the blue trimmer; it may be multi-turn!)");
  lcdInit();
  unsigned long t0 = millis();
  while (millis() - t0 < 5000) {
    fillBlocks();
    delay(300);
  }
  Serial.println("STAGE text 5s");
  t0 = millis();
  while (millis() - t0 < 5000) {
    writeText("DEPET  HOTARU", "LCD1602  OK  #1");
    delay(300);
  }
}
