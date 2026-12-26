// DEPET 12x8 pixel creature renderer — portable, no Arduino dependency.
#pragma once
#include "depet_types.h"

namespace depet {

// Render the creature + particles into fb[row][col] (1 = LED on).
void renderFrame(const Pose &pose, uint8_t fb[kRows][kCols]);
// 16x16 variant for the external LED matrix (same Pose, higher resolution).
void renderFrame16(const Pose &pose, uint8_t fb[16][16]);

// Pack the 96 bits row-major: bit i (r*12+c) -> out[i/8] bit (i%8). 12 bytes.
void packFrame(const uint8_t fb[kRows][kCols], uint8_t out[12]);

const char *actionName(Action a);
const char *shapeName(ShapeId s);
const char *eyeName(EyeMode e);
const char *moodWord(const Snapshot &s);

}  // namespace depet
