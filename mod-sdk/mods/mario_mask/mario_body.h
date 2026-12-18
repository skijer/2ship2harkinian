#ifndef MARIO_BODY_H
#define MARIO_BODY_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"

struct SM64MarioState;

void MarioBody_Register(const SOHModApi* api);
void MarioBody_Enter(PlayState* play, Player* player);
void MarioBody_Exit(PlayState* play, Player* player);
void MarioBody_Update(PlayState* play, Player* player);
void MarioBody_Draw(PlayState* play, Player* player);
// SM64's cap pickup: `ticks` at its 30 Hz, with the cap music.
void MarioBody_PutOnCap(uint32_t capFlag, uint16_t ticks);
// False while the game drives Link and Mario only stands in for him.
bool MarioBody_IsDriven(void);
bool MarioBody_IsAirborne(void);
// The SM64 action, for items that take Mario over.
uint32_t MarioBody_GetAction(void);
void MarioBody_SetAction(uint32_t action);
void MarioBody_WearCap(bool isWorn);
const struct SM64MarioState* MarioBody_GetState(void);
// In SM64 units per tick.
void MarioBody_SetVelocity(Vec3f velocity);
// Where a held prop goes; false without a Mario.
bool MarioBody_GetHand(Vec3f* outHand);
// SM64's bounce off the top of an enemy; false when Mario does not land on it.
bool MarioBody_BounceOn(Vec3f position, float height);
// A small Mario for get-item models, looping SM64 `animation` with `capFlags` at the current matrix.
void MarioBody_DrawFigure(PlayState* play, int32_t animation, uint32_t capFlags);

#endif
