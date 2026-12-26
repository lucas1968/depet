#include "depet_engine.h"

#include <math.h>
#include <string.h>

namespace depet {
namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;
constexpr float kEnergyDrain = 0.0013f;   // per second, awake baseline (~7.5 min from full to nap)
constexpr float kSleepRecover = 0.0070f;  // per second asleep (~90 s to full)
constexpr float kSleepThreshold = 0.27f;  // below this it will nap
constexpr float kSleepNeed = 0.94f;       // wakes naturally above this
constexpr float kTouchLoadMax = 0.58f;    // over-stimulation threshold
constexpr uint32_t kForever = 0xFFFFFFFFu;

inline float easeTo(float cur, float target, float k) { return cur + (target - cur) * k; }

}  // namespace

// ============================================================================
// RNG
// ============================================================================
uint32_t Engine::nextRand() {
  uint32_t x = _rngState;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  _rngState = x ? x : 0x9E3779B9u;
  return _rngState;
}

float Engine::rnd() { return (float)(nextRand() >> 8) * (1.0f / 16777216.0f); }

float Engine::rndRange(float a, float b) { return a + (b - a) * rnd(); }

// ============================================================================
// Lifecycle
// ============================================================================
void Engine::begin(uint32_t seed, uint32_t nowMs) {
  _started = true;
  _rngState = seed ? seed : 0x1234567u;
  _now = nowMs;
  _lastUpdate = nowMs;
  _bootMs = nowMs;
  _seed16 = (uint16_t)(nextRand() & 0xFFFF);
  _seedPhase = rnd() * kTwoPi;

  // temperament (stable character traits)
  _tCuriosity = rndRange(0.45f, 0.85f);
  _tShyness = rndRange(0.25f, 0.65f);
  _tAffection = rndRange(0.50f, 0.85f);
  _tEnergy = rndRange(0.45f, 0.75f);

  // drives
  _mood = 0.58f;
  _energy = 0.88f;
  _curiosity = 0.52f;
  _intimacy = 0.12f;
  _alert = 0.0f;
  _touchLoad = 0.0f;
  _sleepDepth = 0.0f;

  // action
  _action = ACT_IDLE;
  _actionStart = nowMs;
  _actionEnd = nowMs + 2800;
  _petting = false;
  _afterHappyRemember = false;
  _pendingRemember = false;
  _rememberSide = 0;
  _rememberStrength = 0.5f;
  _sleepNext = false;
  _shyHold = false;

  // movement
  _x = 5.5f;
  _targetX = 5.5f;
  _favSide = 99;
  _napX = 5.5f;
  _moveSpeed = 0.0f;
  _moveDir = 0;

  // touch
  for (int i = 0; i < 3; i++) {
    _touchDown[i] = false;
    _touchStr[i] = 0.0f;
    _touchDownAt[i] = 0;
  }
  _touchCommitted = false;
  _petStartAt = 0;
  _lastTouchStartAt = nowMs;
  _lastTouchEndAt = nowMs;
  _lastTouchSide = 0;
  _tapCount = 0;
  _lastTapAt = 0;
  _simTouchActive = false;
  _simTouchSrc = 0;
  _simTouchStr = 0.7f;
  _simTouchUntil = 0;
  _snuggleUntil = 0;

  // timers
  _sinceStimulusAt = nowMs;
  _nextBlinkAt = nowMs + 1500;
  _blinkEndAt = 0;
  _doubleBlinkAt = 0;
  _nextGazeAt = nowMs + 900;
  _gazeTargetX = 0.0f;
  _gazeTargetY = 0.0f;
  _sGazeX = 0.0f;
  _sGazeY = 0.0f;
  _twitchUntil = 0;
  _nextTwitchAt = nowMs + 2200;
  _breathPhase = 0.0f;
  _breath = 0.0f;
  _hopStartAt = 0;
  _hopEndAt = 0;
  _nextHopAt = 0;
  _hopHeight = 1;
  _nextSparkAt = 0;
  _nextMoteAt = 0;
  _nextDreamAt = 0;
  _dreamTwitchUntil = 0;
  _nextDreamNoteAt = 0;
  _dreamNotes = 0;
  _trembleUntil = 0;
  _nextJitterAt = 0;
  _jitterX = 0;

  _nextInviteAt = nowMs + 22000;

  _lightFast = 0.5f;
  _lightSlow = 0.5f;
  _lightPeak = 0.5f;
  _darkMs = 0;
  _lastLightCallAt = nowMs;
  _lightSeen = false;

  _lastCm = -1.0f;
  _closeSinceAt = 0;

  _particleCount = 0;
  _epCount = 0;
  _epHead = 0;
  _evHead = 0;
  _evCount = 0;

  _touches = 0;
  _pets = 0;
  _startles = 0;
  _sleeps = 0;

  pushEvent(OUT_ACTION, (int8_t)_action, 0);
}

void Engine::adoptSoul(uint16_t seed16, float intimacy, float tC, float tShy, float tAff, float tEn) {
  _seed16 = seed16;
  _intimacy = clampf(intimacy, 0.0f, 1.0f);
  _tCuriosity = clampf(tC, 0.05f, 1.0f);
  _tShyness = clampf(tShy, 0.05f, 1.0f);
  _tAffection = clampf(tAff, 0.05f, 1.0f);
  _tEnergy = clampf(tEn, 0.05f, 1.0f);
  _rngState ^= ((uint32_t)seed16 << 16) | seed16;
  if (!_rngState) _rngState = 0x51ED270Bu;
}

// ============================================================================
// Events / memory / particles
// ============================================================================
void Engine::pushEvent(uint8_t kind, int8_t side, uint8_t strength) {
  if (_evCount >= kEventQueue) {
    _evHead = (uint8_t)((_evHead + 1) % kEventQueue);
    _evCount--;
  }
  const uint8_t idx = (uint8_t)((_evHead + _evCount) % kEventQueue);
  _events[idx].kind = kind;
  _events[idx].side = side;
  _events[idx].strength = strength;
  _evCount++;
}

bool Engine::popEvent(OutEvent &ev) {
  if (_evCount == 0) return false;
  ev = _events[_evHead];
  _evHead = (uint8_t)((_evHead + 1) % kEventQueue);
  _evCount--;
  return true;
}

void Engine::remember(uint8_t kind, int8_t side, uint8_t strength) {
  _episodes[_epHead].at = _now;
  _episodes[_epHead].kind = kind;
  _episodes[_epHead].side = side;
  _episodes[_epHead].strength = strength;
  _epHead = (uint8_t)((_epHead + 1) % kMaxEpisodes);
  if (_epCount < kMaxEpisodes) _epCount++;
}

const Episode &Engine::episode(uint8_t i) const {
  const uint8_t idx = (uint8_t)((_epHead + kMaxEpisodes - 1 - (i % kMaxEpisodes)) % kMaxEpisodes);
  return _episodes[idx];
}

void Engine::spawnSpark() {
  if (_particleCount >= kMaxParticles) return;
  static const int8_t cand[10][2] = {
      {1, 0}, {10, 0}, {2, 1}, {9, 1}, {0, 2}, {11, 2}, {0, 5}, {11, 5}, {2, 6}, {9, 6}};
  for (int tries = 0; tries < 5; tries++) {
    const int k = (int)(nextRand() % 10u);
    const float px = (float)cand[k][0];
    const float py = (float)cand[k][1];
    if (absf(px - _x) < 3.8f && py > 1.0f) continue;
    bool dup = false;
    for (int i = 0; i < _particleCount; i++) {
      if (absf(_particles[i].x - px) < 1.0f && absf(_particles[i].y - py) < 1.0f) {
        dup = true;
        break;
      }
    }
    if (dup) continue;
    Particle &p = _particles[_particleCount++];
    p.x = px;
    p.y = py;
    p.vx = 0.0f;
    p.vy = 0.0f;
    p.age = 0;
    p.life = (uint16_t)rndRange(650.0f, 1250.0f);
    p.kind = FX_SPARK;
    return;
  }
}

void Engine::spawnMote() {
  if (_particleCount >= kMaxParticles) return;
  Particle &p = _particles[_particleCount++];
  const bool leftSide = rnd() < 0.5f;
  p.x = leftSide ? rndRange(0.8f, 2.3f) : rndRange(9.7f, 11.2f);
  p.y = rndRange(1.4f, 2.8f);
  p.vx = (leftSide ? 1.0f : -1.0f) * rndRange(0.0f, 0.18f);
  p.vy = rndRange(-0.95f, -0.55f);
  p.age = 0;
  p.life = (uint16_t)rndRange(2200.0f, 3600.0f);
  p.kind = FX_MOTE;
}

// ============================================================================
// Micro scheduling
// ============================================================================
float Engine::breathPeriod() const {
  float p = 4.0f;
  switch (_action) {
    case ACT_SLEEP: p = 7.4f + 1.4f * (1.0f - _sleepDepth); break;
    case ACT_TIRED: p = 5.6f; break;
    case ACT_HAPPY: p = _petting ? 3.4f : 2.3f; break;
    case ACT_STARTLE: p = 5.2f; break;
    case ACT_WAKING: p = 4.2f; break;
    case ACT_YAWN: p = 5.0f; break;
    case ACT_INVITE: p = 3.0f; break;
    case ACT_EXPLORE: p = 3.3f; break;
    case ACT_REMEMBER: p = 4.6f; break;
    case ACT_SHY: p = 4.8f; break;
    case ACT_LOOK: p = 3.6f; break;
    case ACT_IDLE:
    default: p = 4.0f; break;
  }
  p += 0.5f * (1.0f - _energy);
  p -= 0.4f * (_curiosity - 0.5f);
  p += 0.3f * (_tEnergy - 0.6f);
  return clampf(p, 2.0f, 10.5f);
}

void Engine::scheduleBlink() {
  float lo = 2200.0f, hi = 5200.0f;
  if (_action == ACT_TIRED || _action == ACT_SLEEP) {
    lo = 3200.0f;
    hi = 6500.0f;
  } else if (_action == ACT_HAPPY) {
    lo = 1800.0f;
    hi = 4200.0f;
  } else if (_curiosity > 0.7f) {
    lo = 1700.0f;
    hi = 3800.0f;
  }
  if (_alert > 0.5f) {
    lo = 900.0f;
    hi = 2400.0f;
  }
  _nextBlinkAt = _now + (uint32_t)rndRange(lo, hi);
}

void Engine::pickIdleGaze() {
  const float r = rnd();
  if (r < 0.42f) {
    _gazeTargetX = 0.0f;
    _gazeTargetY = 0.0f;
  } else if (r < 0.62f) {
    _gazeTargetX = -0.9f;
    _gazeTargetY = rndRange(-0.3f, 0.3f);
  } else if (r < 0.82f) {
    _gazeTargetX = 0.9f;
    _gazeTargetY = rndRange(-0.3f, 0.3f);
  } else if (r < 0.92f) {
    _gazeTargetX = rndRange(-0.5f, 0.5f);
    _gazeTargetY = -0.8f;
  } else {
    _gazeTargetX = rndRange(-0.5f, 0.5f);
    _gazeTargetY = 0.6f;
  }
  if (_favSide != 99 && rnd() < 0.25f) {
    _gazeTargetX = (float)_favSide * 0.9f;
    _gazeTargetY = (_favSide == 0) ? 0.5f : rndRange(-0.2f, 0.2f);
  }
  uint32_t base = (uint32_t)rndRange(1100.0f, 3200.0f);
  if (_curiosity > 0.7f) base = (uint32_t)((float)base * 0.6f);
  _nextGazeAt = _now + base;
}

uint8_t Engine::pickDream() {
  uint8_t cand[5];
  uint8_t n = 0;
  cand[n++] = 0;
  if (_favSide != 99) cand[n++] = 1;
  bool rhythm = false;
  for (uint8_t i = 0; i < _epCount && i < kMaxEpisodes; i++) {
    if (_episodes[i].kind == EP_KNOCK) rhythm = true;
  }
  if (rhythm) cand[n++] = 2;
  cand[n++] = 3;
  if (absf(_napX - 5.5f) > 0.6f) cand[n++] = 4;
  return cand[nextRand() % n];
}

void Engine::pickLookGaze() {
  static const float dirs[8][2] = {
      {-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -0.8f}, {-1.0f, -0.35f},
      {1.0f, -0.35f}, {0.0f, 0.0f}, {-0.7f, 0.4f}, {0.7f, 0.4f}};
  const int k = (int)(nextRand() % 8u);
  _gazeTargetX = dirs[k][0];
  _gazeTargetY = dirs[k][1];
  _nextGazeAt = _now + (uint32_t)rndRange(520.0f, 1100.0f);
}

// ============================================================================
// Action transitions
// ============================================================================
void Engine::enterAction(Action a) {
  const bool keepSleep = _sleepNext;
  _action = a;
  _actionStart = _now;
  _actionEnd = _now + 1000;
  _sleepNext = false;
  _petting = false;
  _afterHappyRemember = false;
  _shyHold = false;
  _hopEndAt = 0;
  _hopStartAt = 0;

  switch (a) {
    case ACT_IDLE:
      _actionEnd = _now + (uint32_t)rndRange(1500.0f, 4200.0f);
      _targetX = _x;
      _moveSpeed = 0.0f;
      _moveDir = 0;
      _gazeTargetX = 0.0f;
      _gazeTargetY = 0.0f;
      _nextGazeAt = _now + (uint32_t)rndRange(250.0f, 900.0f);
      break;

    case ACT_LOOK:
      _actionEnd = _now + (uint32_t)rndRange(1400.0f, 3200.0f);
      _targetX = _x;
      _moveSpeed = 0.0f;
      _moveDir = 0;
      _nextGazeAt = _now;
      break;

    case ACT_EXPLORE: {
      float tx;
      if (_x < 4.3f) tx = rndRange(5.8f, 7.2f);
      else if (_x > 6.7f) tx = rndRange(3.8f, 5.2f);
      else tx = _x + (rnd() < 0.5f ? -1.0f : 1.0f) * rndRange(1.4f, 2.8f);
      if (absf(tx - _x) < 0.8f) tx = _x + (tx >= _x ? 1.6f : -1.6f);
      _targetX = clampf(tx, 3.5f, 7.5f);
      _moveSpeed = rndRange(0.85f, 1.45f);
      _moveDir = (_targetX >= _x) ? 1 : -1;
      const float dist = absf(_targetX - _x);
      _actionEnd = _now + (uint32_t)(dist / _moveSpeed * 1000.0f) + (uint32_t)rndRange(700.0f, 1600.0f);
      _gazeTargetX = (float)_moveDir * 0.75f;
      _gazeTargetY = 0.12f;
      break;
    }

    case ACT_INVITE:
      _actionEnd = _now + (uint32_t)rndRange(2800.0f, 4400.0f);
      _targetX = 5.5f;
      _moveSpeed = 0.7f;
      _moveDir = (_targetX >= _x) ? 1 : -1;
      _gazeTargetX = 0.0f;
      _gazeTargetY = -0.2f;
      _nextSparkAt = _now + 150;
      pushEvent(OUT_INVITE, 0, 0);
      break;

    case ACT_HAPPY:
      _actionEnd = _now + (uint32_t)rndRange(2100.0f, 3600.0f);
      _targetX = _x;
      _moveSpeed = 0.0f;
      _moveDir = 0;
      _nextHopAt = _now + 180;
      _nextSparkAt = _now + (uint32_t)rndRange(400.0f, 800.0f);
      _gazeTargetX = 0.0f;
      _gazeTargetY = 0.0f;
      pushEvent(OUT_HAPPY, _lastTouchSide, 160);
      break;

    case ACT_SHY: {
      _actionEnd = _now + (uint32_t)rndRange(1900.0f, 3100.0f);
      const float away = (_rememberSide != 0) ? (-0.9f * (float)_rememberSide) : -0.8f;
      _targetX = clampf(_x + away, 3.5f, 7.5f);
      _moveSpeed = 0.55f;
      _moveDir = (away >= 0.0f) ? 1 : -1;
      _gazeTargetX = (_rememberSide != 0) ? (-0.9f * (float)_rememberSide) : 0.9f;
      _gazeTargetY = 0.35f;
      pushEvent(OUT_SHY, _rememberSide, 150);
      break;
    }

    case ACT_STARTLE:
      _actionEnd = _now + (uint32_t)rndRange(750.0f, 1200.0f);
      _targetX = _x;
      _moveSpeed = 0.0f;
      _moveDir = 0;
      _trembleUntil = _now + 520;
      _nextJitterAt = _now;
      _jitterX = 0;
      _startles++;
      pushEvent(OUT_STARTLE, _rememberSide, 220);
      break;

    case ACT_TIRED:
      _actionEnd = _now + (uint32_t)rndRange(2600.0f, 4800.0f);
      _targetX = _x;
      _moveSpeed = 0.0f;
      _moveDir = 0;
      _gazeTargetX = 0.0f;
      _gazeTargetY = 0.55f;
      _nextGazeAt = _now + (uint32_t)rndRange(900.0f, 1800.0f);
      break;

    case ACT_YAWN:
      _sleepNext = keepSleep || (_energy < 0.34f);
      _actionEnd = _now + (uint32_t)rndRange(2200.0f, 2500.0f);
      _targetX = _x;
      _moveSpeed = 0.0f;
      _moveDir = 0;
      pushEvent(OUT_YAWN, 0, 120);
      break;

    case ACT_SLEEP:
      _actionEnd = kForever;
      _targetX = clampf(_napX, 3.5f, 7.5f);
      _moveSpeed = 0.55f;
      _moveDir = (_targetX >= _x) ? 1 : -1;
      _sleeps++;
      _sleepDepth = 0.0f;
      _nextDreamAt = _now + (uint32_t)rndRange(7000.0f, 18000.0f);
      _nextDreamNoteAt = _now + (uint32_t)rndRange(22000.0f, 42000.0f);
      _dreamNotes = 0;
      _nextMoteAt = _now + 500;
      _pendingRemember = false;
      _afterHappyRemember = false;
      _gazeTargetX = 0.0f;
      _gazeTargetY = 0.0f;
      _tapCount = 0;
      _nextBlinkAt = _now + (uint32_t)rndRange(5000.0f, 9000.0f);
      pushEvent(OUT_SLEEP, 0, 200);
      break;

    case ACT_WAKING:
      _actionEnd = _now + (uint32_t)rndRange(1900.0f, 2600.0f);
      _targetX = _x;
      _moveSpeed = 0.0f;
      _moveDir = 0;
      _gazeTargetX = 0.0f;
      _gazeTargetY = 0.0f;
      _sleepDepth = 0.0f;
      _tapCount = 0;
      _blinkEndAt = 0;
      _doubleBlinkAt = 0;
      pushEvent(OUT_WAKE, _pendingRemember ? _rememberSide : 0, 180);
      break;

    case ACT_REMEMBER:
      _pendingRemember = false;
      _afterHappyRemember = false;
      _actionEnd = _now + (uint32_t)clampf(2100.0f + 1500.0f * _rememberStrength + 900.0f * _intimacy, 2000.0f, 6000.0f);
      _targetX = clampf(_x + (float)_rememberSide * 0.45f, 3.5f, 7.5f);
      _moveSpeed = 0.6f;
      _moveDir = (_rememberSide >= 0) ? 1 : -1;
      if (_rememberSide == 0) {
        _gazeTargetX = 0.0f;
        _gazeTargetY = 0.9f;
      } else {
        _gazeTargetX = (float)_rememberSide;
        _gazeTargetY = 0.25f;
      }
      pushEvent(OUT_REMEMBER, _rememberSide, quant(_rememberStrength));
      break;

    default:
      break;
  }
  pushEvent(OUT_ACTION, (int8_t)a, 0);
}

void Engine::advanceAction() {
  const Action a = _action;
  if (a == ACT_HAPPY && _petting) {
    _actionEnd = _now + 400;
    return;
  }

  switch (a) {
    case ACT_YAWN:
      if (_sleepNext) {
        enterAction(ACT_SLEEP);
        return;
      }
      break;

    case ACT_INVITE:
      _mood = maxf(0.05f, _mood - 0.03f);
      _nextInviteAt = _now + (uint32_t)rndRange(32000.0f, 58000.0f);
      if (rnd() < (0.22f + 0.35f * _tShyness)) {
        _rememberSide = 0;
        enterAction(ACT_SHY);
        return;
      }
      break;

    case ACT_HAPPY:
      if (_afterHappyRemember) {
        _pendingRemember = true;
        _afterHappyRemember = false;
      }
      break;

    case ACT_WAKING:
      if (_pendingRemember) {
        enterAction(ACT_REMEMBER);
        return;
      }
      enterAction(ACT_LOOK);
      return;

    case ACT_SHY:
      if (rnd() < 0.55f) {
        enterAction(ACT_LOOK);
        return;
      }
      break;

    case ACT_STARTLE:
      if (rnd() < 0.45f) {
        enterAction(ACT_LOOK);
        return;
      }
      break;

    default:
      break;
  }

  // 1) nap priority
  if (_energy < kSleepThreshold && _alert < 0.35f) {
    _sleepNext = true;
    enterAction(ACT_YAWN);
    return;
  }

  // 2) look back at a remembered touch / sound
  if (_pendingRemember) {
    enterAction(ACT_REMEMBER);
    return;
  }
  if (_afterHappyRemember) {
    _pendingRemember = true;
    _afterHappyRemember = false;
    enterAction(ACT_REMEMBER);
    return;
  }

  // 3) spontaneous invitation when unattended for a while
  if (_now - _sinceStimulusAt > 22000 && _energy > 0.45f && _mood > 0.32f && reached(_now, _nextInviteAt)) {
    const float p = 0.30f + 0.40f * _intimacy + 0.20f * _curiosity - 0.20f * _tShyness;
    _nextInviteAt = _now + (uint32_t)rndRange(30000.0f, 60000.0f);
    if (rnd() < clampf(p, 0.06f, 0.90f)) {
      enterAction(ACT_INVITE);
      return;
    }
  }

  // 4) weighted pick
  const float wIdle = 0.34f + 0.25f * (1.0f - _curiosity);
  const float wLook = 0.26f + 0.30f * _curiosity + 0.12f * _tCuriosity;
  const float wExplore = 0.10f + 0.34f * _curiosity * (1.0f - 0.35f * _tShyness) + 0.10f * (1.0f - _energy);
  const float wTired = (_energy < 0.48f) ? (0.48f - _energy) * 2.6f : 0.0f;
  const float total = wIdle + wLook + wExplore + wTired;
  float roll = rnd() * total;
  Action next;
  if ((roll -= wIdle) < 0.0f) next = ACT_IDLE;
  else if ((roll -= wLook) < 0.0f) next = ACT_LOOK;
  else if ((roll -= wExplore) < 0.0f) next = ACT_EXPLORE;
  else next = ACT_TIRED;
  enterAction(next);
}

// ============================================================================
// Touch state machine (holds, petting, over-petting, sleep snuggle/wake)
// ============================================================================
void Engine::touchEvent(uint8_t source, bool down, float strength, uint32_t nowMs) {
  _now = nowMs;
  if (source > 2) source = 0;
  strength = clampf(strength, 0.0f, 1.0f);
  if (down && strength < 0.30f) strength = 0.65f;
  const int8_t side = (source == 1) ? -1 : (source == 2 ? 1 : 0);

  if (down) {
    if (_touchDown[source]) {
      _touchStr[source] = strength;
      return;
    }
    _touchDown[source] = true;
    _touchStr[source] = strength;
    _touchDownAt[source] = nowMs;
    _touches++;
    _sinceStimulusAt = nowMs;
    _lastTouchStartAt = nowMs;
    _lastTouchSide = side;
    _tapCount = ((nowMs - _lastTapAt) < 2200u) ? (uint8_t)(_tapCount + 1) : 1;
    _lastTapAt = nowMs;
    _touchCommitted = false;
    _curiosity = minf(0.98f, _curiosity + 0.05f * (1.0f - 0.5f * _curiosity));
    remember(EP_TOUCH, side, quant(strength));
    pushEvent(OUT_TOUCH_DOWN, side, quant(strength));

    if (_action == ACT_SLEEP) {
      _sleepDepth = maxf(0.0f, _sleepDepth * 0.7f);
      _snuggleUntil = nowMs + 1500;
      pushEvent(OUT_SNUGGLE, side, quant(strength));
      if (_tapCount >= 2 && (nowMs - _lastTapAt) < 2600u) {
        _pendingRemember = true;
        _rememberSide = side;
        _rememberStrength = strength;
        enterAction(ACT_WAKING);
      }
      return;
    }
    if (_action == ACT_WAKING) {
      _touchCommitted = true;
      return;
    }
    if (_action == ACT_STARTLE) {
      _touchCommitted = true;
      return;
    }
    if (_action == ACT_INVITE) {
      _touchCommitted = true;
      _rememberSide = side;
      _rememberStrength = strength;
      _pets++;
      _intimacy = minf(1.0f, _intimacy + 0.022f);
      _mood = minf(0.98f, _mood + 0.12f);
      _petStartAt = nowMs;
      _touchLoad = minf(1.0f, _touchLoad + 0.12f);
      pushEvent(OUT_ANSWERED, side, quant(strength));
      enterAction(ACT_HAPPY);
      _petting = true;
      _gazeTargetX = (float)side * 0.55f;
      _gazeTargetY = 0.1f;
      return;
    }
    // normal awake: wait 150 ms of hold before committing (hesitation)
    return;
  }

  // ---- release ----
  if (!_touchDown[source]) return;
  _touchDown[source] = false;
  const float s = _touchStr[source];
  _touchStr[source] = 0.0f;
  const uint32_t held = nowMs - _touchDownAt[source];
  _lastTouchEndAt = nowMs;
  remember(EP_TOUCH_END, side, quant(s));
  pushEvent(OUT_TOUCH_UP, side, quant(s));

  if (_action == ACT_SLEEP) {
    _touchCommitted = false;
    return;
  }
  if (_action == ACT_WAKING) {
    _touchCommitted = false;
    return;
  }

  const bool wasCommitted = _touchCommitted;
  _touchCommitted = false;

  if (_petting) {
    _petting = false;
    _afterHappyRemember = true;
    _rememberSide = side;
    _rememberStrength = s;
    _actionEnd = nowMs + 750;
    _mood = minf(0.98f, _mood + 0.03f);
    _curiosity = maxf(0.1f, _curiosity - 0.02f);
    return;
  }
  if (_action == ACT_SHY) {
    _shyHold = false;
    _actionEnd = nowMs + (uint32_t)rndRange(900.0f, 1500.0f);
    _pendingRemember = false;
    _afterHappyRemember = false;
    return;
  }
  if (_action == ACT_STARTLE) return;

  if (wasCommitted || held >= 150u) {
    _rememberSide = side;
    _rememberStrength = s;
    _pendingRemember = true;
    enterAction(ACT_REMEMBER);
    return;
  }

  // quick tap: curious glance, then remember where it was touched
  _alert = maxf(_alert, 0.25f);
  _curiosity = minf(0.98f, _curiosity + 0.05f);
  _mood = minf(0.98f, _mood + 0.01f);
  _intimacy = minf(1.0f, _intimacy + 0.0015f);
  _rememberSide = side;
  _rememberStrength = maxf(s, 0.35f);
  if (_action == ACT_HAPPY) {
    _afterHappyRemember = true;
    _actionEnd = nowMs + 300;
  } else {
    _pendingRemember = true;
    enterAction(ACT_REMEMBER);
  }
}

void Engine::updateTouch(uint32_t now, float dt) {
  // host simulated touch auto-release
  if (_simTouchActive && reached(now, _simTouchUntil)) {
    _simTouchActive = false;
    touchEvent(_simTouchSrc, false, _simTouchStr, now);
  }

  int src = -1;
  for (int i = 0; i < 3; i++) {
    if (_touchDown[i]) {
      src = i;
      break;
    }
  }
  if (src < 0) {
    _touchCommitted = false;
    _shyHold = false;
    return;
  }

  if (_action == ACT_SLEEP) {
    const uint32_t held = now - _touchDownAt[src];
    const float need = 1000.0f + 900.0f * (1.0f - _energy);
    if (held >= (uint32_t)need) {
      _pendingRemember = true;
      _rememberSide = (src == 1) ? -1 : (src == 2 ? 1 : 0);
      _rememberStrength = _touchStr[src];
      enterAction(ACT_WAKING);
    }
    return;
  }
  if (_action == ACT_WAKING || _action == ACT_STARTLE) return;

  const float str = _touchStr[src];
  const uint32_t held = now - _touchDownAt[src];

  if (!_touchCommitted) {
    if (held < 150u) return;
    _touchCommitted = true;
    _petStartAt = now;
    const bool overload = (_touchLoad > kTouchLoadMax) || (_tapCount >= 4 && (now - _lastTapAt) < 2600u);
    if (overload) {
      enterAction(ACT_SHY);
      _shyHold = true;
      _touchLoad = minf(1.0f, _touchLoad + 0.10f);
      return;
    }
    _pets++;
    _rememberSide = (src == 1) ? -1 : (src == 2 ? 1 : 0);
    const bool fav = (_favSide != 99 && _rememberSide == _favSide);
    enterAction(ACT_HAPPY);
    _petting = true;
    _gazeTargetX = (src == 1) ? -0.55f : (src == 2 ? 0.55f : 0.0f);
    _gazeTargetY = 0.1f;
    _mood = minf(0.98f, _mood + (fav ? 0.07f : 0.05f));
    if (fav) _intimacy = minf(1.0f, _intimacy + 0.003f);
    _curiosity = maxf(0.08f, _curiosity - 0.03f);
    _touchLoad = minf(1.0f, _touchLoad + 0.30f);
    return;
  }

  if (_petting) {
    _touchLoad = minf(1.0f, _touchLoad + dt * 0.10f);
    _intimacy = minf(1.0f, _intimacy + dt * 0.0045f);
    _mood = minf(0.98f, _mood + dt * 0.012f);
    _actionEnd = now + 600;
    if (now - _petStartAt > 5200u) {
      _petting = false;
      _touchLoad = minf(1.0f, _touchLoad + 0.15f);
      enterAction(ACT_SHY);
      _shyHold = true;
    }
  } else if (_action == ACT_SHY && _shyHold) {
    _actionEnd = now + 400;
  }
}

// ============================================================================
// Sensing: sound / motion / light / distance
// ============================================================================
void Engine::soundEvent(float strength, int8_t side, uint32_t nowMs) {
  _now = nowMs;
  strength = clampf(strength, 0.0f, 1.0f);
  if (strength < 0.08f) return;
  _sinceStimulusAt = nowMs;
  remember(EP_KNOCK, side, quant(strength));

  if (_action == ACT_SLEEP) {
    if (strength > 0.62f) {
      _pendingRemember = true;
      _rememberSide = side;
      _rememberStrength = strength;
      enterAction(ACT_WAKING);
    } else if (strength > 0.22f) {
      _dreamTwitchUntil = nowMs + 260;
      _sleepDepth = maxf(0.0f, _sleepDepth - 0.15f);
    }
    return;
  }
  if (_action == ACT_WAKING) return;

  if (strength > 0.62f) {
    _alert = maxf(_alert, strength);
    _rememberSide = side;
    _rememberStrength = strength;
    _pendingRemember = (side != 0);
    if (_action != ACT_STARTLE) enterAction(ACT_STARTLE);
  } else {
    _curiosity = minf(0.98f, _curiosity + 0.07f);
    _alert = maxf(_alert, 0.3f + 0.4f * strength);
    _rememberSide = side;
    _rememberStrength = strength;
    _pendingRemember = true;
    if (_action == ACT_IDLE || _action == ACT_LOOK || _action == ACT_EXPLORE ||
        _action == ACT_TIRED || _action == ACT_REMEMBER) {
      enterAction(ACT_LOOK);
      pushEvent(OUT_NOTICE, side, quant(strength));
    }
  }
}

void Engine::motionEvent(float strength, uint32_t nowMs) {
  _now = nowMs;
  strength = clampf(strength, 0.0f, 1.0f);
  if (strength < 0.1f) return;
  _sinceStimulusAt = nowMs;
  remember(EP_MOTION, 0, quant(strength));

  if (_action == ACT_SLEEP) {
    if (strength > 0.78f) {
      _pendingRemember = true;
      _rememberSide = 0;
      enterAction(ACT_WAKING);
    } else if (strength > 0.30f) {
      _dreamTwitchUntil = nowMs + 220;
    }
    return;
  }
  if (_action == ACT_WAKING) return;

  _alert = maxf(_alert, strength);
  if (strength > 0.60f) {
    _pendingRemember = false;
    _rememberSide = 0;
    _rememberStrength = strength;
    if (_action != ACT_STARTLE) enterAction(ACT_STARTLE);
  } else {
    _curiosity = minf(0.98f, _curiosity + 0.06f);
    _pendingRemember = true;
    _rememberSide = 0;
    if (_action == ACT_IDLE || _action == ACT_LOOK || _action == ACT_TIRED) {
      enterAction(ACT_LOOK);
      pushEvent(OUT_NOTICE, 0, quant(strength));
    }
  }
}

void Engine::lightLevel(float level, uint32_t nowMs) {
  _now = nowMs;
  level = clampf(level, 0.0f, 1.0f);
  if (!_lightSeen) {
    _lightSeen = true;
    _lightFast = level;
    _lightSlow = level;
    _lastLightCallAt = nowMs;
    return;
  }
  float dt = (float)(nowMs - _lastLightCallAt) * 0.001f;
  if (dt < 0.0f) dt = 0.0f;
  if (dt > 0.5f) dt = 0.5f;
  _lastLightCallAt = nowMs;
  _lightFast = easeTo(_lightFast, level, minf(1.0f, dt * 14.0f));
  _lightSlow = easeTo(_lightSlow, level, minf(1.0f, dt * 1.2f));

  const float diff = _lightFast - _lightSlow;  // negative = sudden darkening

  if (_action != ACT_SLEEP) {
    if (diff < -0.18f) {  // sudden shadow (someone leans over, lights off)
      _lightSlow = _lightFast - diff * 0.4f;
      _sinceStimulusAt = nowMs;
      remember(EP_SHADOW, 0, quant(-diff));
      _alert = maxf(_alert, 0.4f + 0.5f * (-diff));
      _curiosity = minf(0.98f, _curiosity + 0.08f);
      if (_action != ACT_STARTLE && _action != ACT_WAKING) {
        if (-diff > 0.42f) {
          _rememberSide = 0;
          _pendingRemember = false;
          enterAction(ACT_STARTLE);
        } else {
          _pendingRemember = true;
          _rememberSide = 0;
          enterAction(ACT_LOOK);
          pushEvent(OUT_NOTICE, 0, 90);
        }
      }
    } else if (diff > 0.20f) {  // sudden light
      _lightSlow = _lightFast - diff * 0.4f;
      _sinceStimulusAt = nowMs;
      remember(EP_BRIGHT, 0, quant(diff));
      _curiosity = minf(0.98f, _curiosity + 0.10f);
      if (_action == ACT_IDLE || _action == ACT_TIRED || _action == ACT_YAWN) {
        _pendingRemember = true;
        _rememberSide = 0;
        enterAction(ACT_LOOK);
        pushEvent(OUT_NOTICE, 0, 80);
      }
    }
  } else {
    if (_lightFast > 0.72f && _lightSlow < 0.60f) {
      _pendingRemember = false;
      enterAction(ACT_WAKING);
    }
  }

  // sustained darkness while awake makes it drowsy
  if (level < 0.20f && _action != ACT_SLEEP) _darkMs += (uint32_t)(dt * 1000.0f);
  else _darkMs = 0;

  if (_darkMs > 9000u && _action != ACT_SLEEP && _action != ACT_YAWN && _action != ACT_STARTLE &&
      _action != ACT_WAKING && _action != ACT_HAPPY && _energy > kSleepThreshold) {
    _darkMs = 0;
    _energy = maxf(kSleepThreshold - 0.01f, _energy - 0.08f);
    if (_action == ACT_IDLE || _action == ACT_LOOK || _action == ACT_TIRED || _action == ACT_REMEMBER) {
      _pendingRemember = false;
      enterAction(ACT_TIRED);
    }
  } else if (level > 0.55f && _action == ACT_TIRED) {
    _energy = minf(1.0f, _energy + 0.02f);
  }
}

void Engine::distanceEvent(float cm, uint32_t nowMs) {
  _now = nowMs;
  if (cm < 0.0f) {
    _lastCm = -1.0f;
    _closeSinceAt = 0;
    return;
  }
  const bool first = (_lastCm < 0.0f);
  const float prev = _lastCm;
  _lastCm = cm;
  if (first) {
    if (cm < 22.0f) _closeSinceAt = nowMs;
    return;
  }
  if (cm < 22.0f) {
    if (_closeSinceAt == 0) _closeSinceAt = nowMs;
    _sinceStimulusAt = nowMs;
    if ((prev - cm > 9.0f && cm < 14.0f) || (prev >= 14.0f && cm < 13.0f)) {  // sudden approach
      remember(EP_NEAR, 0, quant(1.0f - cm / 30.0f));
      _curiosity = minf(0.98f, _curiosity + 0.08f);
      _alert = maxf(_alert, 0.55f);
      if (_action == ACT_SLEEP) {
        _pendingRemember = true;
        _rememberSide = 0;
        enterAction(ACT_WAKING);
      } else if (_action != ACT_STARTLE && _action != ACT_WAKING) {
        _rememberSide = 0;
        _pendingRemember = false;
        enterAction(ACT_STARTLE);
      }
    } else if (nowMs - _closeSinceAt > 2600u && _energy > 0.40f && _mood > 0.30f &&
               (_action == ACT_IDLE || _action == ACT_LOOK || _action == ACT_TIRED || _action == ACT_EXPLORE)) {
      _closeSinceAt = nowMs;
      enterAction(ACT_INVITE);
      _closeSinceAt = nowMs;  // re-arm after invite
    }
  } else {
    _closeSinceAt = 0;
  }
}

// ============================================================================
// Host / test commands
// ============================================================================
void Engine::startSimTouch(uint8_t src, float strength, uint32_t holdMs, uint32_t nowMs) {
  if (_simTouchActive) {
    _simTouchActive = false;
    touchEvent(_simTouchSrc, false, _simTouchStr, nowMs);
  }
  if (src > 2) src = 0;
  _simTouchSrc = src;
  _simTouchStr = clampf(strength, 0.3f, 1.0f);
  _simTouchActive = true;
  _simTouchUntil = nowMs + (holdMs ? holdMs : 600000u);
  touchEvent(src, true, _simTouchStr, nowMs);
}

void Engine::cmdPet(float strength, uint32_t nowMs, uint32_t holdMs) {
  _now = nowMs;
  startSimTouch(0, strength, holdMs ? holdMs : 800u, nowMs);
}

void Engine::cmdTouch(uint8_t source, bool down, float strength, uint32_t nowMs) {
  _now = nowMs;
  if (down) {
    startSimTouch(source, strength, 0, nowMs);
  } else {
    if (_simTouchActive) {
      _simTouchActive = false;
      touchEvent(_simTouchSrc, false, _simTouchStr, nowMs);
    } else {
      touchEvent(source, false, strength, nowMs);
    }
  }
}

void Engine::cmdStartle(float strength, uint32_t nowMs) {
  _now = nowMs;
  _alert = maxf(_alert, clampf(strength, 0.3f, 1.0f));
  _rememberSide = 0;
  _pendingRemember = false;
  if (_action == ACT_SLEEP) {
    enterAction(ACT_WAKING);
  } else if (_action != ACT_WAKING && _action != ACT_STARTLE) {
    enterAction(ACT_STARTLE);
  }
}

void Engine::cmdNap(uint32_t nowMs) {
  _now = nowMs;
  if (_action == ACT_SLEEP || _action == ACT_YAWN) return;
  _sleepNext = true;
  enterAction(ACT_YAWN);
  _sleepNext = true;
}

void Engine::cmdWake(uint32_t nowMs) {
  _now = nowMs;
  if (_action == ACT_SLEEP || _action == ACT_YAWN || _action == ACT_TIRED) {
    _energy = maxf(_energy, 0.46f);
    _pendingRemember = false;
    enterAction(ACT_WAKING);
  } else if (_action != ACT_WAKING) {
    _energy = maxf(_energy, 0.46f);
    _pendingRemember = false;
    _rememberSide = 0;
    enterAction(ACT_LOOK);
  }
}

void Engine::cmdForget(uint32_t nowMs) {
  _now = nowMs;
  _intimacy = 0.06f;
  _touchLoad = 0.0f;
  _tapCount = 0;
  _mood = 0.55f;
  _epCount = 0;
  _epHead = 0;
  _nextInviteAt = nowMs + 30000;
  pushEvent(OUT_FORGET, 0, 0);
}

void Engine::cmdRemember(int8_t side, float strength, uint32_t nowMs) {
  _now = nowMs;
  if (_action == ACT_SLEEP) return;
  _rememberSide = side;
  _rememberStrength = clampf(strength, 0.3f, 1.0f);
  _pendingRemember = false;
  _afterHappyRemember = false;
  enterAction(ACT_REMEMBER);
}

void Engine::cmdWelcome(uint32_t nowMs, uint8_t tier) {
  _now = nowMs;
  _curiosity = minf(0.98f, _curiosity + (tier ? 0.12f : 0.08f));
  if (_action == ACT_SLEEP) return;
  _mood = minf(0.98f, _mood + 0.02f);
  pushEvent(OUT_WELCOME, tier ? 2 : 1, tier ? 220 : 120);
  _pendingRemember = false;
  _afterHappyRemember = false;
  if (_tShyness > 0.62f && rnd() < 0.6f) {
    enterAction(ACT_LOOK);
  } else {
    _rememberSide = 0;
    _rememberStrength = tier ? 0.8f : 0.55f;
    enterAction(ACT_REMEMBER);
    _gazeTargetX = 0.0f;
    _gazeTargetY = -0.6f;
  }
}

void Engine::cmdLook(uint32_t nowMs) {
  _now = nowMs;
  if (_action == ACT_SLEEP || _action == ACT_WAKING || _action == ACT_STARTLE) return;
  _pendingRemember = false;
  _afterHappyRemember = false;
  enterAction(ACT_LOOK);
}

void Engine::setHabits(int8_t favSide, float napX) {
  _favSide = favSide;
  _napX = clampf(napX, 3.5f, 7.5f);
}

void Engine::cmdMoodDelta(float delta) { _mood = clampf(_mood + delta, 0.03f, 0.98f); }
void Engine::cmdSetEnergy(float v) { _energy = clampf(v, 0.0f, 1.0f); }
void Engine::cmdSetMood(float v) { _mood = clampf(v, 0.03f, 0.98f); }
void Engine::cmdSetCuriosity(float v) { _curiosity = clampf(v, 0.0f, 0.98f); }
void Engine::cmdSetIntimacy(float v) { _intimacy = clampf(v, 0.0f, 1.0f); }

// ============================================================================
// Main update
// ============================================================================
void Engine::update(uint32_t nowMs) {
  if (!_started) begin(0x1u, nowMs);
  _now = nowMs;
  uint32_t dtms = nowMs - _lastUpdate;
  if (dtms == 0) return;
  if (dtms > 250u) dtms = 250u;
  _lastUpdate = nowMs;
  const float dt = (float)dtms * 0.001f;

  // ---- passive decay & drives ----
  _alert = maxf(0.0f, _alert - dt * 0.55f);
  _touchLoad = maxf(0.0f, _touchLoad - dt * 0.035f);
  _intimacy = maxf(0.0f, _intimacy - dt * 0.00005f);

  const bool sleeping = (_action == ACT_SLEEP);
  if (sleeping) {
    _energy = minf(1.0f, _energy + dt * kSleepRecover);
    _sleepDepth = minf(1.0f, _sleepDepth + dt / 40.0f);
    _curiosity = maxf(0.15f, _curiosity - dt * 0.0025f);
  } else {
    float drain = kEnergyDrain;
    if (_action == ACT_EXPLORE) drain += 0.0007f;
    else if (_action == ACT_HAPPY) drain += 0.0009f;
    else if (_action == ACT_INVITE) drain += 0.0005f;
    else if (_action == ACT_STARTLE) drain += 0.0010f;
    else if (_action == ACT_WAKING) drain += 0.0005f;
    _energy = maxf(0.0f, _energy - dt * drain);

    // curiosity: returns to a temperament-driven baseline; actions consume it,
    // stimuli bump it (in soundEvent / touchEvent / etc.)
    const float curiTarget = 0.38f + 0.34f * _tCuriosity;
    const float curiTau = ((nowMs - _sinceStimulusAt) > 4000u) ? 35.0f : 12.0f;
    _curiosity += (curiTarget - _curiosity) * minf(1.0f, dt / curiTau);
    if (_action == ACT_LOOK || _action == ACT_EXPLORE) _curiosity = maxf(0.12f, _curiosity - dt * 0.010f);
    else if (_action == ACT_INVITE) _curiosity = maxf(0.12f, _curiosity - dt * 0.012f);
    _curiosity = clampf(_curiosity, 0.08f, 0.98f);
  }
  {
    const float target = 0.56f + 0.10f * (_intimacy - 0.25f) + 0.10f * (_energy - 0.5f);
    _mood += (target - _mood) * minf(1.0f, dt * 0.012f);
    _mood = clampf(_mood, 0.03f, 0.98f);
  }

  // ---- breathing ----
  {
    float period = breathPeriod();
    period *= 1.0f + 0.05f * sinf((float)nowMs * 0.00021f + _seedPhase);
    _breathPhase += dt * (kTwoPi / period);
    if (_breathPhase > kTwoPi) _breathPhase -= kTwoPi;
    _breath = sinf(_breathPhase);
  }

  // ---- micro schedulers ----
  if (reached(nowMs, _nextBlinkAt)) {
    const uint32_t bd = (_action == ACT_TIRED) ? 320u : (uint32_t)rndRange(110.0f, 165.0f);
    _blinkEndAt = nowMs + bd;
    scheduleBlink();
    _doubleBlinkAt = (rnd() < 0.16f) ? (_blinkEndAt + 130u) : 0u;
  } else if (_doubleBlinkAt && reached(nowMs, _doubleBlinkAt)) {
    _blinkEndAt = nowMs + (uint32_t)rndRange(110.0f, 160.0f);
    _doubleBlinkAt = 0;
  }
  if (reached(nowMs, _nextTwitchAt)) {
    _twitchUntil = nowMs + (uint32_t)rndRange(110.0f, 200.0f);
    _nextTwitchAt = nowMs + (uint32_t)rndRange(2200.0f, 6500.0f);
  }
  if (_action == ACT_IDLE && reached(nowMs, _nextGazeAt)) {
    pickIdleGaze();
  } else if ((_action == ACT_LOOK || _action == ACT_TIRED) && reached(nowMs, _nextGazeAt)) {
    if (_action == ACT_LOOK) pickLookGaze();
    else pickIdleGaze();
  }

  // ---- particles ----
  for (int i = 0; i < _particleCount;) {
    Particle &p = _particles[i];
    p.age = (uint16_t)(p.age + dtms);
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    if (p.age >= p.life || p.y < -1.2f || p.x < -1.2f || p.x > 12.2f) {
      _particles[i] = _particles[_particleCount - 1];
      _particleCount--;
    } else {
      i++;
    }
  }

  // ---- horizontal movement ----
  {
    const float dx = _targetX - _x;
    const float step = _moveSpeed * dt;
    if (absf(dx) <= step || step <= 0.0f) _x = _targetX;
    else _x += (dx > 0.0f ? step : -step);
    _x = clampf(_x, 3.5f, 7.5f);
  }

  // ---- action-specific time logic ----
  if (_action == ACT_HAPPY && !_petting) {
    if (_hopEndAt && reached(nowMs, _hopEndAt)) {
      _hopEndAt = 0;
      _nextHopAt = nowMs + (uint32_t)rndRange(380.0f, 760.0f);
    }
    if (!_hopEndAt && reached(nowMs, _nextHopAt)) {
      _hopStartAt = nowMs;
      _hopEndAt = nowMs + (uint32_t)rndRange(360.0f, 460.0f);
      _hopHeight = (_energy > 0.55f && rnd() < 0.40f) ? 2 : 1;
    }
  }
  if (_action == ACT_INVITE) {
    if (reached(nowMs, _nextSparkAt)) {
      spawnSpark();
      _nextSparkAt = nowMs + (uint32_t)rndRange(550.0f, 1000.0f);
    }
  } else if (_action == ACT_HAPPY && _petting) {
    if (reached(nowMs, _nextSparkAt)) {
      spawnSpark();
      _nextSparkAt = nowMs + (uint32_t)rndRange(700.0f, 1300.0f);
    }
  }
  if (_action == ACT_SLEEP) {
    if (reached(nowMs, _nextMoteAt)) {
      spawnMote();
      _nextMoteAt = nowMs + (uint32_t)rndRange(1400.0f, 2800.0f);
    }
    if (reached(nowMs, _nextDreamAt)) {
      _dreamTwitchUntil = nowMs + (uint32_t)rndRange(200.0f, 320.0f);
      _nextDreamAt = nowMs + (uint32_t)rndRange(8000.0f, 20000.0f);
    }
    if (_dreamNotes < 3 && _sleepDepth > 0.45f && reached(nowMs, _nextDreamNoteAt)) {
      _dreamNotes++;
      _nextDreamNoteAt = nowMs + (uint32_t)rndRange(150000.0f, 360000.0f);
      _dreamTwitchUntil = nowMs + (uint32_t)rndRange(220.0f, 340.0f);
      pushEvent(OUT_DREAM, (int8_t)pickDream(), quant(0.35f + 0.65f * _sleepDepth));
    }
    if (_energy >= kSleepNeed) {
      _pendingRemember = false;
      enterAction(ACT_WAKING);
    }
  }
  if (_action == ACT_STARTLE) {
    if (reached(nowMs, _nextJitterAt)) {
      _jitterX = (int8_t)((int)(nextRand() % 3u) - 1);
      _nextJitterAt = nowMs + (uint32_t)rndRange(45.0f, 85.0f);
    }
  } else {
    _jitterX = 0;
  }

  // ---- touch holds (may switch actions) ----
  updateTouch(nowMs, dt);

  // ---- action end ----
  if (_action != ACT_SLEEP && reached(nowMs, _actionEnd)) {
    advanceAction();
  }

  // ---- smooth gaze ----
  {
    const float k = minf(1.0f, dt * 9.0f);
    _sGazeX += (_gazeTargetX - _sGazeX) * k;
    _sGazeY += (_gazeTargetY - _sGazeY) * k;
  }
}

// ============================================================================
// Pose + snapshot
// ============================================================================
void Engine::getPose(Pose &p) const {
  memset(&p, 0, sizeof(p));
  p.x = _x;
  p.gazeX = _sGazeX;
  p.gazeY = _sGazeY;
  p.particles = _particles;
  p.particleCount = _particleCount;

  ShapeId shape = SHAPE_REST;
  EyeMode eye = EYE_OPEN;
  MouthMode mouth = MOUTH_NONE;
  FeelMode feel = FEEL_DEFAULT;
  bool useBreath = true;

  const uint32_t now = _now;
  const uint32_t dur = (_actionEnd > _actionStart && _actionEnd != kForever) ? (_actionEnd - _actionStart) : 1u;
  float prog = clampf((float)(now - _actionStart) / (float)dur, 0.0f, 1.0f);
  if (_action == ACT_SLEEP) prog = 1.0f;

  switch (_action) {
    case ACT_IDLE:
      feel = FEEL_DEFAULT;
      break;
    case ACT_LOOK:
      feel = (_curiosity > 0.45f) ? FEEL_PERK : FEEL_DEFAULT;
      break;
    case ACT_EXPLORE:
      feel = FEEL_DEFAULT;
      break;
    case ACT_INVITE:
      feel = FEEL_PERK;
      p.bob = 0.7f * sinf((float)now * 0.0070f + _seedPhase);
      break;
    case ACT_HAPPY:
      eye = EYE_HAPPY;
      mouth = MOUTH_SMILE;
      feel = FEEL_WIDE;
      if (_petting) p.bob = 0.45f * sinf((float)now * 0.0045f);
      break;
    case ACT_SHY:
      shape = SHAPE_EXHALE;
      useBreath = false;
      feel = FEEL_DROOP;
      eye = EYE_OPEN;
      break;
    case ACT_STARTLE:
      shape = SHAPE_REST;
      useBreath = false;
      eye = EYE_WIDE;
      feel = FEEL_PERK;
      p.tuck = 1.0f;
      p.jitterX = (now < _trembleUntil) ? _jitterX : 0;
      break;
    case ACT_TIRED:
      eye = EYE_SLEEPY;
      feel = FEEL_DROOP;
      break;
    case ACT_YAWN:
      if (prog < 0.62f) {
        shape = SHAPE_TALL;
        useBreath = false;
        eye = EYE_HAPPY;
        mouth = MOUTH_YAWN;
        feel = FEEL_PERK;
      } else {
        eye = EYE_SLEEPY;
        feel = FEEL_DROOP;
      }
      break;
    case ACT_SLEEP:
      shape = SHAPE_SLEEP;
      useBreath = false;
      eye = EYE_SLEEPY;
      feel = FEEL_DROOP;
      if (now < _snuggleUntil) mouth = MOUTH_SMILE;
      else if (now < _dreamTwitchUntil) feel = FEEL_WIDE;
      break;
    case ACT_WAKING:
      if (prog < 0.32f) {
        shape = SHAPE_TALL;
        useBreath = false;
        eye = EYE_HAPPY;
        mouth = MOUTH_YAWN;
        feel = FEEL_PERK;
      } else if (prog < 0.64f) {
        eye = EYE_SLEEPY;
        feel = FEEL_DEFAULT;
      } else {
        eye = EYE_OPEN;
        feel = FEEL_DEFAULT;
      }
      break;
    case ACT_REMEMBER:
      feel = FEEL_PERK;
      eye = EYE_OPEN;
      break;
    default:
      break;
  }

  if (useBreath) {
    if (_breath > 0.48f) shape = SHAPE_INHALE;
    else if (_breath < -0.48f) shape = SHAPE_EXHALE;
    else shape = SHAPE_REST;
  }

  // happy hop
  float hopY = 0.0f;
  if (_action == ACT_HAPPY && !_petting && _hopEndAt && now < _hopEndAt) {
    float t = (float)(now - _hopStartAt) / (float)(_hopEndAt - _hopStartAt);
    t = clampf(t, 0.0f, 1.0f);
    hopY = -(float)_hopHeight * sinf(kPi * t);
    if (hopY < -0.35f) p.tuck = 1.0f;
  }
  p.yOff = hopY;

  // exploring bob + look ahead
  if (_action == ACT_EXPLORE && _moveSpeed > 0.0f && absf(_targetX - _x) > 0.05f) {
    p.bob = 0.65f * sinf((float)now * 0.0085f + _seedPhase);
    p.gazeX = (float)_moveDir * 0.8f;
    p.gazeY = 0.12f;
  }

  if (feel == FEEL_DEFAULT && now < _twitchUntil) feel = FEEL_PERK;

  // blink overlay only when eyes are open
  if (eye == EYE_OPEN && now < _blinkEndAt) eye = EYE_BLINK;

  p.shape = shape;
  p.eye = eye;
  p.mouth = mouth;
  p.feel = feel;
}

void Engine::snapshot(Snapshot &s) const {
  memset(&s, 0, sizeof(s));
  s.nowMs = _now;
  s.ageMs = _now - _bootMs;
  s.asleep = (_action == ACT_SLEEP) ? 1 : 0;
  s.action = (uint8_t)_action;
  s.mood = _mood;
  s.energy = _energy;
  s.curiosity = _curiosity;
  s.intimacy = _intimacy;
  s.alert = _alert;
  float t = 0.0f;
  for (int i = 0; i < 3; i++) {
    if (_touchDown[i] && _touchStr[i] > t) t = _touchStr[i];
  }
  s.touch = t;
  s.sleepDepth = _sleepDepth;
  s.breath = _breath;
  s.tCuriosity = _tCuriosity;
  s.tShyness = _tShyness;
  s.tAffection = _tAffection;
  s.tEnergy = _tEnergy;
  s.touches = _touches;
  s.pets = _pets;
  s.startles = _startles;
  s.sleeps = _sleeps;
  s.sinceStimulusMs = _now - _sinceStimulusAt;
  s.sinceTouchMs = _now - _lastTouchEndAt;
  s.lastTouchSide = _lastTouchSide;
  s.episodeCount = _epCount;
  s.particleCount = _particleCount;
  Pose p;
  getPose(p);
  s.shape = (uint8_t)p.shape;
  s.eye = (uint8_t)p.eye;
}

const char *Engine::emotionWord() const {
  if (_action == ACT_SLEEP) return "sleeping";
  if (_action == ACT_WAKING) return "waking";
  if (_action == ACT_STARTLE) return "startled";
  if (_action == ACT_HAPPY) return _petting ? "content" : "happy";
  if (_action == ACT_SHY) return "shy";
  if (_action == ACT_YAWN) return "sleepy";
  if (_action == ACT_TIRED) return "tired";
  if (_action == ACT_INVITE) return "expectant";
  if (_action == ACT_REMEMBER) return "wistful";
  if (_alert > 0.45f) return "alert";
  if (_curiosity > 0.72f) return "curious";
  if (_energy < 0.40f) return "drowsy";
  if (_mood > 0.70f) return "content";
  return "calm";
}

}  // namespace depet
