#ifndef MARIO_NATIVE_ITEMS_H
#define MARIO_NATIVE_ITEMS_H

#include <stdbool.h>

#include "mario_host.h"

// The ocarina and the bottles, which Mario uses as Link does.
void MarioNativeItems_Register(const SOHModApi* api);
bool MarioNativeItems_Use(PlayState* play, Player* player, uint8_t itemButton);
// The pictograph box, which the Lakitu Camera stands for.
bool MarioNativeItems_TakePicture(PlayState* play, Player* player);
// While Link's body plays out an action the game does not count as its own.
bool MarioNativeItems_IsBusy(Player* player);

#endif
