#include "game/compatibility/tablemotion.h"

using namespace TableMotion;

static_assert(supported("TTT") && supported("ENEMYTTT") && supported("CUPGAME"));
static_assert(!supported("OTHER"));
static_assert(allowed("TTT", "R_PLACE_X_0"));
static_assert(allowed("ENEMYTTT", "R_PLACE_O_8"));
static_assert(allowed("ENEMYTTT", "R_PLACE_O_4_RESTART"));
static_assert(allowed("TTT", "R_RESTARTALLPOSITION"));
static_assert(allowed("CUPGAME", "R_CUPGAME_RANDOM_01"));
static_assert(allowed("CUPGAME", "R_CUPGAME_RANDOM_02_CHECK_01"));
static_assert(!allowed("TTT", "R_PLACE_O_0"));
static_assert(!allowed("ENEMYTTT", "R_PLACE_X_4"));
static_assert(!allowed("TTT", "R_PLACE_X_9"));
static_assert(!allowed("TTT", "R_PLACE_X_"));
static_assert(!allowed("TTT", "R_PLACE_X_4_OTHER"));
static_assert(!allowed("CUPGAME", "R_PLACE_X_4"));
static_assert(!allowed("OTHER", "S_S1"));
static_assert(allowed("CUPGAME", "S_S1"));
static_assert(allowed("CUPGAME", "R_CUPGAME_RANDOM_16_CHECK_03"));
static_assert(!allowed("CUPGAME", "R_CUPGAME_RANDOM_"));
static_assert(!allowed("CUPGAME", "R_CUPGAME_RANDOM_00"));
static_assert(!allowed("CUPGAME", "R_CUPGAME_RANDOM_17"));
static_assert(!allowed("CUPGAME", "R_CUPGAME_RANDOM_01_CHECK_04"));
static_assert(!allowed("CUPGAME", "R_CUPGAME_RANDOM_0X"));

int main() {
  return 0;
  }
