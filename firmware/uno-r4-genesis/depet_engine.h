// DEPET non-blocking behaviour engine — portable, no Arduino dependency.
//
// Drives: mood, energy, curiosity, intimacy, alert, touch-load (habituation),
//         short-term episode memory, particles (sparkles / sleep motes).
// Actions: idle, look, explore, invite, happy, shy, startle, tired, yawn,
//          sleep, waking, remember.
#pragma once
#include "depet_types.h"

namespace depet {

class Engine {
 public:
  // Lifecycle
  void begin(uint32_t seed, uint32_t nowMs);
  void update(uint32_t nowMs);

  // ---- perception (real sensors or host injection) ----
  // source: 0 = LOVE pad / heart (centre), 1 = left pad, 2 = right pad
  void touchEvent(uint8_t source, bool down, float strength, uint32_t nowMs);
  // side: -1 left, 0 centre/unknown, +1 right
  void soundEvent(float strength, int8_t side, uint32_t nowMs);
  // normalised ambient light 0..1 (call periodically); detects shadows/bright
  void lightLevel(float level, uint32_t nowMs);
  void motionEvent(float strength, uint32_t nowMs);
  void distanceEvent(float cm, uint32_t nowMs);  // < 0 = no reading

  // ---- host / test commands ----
  void cmdPet(float strength, uint32_t nowMs, uint32_t holdMs = 800);
  void cmdTouch(uint8_t source, bool down, float strength, uint32_t nowMs);
  void cmdStartle(float strength, uint32_t nowMs);
  void cmdNap(uint32_t nowMs);
  void cmdWake(uint32_t nowMs);
  void cmdForget(uint32_t nowMs);
  void cmdRemember(int8_t side, float strength, uint32_t nowMs);
  void cmdLook(uint32_t nowMs);
  void cmdWelcome(uint32_t nowMs, uint8_t tier);
  void cmdMoodDelta(float delta);
  void cmdSetEnergy(float v);
  void cmdSetMood(float v);
  void cmdSetCuriosity(float v);
  void cmdSetIntimacy(float v);

  // ---- queries ----
  void snapshot(Snapshot &s) const;
  void getPose(Pose &p) const;
  bool popEvent(OutEvent &ev);
  const char *emotionWord() const;

  uint8_t episodeCount() const { return _epCount; }
  const Episode &episode(uint8_t i) const;  // 0 = newest
  uint8_t particleCount() const { return _particleCount; }
  const Particle &particle(uint8_t i) const { return _particles[i]; }

  // ---- soul persistence hooks ----
  float intimacy() const { return _intimacy; }
  float tCuriosity() const { return _tCuriosity; }
  float tShyness() const { return _tShyness; }
  float tAffection() const { return _tAffection; }
  float tEnergy() const { return _tEnergy; }
  uint16_t seed16() const { return _seed16; }
  void adoptSoul(uint16_t seed16, float intimacy, float tC, float tShy, float tAff, float tEn);

  // ---- habits (a life of its own: favourite side + nap corner) ----
  void setHabits(int8_t favSide, float napX);  // favSide: -1 left, 0 heart, +1 right, 99 none
  int8_t favSide() const { return _favSide; }
  float napX() const { return _napX; }
  float posX() const { return _x; }

  // diagnostics
  float breathPeriod() const;

 private:
  uint32_t nextRand();
  float rnd();
  float rndRange(float a, float b);

  void pushEvent(uint8_t kind, int8_t side, uint8_t strength);
  void remember(uint8_t kind, int8_t side, uint8_t strength);

  void enterAction(Action a);
  void advanceAction();
  void updateTouch(uint32_t now, float dt);

  void scheduleBlink();
  void pickIdleGaze();
  void pickLookGaze();
  uint8_t pickDream();
  void spawnSpark();
  void spawnMote();
  void startSimTouch(uint8_t src, float strength, uint32_t holdMs, uint32_t nowMs);

  // ---- time / rng ----
  bool _started;
  uint32_t _now;
  uint32_t _lastUpdate;
  uint32_t _bootMs;
  uint32_t _rngState;
  uint16_t _seed16;
  float _seedPhase;

  // ---- drives ----
  float _mood;
  float _energy;
  float _curiosity;
  float _intimacy;
  float _alert;
  float _touchLoad;
  float _sleepDepth;

  // ---- temperament ----
  float _tCuriosity, _tShyness, _tAffection, _tEnergy;

  // ---- action ----
  Action _action;
  uint32_t _actionStart, _actionEnd;
  bool _petting;
  bool _afterHappyRemember;
  bool _pendingRemember;
  int8_t _rememberSide;
  float _rememberStrength;
  bool _sleepNext;
  bool _shyHold;

  // ---- movement ----
  float _x, _targetX, _moveSpeed;
  int8_t _moveDir;
  int8_t _favSide;
  float _napX;

  // ---- touch ----
  bool _touchDown[3];
  float _touchStr[3];
  uint32_t _touchDownAt[3];
  bool _touchCommitted;
  uint32_t _petStartAt;
  uint32_t _lastTouchStartAt, _lastTouchEndAt;
  int8_t _lastTouchSide;
  uint8_t _tapCount;
  uint32_t _lastTapAt;
  bool _simTouchActive;
  uint8_t _simTouchSrc;
  float _simTouchStr;
  uint32_t _simTouchUntil;
  uint32_t _snuggleUntil;

  // ---- timers / micro motion ----
  uint32_t _sinceStimulusAt;
  uint32_t _nextBlinkAt, _blinkEndAt, _doubleBlinkAt;
  uint32_t _nextGazeAt;
  float _gazeTargetX, _gazeTargetY;
  float _sGazeX, _sGazeY;
  uint32_t _twitchUntil, _nextTwitchAt;
  float _breathPhase, _breath;
  uint32_t _hopStartAt, _hopEndAt, _nextHopAt;
  uint8_t _hopHeight;
  uint32_t _nextSparkAt, _nextMoteAt, _nextDreamAt, _dreamTwitchUntil;
  uint32_t _nextDreamNoteAt;
  uint8_t _dreamNotes;
  uint32_t _trembleUntil, _nextJitterAt;
  int8_t _jitterX;

  // ---- behaviour scheduling ----
  uint32_t _nextInviteAt;

  // ---- light sensing ----
  float _lightFast, _lightSlow;
  float _lightPeak;
  uint32_t _darkMs;
  uint32_t _lastLightCallAt;
  bool _lightSeen;

  // ---- distance sensing ----
  float _lastCm;
  uint32_t _closeSinceAt;

  // ---- particles ----
  Particle _particles[kMaxParticles];
  uint8_t _particleCount;

  // ---- memory ring ----
  Episode _episodes[kMaxEpisodes];
  uint8_t _epCount, _epHead;

  // ---- event ring ----
  OutEvent _events[kEventQueue];
  uint8_t _evHead, _evCount;

  // ---- counters ----
  uint32_t _touches, _pets, _startles, _sleeps;
};

}  // namespace depet
