// Link's limbs as Player_Draw would place them, read without drawing him: the takeover skips Player_Draw.
#ifndef RAYMAN_LINK_SKELETON_H
#define RAYMAN_LINK_SKELETON_H

#include "rayman_anim.h"

// Indexed by PLAYER_LIMB_*. Each is in Rayman 2 space (metres, Z up, facing -Y) around Link's feet and facing, with
// its rotation stripped of scale.
typedef struct RaymanLinkLimbs {
    RaymanMatrix limb[PLAYER_LIMB_MAX];
} RaymanLinkLimbs;

// Link this frame, from the joint table his action func just animated, his legs planted on the floor as Player_Draw
// plants them.
bool RaymanLinkSkeleton_GetCurrent(PlayState* play, Player* player, RaymanLinkLimbs* limbs);
// Link standing at rest (frame 0 of his idle) in his current body.
bool RaymanLinkSkeleton_GetRest(Player* player, RaymanLinkLimbs* limbs);
// The appearance word Link's animation carries: eyes in the low nibble, mouth in the next, hands in the high byte.
uint16_t RaymanLinkSkeleton_GetAppearance(const Player* player);

#endif
