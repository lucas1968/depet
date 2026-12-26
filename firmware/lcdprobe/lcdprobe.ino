// LCD1602 I2C probe: blinks each PCF8574 output bit (to find the backlight pin),
// then drives the display with the standard and alternate backpack mappings.
#include <Wire.h>

uint8_t addr = 0;
uint8_t g_bits[8] = {0, 1, 2, 3, 4, 5, 6, 7};  // RS, RW, E, BL, D4, D5, D6, D7

void pcf(uint8_t v) {
  Wire.beginTransmission(addr);
  Wire.write(v);
  Wire.endTransmission();
  delayMicroseconds(60);
}

void setMap(bool alt) {
  static const uint8_t stdBits[8] = {0, 1, 2, 3, 4, 5, 6, 7};
  static const uint8_t altBits[8] = {4, 5, 6, 7, 0, 1, 2, 3};
  for (int i = 0; i < 8; i++) g_bits[i] = alt ? altBits[i] : stdBits[i];
}

uint8_t packNib(uint8_t nib, bool rs) {
  uint8_t v = (uint8_t)(1u << g_bits[3]);
  if (rs) v |= (uint8_t)(1u << g_bits[0]);
  for (int i = 0; i < 4; i++) {
    if (nib & (1u << i)) v |= (uint8_t)(1u << g_bits[4 + i]);
  }
  return v;
}

void sendNib(uint8_t nib, bool rs) {
  uint8_t v = packNib(nib, rs);
  uint8_t e = (uint8_t)(1u << g_bits[2]);
  pcf((uint8_t)(v | e));
  pcf((uint8_t)(v & (uint8_t)~e));
  delayMicroseconds(70);
}

void sendByte(uint8_t b, bool rs) {
  sendNib((uint8_t)(b >> 4), rs);
  sendNib((uint8_t)(b & 0x0F), rs);
}

void lcdInit() {
  delay(60);
  pcf(0);
  delay(40);
  sendNib(0x3, false);
  delay(6);
  sendNib(0x3, false);
  delay(6);
  sendNib(0x3, false);
  delayMicroseconds(200);
  sendNib(0x2, false);
  delayMicroseconds(200);
  sendByte(0x28, false);
  delayMicroseconds(100);
  sendByte(0x08, false);
  delayMicroseconds(100);
  sendByte(0x01, false);
  delay(4);
  sendByte(0x06, false);
  delayMicroseconds(100);
  sendByte(0x0C, false);
  delayMicroseconds(100);
}

void lcdText(const char *s1, const char *s2) {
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
  Serial.println("LCDPROBE v1");
  Serial.print("addr=0x");
  Serial.println(addr, HEX);
}

void loop() {
  if (!addr) {
    delay(1000);
    return;
  }
  for (uint8_t bit = 0; bit < 8; bit++) {
    Serial.print("STAGE blink bit ");
    Serial.println(bit);
    for (int k = 0; k < 3; k++) {
      pcf((uint8_t)(1u << bit));
      delay(200);
      pcf(0);
      delay(200);
    }
  }
  setMap(false);
  Serial.println("STAGE std-map text");
  unsigned long t0 = millis();
  lcdInit();
  while (millis() - t0 < 5000) {
    lcdText("DEPET  HOTARU", "STD  MAP  0x27 OK");
    delay(350);
  }
  setMap(true);
  Serial.println("STAGE alt-map text");
  t0 = millis();
  lcdInit();
  while (millis() - t0 < 5000) {
    lcdText("DEPET  HOTARU", "ALT  MAP  0x27 OK");
    delay(350);
  }
}
