#ifndef MARIO_SHARED_SLOTS_H
#define MARIO_SHARED_SLOTS_H

#include "mario_host.h"

// The ocarina and the bottles on the Mario page; equipping one puts Link's own item on the button.
void MarioSharedSlots_Register(const SOHModApi* api);
void MarioSharedSlots_Update(PlayState* play);

#endif
