#ifndef MARIO_POWERS_H
#define MARIO_POWERS_H

#include <stdbool.h>

#include "mario_host.h"

#define MARIO_WING_CAP_KEY "mario_mask.wing_cap"
#define MARIO_METAL_CAP_KEY "mario_mask.metal_cap"
#define MARIO_VANISH_CAP_KEY "mario_mask.vanish_cap"
#define MARIO_CAPPY_KEY "mario_mask.cappy"
#define MARIO_FIRE_FLOWER_KEY "mario_mask.fire_flower"
#define MARIO_ICE_FLOWER_KEY "mario_mask.ice_flower"
#define MARIO_GOLD_FLOWER_KEY "mario_mask.gold_flower"
#define MARIO_BOBOMB_KEY "mario_mask.bobomb"
#define MARIO_SHELL_KEY "mario_mask.shell"
#define MARIO_HAMMER_KEY "mario_mask.hammer"
#define MARIO_POW_KEY "mario_mask.pow"
#define MARIO_BULLET_KEY "mario_mask.bullet"
#define MARIO_KING_KEY "mario_mask.king_bobomb"
#define MARIO_CAMERA_KEY "mario_mask.camera"
#define MARIO_BOO_KEY "mario_mask.boo"
#define MARIO_CAPE_KEY "mario_mask.cape"
#define MARIO_STAR_KEY "mario_mask.star"
#define MARIO_PUNCH_KEY "mario_mask.punch"
#define MARIO_CROUCH_KEY "mario_mask.crouch"

// The items on Mario's buttons and the punch and crouch abilities, each an item of its own.
void MarioPowers_Register(const SOHModApi* api);
// Whatever the seed does not shuffle comes with the mask, except what is linked to Link's items.
void MarioPowers_GrantWithMask(void);
bool MarioPowers_CanPunch(void);
bool MarioPowers_CanCrouch(void);
// Uses the Mario item `itemKey` names; false when it names none or Mario cannot use it now.
bool MarioPowers_Use(PlayState* play, Player* player, const char* itemKey);

#endif
