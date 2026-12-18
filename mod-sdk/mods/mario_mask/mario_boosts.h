#ifndef MARIO_BOOSTS_H
#define MARIO_BOOSTS_H

#include <stdbool.h>

#include "mario_host.h"

// Invincible for a while, hurting whatever Mario touches, for magic.
bool MarioBoosts_UseStar(PlayState* play, Player* player);
// A great leap from the ground; held jump then glides until Mario lands.
bool MarioBoosts_UseCape(PlayState* play, Player* player);
// Toggles seeing what the Lens of Truth shows, at its magic rate.
bool MarioBoosts_UseBoo(PlayState* play, Player* player);
// Stuns everything around a grounded Mario, for a Deku Nut.
bool MarioBoosts_UsePow(PlayState* play, Player* player);
void MarioBoosts_SetApi(const SOHModApi* api);
void MarioBoosts_Update(PlayState* play, Player* player);
void MarioBoosts_Reset(void);

#endif
