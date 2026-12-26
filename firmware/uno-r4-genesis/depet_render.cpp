// DEPET 12x8 pixel creature renderer.
//
// The creature is a small glowing "hotaru" (firefly spirit):
//   body  : a rounded blob that breathes between three silhouettes
//   eyes  : negative-space sockets (2x2) that blink, squint or widen
//   feelers: two 2-pixel antennae with four postures
//   feet  : two nubs that tuck during hops
#include "depet_render.h"

#include <string.h>

namespace depet {
namespace {

// Row bitmasks (bit c = column c, 12 columns). Default centre is col 5.5.
// SHAPE_EXHALE : rows 2..6, widths 4, 8, 8, 8, 4
const uint16_t kExhale[kRows] = {0, 0, 0x0F0, 0x3FC, 0x3FC, 0x3FC, 0x0F0, 0};
// SHAPE_REST   : rows 2..6, widths 6, 8, 10, 8, 6
const uint16_t kRest[kRows] = {0, 0, 0x1F8, 0x3FC, 0x7FE, 0x3FC, 0x1F8, 0};
// SHAPE_INHALE : rows 2..6, widths 8, 10, 10, 10, 8
const uint16_t kInhale[kRows] = {0, 0, 0x3FC, 0x7FE, 0x7FE, 0x7FE, 0x3FC, 0};
// SHAPE_TALL   : rows 1..6, widths 2, 6, 8, 10, 8, 6 (yawn / waking stretch)
const uint16_t kTall[kRows] = {0, 0x060, 0x1F8, 0x3FC, 0x7FE, 0x3FC, 0x1F8, 0};
// SHAPE_SLEEP  : rows 3..7, widths 6, 8, 10, 8, 6 (curled at the bottom)
const uint16_t kSleep[kRows] = {0, 0, 0, 0x1F8, 0x3FC, 0x7FE, 0x3FC, 0x1F8};

inline void setPx(uint8_t fb[kRows][kCols], int r, int c, uint8_t v) {
  if (r >= 0 && r < kRows && c >= 0 && c < kCols) fb[r][c] = v;
}

inline void clearRect(uint8_t fb[kRows][kCols], int r, int c, int h, int w) {
  for (int rr = r; rr < r + h; rr++)
    for (int cc = c; cc < c + w; cc++) setPx(fb, rr, cc, 0);
}

const uint16_t *shapeRows(ShapeId s) {
  switch (s) {
    case SHAPE_EXHALE: return kExhale;
    case SHAPE_INHALE: return kInhale;
    case SHAPE_TALL: return kTall;
    case SHAPE_SLEEP: return kSleep;
    case SHAPE_REST:
    default: return kRest;
  }
}

}  // namespace

void renderFrame(const Pose &p, uint8_t fb[kRows][kCols]) {
  memset(fb, 0, (size_t)kRows * kCols);

  int dx = iround(p.x - 5.5f) + (int)p.jitterX;
  if (dx < -3) dx = -3;
  if (dx > 3) dx = 3;
  int dy = iround(p.yOff + p.bob);

  // ---- body silhouette (shifted copy of the row masks)
  const uint16_t *rows = shapeRows(p.shape);
  for (int r = 0; r < kRows; r++) {
    uint16_t m = rows[r];
    if (!m) continue;
    int rr = r + dy;
    if (rr < 0 || rr >= kRows) continue;
    if (dx >= 0) m = (uint16_t)((m << dx) & 0x0FFF);
    else m = (uint16_t)(m >> (-dx));
    for (int c = 0; c < kCols; c++)
      if (m & (1u << c)) fb[rr][c] = 1;
  }

  const int cxI = 6 + dx;  // integer centre column for default x = 5.5

  // ---- feet (skipped while sleeping or tucked in a hop)
  if (p.shape != SHAPE_SLEEP && p.tuck < 0.5f) {
    int fr = 7 + dy;
    setPx(fb, fr, cxI - 2, 1);
    setPx(fb, fr, cxI + 1, 1);
  }

  // ---- antennae (two 2-pixel feelers above the head)
  {
    const int anchor = ((p.shape == SHAPE_SLEEP) ? 3 : 2) + dy;
    const int axL = cxI - 2;
    const int axR = cxI + 1;
    switch (p.feel) {
      case FEEL_PERK:
        setPx(fb, anchor - 1, axL, 1);
        setPx(fb, anchor - 2, axL, 1);
        setPx(fb, anchor - 1, axR, 1);
        setPx(fb, anchor - 2, axR, 1);
        break;
      case FEEL_WIDE:
        setPx(fb, anchor - 1, axL - 1, 1);
        setPx(fb, anchor - 2, axL - 2, 1);
        setPx(fb, anchor - 1, axR + 1, 1);
        setPx(fb, anchor - 2, axR + 2, 1);
        break;
      case FEEL_DROOP:
        setPx(fb, anchor - 1, axL - 1, 1);
        setPx(fb, anchor - 1, axL - 2, 1);
        setPx(fb, anchor - 1, axR + 1, 1);
        setPx(fb, anchor - 1, axR + 2, 1);
        break;
      case FEEL_DEFAULT:
      default:
        setPx(fb, anchor - 1, axL, 1);
        setPx(fb, anchor - 2, axL - 1, 1);
        setPx(fb, anchor - 1, axR, 1);
        setPx(fb, anchor - 2, axR + 1, 1);
        break;
    }
  }

  // ---- face : negative-space eye sockets
  {
    const int eyeTop = 4 + dy + ((p.shape == SHAPE_SLEEP) ? 1 : 0);
    const int eyes[2] = {cxI - 3, cxI + 1};
    switch (p.eye) {
      case EYE_OPEN:
        for (int e = 0; e < 2; e++) {
          const int c0 = eyes[e];
          clearRect(fb, eyeTop, c0, 2, 2);
          if (absf(p.gazeX) > 0.2f || absf(p.gazeY) > 0.2f) {
            const int pc = c0 + (p.gazeX > 0.2f ? 1 : 0);
            const int pr = eyeTop + (p.gazeY > 0.2f ? 1 : 0);
            setPx(fb, pr, pc, 1);
          }
        }
        break;
      case EYE_BLINK:
      case EYE_SLEEPY:
        for (int e = 0; e < 2; e++) clearRect(fb, eyeTop + 1, eyes[e], 1, 2);
        break;
      case EYE_HAPPY:
        for (int e = 0; e < 2; e++) clearRect(fb, eyeTop, eyes[e], 1, 2);
        break;
      case EYE_WIDE:
        for (int e = 0; e < 2; e++) clearRect(fb, eyeTop - 1, eyes[e], 3, 2);
        break;
      default:
        break;
    }

    // ---- mouth (optional)
    if (p.mouth == MOUTH_SMILE) {
      clearRect(fb, eyeTop + 2, cxI - 1, 1, 2);
    } else if (p.mouth == MOUTH_YAWN) {
      clearRect(fb, eyeTop + 1, cxI - 1, 2, 2);
    }
  }

  // ---- particles (sparkles / drifting sleep motes)
  for (uint8_t i = 0; i < p.particleCount && i < kMaxParticles; i++) {
    const Particle &pt = p.particles[i];
    int r = iround(pt.y);
    int c = iround(pt.x);
    if (pt.kind == FX_SPARK) {
      setPx(fb, r, c, 1);
      if (pt.age > pt.life / 5 && pt.age < (pt.life * 4) / 5) {
        setPx(fb, r - 1, c, 1);
        setPx(fb, r + 1, c, 1);
        setPx(fb, r, c - 1, 1);
        setPx(fb, r, c + 1, 1);
      }
    } else if (pt.kind == FX_MOTE) {
      if ((pt.age / 90) % 4 != 3) setPx(fb, r, c, 1);  // gentle twinkle
    }
  }
}

// ============================================================================
// 16x16 renderer for the external LED matrix (two HT16K33 chips)
// ============================================================================
namespace {

struct Shape16Def {
  uint8_t top;
  uint8_t n;
  uint8_t w[12];
  uint8_t anchor;
};

const Shape16Def kShape16[SHAPE_COUNT] = {
    /* SHAPE_EXHALE */ {5, 9, {4, 8, 10, 10, 10, 10, 10, 8, 4}, 5},
    /* SHAPE_REST   */ {4, 10, {6, 8, 10, 12, 14, 14, 12, 10, 8, 6}, 4},
    /* SHAPE_INHALE */ {3, 11, {4, 8, 10, 12, 14, 14, 14, 14, 12, 10, 8}, 3},
    /* SHAPE_TALL   */ {2, 12, {2, 4, 8, 10, 12, 14, 14, 12, 10, 8, 6, 4}, 4},
    /* SHAPE_SLEEP  */ {6, 10, {6, 8, 10, 12, 14, 14, 12, 10, 8, 6}, 6},
};

inline void setPx16(uint8_t fb[16][16], int r, int c, uint8_t v) {
  if (r >= 0 && r < 16 && c >= 0 && c < 16) fb[r][c] = v;
}

inline void clearRect16(uint8_t fb[16][16], int r, int c, int h, int w) {
  for (int rr = r; rr < r + h; rr++)
    for (int cc = c; cc < c + w; cc++) setPx16(fb, rr, cc, 0);
}

}  // namespace

void renderFrame16(const Pose &p, uint8_t fb[16][16]) {
  memset(fb, 0, (size_t)16 * 16);
  int dx = iround((p.x - 5.5f) * 1.5f) + (int)p.jitterX;
  if (dx < -3) dx = -3;
  if (dx > 3) dx = 3;
  const int dy = iround(p.yOff * 1.5f + p.bob * 2.0f);
  const ShapeId sid = (p.shape < SHAPE_COUNT) ? p.shape : SHAPE_REST;
  const Shape16Def &sh = kShape16[sid];
  const int cxI = 8 + dx;

  for (int i = 0; i < sh.n; i++) {
    const int r = sh.top + i + dy;
    if (r < 0 || r >= 16) continue;
    const int w = sh.w[i];
    const int c0 = 8 - w / 2 + dx;
    for (int c = c0; c < c0 + w; c++) {
      if (c >= 0 && c < 16) fb[r][c] = 1;
    }
  }

  if (sid != SHAPE_SLEEP && p.tuck < 0.5f) {
    const int fr = 14 + dy;
    for (int k = 0; k < 2; k++) {
      setPx16(fb, fr, cxI - 3 + k, 1);
      setPx16(fb, fr, cxI + 1 + k, 1);
    }
  }

  {
    const int ay = sh.anchor + dy;
    const int l = cxI - 3;
    const int r = cxI + 2;
    switch (p.feel) {
      case FEEL_PERK:
        setPx16(fb, ay - 1, l, 1); setPx16(fb, ay - 2, l, 1); setPx16(fb, ay - 3, l, 1);
        setPx16(fb, ay - 1, r, 1); setPx16(fb, ay - 2, r, 1); setPx16(fb, ay - 3, r, 1);
        break;
      case FEEL_WIDE:
        setPx16(fb, ay - 1, l - 1, 1); setPx16(fb, ay - 2, l - 2, 1); setPx16(fb, ay - 3, l - 3, 1);
        setPx16(fb, ay - 1, r + 1, 1); setPx16(fb, ay - 2, r + 2, 1); setPx16(fb, ay - 3, r + 3, 1);
        break;
      case FEEL_DROOP:
        setPx16(fb, ay - 1, l - 1, 1); setPx16(fb, ay - 1, l - 2, 1); setPx16(fb, ay - 1, l - 3, 1);
        setPx16(fb, ay - 1, r + 1, 1); setPx16(fb, ay - 1, r + 2, 1); setPx16(fb, ay - 1, r + 3, 1);
        break;
      case FEEL_DEFAULT:
      default:
        setPx16(fb, ay - 1, l, 1); setPx16(fb, ay - 2, l - 1, 1); setPx16(fb, ay - 3, l - 2, 1);
        setPx16(fb, ay - 1, r, 1); setPx16(fb, ay - 2, r + 1, 1); setPx16(fb, ay - 3, r + 2, 1);
        break;
    }
  }

  {
    const int eyeTop = 8 + dy + ((sid == SHAPE_SLEEP) ? 2 : 0);
    const int eyes[2] = {cxI - 4, cxI + 1};
    switch (p.eye) {
      case EYE_OPEN: {
        const int gx = (p.gazeX > 0.2f) ? 1 : ((p.gazeX < -0.2f) ? -1 : 0);
        const int gy = (p.gazeY > 0.2f) ? 1 : ((p.gazeY < -0.2f) ? -1 : 0);
        for (int e = 0; e < 2; e++) {
          const int c0 = eyes[e];
          clearRect16(fb, eyeTop, c0, 3, 3);
          setPx16(fb, eyeTop + 1 + gy, c0 + 1 + gx, 1);
        }
        break;
      }
      case EYE_BLINK:
      case EYE_SLEEPY:
        for (int e = 0; e < 2; e++) clearRect16(fb, eyeTop + 2, eyes[e], 1, 3);
        break;
      case EYE_HAPPY:
        for (int e = 0; e < 2; e++) clearRect16(fb, eyeTop, eyes[e], 1, 3);
        break;
      case EYE_WIDE:
        for (int e = 0; e < 2; e++) clearRect16(fb, eyeTop - 1, eyes[e], 4, 3);
        break;
      default:
        break;
    }
    if (p.mouth == MOUTH_SMILE) {
      clearRect16(fb, eyeTop + 3, cxI - 1, 1, 2);
    } else if (p.mouth == MOUTH_YAWN) {
      clearRect16(fb, eyeTop + 3, cxI - 1, 2, 2);
    }
  }

  for (uint8_t i = 0; i < p.particleCount && i < kMaxParticles; i++) {
    const Particle &pt = p.particles[i];
    const int r = iround(pt.y * 2.0f);
    const int c = iround(pt.x * (16.0f / 12.0f));
    if (pt.kind == FX_SPARK) {
      setPx16(fb, r, c, 1);
      if (pt.age > pt.life / 5 && pt.age < (pt.life * 4) / 5) {
        setPx16(fb, r - 1, c, 1);
        setPx16(fb, r + 1, c, 1);
        setPx16(fb, r, c - 1, 1);
        setPx16(fb, r, c + 1, 1);
      }
    } else if (pt.kind == FX_MOTE) {
      if ((pt.age / 90) % 4 != 3) setPx16(fb, r, c, 1);
    }
  }
}

void packFrame(const uint8_t fb[kRows][kCols], uint8_t out[12]) {
  memset(out, 0, 12);
  for (int r = 0; r < kRows; r++) {
    for (int c = 0; c < kCols; c++) {
      if (!fb[r][c]) continue;
      const int i = r * kCols + c;
      out[i >> 3] |= (uint8_t)(1u << (i & 7));
    }
  }
}

const char *actionName(Action a) {
  switch (a) {
    case ACT_IDLE: return "idle";
    case ACT_LOOK: return "look";
    case ACT_EXPLORE: return "explore";
    case ACT_INVITE: return "invite";
    case ACT_HAPPY: return "happy";
    case ACT_SHY: return "shy";
    case ACT_STARTLE: return "startle";
    case ACT_TIRED: return "tired";
    case ACT_YAWN: return "yawn";
    case ACT_SLEEP: return "sleep";
    case ACT_WAKING: return "waking";
    case ACT_REMEMBER: return "remember";
    default: return "?";
  }
}

const char *shapeName(ShapeId s) {
  switch (s) {
    case SHAPE_EXHALE: return "exhale";
    case SHAPE_REST: return "rest";
    case SHAPE_INHALE: return "inhale";
    case SHAPE_TALL: return "tall";
    case SHAPE_SLEEP: return "sleep";
    default: return "?";
  }
}

const char *eyeName(EyeMode e) {
  switch (e) {
    case EYE_OPEN: return "open";
    case EYE_BLINK: return "blink";
    case EYE_HAPPY: return "happy";
    case EYE_SLEEPY: return "sleepy";
    case EYE_WIDE: return "wide";
    default: return "?";
  }
}

const char *moodWord(const Snapshot &s) {
  if (s.asleep) return "sleeping";
  switch ((Action)s.action) {
    case ACT_WAKING: return "waking";
    case ACT_STARTLE: return "startled";
    case ACT_HAPPY: return "happy";
    case ACT_SHY: return "shy";
    case ACT_YAWN: return "sleepy";
    case ACT_TIRED: return "tired";
    case ACT_INVITE: return "expectant";
    case ACT_REMEMBER: return "wistful";
    default: break;
  }
  if (s.alert > 0.45f) return "alert";
  if (s.curiosity > 0.72f) return "curious";
  if (s.energy < 0.40f) return "drowsy";
  if (s.mood > 0.70f) return "content";
  return "calm";
}

}  // namespace depet
