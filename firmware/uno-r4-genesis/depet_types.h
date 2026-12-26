// DEPET portable core types — shared by Arduino firmware and host simulator.
#pragma once
#include <stdint.h>

namespace depet {

constexpr int kCols = 12;
constexpr int kRows = 8;
constexpr int kMaxParticles = 6;
constexpr int kMaxEpisodes = 8;
constexpr int kEventQueue = 16;

enum Action : uint8_t {
  ACT_IDLE = 0,
  ACT_LOOK,
  ACT_EXPLORE,
  ACT_INVITE,
  ACT_HAPPY,
  ACT_SHY,
  ACT_STARTLE,
  ACT_TIRED,
  ACT_YAWN,
  ACT_SLEEP,
  ACT_WAKING,
  ACT_REMEMBER,
  ACT_COUNT
};

enum ShapeId : uint8_t { SHAPE_EXHALE = 0, SHAPE_REST, SHAPE_INHALE, SHAPE_TALL, SHAPE_SLEEP, SHAPE_COUNT };
enum EyeMode : uint8_t { EYE_OPEN = 0, EYE_BLINK, EYE_HAPPY, EYE_SLEEPY, EYE_WIDE };
enum FeelMode : uint8_t { FEEL_DEFAULT = 0, FEEL_PERK, FEEL_WIDE, FEEL_DROOP };
enum MouthMode : uint8_t { MOUTH_NONE = 0, MOUTH_SMILE, MOUTH_YAWN };

enum OutKind : uint8_t {
  OUT_NONE = 0,
  OUT_ACTION,
  OUT_HAPPY,
  OUT_STARTLE,
  OUT_TOUCH_DOWN,
  OUT_TOUCH_UP,
  OUT_NOTICE,
  OUT_INVITE,
  OUT_ANSWERED,
  OUT_SHY,
  OUT_SNUGGLE,
  OUT_WAKE,
  OUT_SLEEP,
  OUT_DREAM,
  OUT_YAWN,
  OUT_REMEMBER,
  OUT_FORGET,
  OUT_WELCOME
};

enum EpisodeKind : uint8_t {
  EP_TOUCH = 0,
  EP_TOUCH_END,
  EP_KNOCK,
  EP_SHADOW,
  EP_BRIGHT,
  EP_MOTION,
  EP_NEAR,
  EP_STARTLE,
  EP_INVITE,
  EP_SLEEP
};

enum ParticleKind : uint8_t { FX_NONE = 0, FX_SPARK, FX_MOTE };

struct OutEvent {
  uint8_t kind;
  int8_t side;
  uint8_t strength;
};

struct Episode {
  uint32_t at;
  uint8_t kind;
  int8_t side;
  uint8_t strength;
};

struct Particle {
  float x, y;
  float vx, vy;
  uint16_t age, life;  // milliseconds
  uint8_t kind;
};

struct Pose {
  float x;            // horizontal centre in pixels (5.5 = middle)
  float yOff;         // vertical offset from hop / bounce (pixels, negative = up)
  float bob;          // extra smooth bob added before rounding
  int8_t jitterX;     // startle shake
  ShapeId shape;
  EyeMode eye;
  MouthMode mouth;
  FeelMode feel;
  float gazeX, gazeY; // -1..1
  float tuck;         // >.5 hides feet
  const Particle *particles;
  uint8_t particleCount;
};

struct Snapshot {
  uint32_t nowMs;
  uint32_t ageMs;
  uint8_t asleep;
  uint8_t action;
  uint8_t eye;
  uint8_t shape;
  float mood, energy, curiosity, intimacy, alert;
  float touch;
  float sleepDepth;
  float breath;
  float tCuriosity, tShyness, tAffection, tEnergy;
  uint32_t touches, pets, startles, sleeps;
  uint32_t sinceStimulusMs;
  uint32_t sinceTouchMs;
  int8_t lastTouchSide;
  uint8_t episodeCount;
  uint8_t particleCount;
};

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float absf(float v) { return v < 0.0f ? -v : v; }
inline int iround(float v) { return (int)(v >= 0.0f ? v + 0.5f : v - 0.5f); }
inline bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }
inline uint8_t quant(float v) { return (uint8_t)(clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

}  // namespace depet
