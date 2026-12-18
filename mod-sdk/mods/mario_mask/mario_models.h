#ifndef MARIO_MODELS_H
#define MARIO_MODELS_H

#include <stdbool.h>

#include "mario_host.h"

typedef enum MarioModel {
    MARIO_MODEL_WING_CAP_BOX,
    MARIO_MODEL_METAL_CAP_BOX,
    MARIO_MODEL_VANISH_CAP_BOX,
    MARIO_MODEL_CAP,
    MARIO_MODEL_SHELL,
    MARIO_MODEL_BOBOMB_BODY,
    MARIO_MODEL_BOBOMB_EYES,
    MARIO_MODEL_BOBOMB_RIGHT_FOOT,
    MARIO_MODEL_BOBOMB_LEFT_FOOT,
    MARIO_MODEL_BOBOMB_LID,
    MARIO_MODEL_BULLET,
    MARIO_MODEL_COUNT
} MarioModel;

// A model of the player's SM64 ROM at the current matrix, in SM64 units; false without the ROM.
bool MarioModels_Draw(PlayState* play, MarioModel model);
// The same, centred and as large as a native get-item.
bool MarioModels_DrawGetItem(PlayState* play, MarioModel model);

#endif
