// DEPET I2C diagnostics: idle line levels + 100k address scan.
#include <Wire.h>

void lineInfo() {
  pinMode(A4, INPUT);
  pinMode(A5, INPUT);
  delay(3);
  const int f4 = digitalRead(A4);
  const int f5 = digitalRead(A5);
  pinMode(A4, INPUT_PULLUP);
  pinMode(A5, INPUT_PULLUP);
  delay(3);
  const int p4 = digitalRead(A4);
  const int p5 = digitalRead(A5);
  Serial.print("idle A4(SDA) float=");
  Serial.print(f4);
  Serial.print(" pullup=");
  Serial.print(p4);
  Serial.print(" | A5(SCL) float=");
  Serial.print(f5);
  Serial.print(" pullup=");
  Serial.println(p5);
}

int scanOnce() {
  int found = 0;
  for (uint8_t a = 8; a < 128; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.print("FOUND 0x");
      Serial.println(a, HEX);
      found++;
    }
  }
  return found;
}

void setup() {
  Serial.begin(115200);
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 500) {
  }
  Serial.println();
  Serial.println("I2CSCAN v2");
  lineInfo();
  Wire.begin();
  Wire.setClock(100000);
  Serial.print("found=");
  Serial.println(scanOnce());
  Serial.println("SCAN_DONE");
}

void loop() {
  static unsigned long last = 0;
  if (millis() - last >= 2000) {
    last = millis();
    Serial.print("rescan found=");
    Serial.println(scanOnce());
  }
}
