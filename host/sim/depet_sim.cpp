// DEPET host-side simulator / behaviour test harness.
// Compiles the exact same engine + renderer as the firmware with a desktop C++ compiler.
//
// Build (Windows, zig c++ from pip):
//   zig c++ -std=c++17 -O2 -I ..\..\firmware\uno-r4-genesis depet_sim.cpp ^
//       ..\..\firmware\uno-r4-genesis\depet_engine.cpp ^
//       ..\..\firmware\uno-r4-genesis\depet_render.cpp -o depet_sim.exe
//
// Usage:
//   depet_sim.exe --scenario      scripted interaction test with ASCII frames
//   depet_sim.exe --auto 15       N minutes autonomous time-lapse + action histogram
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "depet_engine.h"
#include "depet_render.h"

using namespace depet;

static const char *outName(uint8_t k) {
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
    default: return "?";
  }
}

static const char *epName(uint8_t k) {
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

static void printAscii(const Engine &e, const char *label, uint32_t now) {
  Pose p;
  e.getPose(p);
  uint8_t fb[kRows][kCols];
  renderFrame(p, fb);
  Snapshot s;
  e.snapshot(s);
  std::printf("\n  [frame %s] t=%ums action=%s emotion=%s shape=%s eye=%s\n", label, (unsigned)now,
              actionName((Action)s.action), e.emotionWord(), shapeName((ShapeId)s.shape), eyeName((EyeMode)s.eye));
  std::printf("  +------------+\n");
  for (int r = 0; r < kRows; r++) {
    std::printf("  |");
    for (int c = 0; c < kCols; c++) std::printf("%c", fb[r][c] ? '#' : '.');
    std::printf("|\n");
  }
  std::printf("  +------------+\n");
}

static void printStateLine(const Engine &e, uint32_t t) {
  Snapshot s;
  e.snapshot(s);
  std::printf("t=%6.1fs act=%-8s emo=%-9s energy=%.2f mood=%.2f cur=%.2f int=%.2f alert=%.2f breath=%+.2f mem=%u fx=%u\n",
              (double)t / 1000.0, actionName((Action)s.action), e.emotionWord(), s.energy, s.mood, s.curiosity,
              s.intimacy, s.alert, s.breath, (unsigned)s.episodeCount, (unsigned)s.particleCount);
}

struct Logger {
  Engine *e;
  uint32_t t = 0;
  int lastAction = -1;
  bool verbose = true;
  int hist[ACT_COUNT] = {0};
  int evCount[OUT_WELCOME + 1] = {0};

  void drain() {
    OutEvent ev;
    while (e->popEvent(ev)) {
      evCount[ev.kind]++;
      if (ev.kind == OUT_ACTION) {
        hist[ev.side]++;
        if (verbose && ev.side != lastAction) {
          lastAction = ev.side;
          Snapshot s;
          e->snapshot(s);
          std::printf("  -> t=%6.1fs action=%-9s (%s) energy=%.2f mood=%.2f cur=%.2f int=%.2f\n", (double)t / 1000.0,
                      actionName((Action)ev.side), e->emotionWord(), s.energy, s.mood, s.curiosity, s.intimacy);
        }
      } else if (verbose && ev.kind != OUT_TOUCH_DOWN && ev.kind != OUT_TOUCH_UP) {
        std::printf("     t=%6.1fs event=%-11s side=%d strength=%.2f\n", (double)t / 1000.0, outName(ev.kind), ev.side,
                    ev.strength / 255.0);
      }
    }
  }
  void step(uint32_t ms) {
    uint32_t end = t + ms;
    while (t < end) {
      t += 20;
      e->update(t);
      drain();
    }
  }
};

static void scenario() {
  Engine eng;
  eng.begin(0x5EED1234u, 0);
  Logger lg;
  lg.e = &eng;

  std::printf("================ DEPET scenario (seed 0x5EED1234) ================\n");

  // 1) autonomous life for 60 s
  std::printf("\n[1] autonomous 60s\n");
  lg.verbose = false;
  for (int sec = 0; sec < 60; sec++) {
    lg.step(1000);
    if (sec % 10 == 0) {
      std::printf("  ");
      printStateLine(eng, lg.t);
    }
  }
  lg.verbose = true;
  printAscii(eng, "autonomous", lg.t);

  // 2) gentle pet hold 1.5 s
  std::printf("\n[2] gentle pet hold 1.5s @ t=%.1fs\n", (double)lg.t / 1000.0);
  eng.cmdPet(0.75f, lg.t, 1500);
  lg.drain();
  lg.step(900);
  printAscii(eng, "petting", lg.t);
  lg.step(700);  // release at ~1.5s, then afterglow + remember
  lg.step(500);
  printAscii(eng, "after release ~0.5s", lg.t);
  lg.step(2500);
  printStateLine(eng, lg.t);

  // 3) knock soft then hard
  lg.step(4000);
  std::printf("\n[3] soft knock @ t=%.1fs then hard knock\n", (double)lg.t / 1000.0);
  eng.soundEvent(0.35f, 0, lg.t);
  lg.drain();
  lg.step(1000);
  lg.step(2500);
  std::printf("  hard knock @ t=%.1fs\n", (double)lg.t / 1000.0);
  eng.soundEvent(0.85f, 0, lg.t);
  lg.drain();
  lg.step(150);
  printAscii(eng, "startle", lg.t);
  lg.step(2500);

  // 4) over-petting -> shy
  lg.step(4000);
  std::printf("\n[4] long hold 7s -> shy @ t=%.1fs\n", (double)lg.t / 1000.0);
  eng.cmdTouch(0, true, 0.7f, lg.t);
  lg.drain();
  lg.step(2500);
  lg.step(3200);  // crossed 5.2s hold -> shy
  printAscii(eng, "over-petted / shy", lg.t);
  eng.cmdTouch(0, false, 0.7f, lg.t);
  lg.drain();
  lg.step(2500);
  lg.step(2500);

  // 5) nap then natural wake
  std::printf("\n[5] nap -> sleep -> natural wake @ t=%.1fs\n", (double)lg.t / 1000.0);
  eng.cmdNap(lg.t);
  lg.drain();
  lg.step(400);
  printAscii(eng, "yawn", lg.t);
  lg.step(2600);
  printAscii(eng, "sleep", lg.t);
  lg.verbose = false;
  uint32_t sleepStart = lg.t;
  while (lg.t - sleepStart < 180000u) {
    lg.step(1000);
    Snapshot s;
    eng.snapshot(s);
    if (s.action != ACT_SLEEP && lg.t - sleepStart > 5000u) break;
  }
  lg.verbose = true;
  std::printf("  sleep lasted %.1fs (energy recovered)\n", (double)(lg.t - sleepStart) / 1000.0);
  printAscii(eng, "waking", lg.t);
  lg.step(4000);

  // 6) low energy -> natural yawn + sleep
  std::printf("\n[6] energy forced to 0.20 @ t=%.1fs\n", (double)lg.t / 1000.0);
  eng.cmdSetEnergy(0.20f);
  lg.step(9000);
  printStateLine(eng, lg.t);
  lg.step(2600);
  printStateLine(eng, lg.t);
  eng.cmdWake(lg.t);
  lg.drain();
  lg.step(3500);

  // 7) distance approach
  std::printf("\n[7] distance approach @ t=%.1fs\n", (double)lg.t / 1000.0);
  eng.distanceEvent(30.0f, lg.t);
  lg.step(300);
  eng.distanceEvent(20.0f, lg.t);
  lg.step(300);
  eng.distanceEvent(12.0f, lg.t);
  lg.drain();
  lg.step(150);
  for (int i = 0; i < 3; i++) {
    eng.distanceEvent(8.0f, lg.t);
    lg.step(300);
  }
  lg.step(2500);
  printStateLine(eng, lg.t);

  // 8) light: steady bright, then sudden shadow
  std::printf("\n[8] light: steady 0.9 then shadow @ t=%.1fs\n", (double)lg.t / 1000.0);
  for (int i = 0; i < 20; i++) {
    eng.lightLevel(0.9f, lg.t);
    lg.step(50);
  }
  eng.lightLevel(0.08f, lg.t);
  lg.drain();
  lg.step(200);
  printStateLine(eng, lg.t);
  lg.step(3000);

  std::printf("\n---- action histogram so far ----\n");
  for (int i = 0; i < ACT_COUNT; i++) {
    if (lg.hist[i]) std::printf("  %-9s %d\n", actionName((Action)i), lg.hist[i]);
  }
  printStateLine(eng, lg.t);
}

static void autoRun(int minutes) {
  Engine eng;
  eng.begin(0x00C0FFEEu, 0);
  Logger lg;
  lg.e = &eng;
  lg.verbose = false;
  const uint32_t total = (uint32_t)minutes * 60000u;
  uint32_t nextPrint = 0;
  uint32_t sleepEpisodes = 0;
  bool wasAsleep = false;
  while (lg.t < total) {
    lg.step(200);
    Snapshot s;
    eng.snapshot(s);
    if (s.asleep && !wasAsleep) sleepEpisodes++;
    wasAsleep = s.asleep;
    if (lg.t >= nextPrint) {
      nextPrint += 30000;
      std::printf("  ");
      printStateLine(eng, lg.t);
    }
  }
  std::printf("\n---- %d min autonomous summary (seed 0x00C0FFEE) ----\n", minutes);
  std::printf("sleep episodes: %u  invites: %d  happy: %d  remembers: %d  startles: %d  shy: %d\n",
              (unsigned)sleepEpisodes, lg.evCount[OUT_INVITE], lg.evCount[OUT_HAPPY], lg.evCount[OUT_REMEMBER],
              lg.evCount[OUT_STARTLE], lg.evCount[OUT_SHY]);
  for (int i = 0; i < ACT_COUNT; i++) {
    if (lg.hist[i]) std::printf("  %-9s %d\n", actionName((Action)i), lg.hist[i]);
  }
}

int main(int argc, char **argv) {
  if (argc >= 2 && std::strcmp(argv[1], "--auto") == 0) {
    int mins = (argc >= 3) ? std::atoi(argv[2]) : 10;
    autoRun(mins);
  } else if (argc >= 2 && std::strcmp(argv[1], "--frames") == 0) {
    // dump one frame per action for quick visual check
    Engine eng;
    eng.begin(0x5EED1234u, 0);
    const char *names[] = {"idle", "blink", "look", "invite", "happy", "shy", "startle", "tired", "yawn", "sleep", "waking", "remember"};
    (void)names;
    printAscii(eng, "initial", 0);
  } else {
    scenario();
  }
  return 0;
}
