// DEPET wiring diagnostic v2 — guarded HC-SR04 pulse test + PIR / analog probes.
// Note: on UNO R4 core INPUT_PULLDOWN is not implemented, so we only use INPUT_PULLUP
// and only drive D4 when it is not held LOW (to avoid shorting a pin tied to GND).
#include <Arduino.h>
#include "Arduino_CapacitiveTouch.h"

CapacitiveTouch love(LOVE_BUTTON);

void setup() {
  Serial.begin(115200);
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 1200) {
  }
  bool loveOk = love.begin();
  love.setThreshold(500);
  Serial.println();
  Serial.println("WIREDIAG v2");
  Serial.print("loveOk=");
  Serial.println(loveOk ? 1 : 0);
  Serial.println("READY");
}

void loop() {
  static unsigned long last = 0;
  if (millis() - last < 400) return;
  last = millis();

  pinMode(2, INPUT_PULLUP);
  delayMicroseconds(300);
  int d2 = digitalRead(2);

  pinMode(4, INPUT_PULLUP);
  delayMicroseconds(300);
  int d4pu = digitalRead(4);
  pinMode(5, INPUT_PULLUP);
  delayMicroseconds(300);
  int d5pu = digitalRead(5);

  unsigned long dur = 0;
  float cm = -1.0f;
  bool tried = false;
  if (d4pu == HIGH) {
    tried = true;
    pinMode(4, OUTPUT);
    digitalWrite(4, LOW);
    pinMode(5, INPUT);
    delayMicroseconds(4);
    digitalWrite(4, HIGH);
    delayMicroseconds(10);
    digitalWrite(4, LOW);
    dur = pulseIn(5, HIGH, 30000UL);
    if (dur > 0) cm = (float)dur / 58.0f;
    pinMode(4, INPUT_PULLUP);
  }

  Serial.print("D2=");
  Serial.print(d2);
  Serial.print(" D4pu=");
  Serial.print(d4pu);
  Serial.print(" D5pu=");
  Serial.print(d5pu);
  Serial.print(" tried=");
  Serial.print(tried ? 1 : 0);
  Serial.print(" echo_us=");
  Serial.print(dur);
  Serial.print(" cm=");
  Serial.print(cm, 1);
  Serial.print(" A0=");
  Serial.print(analogRead(A0));
  Serial.print(" A1=");
  Serial.print(analogRead(A1));
  Serial.print(" touch=");
  Serial.println(love.read());
}
