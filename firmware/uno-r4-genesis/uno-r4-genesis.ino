// DEPET · first physical lifeform · uno-r4-genesis
//
// Target : Arduino UNO R4 WiFi (arduino:renesas_uno:unor4wifi)
// Display: onboard 12x8 LED matrix
// Touch  : onboard LOVE pad (back of board) + optional side pads (D9/D6)
// Link   : USB serial JSON Lines (115200), see PROTOCOL.md
//
// The behaviour engine and renderer live in depet_engine.* / depet_render.* and
// are shared verbatim with the host simulator (host/sim/depet_sim.cpp).

#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "Arduino_LED_Matrix.h"
#include "Arduino_CapacitiveTouch.h"
#include <EEPROM.h>
#include <ArduinoJson.h>

#include "depet_config.h"
#if DEPET_ENABLE_LCD || DEPET_ENABLE_MX16
#include <Wire.h>
#endif
#if DEPET_ENABLE_LCD
#include <new>
#include <LiquidCrystal_I2C.h>
#endif
#if DEPET_ENABLE_AUDIO
#include <FspTimer.h>
#endif
#include "depet_types.h"
#include "depet_soul.h"
#include "depet_engine.h"
#include "depet_render.h"
#include "depet_audio.h"

using namespace depet;

// ---------------------------------------------------------------------------
// Hardware objects
// ---------------------------------------------------------------------------
ArduinoLEDMatrix matrix;
CapacitiveTouch loveTouch(LOVE_BUTTON);
#if DEPET_ENABLE_SIDE_TOUCH
CapacitiveTouch leftTouch(9);
CapacitiveTouch rightTouch(6);
#endif

Engine pet;

// ---------------------------------------------------------------------------
// Rendering state
// ---------------------------------------------------------------------------
uint8_t fb[kRows][kCols];
uint8_t lastFb[kRows][kCols];
uint8_t frameBytes[12];
bool matrixOk = false;
bool firstFrame = true;

// ---------------------------------------------------------------------------
// Serial / telemetry state
// ---------------------------------------------------------------------------
char lineBuf[DEPET_MAX_LINE];
uint16_t lineLen = 0;
uint32_t telemetryMs = DEPET_TELEMETRY_MS;
bool telemetryFrames = false;
uint32_t lastTelemetryAt = 0;
uint32_t lastRenderAt = 0;
uint32_t lastSoulSaveAt = 0;
uint32_t lastTouchSampleAt = 0;
uint32_t lastDiagLightAt = 0;
bool loveOk = false;

// ---------------------------------------------------------------------------
// Touch sampling (LOVE pad + optional sides)
// ---------------------------------------------------------------------------
struct TouchChannel {
  bool down;
  uint8_t highCount;
  uint8_t lowCount;
  int raw;
};

TouchChannel chLove = {false, 0, 0, 0};
#if DEPET_ENABLE_SIDE_TOUCH
TouchChannel chLeft = {false, 0, 0, 0};
TouchChannel chRight = {false, 0, 0, 0};
uint8_t sideTouchTurn = 0;
uint32_t lastSideTouchAt = 0;
#endif

// ---------------------------------------------------------------------------
// Optional sensors state
// ---------------------------------------------------------------------------
#if DEPET_ENABLE_LIGHT
int lightRaw = 0;
#endif
#if DEPET_ENABLE_SOUND
int knockPeak = 0;
int knockBaseline = 0;
int lastKnockDev = 0;
uint32_t lastKnockEvalAt = 0;
#endif
#if DEPET_ENABLE_MOTION
bool motionPrev = false;
uint32_t lastMotionAt = 0;
#endif
#if DEPET_ENABLE_DISTANCE
uint32_t lastDistAt = 0;
float lastDistanceCm = -1.0f;
#endif

#if DEPET_ENABLE_LCD
uint8_t lcdStorage[sizeof(LiquidCrystal_I2C)];
LiquidCrystal_I2C *lcd = nullptr;
uint8_t lcdAddr = 0;
bool lcdOk = false;
uint8_t lcdLastFb[kRows][kCols];
char lcdLastEmotion[12] = "";
char lcdLastLine2[17] = "";
uint32_t lastLcdFaceAt = 0;
uint32_t lastLcdStatusAt = 0;
uint32_t lcdBannerUntil = 0;
#endif

#if DEPET_ENABLE_MX16
bool mxOk = false;
const uint8_t mxAddr[2] = {0x70, 0x71};
uint8_t mxBuf[2][16];
uint8_t mxSent[2][16];
uint8_t mxMode = 0;
bool mxSwap = false, mxFlipX = false, mxFlipY = false, mxBitRev = false;
uint32_t lastMxAt = 0;
uint32_t mxTestUntil = 0;
uint8_t mxBright = 0;
#endif

int8_t localHour = -1;
bool nightMode = false;

bool isNightNow() {
  return localHour >= 0 && (localHour >= DEPET_NIGHT_START_HOUR || localHour < DEPET_NIGHT_END_HOUR);
}

#if DEPET_ENABLE_AUDIO
AudioEngine audio;
bool audioPlaying = false;
uint32_t audioNoteEndAt = 0;
uint32_t audioDeafUntil = 0;
uint16_t audioLastFreq = 0;
int audioMicPeak = 0;
inline bool audioBusy(uint32_t now) { return audioPlaying || !reached(now, audioDeafUntil); }

// Low-duty (12.5%) tone instead of tone()'s 50% square wave: softer / quieter
// on a passive buzzer or magnetic buzzer module, while still fully programmable.
class SoftTone {
 public:
  void begin(uint8_t pin) {
    _pin = pin;
    pinMode(_pin, OUTPUT);
    digitalWrite(_pin, LOW);
  }
  void play(uint16_t freq) {
    if (freq == 0) {
      stop();
      return;
    }
    _step = 0;
    const float mult = nightMode ? 32.0f : 16.0f;
    if (!_timer.is_opened()) {
      uint8_t type = 0;
      const int8_t ch = FspTimer::get_available_timer(type);
      if (ch < 0) return;
      _timer.begin(TIMER_MODE_PERIODIC, type, ch, (float)freq * mult, 50.0f, &SoftTone::isr, this);
      _timer.setup_overflow_irq();
      _timer.open();
    } else {
      _timer.set_frequency((float)freq * mult);
    }
    _timer.start();
  }
  void stop() {
    if (_timer.is_opened()) _timer.stop();
    digitalWrite(_pin, LOW);
  }

 private:
  static void isr(timer_callback_args_t *arg) {
    SoftTone *self = (SoftTone *)arg->p_context;
    if (!self) return;
    const uint8_t mask = nightMode ? 31 : 15;
    self->_step = (uint8_t)((self->_step + 1) & mask);
    digitalWrite(self->_pin, self->_step == 0 ? HIGH : LOW);
  }
  FspTimer _timer;
  uint8_t _pin = 3;
  volatile uint8_t _step = 0;
};
SoftTone softTone;
#endif

// ---------------------------------------------------------------------------
// EEPROM soul record (11 bytes): magics/version/bond/traits/seed16/checksum
// ---------------------------------------------------------------------------
SoulRecord soul;
uint8_t savedBond = 0;

uint8_t soulChecksum(const uint8_t *b) {
  uint8_t sum = 0x5A;
  for (int i = 2; i <= 9; i++) sum = (uint8_t)(sum + b[i]);
  return sum;
}

SoulRecord loadSoul() {
  SoulRecord r;
  uint8_t b[11];
  for (int i = 0; i < 11; i++) b[i] = EEPROM.read(i);
  if (b[0] != 'D' || b[1] != 'P' || b[2] != 1) return r;
  if (soulChecksum(b) != b[10]) return r;
  r.valid = true;
  r.bond = b[3];
  r.tC = b[4];
  r.tShy = b[5];
  r.tAff = b[6];
  r.tEn = b[7];
  r.seed16 = (uint16_t)(b[8] | ((uint16_t)b[9] << 8));
  return r;
}

void writeSoul() {
  uint8_t b[11];
  b[0] = 'D';
  b[1] = 'P';
  b[2] = 1;
  b[3] = (uint8_t)quant(pet.intimacy());
  b[4] = (uint8_t)quant(pet.tCuriosity());
  b[5] = (uint8_t)quant(pet.tShyness());
  b[6] = (uint8_t)quant(pet.tAffection());
  b[7] = (uint8_t)quant(pet.tEnergy());
  const uint16_t sd = pet.seed16();
  b[8] = (uint8_t)(sd & 0xFF);
  b[9] = (uint8_t)(sd >> 8);
  b[10] = soulChecksum(b);
  for (int i = 0; i < 11; i++) EEPROM.update(i, b[i]);
  savedBond = b[3];
}

// ---------------------------------------------------------------------------
// Journal: 16-entry ring cached in RAM, flushed to EEPROM every 15 s.
//   12..15 lifeSec (u32) | 16 'J' 17 'L' 18 ver 19..20 count (u16) | 32.. entries (7 B each)
// ---------------------------------------------------------------------------
static const int kLifeSecAddr = 12;
static const int kJHeadAddr = 16;
static const int kJBaseAddr = 32;
static const uint8_t kJMax = 16;

enum JournalKind : uint8_t {
  J_REMEMBER = 1, J_HAPPY, J_SHY, J_KNOCK, J_SHADOW, J_BRIGHT, J_MOTION, J_NEAR,
  J_STARTLE, J_INVITE, J_ANSWERED, J_SLEEP, J_WAKE, J_YAWN, J_RHYTHM, J_PEER,
  J_SNUGGLE, J_FORGET, J_WELCOME, J_DREAM
};

JEntry jCache[kJMax];
uint16_t jCount = 0;
bool jDirty = false;
uint32_t lastJournalSaveAt = 0;
uint32_t lifeSec = 0;
uint32_t lastLifeTickAt = 0;
uint32_t lastLifeSaveAt = 0;

bool replayActive = false;
uint8_t replayQueue[6];
int8_t replaySide[6];
uint8_t replayStrength[6];
uint32_t replayAge[6];
uint8_t replayLen = 0;
uint8_t replayPos = 0;
uint32_t replayNextAt = 0;

const char *journalName(uint8_t k) {
  switch (k) {
    case J_REMEMBER: return "remember";
    case J_HAPPY: return "happy";
    case J_SHY: return "shy";
    case J_KNOCK: return "knock";
    case J_SHADOW: return "shadow";
    case J_BRIGHT: return "bright";
    case J_MOTION: return "motion";
    case J_NEAR: return "near";
    case J_STARTLE: return "startle";
    case J_INVITE: return "invite";
    case J_ANSWERED: return "answered";
    case J_SLEEP: return "sleep";
    case J_WAKE: return "wake";
    case J_YAWN: return "yawn";
    case J_RHYTHM: return "rhythm";
    case J_PEER: return "peer";
    case J_SNUGGLE: return "snuggle";
    case J_FORGET: return "forget";
    case J_WELCOME: return "welcome";
    case J_DREAM: return "dream";
    default: return "?";
  }
}

const char *dreamName(int8_t id) {
  switch (id) {
    case 0: return "fireflies";
    case 1: return "warm-touch";
    case 2: return "peer-rhythm";
    case 3: return "far-edge";
    case 4: return "nap-corner";
    default: return "?";
  }
}

void journalFlush() {
  if (!jDirty) return;
  for (uint8_t i = 0; i < kJMax; i++) {
    const int a = kJBaseAddr + (int)i * 7;
    const JEntry &e = jCache[i];
    EEPROM.update(a, (uint8_t)(e.atSec & 0xFF));
    EEPROM.update(a + 1, (uint8_t)((e.atSec >> 8) & 0xFF));
    EEPROM.update(a + 2, (uint8_t)((e.atSec >> 16) & 0xFF));
    EEPROM.update(a + 3, (uint8_t)((e.atSec >> 24) & 0xFF));
    EEPROM.update(a + 4, e.kind);
    EEPROM.update(a + 5, (uint8_t)e.side);
    EEPROM.update(a + 6, e.strength);
  }
  EEPROM.update(kJHeadAddr + 3, (uint8_t)(jCount & 0xFF));
  EEPROM.update(kJHeadAddr + 4, (uint8_t)(jCount >> 8));
  jDirty = false;
}

void journalSetup() {
  if (EEPROM.read(kJHeadAddr) != 'J' || EEPROM.read(kJHeadAddr + 1) != 'L' ||
      EEPROM.read(kJHeadAddr + 2) != 1) {
    EEPROM.update(kJHeadAddr, 'J');
    EEPROM.update(kJHeadAddr + 1, 'L');
    EEPROM.update(kJHeadAddr + 2, 1);
    EEPROM.update(kJHeadAddr + 3, 0);
    EEPROM.update(kJHeadAddr + 4, 0);
    jCount = 0;
  } else {
    jCount = (uint16_t)EEPROM.read(kJHeadAddr + 3) | ((uint16_t)EEPROM.read(kJHeadAddr + 4) << 8);
  }
  for (uint8_t i = 0; i < kJMax; i++) {
    const int a = kJBaseAddr + (int)i * 7;
    JEntry &e = jCache[i];
    e.atSec = (uint32_t)EEPROM.read(a) | ((uint32_t)EEPROM.read(a + 1) << 8) |
              ((uint32_t)EEPROM.read(a + 2) << 16) | ((uint32_t)EEPROM.read(a + 3) << 24);
    e.kind = EEPROM.read(a + 4);
    e.side = (int8_t)EEPROM.read(a + 5);
    e.strength = EEPROM.read(a + 6);
  }
  uint32_t ls = 0;
  for (int i = 0; i < 4; i++) ls |= ((uint32_t)EEPROM.read(kLifeSecAddr + i)) << (8 * i);
  lifeSec = ls;
  jDirty = false;
}

void lifeSave() {
  const uint32_t t = lifeSec;
  for (int i = 0; i < 4; i++) EEPROM.update(kLifeSecAddr + i, (uint8_t)((t >> (8 * i)) & 0xFF));
}

JEntry journalEntry(uint16_t absIndex) {
  return jCache[absIndex % kJMax];
}

void journalAppend(uint8_t kind, int8_t side, uint8_t strength) {
  if (kind == 0) return;
  JEntry &e = jCache[jCount % kJMax];
  e.atSec = lifeSec;
  e.kind = kind;
  e.side = side;
  e.strength = strength;
  jCount++;
  jDirty = true;
}

void journalClear() {
  jCount = 0;
  jDirty = true;
  journalFlush();
}

static const int kNapSpotAddr = 198;
int8_t favSide = 99;
float napX = 5.5f;

void habitsSetup() {
  int cnt[3] = {0, 0, 0};
  for (uint16_t i = 0; i < jCount && i < kJMax; i++) {
    const JEntry &e = jCache[i];
    if (e.kind != J_REMEMBER) continue;
    if (e.side < 0) cnt[0]++;
    else if (e.side == 0) cnt[1]++;
    else cnt[2]++;
  }
  int best = 0;
  for (int k = 1; k < 3; k++) {
    if (cnt[k] > cnt[best]) best = k;
  }
  favSide = (cnt[best] == 0) ? 99 : (int8_t)(best - 1);

  const uint8_t v = EEPROM.read(kNapSpotAddr);
  if (EEPROM.read(kNapSpotAddr + 1) == (uint8_t)(0xA5 ^ v) && v >= 35 && v <= 75) {
    napX = (float)v / 10.0f;
  } else {
    const uint8_t pick = (uint8_t)((pet.seed16() >> 4) % 3);
    napX = (pick == 0) ? 3.5f : ((pick == 1) ? 5.5f : 7.5f);
    const uint8_t v2 = (uint8_t)(napX * 10.0f + 0.5f);
    EEPROM.update(kNapSpotAddr, v2);
    EEPROM.update(kNapSpotAddr + 1, (uint8_t)(0xA5 ^ v2));
  }
  pet.setHabits(favSide, napX);
}

uint8_t journalKindForEvent(uint8_t outKind) {
  switch (outKind) {
    case OUT_REMEMBER: return J_REMEMBER;
    case OUT_HAPPY: return J_HAPPY;
    case OUT_SHY: return J_SHY;
    case OUT_STARTLE: return J_STARTLE;
    case OUT_INVITE: return J_INVITE;
    case OUT_ANSWERED: return J_ANSWERED;
    case OUT_SLEEP: return J_SLEEP;
    case OUT_WAKE: return J_WAKE;
    case OUT_YAWN: return J_YAWN;
    case OUT_SNUGGLE: return J_SNUGGLE;
    case OUT_WELCOME: return J_WELCOME;
    case OUT_DREAM: return J_DREAM;
    default: return 0;
  }
}

// ---------------------------------------------------------------------------
// Wall clock (host synced) + time-apart welcome (no guilt, no pressure)
//   184..187 firstMetEpoch (u32) | 188..191 lastSeenEpoch (u32)
// ---------------------------------------------------------------------------
static const int kFirstMetAddr = 184;
static const int kLastSeenAddr = 188;
bool clockSynced = false;
uint32_t epochBase = 0;
uint32_t epochSetAtMs = 0;
uint32_t firstMetEpoch = 0;
uint32_t lastSeenEpoch = 0;
uint32_t lastSeenSaveAt = 0;

uint32_t eeReadU32(int addr) {
  uint32_t v = 0;
  for (int i = 0; i < 4; i++) v |= ((uint32_t)EEPROM.read(addr + i)) << (8 * i);
  return v;
}

void eeWriteU32(int addr, uint32_t v) {
  for (int i = 0; i < 4; i++) EEPROM.update(addr + i, (uint8_t)((v >> (8 * i)) & 0xFF));
}

void clockSetup() {
  firstMetEpoch = eeReadU32(kFirstMetAddr);
  lastSeenEpoch = eeReadU32(kLastSeenAddr);
}

uint32_t clockNowEpoch() {
  return clockSynced ? epochBase + (millis() - epochSetAtMs) / 1000u : 0u;
}

uint32_t daysTogetherNow() {
  if (!clockSynced || firstMetEpoch == 0) return 0;
  const uint32_t e = clockNowEpoch();
  return (e > firstMetEpoch) ? (e - firstMetEpoch) / 86400u : 0u;
}

void clockSaveLastSeen() {
  if (!clockSynced) return;
  const uint32_t e = clockNowEpoch();
  if (e != lastSeenEpoch) {
    lastSeenEpoch = e;
    eeWriteU32(kLastSeenAddr, e);
  }
}

// ---------------------------------------------------------------------------
// Rhythm memory (2 slots in EEPROM at 160..183) + social consent (addr 24)
// ---------------------------------------------------------------------------
static const int kRhBaseAddr = 160;
static const uint8_t kRhMax = 2;
RhythmMemory rhMem[kRhMax];
uint8_t rhMemCount = 0;
bool socialConsent = true;

uint32_t rhTimes[6];
uint8_t rhCount = 0;
uint32_t rhLastAt = 0;
uint32_t rhFinalizeAt = 0;
uint8_t rhStrengthPeak = 0;

void rhythmSave() {
  EEPROM.update(kRhBaseAddr, 'R');
  EEPROM.update(kRhBaseAddr + 1, 'H');
  EEPROM.update(kRhBaseAddr + 2, 1);
  EEPROM.update(kRhBaseAddr + 3, rhMemCount);
  for (uint8_t i = 0; i < kRhMax; i++) {
    const int a = kRhBaseAddr + 4 + (int)i * 10;
    const RhythmMemory &m = rhMem[i];
    EEPROM.update(a, m.len);
    EEPROM.update(a + 1, m.fam);
    for (int k = 0; k < 4; k++) {
      EEPROM.update(a + 2 + k * 2, (uint8_t)(m.iv[k] & 0xFF));
      EEPROM.update(a + 3 + k * 2, (uint8_t)(m.iv[k] >> 8));
    }
  }
}

void rhythmLoad() {
  if (EEPROM.read(kRhBaseAddr) != 'R' || EEPROM.read(kRhBaseAddr + 1) != 'H' ||
      EEPROM.read(kRhBaseAddr + 2) != 1) {
    rhMemCount = 0;
    for (uint8_t i = 0; i < kRhMax; i++) {
      rhMem[i].len = 0;
      rhMem[i].fam = 0;
      for (int k = 0; k < 4; k++) rhMem[i].iv[k] = 0;
    }
    rhythmSave();
    return;
  }
  rhMemCount = EEPROM.read(kRhBaseAddr + 3);
  if (rhMemCount > kRhMax) rhMemCount = kRhMax;
  for (uint8_t i = 0; i < kRhMax; i++) {
    const int a = kRhBaseAddr + 4 + (int)i * 10;
    RhythmMemory &m = rhMem[i];
    m.len = EEPROM.read(a);
    m.fam = EEPROM.read(a + 1);
    for (int k = 0; k < 4; k++) {
      m.iv[k] = (uint16_t)EEPROM.read(a + 2 + k * 2) | ((uint16_t)EEPROM.read(a + 3 + k * 2) << 8);
    }
  }
}

void rhythmClear() {
  rhMemCount = 0;
  for (uint8_t i = 0; i < kRhMax; i++) {
    rhMem[i].len = 0;
    rhMem[i].fam = 0;
    for (int k = 0; k < 4; k++) rhMem[i].iv[k] = 0;
  }
  rhythmSave();
}

int8_t rhythmFind(const uint16_t *iv, uint8_t len) {
  for (uint8_t s = 0; s < rhMemCount; s++) {
    const RhythmMemory &m = rhMem[s];
    if (m.len != len) continue;
    bool ok = true;
    for (uint8_t i = 0; i < len; i++) {
      const int a = (int)m.iv[i];
      const int b = (int)iv[i];
      int tol = b / 4;
      if (tol < 50) tol = 50;
      if (a - b > tol || b - a > tol) {
        ok = false;
        break;
      }
    }
    if (ok) return (int8_t)s;
  }
  return -1;
}

void rhythmLearn(const uint16_t *iv, uint8_t len) {
  const int8_t slot = rhythmFind(iv, len);
  if (slot >= 0) {
    if (rhMem[slot].fam < 9) rhMem[slot].fam++;
    rhythmSave();
    return;
  }
  if (rhMemCount >= kRhMax) {
    rhMem[1] = rhMem[0];
    rhMemCount = kRhMax;
    RhythmMemory &m = rhMem[0];
    m.len = len;
    m.fam = 1;
    for (uint8_t i = 0; i < 4; i++) m.iv[i] = (i < len) ? iv[i] : 0;
  } else {
    RhythmMemory &m = rhMem[rhMemCount++];
    m.len = len;
    m.fam = 1;
    for (uint8_t i = 0; i < 4; i++) m.iv[i] = (i < len) ? iv[i] : 0;
  }
  rhythmSave();
}

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
const char *outKindName(uint8_t k) {
  switch (k) {
    case OUT_ACTION: return "action";
    case OUT_HAPPY: return "happy";
    case OUT_STARTLE: return "startle";
    case OUT_TOUCH_DOWN: return "touch_down";
    case OUT_TOUCH_UP: return "touch_up";
    case OUT_NOTICE: return "notice";
    case OUT_INVITE: return "invite";
    case OUT_ANSWERED: return "answered";
    case OUT_SHY: return "shy";
    case OUT_SNUGGLE: return "snuggle";
    case OUT_WAKE: return "wake";
    case OUT_SLEEP: return "sleep";
    case OUT_DREAM: return "dream";
    case OUT_YAWN: return "yawn";
    case OUT_REMEMBER: return "remember";
    case OUT_FORGET: return "forget";
    case OUT_WELCOME: return "welcome";
    default: return "unknown";
  }
}

const char *episodeName(uint8_t k) {
  switch (k) {
    case EP_TOUCH: return "touch";
    case EP_TOUCH_END: return "touch_end";
    case EP_KNOCK: return "knock";
    case EP_SHADOW: return "shadow";
    case EP_BRIGHT: return "bright";
    case EP_MOTION: return "motion";
    case EP_NEAR: return "near";
    case EP_STARTLE: return "startle";
    case EP_INVITE: return "invite";
    case EP_SLEEP: return "sleep";
    default: return "?";
  }
}

float r2(float v) { return (float)((int)(v * 100.0f + (v >= 0 ? 0.5f : -0.5f))) / 100.0f; }

void frameToHex(char out[25]) {
  static const char *hex = "0123456789abcdef";
  for (int i = 0; i < 12; i++) {
    out[i * 2] = hex[(frameBytes[i] >> 4) & 0x0F];
    out[i * 2 + 1] = hex[frameBytes[i] & 0x0F];
  }
  out[24] = '\0';
}

void renderNow() {
  Pose p;
  pet.getPose(p);
  renderFrame(p, fb);
  const bool changed = firstFrame || memcmp(fb, lastFb, sizeof(fb)) != 0;
  if (!changed) return;
  memcpy(lastFb, fb, sizeof(fb));
  packFrame(fb, frameBytes);
  if (matrixOk) matrix.renderBitmap(fb, kRows, kCols);
  firstFrame = false;
}

void sendDoc(JsonDocument &doc) {
  serializeJson(doc, Serial);
  Serial.print('\n');
}

void sendAck(const char *cmd, uint32_t now) {
  JsonDocument doc;
  doc["type"] = "ack";
  doc["cmd"] = cmd;
  doc["t"] = now;
  sendDoc(doc);
}

void sendError(const char *code, uint32_t now) {
  JsonDocument doc;
  doc["type"] = "error";
  doc["code"] = code;
  doc["t"] = now;
  sendDoc(doc);
}

void sendHello(uint32_t now) {
  JsonDocument doc;
  doc["type"] = "hello";
  doc["fw"] = DEPET_FW_VERSION;
  doc["name"] = DEPET_NAME;
  doc["species"] = DEPET_SPECIES;
  doc["board"] = DEPET_BOARD;
  doc["protocol"] = DEPET_PROTOCOL;
  doc["baud"] = DEPET_SERIAL_BAUD;
  doc["t"] = now;
  doc["matrix"] = matrixOk;
  doc["loveTouch"] = loveOk;

  JsonArray caps = doc["caps"].to<JsonArray>();
  caps.add("led_matrix");
#if DEPET_ENABLE_LCD
  if (lcdOk) caps.add("lcd1602");
#endif
#if DEPET_ENABLE_TOUCH
  caps.add("love_touch");
#endif
#if DEPET_ENABLE_SIDE_TOUCH
  caps.add("side_touch");
#endif
#if DEPET_ENABLE_LIGHT
  caps.add("light");
#endif
#if DEPET_ENABLE_SOUND
  caps.add("sound");
#endif
#if DEPET_ENABLE_MOTION
  caps.add("motion");
#endif
#if DEPET_ENABLE_DISTANCE
  caps.add("distance");
#endif
#if DEPET_ENABLE_AUDIO
  caps.add("audio");
#endif
  caps.add("rhythm_social");
#if DEPET_ENABLE_MX16
  if (mxOk) caps.add("mx16");
#endif

  JsonObject s = doc["soul"].to<JsonObject>();
  s["seed"] = pet.seed16();
  s["bond"] = r2(pet.intimacy());
  s["persisted"] = soul.valid;
  JsonObject tm = s["temperament"].to<JsonObject>();
  tm["curiosity"] = r2(pet.tCuriosity());
  tm["shyness"] = r2(pet.tShyness());
  tm["affection"] = r2(pet.tAffection());
  tm["energy"] = r2(pet.tEnergy());
  sendDoc(doc);
}

void sendState(uint32_t now, bool withFrame) {
  if (withFrame) renderNow();
  Snapshot s;
  pet.snapshot(s);

  JsonDocument doc;
  doc["type"] = "state";
  doc["t"] = s.nowMs;
  doc["age"] = s.ageMs;
  doc["asleep"] = (bool)s.asleep;
  doc["action"] = actionName((Action)s.action);
  doc["emotion"] = pet.emotionWord();
  doc["eye"] = eyeName((EyeMode)s.eye);
  doc["shape"] = shapeName((ShapeId)s.shape);
  doc["mood"] = r2(s.mood);
  doc["energy"] = r2(s.energy);
  doc["curiosity"] = r2(s.curiosity);
  doc["intimacy"] = r2(s.intimacy);
  doc["alert"] = r2(s.alert);
  doc["touch"] = r2(s.touch);
  doc["breath"] = r2(s.breath);
  doc["sleepDepth"] = r2(s.sleepDepth);

  JsonObject tm = doc["temperament"].to<JsonObject>();
  tm["curiosity"] = r2(s.tCuriosity);
  tm["shyness"] = r2(s.tShyness);
  tm["affection"] = r2(s.tAffection);
  tm["energy"] = r2(s.tEnergy);

  JsonObject counts = doc["counts"].to<JsonObject>();
  counts["touches"] = s.touches;
  counts["pets"] = s.pets;
  counts["startles"] = s.startles;
  counts["sleeps"] = s.sleeps;

  doc["sinceStimulusMs"] = s.sinceStimulusMs;
  doc["sinceTouchMs"] = s.sinceTouchMs;
  doc["lastTouchSide"] = s.lastTouchSide;
  doc["touchRaw"] = chLove.raw;
  doc["touchThr"] = DEPET_TOUCH_THRESHOLD;
  doc["particles"] = s.particleCount;

  JsonArray mem = doc["memory"].to<JsonArray>();
  int n = s.episodeCount;
  if (n > 4) n = 4;
  for (int i = 0; i < n; i++) {
    const Episode &ep = pet.episode((uint8_t)i);
    JsonObject o = mem.add<JsonObject>();
    o["kind"] = episodeName(ep.kind);
    o["side"] = ep.side;
    o["strength"] = r2(ep.strength / 255.0f);
    o["ageMs"] = s.nowMs - ep.at;
  }

  if (withFrame) {
    char hex[25];
    frameToHex(hex);
    doc["frame"] = hex;
#if DEPET_ENABLE_MX16
    if (mxOk) {
      char h16[65];
      frame16ToHex(h16);
      doc["frame16"] = h16;
    }
#endif
  }
  sendDoc(doc);
}

void sendFrame(uint32_t now) {
  renderNow();
  JsonDocument doc;
  doc["type"] = "frame";
  doc["t"] = now;
  char hex[25];
  frameToHex(hex);
  doc["fb"] = hex;
#if DEPET_ENABLE_MX16
  if (mxOk) {
    char h16[65];
    frame16ToHex(h16);
    doc["fb16"] = h16;
  }
#endif
  sendDoc(doc);
}

void sendEvent(const OutEvent &ev, uint32_t now) {
  JsonDocument doc;
  doc["type"] = "event";
  doc["name"] = outKindName(ev.kind);
  doc["t"] = now;
  if (ev.kind == OUT_ACTION) {
    doc["action"] = actionName((Action)ev.side);
  } else {
    doc["side"] = ev.side;
    doc["strength"] = r2(ev.strength / 255.0f);
    if (ev.kind == OUT_DREAM) doc["dream"] = dreamName(ev.side);
  }
  Snapshot s;
  pet.snapshot(s);
  doc["action"] = actionName((Action)s.action);
  doc["emotion"] = pet.emotionWord();
  doc["energy"] = r2(s.energy);
  doc["mood"] = r2(s.mood);
  doc["curiosity"] = r2(s.curiosity);
  doc["intimacy"] = r2(s.intimacy);
  doc["alert"] = r2(s.alert);
  sendDoc(doc);
}

void sendDiary(uint32_t now) {
  JsonDocument doc;
  doc["type"] = "diary";
  doc["t"] = now;
  doc["lifeSec"] = lifeSec;
  doc["daysTogether"] = daysTogetherNow();
  doc["total"] = jCount;
  JsonArray arr = doc["entries"].to<JsonArray>();
  int n = (int)jCount;
  if (n > (int)kJMax) n = (int)kJMax;
  for (int i = 0; i < n; i++) {
    const JEntry e = journalEntry((uint16_t)(jCount - 1 - i));
    JsonObject o = arr.add<JsonObject>();
    o["kind"] = journalName(e.kind);
    o["side"] = e.side;
    o["strength"] = r2(e.strength / 255.0f);
    o["ageSec"] = (lifeSec >= e.atSec) ? (lifeSec - e.atSec) : 0u;
  }
  Snapshot s;
  pet.snapshot(s);
  JsonObject c = doc["counts"].to<JsonObject>();
  c["touches"] = s.touches;
  c["pets"] = s.pets;
  c["startles"] = s.startles;
  c["sleeps"] = s.sleeps;
  sendDoc(doc);
}

void sendReplayMsg(uint32_t now, bool done, uint8_t index, uint8_t total, uint8_t kind, int8_t side, uint32_t ageSec) {
  JsonDocument doc;
  doc["type"] = "replay";
  doc["t"] = now;
  if (done) {
    doc["done"] = true;
    doc["total"] = total;
  } else {
    doc["index"] = index + 1;
    doc["total"] = total;
    doc["kind"] = journalName(kind);
    doc["side"] = side;
    doc["ageSec"] = ageSec;
  }
  sendDoc(doc);
}

void startReplay(uint8_t n, uint32_t now) {
  if (jCount == 0) {
    sendReplayMsg(now, true, 0, 0, 0, 0, 0);
    return;
  }
  if (n > 6) n = 6;
  if (n > jCount) n = (uint8_t)jCount;
  replayLen = n;
  replayPos = 0;
  replayActive = true;
  replayNextAt = now;
  for (uint8_t i = 0; i < n; i++) {
    const JEntry e = journalEntry((uint16_t)(jCount - 1 - i));
    replayQueue[i] = e.kind;
    replaySide[i] = e.side;
    replayStrength[i] = e.strength;
    replayAge[i] = (lifeSec >= e.atSec) ? (lifeSec - e.atSec) : 0u;
  }
}

void replayTick(uint32_t now) {
  if (!replayActive) return;
  if (!reached(now, replayNextAt)) return;
  if (replayPos >= replayLen) {
    replayActive = false;
    sendReplayMsg(now, true, 0, replayLen, 0, 0, 0);
    return;
  }
  const uint8_t i = replayPos++;
  const uint8_t kind = replayQueue[i];
  const int8_t side = replaySide[i];
  const float str = replayStrength[i] / 255.0f;
#if DEPET_ENABLE_AUDIO
  if (kind == J_STARTLE) audio.onEvent(OUT_STARTLE, now);
  else if (kind == J_INVITE || kind == J_ANSWERED) audio.onEvent(OUT_INVITE, now);
  else if (kind == J_SLEEP) audio.onEvent(OUT_SLEEP, now);
  else if (kind == J_KNOCK) audio.onEvent(OUT_NOTICE, now);
  else audio.onEvent(OUT_REMEMBER, now);
#endif
  pet.cmdRemember(side, str < 0.35f ? 0.5f : str, now);
  sendReplayMsg(now, false, i, replayLen, kind, side, replayAge[i]);
  replayNextAt = now + 2600u;
}

void sendSocial(const char *gesture, const uint16_t *iv, uint8_t len, bool familiar, uint32_t delayMs,
                const char *peer, uint32_t now) {
  JsonDocument doc;
  doc["type"] = "social";
  doc["t"] = now;
  doc["gesture"] = gesture;
  if (len > 0) {
    JsonArray arr = doc["intervals"].to<JsonArray>();
    for (uint8_t i = 0; i < len; i++) arr.add(iv[i]);
    doc["length"] = len;
    doc["familiar"] = familiar;
  }
  if (delayMs > 0) doc["delayMs"] = delayMs;
  if (peer && peer[0]) doc["peer"] = peer;
  doc["consent"] = socialConsent;
  sendDoc(doc);
}

void handleRhythm(const uint16_t *rawIv, uint8_t len, uint8_t strength, const char *peer, uint32_t now) {
  if (len < 1) return;
  if (len > 4) len = 4;
  uint16_t pat[4];
  for (uint8_t i = 0; i < len; i++) pat[i] = (uint16_t)clampf((float)rawIv[i], 90.0f, 1500.0f);

  sendSocial("heard", pat, len, false, 0, peer, now);
  if (!socialConsent) {
    sendSocial("decline", pat, len, false, 0, peer, now);
    return;
  }

  Snapshot s;
  pet.snapshot(s);
  if (s.asleep || s.action == ACT_YAWN || s.action == ACT_WAKING) return;

  const int8_t slot = rhythmFind(pat, len);
  const bool familiar = (slot >= 0);
  rhythmLearn(pat, len);
  journalAppend(J_RHYTHM, familiar ? 1 : 0, strength);
  pet.cmdMoodDelta(familiar ? 0.05f : 0.02f);
  pet.cmdLook(now);

  const uint16_t halfBeat = (uint16_t)clampf((float)pat[len - 1] * 0.5f, 170.0f, 460.0f);
  const uint32_t delay = (uint32_t)halfBeat + (familiar ? 90u : 30u);
#if DEPET_ENABLE_AUDIO
  audio.queueRhythm(pat, len, familiar ? 440 : 392, delay, now);
#endif
  sendSocial("echo", pat, len, familiar, delay, peer, now);
  if (familiar) sendSocial("recognized", pat, len, true, 0, peer, now);
}

void rhythmFeed(uint32_t now, uint8_t strength) {
  if (rhCount > 0 && (now - rhLastAt) > 1600u) rhCount = 0;
  if (rhCount == 0 || strength > rhStrengthPeak) rhStrengthPeak = strength;
  if (rhCount < 6) rhTimes[rhCount] = now;
  rhCount++;
  rhLastAt = now;
  const uint32_t interval = (rhCount >= 2) ? (rhTimes[rhCount - 1] - rhTimes[rhCount - 2]) : 300u;
  rhFinalizeAt = now + (uint32_t)clampf((float)interval * 1.35f, 650.0f, 1400.0f);
  if (rhCount >= 6) {
    const uint8_t n = rhCount;
    rhCount = 0;
    uint8_t len = (uint8_t)(n - 1);
    if (len > 4) len = 4;
    uint16_t pat[4];
    for (uint8_t i = 0; i < len; i++) {
      pat[i] = (uint16_t)clampf((float)(rhTimes[i + 1] - rhTimes[i]), 70.0f, 1500.0f);
    }
    handleRhythm(pat, len, rhStrengthPeak, nullptr, now);
  }
}

void rhythmTick(uint32_t now) {
  if (rhCount >= 2 && reached(now, rhFinalizeAt)) {
    const uint8_t n = rhCount;
    rhCount = 0;
    uint8_t len = (uint8_t)(n - 1);
    if (len > 4) len = 4;
    uint16_t pat[4];
    for (uint8_t i = 0; i < len; i++) {
      pat[i] = (uint16_t)clampf((float)(rhTimes[i + 1] - rhTimes[i]), 70.0f, 1500.0f);
    }
    handleRhythm(pat, len, rhStrengthPeak, nullptr, now);
  }
}

void sendDiag(uint32_t now) {
  JsonDocument doc;
  doc["type"] = "diag";
  doc["t"] = now;
  doc["matrix"] = matrixOk;
  doc["loveOk"] = loveOk;
  doc["touchRaw"] = chLove.raw;
  doc["touchThr"] = DEPET_TOUCH_THRESHOLD;
  doc["loveDown"] = chLove.down;
#if DEPET_ENABLE_LIGHT
  doc["lightRaw"] = lightRaw;
  doc["lightRawA0"] = analogRead(A0);
#else
  doc["lightRawA0"] = analogRead(A0);
#endif
  doc["soundRawA1"] = analogRead(A1);
#if DEPET_ENABLE_SOUND
  doc["knockPeak"] = knockPeak;
  doc["knockBase"] = knockBaseline;
  doc["knockLast"] = lastKnockDev;
  doc["knockThr"] = DEPET_KNOCK_THRESHOLD;
#endif
#if DEPET_ENABLE_SIDE_TOUCH
  doc["leftRaw"] = chLeft.raw;
  doc["rightRaw"] = chRight.raw;
  doc["leftDown"] = chLeft.down;
  doc["rightDown"] = chRight.down;
#endif
#if DEPET_ENABLE_MOTION
  doc["motionLevel"] = digitalRead(2);
#endif
#if DEPET_ENABLE_DISTANCE
  doc["distanceLastCm"] = r2(lastDistanceCm);
#endif
#if DEPET_ENABLE_LCD
  doc["lcd"] = lcdOk;
  doc["lcdAddr"] = lcdAddr;
#endif
#if DEPET_ENABLE_MX16
  doc["mx16"] = mxOk;
  doc["mxMode"] = mxMode;
  doc["mxSwap"] = mxSwap;
  doc["mxFlipX"] = mxFlipX;
  doc["mxFlipY"] = mxFlipY;
  doc["mxBitRev"] = mxBitRev;
#endif
#if DEPET_ENABLE_AUDIO
  doc["audio"] = true;
  doc["audioPlaying"] = audioPlaying;
  doc["audioFreq"] = audioLastFreq;
  doc["audioMicPeak"] = audioMicPeak;
  doc["audioPending"] = audio.pending();
#endif
  doc["journal"] = jCount;
  doc["lifeSec"] = lifeSec;
  doc["replayActive"] = replayActive;
  doc["consent"] = socialConsent;
  doc["rhythmMem"] = rhMemCount;
  doc["favSide"] = (favSide == 99) ? "none" : (favSide < 0 ? "left" : (favSide > 0 ? "right" : "heart"));
  doc["napX"] = r2(napX);
  {
    uint16_t dc = 0;
    const uint16_t n = (jCount < kJMax) ? jCount : (uint16_t)kJMax;
    for (uint16_t i = 0; i < n; i++) {
      if (jCache[i].kind == J_DREAM) dc++;
    }
    doc["dreams"] = dc;
  }
  doc["hour"] = localHour;
  doc["night"] = nightMode;
  doc["clockSynced"] = clockSynced;
  doc["daysTogether"] = daysTogetherNow();
  doc["lastSeenEpoch"] = lastSeenEpoch;
  sendDoc(doc);
}

void sendWelcomeMsg(uint32_t now, uint32_t gapSec, uint8_t tier) {
  JsonDocument doc;
  doc["type"] = "event";
  doc["name"] = "welcome";
  doc["t"] = now;
  doc["gapSec"] = gapSec;
  doc["tier"] = tier;
  doc["daysTogether"] = daysTogetherNow();
  Snapshot s;
  pet.snapshot(s);
  doc["action"] = actionName((Action)s.action);
  doc["emotion"] = pet.emotionWord();
  doc["mood"] = r2(s.mood);
  doc["intimacy"] = r2(s.intimacy);
  sendDoc(doc);
}

void syncClock(uint32_t epoch, uint32_t forcedGap, uint32_t now) {
  clockSynced = true;
  epochBase = epoch;
  epochSetAtMs = now;
  if (firstMetEpoch == 0) {
    firstMetEpoch = epoch;
    eeWriteU32(kFirstMetAddr, firstMetEpoch);
  }
  uint32_t gap = forcedGap;
  if (gap == 0 && lastSeenEpoch != 0 && epoch > lastSeenEpoch) gap = epoch - lastSeenEpoch;
  if (gap >= 21600u) {
    const uint8_t tier = (gap >= 259200u) ? 1 : 0;
    pet.cmdWelcome(now, tier);
    journalAppend(J_WELCOME, tier ? 2 : 1, gap >= 86400u ? 255 : 128);
    sendWelcomeMsg(now, gap, tier);
#if DEPET_ENABLE_LCD
    lcdShowWelcome(now, gap);
#endif
  }
  lastSeenEpoch = epoch;
  eeWriteU32(kLastSeenAddr, lastSeenEpoch);
}

// ---------------------------------------------------------------------------
// Touch sampling
// ---------------------------------------------------------------------------
void sampleTouch(TouchChannel &ch, CapacitiveTouch &ct, uint8_t source, uint32_t now) {
  const int raw = ct.read();
  ch.raw = raw;
  const bool over = raw > DEPET_TOUCH_THRESHOLD;
  if (over) {
    if (ch.highCount < 3) ch.highCount++;
    ch.lowCount = 0;
  } else {
    if (ch.lowCount < 3) ch.lowCount++;
    ch.highCount = 0;
  }
  if (!ch.down && ch.highCount >= 2) {
    ch.down = true;
    const float strength = clampf(0.55f + (float)raw / 8000.0f, 0.55f, 1.0f);
    pet.touchEvent(source, true, strength, now);
  } else if (ch.down && ch.lowCount >= 3) {
    ch.down = false;
    pet.touchEvent(source, false, 0.7f, now);
  }
}

#if DEPET_ENABLE_SIDE_TOUCH
void sampleSideTouch(TouchChannel &ch, CapacitiveTouch &ct, uint8_t source, uint32_t now) {
  const int raw = ct.read();
  ch.raw = raw;
  const bool over = raw > DEPET_SIDE_TOUCH_THRESHOLD;
  if (over) {
    if (ch.highCount < 3) ch.highCount++;
    ch.lowCount = 0;
  } else {
    if (ch.lowCount < 3) ch.lowCount++;
    ch.highCount = 0;
  }
  if (!ch.down && ch.highCount >= 2) {
    ch.down = true;
    const float strength = clampf(0.55f + (float)raw / 8000.0f, 0.55f, 1.0f);
    pet.touchEvent(source, true, strength, now);
  } else if (ch.down && ch.lowCount >= 3) {
    ch.down = false;
    pet.touchEvent(source, false, 0.7f, now);
  }
}
#endif

// ---------------------------------------------------------------------------
// Optional sensors
// ---------------------------------------------------------------------------
void pollSensors(uint32_t now) {
#if DEPET_ENABLE_TOUCH
  if (loveOk && now - lastTouchSampleAt >= 25u) {
    lastTouchSampleAt = now;
    sampleTouch(chLove, loveTouch, 0, now);
  }
#endif

#if DEPET_ENABLE_SIDE_TOUCH
  if (now - lastSideTouchAt >= 30u) {
    lastSideTouchAt = now;
    if (sideTouchTurn == 0) sampleSideTouch(chLeft, leftTouch, 1, now);
    else sampleSideTouch(chRight, rightTouch, 2, now);
    sideTouchTurn ^= 1;
  }
#endif

#if DEPET_ENABLE_LIGHT
  if (now - lastDiagLightAt >= 50u) {
    lastDiagLightAt = now;
    lightRaw = analogRead(A0);
    const float level = clampf(((float)lightRaw - (float)DEPET_LIGHT_DARK) /
                                   ((float)DEPET_LIGHT_BRIGHT - (float)DEPET_LIGHT_DARK),
                               0.0f, 1.0f);
    pet.lightLevel(level, now);
  }
#endif

#if DEPET_ENABLE_SOUND
  {
    const int v = analogRead(A1);
    const int dev = v - knockBaseline;
    if (dev > knockPeak) knockPeak = dev;
#if DEPET_ENABLE_AUDIO
    const int adev = dev < 0 ? -dev : dev;
    if (audioBusy(now) && adev > audioMicPeak) audioMicPeak = adev;
#endif
    if (now - lastKnockEvalAt >= 20u) {
      lastKnockEvalAt = now;
#if DEPET_ENABLE_AUDIO
      const bool deaf = audioBusy(now);
#else
      const bool deaf = false;
#endif
      if (!deaf && knockPeak > DEPET_KNOCK_THRESHOLD) {
        const float strength = clampf(0.35f + (float)(knockPeak - DEPET_KNOCK_THRESHOLD) / 300.0f, 0.35f, 1.0f);
        lastKnockDev = knockPeak;
        rhythmFeed(now, quant(strength));
        pet.soundEvent(strength, 0, now);
      } else if (!deaf) {
        knockBaseline += (v - knockBaseline) / 64;
      }
      knockPeak = 0;
    }
  }
#endif

#if DEPET_ENABLE_MOTION
  {
    const bool level = digitalRead(2) == HIGH;
    const bool active = DEPET_MOTION_IS_PIR ? level : !level;
    if (active && !motionPrev && now - lastMotionAt > 600u) {
      lastMotionAt = now;
      pet.motionEvent(DEPET_MOTION_IS_PIR ? 0.55f : 0.65f, now);
    }
    motionPrev = active;
  }
#endif

#if DEPET_ENABLE_DISTANCE
  if (now - lastDistAt >= 220u) {
    lastDistAt = now;
    digitalWrite(4, LOW);
    delayMicroseconds(2);
    digitalWrite(4, HIGH);
    delayMicroseconds(10);
    digitalWrite(4, LOW);
    const unsigned long dur = pulseIn(5, HIGH, 24000UL);
    if (dur > 0) {
      const float cm = (float)dur / 58.0f;
      lastDistanceCm = cm;
      pet.distanceEvent(cm, millis());
    } else {
      lastDistanceCm = -1.0f;
      pet.distanceEvent(999.0f, millis());
    }
  }
#endif
}

// ---------------------------------------------------------------------------
// Host command handling (JSON Lines)
// ---------------------------------------------------------------------------
void handleCommand(char *line, uint32_t now) {
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, line);
  if (err) {
    sendError("bad_json", now);
    return;
  }
  const char *cmd = doc["cmd"] | "";
  if (cmd[0] == '\0') {
    sendError("missing_cmd", now);
    return;
  }

  if (strcmp(cmd, "ping") == 0) {
    JsonDocument o;
    o["type"] = "pong";
    if (!doc["id"].isNull()) o["id"] = doc["id"];
    o["t"] = now;
    o["fw"] = DEPET_FW_VERSION;
    sendDoc(o);
    return;
  }
  if (strcmp(cmd, "hello") == 0) {
    sendHello(now);
    return;
  }
  if (strcmp(cmd, "state") == 0) {
    sendState(now, false);
    return;
  }
  if (strcmp(cmd, "frame") == 0) {
    sendFrame(now);
    return;
  }
  if (strcmp(cmd, "diag") == 0) {
    sendDiag(now);
    return;
  }
  if (strcmp(cmd, "lcdtest") == 0) {
#if DEPET_ENABLE_LCD
    lcdShowTest(now);
#endif
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "mxtest") == 0) {
#if DEPET_ENABLE_MX16
    mxTestUntil = now + 4000u;
#endif
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "mxcfg") == 0) {
#if DEPET_ENABLE_MX16
    if (!doc["mode"].isNull()) mxMode = (uint8_t)(doc["mode"] | 0);
    if (!doc["swap"].isNull()) mxSwap = doc["swap"] | false;
    if (!doc["flipx"].isNull()) mxFlipX = doc["flipx"] | false;
    if (!doc["flipy"].isNull()) mxFlipY = doc["flipy"] | false;
    if (!doc["bitrev"].isNull()) mxBitRev = doc["bitrev"] | false;
    mxSaveCfg();
    JsonDocument o;
    o["type"] = "ack";
    o["cmd"] = "mxcfg";
    o["t"] = now;
    o["mode"] = mxMode;
    o["swap"] = mxSwap;
    o["flipx"] = mxFlipX;
    o["flipy"] = mxFlipY;
    o["bitrev"] = mxBitRev;
    sendDoc(o);
#else
    sendError("no_mx16", now);
#endif
    return;
  }
  if (strcmp(cmd, "telemetry") == 0) {
    if (!doc["interval_ms"].isNull()) {
      long v = doc["interval_ms"] | (long)telemetryMs;
      if (v < 100) v = 100;
      if (v > 60000) v = 60000;
      telemetryMs = (uint32_t)v;
      lastTelemetryAt = now;
    }
    if (!doc["frames"].isNull()) telemetryFrames = doc["frames"] | false;
    JsonDocument o;
    o["type"] = "ack";
    o["cmd"] = "telemetry";
    o["interval_ms"] = telemetryMs;
    o["frames"] = telemetryFrames;
    o["t"] = now;
    sendDoc(o);
    return;
  }
  if (strcmp(cmd, "pet") == 0) {
    const float strength = (float)(doc["strength"] | 0.7f);
    long hold = doc["hold_ms"] | 800L;
    if (hold < 150) hold = 150;
    if (hold > 8000) hold = 8000;
    pet.cmdPet(strength, now, (uint32_t)hold);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "touch") == 0) {
    const bool down = doc["down"] | true;
    const float strength = (float)(doc["strength"] | 0.7f);
    uint8_t src = 0;  // 0 = love, 1 = left, 2 = right
    if (doc["side"].is<const char *>()) {
      const char *side = doc["side"] | "love";
      if (strcmp(side, "left") == 0) src = 1;
      else if (strcmp(side, "right") == 0) src = 2;
    } else if (!doc["side"].isNull()) {
      const int s = doc["side"] | 0;
      if (s == 1) src = 1;
      else if (s == 2) src = 2;
    }
    pet.cmdTouch(src, down, strength, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "knock") == 0) {
    const float strength = (float)(doc["strength"] | 0.7f);
    const int side = doc["side"] | 0;
    rhythmFeed(now, quant(strength));
    pet.soundEvent(strength, (int8_t)side, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "rhythm") == 0) {
    uint16_t pat[4];
    uint8_t len = 0;
    for (JsonVariant v : doc["intervals"].as<JsonArray>()) {
      if (len >= 4) break;
      pat[len++] = (uint16_t)clampf(v.as<float>(), 70.0f, 1500.0f);
    }
    const float strength = (float)(doc["strength"] | 0.7f);
    const char *peer = doc["peer"] | "";
    if (len > 0) handleRhythm(pat, len, quant(strength), peer, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "consent") == 0) {
    const bool on = doc["social"] | true;
    socialConsent = on;
    EEPROM.update(24, on ? 1 : 0);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "clock") == 0) {
    const long epoch = doc["epoch"] | 0L;
    const long forced = doc["test_gap_sec"] | 0L;
    if (!doc["hour"].isNull()) {
      const long h = doc["hour"] | -1L;
      localHour = (h >= 0 && h <= 23) ? (int8_t)h : -1;
      nightMode = isNightNow();
    }
    if (epoch > 1600000000L) syncClock((uint32_t)epoch, forced > 0 ? (uint32_t)forced : 0u, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "startle") == 0) {
    const float strength = (float)(doc["strength"] | 0.8f);
    pet.cmdStartle(strength, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "light") == 0) {
    float level = (float)(doc["level"] | 0.5f);
    pet.lightLevel(level, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "dark") == 0) {
    pet.lightLevel(0.05f, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "bright") == 0) {
    pet.lightLevel(1.0f, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "motion") == 0) {
    const float strength = (float)(doc["strength"] | 0.6f);
    pet.motionEvent(strength, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "distance") == 0) {
    const float cm = (float)(doc["cm"] | 999.0f);
    pet.distanceEvent(cm, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "nap") == 0) {
    pet.cmdNap(now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "wake") == 0) {
    pet.cmdWake(now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "forget") == 0) {
    pet.cmdForget(now);
    journalClear();
    rhythmClear();
    writeSoul();
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "diary") == 0) {
    sendDiary(now);
    return;
  }
  if (strcmp(cmd, "replay") == 0) {
    int n = doc["count"] | 3;
    if (n < 1) n = 1;
    startReplay((uint8_t)n, now);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "mood") == 0) {
    const float delta = (float)(doc["delta"] | 0.0f);
    pet.cmdMoodDelta(delta);
    sendAck(cmd, now);
    return;
  }
  if (strcmp(cmd, "set") == 0) {
    if (!doc["energy"].isNull()) pet.cmdSetEnergy((float)(doc["energy"] | 0.5f));
    if (!doc["mood"].isNull()) pet.cmdSetMood((float)(doc["mood"] | 0.5f));
    if (!doc["curiosity"].isNull()) pet.cmdSetCuriosity((float)(doc["curiosity"] | 0.5f));
    if (!doc["intimacy"].isNull()) pet.cmdSetIntimacy((float)(doc["intimacy"] | 0.5f));
    sendAck(cmd, now);
    return;
  }
  sendError("unknown_cmd", now);
}

void pollSerial(uint32_t now) {
  while (Serial.available() > 0) {
    const int c = Serial.read();
    if (c < 0) break;
    if (c == '\r') continue;
    if (c == '\n') {
      if (lineLen > 0) {
        lineBuf[lineLen] = '\0';
        handleCommand(lineBuf, now);
        lineLen = 0;
      }
      continue;
    }
    if (lineLen < DEPET_MAX_LINE - 1) {
      lineBuf[lineLen++] = (char)c;
    } else {
      lineLen = 0;
      sendError("line_too_long", now);
    }
  }
}

// ---------------------------------------------------------------------------
// Optional LCD1602 (16x2) mirror: double-wide creature face + emotion + bars
// ---------------------------------------------------------------------------
#if DEPET_ENABLE_LCD
bool lcdProbe(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

void lcdSetup() {
  Wire.begin();
  static const uint8_t cands[2] = {0x27, 0x3F};
  for (int i = 0; i < 2; i++) {
    if (lcdProbe(cands[i])) {
      lcdAddr = cands[i];
      break;
    }
  }
  if (lcdAddr == 0) return;
  lcd = new (lcdStorage) LiquidCrystal_I2C(lcdAddr, 16, 2);
  lcd->init();
  lcd->display();
  lcd->backlight();
  lcd->clear();
  lcd->setCursor(0, 0);
  lcd->print("DEPET  HOTARU");
  char info[17];
  snprintf(info, sizeof(info), "LCD %02X  READY", (unsigned)lcdAddr);
  lcd->setCursor(0, 1);
  lcd->print(info);
  lcdBannerUntil = millis() + 1800u;
  lcdOk = true;
  memset(lcdLastFb, 0, sizeof(lcdLastFb));
  lcdLastEmotion[0] = '\0';
  lcdLastLine2[0] = '\0';
}

void lcdShowTest(uint32_t now) {
  if (!lcdOk) return;
  lcd->clear();
  lcd->setCursor(0, 0);
  lcd->print("DEPET  HOTARU");
  char info[17];
  snprintf(info, sizeof(info), "LCD %02X  TEST", (unsigned)lcdAddr);
  lcd->setCursor(0, 1);
  lcd->print(info);
  lcdBannerUntil = now + 2600u;
  lcdLastEmotion[0] = '\0';
  lcdLastLine2[0] = '\0';
  memset(lcdLastFb, 0, sizeof(lcdLastFb));
}

void lcdShowWelcome(uint32_t now, uint32_t gapSec) {
  if (!lcdOk) return;
  lcd->clear();
  lcd->setCursor(0, 0);
  lcd->print("WELCOME BACK");
  char info[17];
  if (gapSec >= 86400u) snprintf(info, sizeof(info), "%lud apart", (unsigned long)(gapSec / 86400u));
  else if (gapSec >= 3600u) snprintf(info, sizeof(info), "%luh apart", (unsigned long)(gapSec / 3600u));
  else snprintf(info, sizeof(info), "%lum apart", (unsigned long)(gapSec / 60u));
  lcd->setCursor(0, 1);
  lcd->print(info);
  lcdBannerUntil = now + 2200u;
  lcdLastEmotion[0] = '\0';
  lcdLastLine2[0] = '\0';
  memset(lcdLastFb, 0, sizeof(lcdLastFb));
}

void lcdPushFace() {
  if (!lcdOk) return;
  uint8_t glyph[8];
  for (int c = 0; c < 5; c++) {
    for (int r = 0; r < 8; r++) {
      uint8_t b = 0;
      for (int k = 0; k < 5; k++) {
        const int px = c * 5 + k;
        if (px < 24 && fb[r][px >> 1]) b |= (uint8_t)(1u << (4 - k));
      }
      glyph[r] = b;
    }
    lcd->createChar((uint8_t)c, glyph);
  }
  lcd->setCursor(0, 0);
  for (int c = 0; c < 5; c++) lcd->write((uint8_t)c);
  memcpy(lcdLastFb, fb, sizeof(lcdLastFb));
}

void lcdTick(uint32_t now) {
  if (!lcdOk) return;
  if (!reached(now, lcdBannerUntil)) return;
  if (now - lastLcdFaceAt >= 90u && memcmp(fb, lcdLastFb, sizeof(lcdLastFb)) != 0) {
    lastLcdFaceAt = now;
    lcdPushFace();
  }
  if (now - lastLcdStatusAt >= 350u) {
    lastLcdStatusAt = now;
    Snapshot s;
    pet.snapshot(s);
    char emoPad[11];
    snprintf(emoPad, sizeof(emoPad), "%-10.10s", pet.emotionWord());
    const int ef = (int)(clampf(s.energy, 0.0f, 1.0f) * 6.0f + 0.5f);
    const int cf = (int)(clampf(s.curiosity, 0.0f, 0.999f) * 3.0f);
    char line2[17];
    if (replayActive) {
      char nm[5];
      const uint8_t idx = replayPos > 0 ? (uint8_t)(replayPos - 1) : 0;
      strncpy(nm, journalName(replayQueue[idx]), 4);
      nm[4] = '\0';
      snprintf(line2, sizeof(line2), "REPLAY %u/%u %s", (unsigned)(idx + 1), (unsigned)replayLen, nm);
    } else {
      snprintf(line2, sizeof(line2), "E[%c%c%c%c%c%c] C[%c%c%c]",
               ef > 0 ? '#' : '-', ef > 1 ? '#' : '-', ef > 2 ? '#' : '-',
               ef > 3 ? '#' : '-', ef > 4 ? '#' : '-', ef > 5 ? '#' : '-',
               cf > 0 ? '#' : '-', cf > 1 ? '#' : '-', cf > 2 ? '#' : '-');
    }
    if (strcmp(emoPad, lcdLastEmotion) != 0) {
      strncpy(lcdLastEmotion, emoPad, sizeof(lcdLastEmotion) - 1);
      lcdLastEmotion[sizeof(lcdLastEmotion) - 1] = '\0';
      lcd->setCursor(6, 0);
      lcd->print(emoPad);
    }
    if (strcmp(line2, lcdLastLine2) != 0) {
      strncpy(lcdLastLine2, line2, sizeof(lcdLastLine2) - 1);
      lcdLastLine2[16] = '\0';
      lcd->setCursor(0, 1);
      lcd->print(line2);
    }
  }
}
#endif

// ---------------------------------------------------------------------------
// Optional generative ambient audio (passive buzzer / speaker on PWM pin)
// ---------------------------------------------------------------------------
#if DEPET_ENABLE_AUDIO
void audioTick(uint32_t now) {
  if (audioPlaying && reached(now, audioNoteEndAt)) {
    softTone.stop();
    audioPlaying = false;
    audioDeafUntil = now + 70u;
  }
  if (!audioPlaying) {
    Snapshot s;
    pet.snapshot(s);
    Note n;
    if (audio.next(now, s, n)) {
      if (n.freq > 0) {
        softTone.play(n.freq);
        audioPlaying = true;
        uint32_t dur = (uint32_t)n.durMs;
        uint32_t cycMs = (4000UL / (uint32_t)n.freq) + 1u;
        if (cycMs < 8u) cycMs = 8u;
        if (dur > cycMs) dur = cycMs;
        audioNoteEndAt = now + dur;
        audioLastFreq = n.freq;
        audioDeafUntil = audioNoteEndAt + 70u;
        audioMicPeak = 0;
      }
    }
  }
}
#endif

// ---------------------------------------------------------------------------
// Optional MAKEROBO 16x16 LED matrix (two HT16K33 chips: 0x70 + 0x71)
// ---------------------------------------------------------------------------
#if DEPET_ENABLE_MX16
uint8_t mxFlags() {
  return (uint8_t)((mxSwap ? 1 : 0) | (mxFlipX ? 2 : 0) | (mxFlipY ? 4 : 0) | (mxBitRev ? 8 : 0));
}

void mxSaveCfg() {
  EEPROM.update(192, 'M');
  EEPROM.update(193, 'X');
  EEPROM.update(194, 1);
  EEPROM.update(195, mxMode);
  EEPROM.update(196, mxFlags());
  EEPROM.update(197, (uint8_t)(0x5A ^ mxMode ^ mxFlags()));
}

void mxLoadCfg() {
  if (EEPROM.read(192) == 'M' && EEPROM.read(193) == 'X' && EEPROM.read(194) == 1 &&
      EEPROM.read(197) == (uint8_t)(0x5A ^ EEPROM.read(195) ^ EEPROM.read(196))) {
    mxMode = EEPROM.read(195);
    const uint8_t f = EEPROM.read(196);
    mxSwap = (f & 1) != 0;
    mxFlipX = (f & 2) != 0;
    mxFlipY = (f & 4) != 0;
    mxBitRev = (f & 8) != 0;
  }
}

void packFrame16(const uint8_t fb16[16][16], uint8_t out[32]) {
  memset(out, 0, 32);
  for (int r = 0; r < 16; r++) {
    for (int c = 0; c < 16; c++) {
      if (!fb16[r][c]) continue;
      const int i = r * 16 + c;
      out[i >> 3] |= (uint8_t)(1u << (i & 7));
    }
  }
}

void frame16ToHex(char out[65]) {
  static const char *hex = "0123456789abcdef";
  uint8_t fb16[16][16];
  Pose p;
  pet.getPose(p);
  renderFrame16(p, fb16);
  uint8_t b[32];
  packFrame16(fb16, b);
  for (int i = 0; i < 32; i++) {
    out[i * 2] = hex[(b[i] >> 4) & 0x0F];
    out[i * 2 + 1] = hex[b[i] & 0x0F];
  }
  out[64] = '\0';
}

void mxPushFrame(const uint8_t fb16[16][16]) {
  memset(mxBuf, 0, sizeof(mxBuf));
  for (int r = 0; r < 16; r++) {
    for (int c = 0; c < 16; c++) {
      if (!fb16[r][c]) continue;
      const int rr = mxFlipY ? (15 - r) : r;
      const int cc = mxFlipX ? (15 - c) : c;
      uint8_t chip, rowAddr, bit;
      if (mxMode == 0) {
        chip = (cc < 8) ? 0 : 1;
        rowAddr = (uint8_t)rr;
        bit = (uint8_t)(cc & 7);
      } else {
        chip = (rr < 8) ? 0 : 1;
        rowAddr = (uint8_t)cc;
        bit = (uint8_t)(rr & 7);
      }
      if (mxSwap) chip ^= 1;
      if (mxBitRev) bit = (uint8_t)(7 - bit);
      mxBuf[chip][rowAddr] |= (uint8_t)(1u << bit);
    }
  }
  for (int ch = 0; ch < 2; ch++) {
    if (memcmp(mxBuf[ch], mxSent[ch], 16) == 0) continue;
    Wire.beginTransmission(mxAddr[ch]);
    Wire.write(0x00);
    for (int i = 0; i < 16; i++) Wire.write(mxBuf[ch][i]);
    Wire.endTransmission();
    memcpy(mxSent[ch], mxBuf[ch], 16);
  }
}

void mxSetBrightness(uint8_t level) {
  level &= 0x0F;
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(mxAddr[i]);
    Wire.write((uint8_t)(0xE0 | level));
    Wire.endTransmission();
  }
  mxBright = level;
}

void mxSetup() {
  mxLoadCfg();
  bool ok[2] = {false, false};
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(mxAddr[i]);
    ok[i] = (Wire.endTransmission() == 0);
  }
  mxOk = ok[0] && ok[1];
  if (!mxOk) return;
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(mxAddr[i]);
    Wire.write(0x21);
    Wire.endTransmission();
    Wire.beginTransmission(mxAddr[i]);
    Wire.write(0x81);
    Wire.endTransmission();
    Wire.beginTransmission(mxAddr[i]);
    Wire.write(0x00);
    for (int k = 0; k < 16; k++) Wire.write(0x00);
    Wire.endTransmission();
  }
  mxSetBrightness(DEPET_MX_BRIGHT_DAY);
  memset(mxSent, 0, sizeof(mxSent));
}

void mxTick(uint32_t now) {
  if (!mxOk) return;
  const uint8_t want = nightMode ? DEPET_MX_BRIGHT_NIGHT : DEPET_MX_BRIGHT_DAY;
  if (mxBright != want) mxSetBrightness(want);
  if (now - lastMxAt < 45u) return;
  lastMxAt = now;
  if (!reached(now, mxTestUntil)) {
    uint8_t t[16][16];
    memset(t, 0, sizeof(t));
    for (int i = 0; i < 16; i++) {
      t[0][i] = 1;
      t[i][0] = 1;
    }
    for (int r = 1; r <= 5; r++)
      for (int c = 1; c <= 5; c++) t[r][c] = 1;
    mxPushFrame(t);
    return;
  }
  Pose p;
  pet.getPose(p);
  uint8_t f16[16][16];
  renderFrame16(p, f16);
  mxPushFrame(f16);
}
#endif

// ---------------------------------------------------------------------------
// Setup / loop
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(DEPET_SERIAL_BAUD);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 900u) {
  }

  matrixOk = matrix.begin() != 0;
  matrix.clear();

  // Begin touch channels in ascending CTSU order (D9=TS2, D6=TS12, LOVE=TS27):
  // the CapacitiveTouch library keeps per-object indices stable only when
  // channels are appended in increasing TS order.
#if DEPET_ENABLE_SIDE_TOUCH
  leftTouch.begin();
  leftTouch.setThreshold(DEPET_SIDE_TOUCH_THRESHOLD);
  rightTouch.begin();
  rightTouch.setThreshold(DEPET_SIDE_TOUCH_THRESHOLD);
#endif
#if DEPET_ENABLE_TOUCH
  loveOk = loveTouch.begin();
  loveTouch.setThreshold(DEPET_TOUCH_THRESHOLD);
#endif
#if DEPET_ENABLE_MOTION
  pinMode(2, DEPET_MOTION_IS_PIR ? INPUT : INPUT_PULLUP);
#endif
#if DEPET_ENABLE_DISTANCE
  pinMode(4, OUTPUT);
  pinMode(5, INPUT);
  digitalWrite(4, LOW);
#endif
#if DEPET_ENABLE_SOUND
  {
    long sum = 0;
    for (int i = 0; i < 16; i++) {
      sum += analogRead(A1);
      delay(2);
    }
    knockBaseline = (int)(sum / 16);
  }
#endif
#if DEPET_ENABLE_LCD
  lcdSetup();
#endif
#if DEPET_ENABLE_MX16
  mxSetup();
#endif

  // seed from floating-pin noise so every boot has slightly different character
  uint32_t seed = micros();
  const uint8_t noisePins[4] = {A2, A3, A0, A1};
  for (int i = 0; i < 4; i++) {
    for (int k = 0; k < 6; k++) {
      seed = seed * 1664525u + 1013904223u + (uint32_t)analogRead(noisePins[i]);
    }
  }
  if (seed == 0) seed = 0xA5A5F00Du;
#if DEPET_ENABLE_LCD
  Wire.begin();
#endif

  const uint32_t now = millis();
  pet.begin(seed, now);
#if DEPET_ENABLE_AUDIO
  softTone.begin(DEPET_AUDIO_PIN);
  audio.begin(seed ^ 0x9E3779B9u, now);
#endif

  soul = loadSoul();
  if (soul.valid) {
    pet.adoptSoul(soul.seed16, soul.bond / 255.0f, soul.tC / 255.0f, soul.tShy / 255.0f,
                  soul.tAff / 255.0f, soul.tEn / 255.0f);
    savedBond = soul.bond;
  } else {
    savedBond = (uint8_t)quant(pet.intimacy());
  }
  journalSetup();
  rhythmLoad();
  habitsSetup();
  clockSetup();
  {
    const uint8_t c = EEPROM.read(24);
    if (c == 0xFF) {
      EEPROM.update(24, 1);
      socialConsent = true;
    } else {
      socialConsent = (c != 0);
    }
  }
  lastLifeTickAt = now;
  lastLifeSaveAt = now;
  lastJournalSaveAt = now;
  lastSeenSaveAt = now;

  memset(lastFb, 0xFF, sizeof(lastFb));
  firstFrame = true;
  renderNow();

  lastTelemetryAt = now;
  lastRenderAt = now;
  lastSoulSaveAt = now;
  lastTouchSampleAt = now;

  sendHello(now);
  sendState(now, false);
}

void loop() {
  uint32_t now = millis();
  nightMode = isNightNow();

  {
    const uint32_t d = now - lastLifeTickAt;
    if (d >= 1000u) {
      lifeSec += d / 1000u;
      lastLifeTickAt += (d / 1000u) * 1000u;
    }
    if (now - lastLifeSaveAt >= 10000u) {
      lastLifeSaveAt = now;
      lifeSave();
    }
    if (jDirty && now - lastJournalSaveAt >= 15000u) {
      lastJournalSaveAt = now;
      journalFlush();
    }
    if (clockSynced && now - lastSeenSaveAt >= 60000u) {
      lastSeenSaveAt = now;
      clockSaveLastSeen();
    }
  }

  pollSerial(now);
  pollSensors(now);
  pet.update(now);

  // emit engine events as JSONL
  OutEvent ev;
  while (pet.popEvent(ev)) {
#if DEPET_ENABLE_AUDIO
    audio.onEvent(ev.kind, now);
#endif
    const uint8_t jk = journalKindForEvent(ev.kind);
    if (jk) journalAppend(jk, ev.side, ev.strength);
    if (ev.kind != OUT_WELCOME) sendEvent(ev, now);
  }

  if (now - lastRenderAt >= (uint32_t)DEPET_RENDER_MS) {
    lastRenderAt = now;
    renderNow();
  }
#if DEPET_ENABLE_LCD
  lcdTick(now);
#endif
#if DEPET_ENABLE_AUDIO
  audioTick(now);
#endif
  replayTick(now);
  rhythmTick(now);
#if DEPET_ENABLE_MX16
  mxTick(now);
#endif

  if (now - lastTelemetryAt >= telemetryMs) {
    lastTelemetryAt = now;
    sendState(now, telemetryFrames);
  }

  if (now - lastSoulSaveAt >= 5000u) {
    lastSoulSaveAt = now;
    const uint8_t b = (uint8_t)quant(pet.intimacy());
    const int diff = (int)b - (int)savedBond;
    if (diff >= 3 || diff <= -3) writeSoul();
  }
}
