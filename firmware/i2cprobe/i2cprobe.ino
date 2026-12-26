// DEPET I2C probe v4: idle line levels, bus recovery (SCL pulses + STOP), candidate scan.
#include <Wire.h>

const uint8_t kCands[] = {0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
                          0x40, 0x41, 0x42, 0x43, 0x3C, 0x3D,
                          0x20, 0x21, 0x27, 0x3F,
                          0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37,
                          0x60, 0x61, 0x62, 0x63};

void reportLines(const char *tag) {
  pinMode(A4, INPUT);
  pinMode(A5, INPUT);
  delay(2);
  const int f4 = digitalRead(A4);
  const int f5 = digitalRead(A5);
  pinMode(A4, INPUT_PULLUP);
  pinMode(A5, INPUT_PULLUP);
  delay(2);
  const int p4 = digitalRead(A4);
  const int p5 = digitalRead(A5);
  Serial.print(tag);
  Serial.print(" float SDA=");
  Serial.print(f4);
  Serial.print(" SCL=");
  Serial.print(f5);
  Serial.print(" | pullup SDA=");
  Serial.print(p4);
  Serial.print(" SCL=");
  Serial.println(p5);
}

void busRecover() {
  pinMode(A4, INPUT_PULLUP);
  pinMode(A5, INPUT_PULLUP);
  delay(2);
  for (int i = 0; i < 18 && digitalRead(A4) == LOW; i++) {
    pinMode(A5, OUTPUT);
    digitalWrite(A5, LOW);
    delayMicroseconds(6);
    digitalWrite(A5, HIGH);
    delayMicroseconds(6);
    pinMode(A5, INPUT_PULLUP);
    delayMicroseconds(6);
  }
  // STOP condition: SDA rises while SCL is high
  pinMode(A4, OUTPUT);
  digitalWrite(A4, LOW);
  delayMicroseconds(6);
  pinMode(A5, INPUT_PULLUP);
  delayMicroseconds(6);
  pinMode(A4, INPUT_PULLUP);
  delayMicroseconds(10);
}

void setup() {
  Serial.begin(115200);
  delay(120);
  Serial.println();
  Serial.println("I2CPROBE v4");
}

void loop() {
  reportLines("before");
  busRecover();
  reportLines("after ");
  Wire.begin();
  Wire.setClock(100000);
  int found = 0;
  for (uint8_t i = 0; i < sizeof(kCands); i++) {
    const uint8_t a = kCands[i];
    const unsigned long t0 = micros();
    Wire.beginTransmission(a);
    const uint8_t rc = Wire.endTransmission();
    const unsigned long dt = micros() - t0;
    if (rc == 0) {
      found++;
      Serial.print("FOUND 0x");
      Serial.print(a, HEX);
      Serial.print(" rc=0 us=");
      Serial.println(dt);
    }
  }
  Serial.print("scan found=");
  Serial.print(found);
  Serial.print(" (first addr rc=");
  Wire.beginTransmission(kCands[0]);
  Serial.print(Wire.endTransmission());
  Serial.println(")");
  delay(1200);
}
