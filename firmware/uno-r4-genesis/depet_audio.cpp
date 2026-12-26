#include "depet_audio.h"

namespace depet {
namespace {

// Lower, softer registers so a 5 V buzzer sounds less piercing.
const uint16_t kMinorPenta[11] = {147, 165, 196, 220, 262, 294, 330, 392, 440, 523, 587};
const uint16_t kMajorPenta[11] = {196, 220, 262, 294, 330, 392, 440, 523, 587, 659, 784};
const uint16_t kLowPenta[8] = {98, 110, 131, 147, 165, 196, 220, 262};

}  // namespace

uint32_t AudioEngine::nextRand() {
  uint32_t x = _rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  _rng = x ? x : 0x9E3779B9u;
  return _rng;
}

uint32_t AudioEngine::rndRange(uint32_t a, uint32_t b) { return a + (nextRand() % (b - a + 1u)); }

void AudioEngine::queue(const Note *notes, uint8_t len, uint32_t nowMs) {
  if (len > 6) len = 6;
  for (uint8_t i = 0; i < len; i++) _motif[i] = notes[i];
  _motifLen = len;
  _motifPos = 0;
  _nextNoteAt = nowMs;
}

void AudioEngine::begin(uint32_t seed, uint32_t nowMs) {
  _rng = seed ? seed : 0xA341316Cu;
  _nextNoteAt = nowMs + rndRange(2600, 5200);
  _lastFreq = 0;
  _deg = (uint8_t)rndRange(2, 6);
  _motifLen = 0;
  _motifPos = 0;
}

void AudioEngine::onEvent(uint8_t outKind, uint32_t nowMs) {
  const bool busy = (_motifPos < _motifLen);
  switch (outKind) {
    case OUT_HAPPY: {
      static const Note m[] = {{330, 80, 60}, {392, 80, 60}, {523, 140, 340}};
      if (!busy) queue(m, 3, nowMs);
      break;
    }
    case OUT_ANSWERED: {
      static const Note m[] = {{392, 70, 50}, {523, 70, 50}, {659, 140, 340}};
      queue(m, 3, nowMs);
      break;
    }
    case OUT_INVITE: {
      static const Note m[] = {{392, 130, 180}, {523, 220, 460}};
      if (!busy) queue(m, 2, nowMs);
      break;
    }
    case OUT_SHY: {
      static const Note m[] = {{262, 220, 240}, {196, 330, 700}};
      if (!busy) queue(m, 2, nowMs);
      break;
    }
    case OUT_STARTLE: {
      static const Note m[] = {{587, 45, 170}};
      queue(m, 1, nowMs);
      break;
    }
    case OUT_REMEMBER: {
      static const Note m[] = {{330, 180, 260}, {262, 300, 640}};
      if (!busy) queue(m, 2, nowMs);
      break;
    }
    case OUT_WAKE: {
      static const Note m[] = {{262, 130, 140}, {330, 130, 140}, {392, 220, 460}};
      if (!busy) queue(m, 3, nowMs);
      break;
    }
    case OUT_YAWN: {
      static const Note m[] = {{131, 320, 240}, {110, 430, 640}};
      if (!busy) queue(m, 2, nowMs);
      break;
    }
    case OUT_SLEEP: {
      static const Note m[] = {{165, 280, 320}, {131, 430, 900}};
      if (!busy) queue(m, 2, nowMs);
      break;
    }
    case OUT_DREAM: {
      static const Note m[] = {{294, 70, 90}, {311, 80, 220}};
      if (!busy) queue(m, 2, nowMs);
      break;
    }
    case OUT_SNUGGLE: {
      static const Note m[] = {{392, 160, 180}, {330, 260, 460}};
      if (!busy) queue(m, 2, nowMs);
      break;
    }
    case OUT_NOTICE: {
      static const Note m[] = {{440, 70, 200}};
      if (!busy) queue(m, 1, nowMs);
      break;
    }
    case OUT_FORGET: {
      static const Note m[] = {{262, 200, 220}, {196, 330, 560}};
      if (!busy) queue(m, 2, nowMs);
      break;
    }
    case OUT_WELCOME: {
      static const Note m[] = {{262, 160, 190}, {330, 160, 190}, {392, 300, 620}};
      if (!busy) queue(m, 3, nowMs);
      break;
    }
    default:
      break;
  }
}

void AudioEngine::queueRhythm(const uint16_t *intervalsMs, uint8_t len, uint16_t freq, uint32_t startDelayMs,
                              uint32_t nowMs) {
  if (len < 1) return;
  if (len > 4) len = 4;
  const uint16_t dur = 55;
  for (uint8_t i = 0; i <= len; i++) {
    uint16_t gap;
    if (i < len) {
      uint16_t iv = intervalsMs[i];
      if (iv < 90) iv = 90;
      gap = (iv > dur + 30) ? (uint16_t)(iv - dur) : 30;
    } else {
      gap = 240;
    }
    _motif[i].freq = freq;
    _motif[i].durMs = dur;
    _motif[i].gapMs = gap;
  }
  _motifLen = (uint8_t)(len + 1);
  _motifPos = 0;
  _nextNoteAt = nowMs + startDelayMs;
  _lastFreq = freq;
}

bool AudioEngine::next(uint32_t nowMs, const Snapshot &s, Note &n) {
  if (_motifPos < _motifLen) {
    if (!reached(nowMs, _nextNoteAt)) return false;
    n = _motif[_motifPos++];
    _nextNoteAt = nowMs + (uint32_t)n.durMs + (uint32_t)n.gapMs;
    if (n.freq) _lastFreq = n.freq;
    if (_motifPos >= _motifLen) {
      _motifLen = 0;
      _motifPos = 0;
    }
    return true;
  }
  if (!reached(nowMs, _nextNoteAt)) return false;

  const Action act = (Action)s.action;
  const bool sleeping = (s.asleep != 0);
  const bool lowMode = sleeping || act == ACT_TIRED || act == ACT_YAWN || act == ACT_SHY;
  const bool bright = act == ACT_HAPPY || act == ACT_INVITE || act == ACT_WAKING;

  const uint16_t *tab;
  int lo, hi;
  if (lowMode) {
    tab = kLowPenta;
    lo = 0;
    hi = 5;
  } else if (bright) {
    tab = kMajorPenta;
    lo = 2;
    hi = 9;
  } else {
    tab = kMinorPenta;
    lo = 1;
    hi = 8;
  }

  int cur = (int)_deg;
  if (cur < lo || cur > hi) cur = (lo + hi) / 2;
  const uint32_t roll = nextRand() % 100u;
  int step;
  if (roll < 26u) step = 0;
  else if (roll < 44u) step = -1;
  else if (roll < 62u) step = 1;
  else if (roll < 76u) step = -2;
  else if (roll < 90u) step = 2;
  else step = (roll < 95u) ? -3 : 3;

  int idx = cur + step;
  if (idx < lo) idx = lo + (lo - idx);
  if (idx > hi) idx = hi - (idx - hi);
  if (idx < lo) idx = lo;
  if (idx > hi) idx = hi;
  if (tab[idx] == _lastFreq) idx = (idx + 1 <= hi) ? idx + 1 : idx - 1;
  _deg = (uint8_t)idx;
  uint16_t f = tab[idx];

  uint32_t dur, gap;
  if (sleeping) {
    dur = rndRange(260, 420);
    gap = rndRange(5000, 10500);
  } else if (act == ACT_TIRED || act == ACT_YAWN) {
    dur = rndRange(200, 340);
    gap = rndRange(2800, 6200);
  } else if (act == ACT_HAPPY || act == ACT_WAKING) {
    dur = rndRange(80, 140);
    gap = rndRange(420, 1100);
  } else if (act == ACT_INVITE) {
    dur = rndRange(110, 190);
    gap = rndRange(800, 1700);
  } else {
    dur = rndRange(120, 260);
    gap = rndRange(2200, 6200);
    if (s.curiosity > 0.70f) gap = gap * 78u / 100u;
    if (s.energy < 0.35f) gap = gap * 140u / 100u;
  }

  if (!sleeping && act != ACT_HAPPY && act != ACT_INVITE && (nextRand() % 100u) < 12u) {
    dur = rndRange(360, 620);
    idx = lo + (int)(nextRand() % 3u);
    f = tab[idx];
    _deg = (uint8_t)idx;
  }
  if ((nextRand() % 100u) < 14u) gap += rndRange(2000, 5000);

  n.freq = f;
  n.durMs = (uint16_t)dur;
  n.gapMs = (uint16_t)gap;
  _lastFreq = f;
  _nextNoteAt = nowMs + (uint32_t)n.durMs + (uint32_t)n.gapMs;
  return true;
}

}  // namespace depet
