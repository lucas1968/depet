// DEPET generative ambient composer (portable, no Arduino dependency).
//
// A small non-repeating ambient generator driven by the creature's state:
//   - scale / register / density follow action + drives (calm, curious, happy, tired, sleep)
//   - random walk on pentatonic scales with occasional long drones and long silences
//   - short interaction motifs queued from engine events (happy arpeggio, invite question, ...)
#pragma once
#include <stdint.h>

#include "depet_types.h"

namespace depet {

struct Note {
  uint16_t freq;   // Hz, 0 = rest
  uint16_t durMs;
  uint16_t gapMs;
};

class AudioEngine {
 public:
  void begin(uint32_t seed, uint32_t nowMs);
  // Returns true and fills `n` when a new note should start now.
  bool next(uint32_t nowMs, const Snapshot &s, Note &n);
  // Queue an interaction motif from an engine OutKind.
  void onEvent(uint8_t outKind, uint32_t nowMs);
  // Queue a knock-rhythm echo: len intervals -> len+1 taps of `freq`, starting after startDelayMs.
  void queueRhythm(const uint16_t *intervalsMs, uint8_t len, uint16_t freq, uint32_t startDelayMs, uint32_t nowMs);
  uint8_t pending() const { return (uint8_t)(_motifLen - _motifPos); }

 private:
  uint32_t nextRand();
  uint32_t rndRange(uint32_t a, uint32_t b);
  void queue(const Note *notes, uint8_t len, uint32_t nowMs);

  uint32_t _rng = 1;
  uint32_t _nextNoteAt = 0;
  uint16_t _lastFreq = 0;
  uint8_t _deg = 4;
  Note _motif[6];
  uint8_t _motifLen = 0;
  uint8_t _motifPos = 0;
};

}  // namespace depet
