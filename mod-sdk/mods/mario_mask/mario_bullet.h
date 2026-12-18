#ifndef MARIO_BULLET_H
#define MARIO_BULLET_H

#include <stdbool.h>

#include "mario_host.h"

// The game's own bombchu, from the bombchu bag, looking like a Bullet Bill.
bool MarioBullet_Launch(PlayState* play, Player* player);

#endif
