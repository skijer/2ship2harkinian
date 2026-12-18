#ifndef MARIO_BOBOMB_H
#define MARIO_BOBOMB_H

#include <stdbool.h>

#include "mario_host.h"

// The game's own bomb, from the bomb bag, looking like a Bob-omb.
bool MarioBobomb_Place(PlayState* play, Player* player);
// The same for a powder keg.
bool MarioBobomb_PlaceKing(PlayState* play, Player* player);
// Standing on the current matrix's origin; false without the ROM.
bool MarioBobomb_DrawModel(PlayState* play, float scale);

#endif
