#ifndef MARIO_CONTROLS_H
#define MARIO_CONTROLS_H

#include <stdint.h>

#include "mario_host.h"

typedef enum MarioAction {
    MARIO_ACTION_JUMP,
    MARIO_ACTION_PUNCH,
    MARIO_ACTION_INTERACT,
    MARIO_ACTION_CROUCH,
    MARIO_ACTION_TARGET,
    MARIO_ACTION_FIRST_PERSON,
    MARIO_ACTION_COUNT
} MarioAction;

typedef struct MarioBindings {
    uint32_t buttons[MARIO_ACTION_COUNT];
} MarioBindings;

void MarioControls_ReadBindings(MarioBindings* bindings);
// The modifier button that swaps Link and Mario, or 0 when the game has none to give.
uint32_t MarioControls_GetTransformButton(void);
void MarioControls_RegisterMenu(const SOHModApi* api);

#endif
