#ifndef MARIO_ITEM_H
#define MARIO_ITEM_H

#include <stdbool.h>

#include "mario_host.h"

#define MARIO_MASK_KEY "mario_mask.mask"

void MarioItem_Register(const SOHModApi* api);
// On the ground and out of the water.
bool MarioItem_CanWearMask(Player* player);
// The Mario Mask's model, at the current matrix.
void MarioItem_DrawMaskModel(PlayState* play);

#endif
