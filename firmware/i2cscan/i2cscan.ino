// DEPET I2C bus scan + analog pin snapshot.
// On UNO R4 WiFi, Wire (I2C) is fixed to SDA = A4 / D18, SCL = A5 / D19.
#include <Wire.h>

void scanOnce() {
  Wire.begin();
  int found = 0;
  for (uint8_t a = 8; a < 120; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.print("FOUND 0x");
      Serial.println(a, HEX);
      found++;
    }
  }
  Serial.print("found=");
  Serial.print(found);
  Serial.print(" A0=");
  Serial.print(analogRead(A0));
  Serial.print(" A1=");
  Serial.print(analogRead(A1));
  Serial.print(" A2=");
  Serial.print(analogRead(A2));
  Serial.print(" A3=");
  Serial.println(analogRead(A3));
  Serial.println("SCAN_DONE");
}

void setup() {
  Serial.begin(115200);
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 1200) {
  }
  Serial.println();
  Serial.println("I2CSCAN v1  (Wire: SDA=A4/D18, SCL=A5/D19)");
  scanOnce();
}

void loop() {
  static unsigned long last = 0;
  if (millis() - last >= 2000) {
    last = millis();
    scanOnce();
  }
}
