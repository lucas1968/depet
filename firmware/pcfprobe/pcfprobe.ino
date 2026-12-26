// PCF8574 I2C loopback probe: verify data writes reach the backpack chip and can be read back.
#include <Wire.h>

uint8_t addr = 0;

void setup() {
  Serial.begin(115200);
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 1000) {
  }
  Serial.println();
  Serial.println("PCFTEST v1");
  Wire.begin();
  Wire.setClock(100000);
  const uint8_t cands[2] = {0x27, 0x3F};
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(cands[i]);
    uint8_t rc = Wire.endTransmission();
    Serial.print("probe 0x");
    Serial.print(cands[i], HEX);
    Serial.print(" rc=");
    Serial.println(rc);
    if (rc == 0 && addr == 0) addr = cands[i];
  }
  Serial.print("addr=0x");
  Serial.println(addr, HEX);
}

void loop() {
  if (!addr) {
    delay(1000);
    return;
  }
  const uint8_t pats[4] = {0x00, 0xFF, 0x55, 0xAA};
  for (int i = 0; i < 4; i++) {
    Wire.beginTransmission(addr);
    Wire.write(pats[i]);
    uint8_t rc = Wire.endTransmission();
    delay(2);
    uint8_t got = 0;
    uint8_t n = Wire.requestFrom((int)addr, 1);
    if (n >= 1) got = Wire.read();
    Serial.print("write=0x");
    Serial.print(pats[i], HEX);
    Serial.print(" rc=");
    Serial.print(rc);
    Serial.print(" read_n=");
    Serial.print(n);
    Serial.print(" read=0x");
    Serial.println(got, HEX);
    delay(180);
  }
  Serial.println("----");
  delay(1200);
}
