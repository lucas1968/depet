// DEPET EEPROM soul record layout (11 bytes at address 0).
#pragma once
#include <stdint.h>

struct SoulRecord {
  bool valid = false;
  uint8_t bond = 31;
  uint8_t tC = 153;
  uint8_t tShy = 102;
  uint8_t tAff = 166;
  uint8_t tEn = 153;
  uint16_t seed16 = 0;
};

struct JEntry {
  uint32_t atSec;
  uint8_t kind;
  int8_t side;
  uint8_t strength;
};

struct RhythmMemory {
  uint8_t len;
  uint16_t iv[4];
  uint8_t fam;
};
