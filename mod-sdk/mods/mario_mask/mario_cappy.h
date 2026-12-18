#ifndef MARIO_CAPPY_H
#define MARIO_CAPPY_H

#include <stdbool.h>

#include "mario_host.h"

// SM64 draws its loose cap at a quarter, in a world four times the game's.
#define MARIO_CAP_SCALE (0.25f / MARIO_WORLD_SCALE)

// The thrown cap hits what arrows and the Zora boomerangs hit, hovers, comes back, and launches a
// Mario who touches it. One is out at a time.
bool MarioCappy_Throw(PlayState* play, Player* player);
void MarioCappy_Update(PlayState* play, Player* player);
void MarioCappy_Draw(PlayState* play);
void MarioCappy_Reset(void);

#endif
