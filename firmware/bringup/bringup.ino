// DEPET bring-up test — not the final firmware.
// Verifies: LED matrix, LOVE capacitive pad, Serial over USB, A0 light pin.

#include "Arduino_LED_Matrix.h"
#include "Arduino_CapacitiveTouch.h"

ArduinoLEDMatrix matrix;
CapacitiveTouch love = CapacitiveTouch(LOVE_BUTTON);

static uint8_t face[8][12] = {
  { 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0 },
  { 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0 },
  { 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0 },
  { 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0 },
  { 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 0 },
  { 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 0 },
  { 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0 },
  { 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0 },
};

unsigned long lastPrint = 0;
int lastRaw = -1;

void setup() {
  Serial.begin(115200);
  matrix.begin();
  matrix.renderBitmap(face, 8, 12);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);

  bool touchOk = love.begin();
  love.setThreshold(500);

  // give USB CDC a moment to enumerate
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 3000) { }

  Serial.println();
  Serial.println("DEPET_BRINGUP fw=bringup-0");
  Serial.print("touch.begin=");
  Serial.println(touchOk ? "OK" : "FAIL");
  Serial.println("READY");
}

void loop() {
  unsigned long now = millis();
  if (now - lastPrint >= 100) {
    lastPrint = now;
    int raw = love.read();
    bool touched = love.isTouched();
    int light = analogRead(A0);
    Serial.print("t=");
    Serial.print(now);
    Serial.print(" touch_delta=");
    Serial.print(raw);
    Serial.print(" touched=");
    Serial.print(touched ? 1 : 0);
    Serial.print(" touch_thr=");
    Serial.print(love.getThreshold());
    Serial.print(" a0=");
    Serial.print(light);
    Serial.println();
  }
}
