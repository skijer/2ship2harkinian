// Link's own items from Rayman's C buttons, every one human Link can use: a press hands the frame to Link's action
// func, which uses the item with his own logic and animations while Rayman's parts follow his limbs. When Link is
// done, or Rayman's A or B puts the item away, Rayman moves himself again. An item the game itself disables stays
// dimmed and silent, as for Link; transformation masks stay the emblem's way out of Rayman.
#ifndef RAYMAN_ITEMS_H
#define RAYMAN_ITEMS_H

#include "rayman_anim.h"

void RaymanItems_Register(const SOHModApi* api);
// Assumes the form's filter has already taken every C button from Link; gives back what the item needs.
void RaymanItems_RouteButtons(Player* player, Input* input);
// Decided in the input filter, before the form's update runs this frame.
bool RaymanItems_IsLinkUsingItem(void);
// The takeover freezes Link's action func; while he uses an item it runs as it does for Link. Assumes the host's
// VB_EXECUTE_PLAYER_ACTION_FUNC hook has already decided `should`.
void RaymanItems_ResolveActionFunc(bool* should);
bool RaymanItems_IsGameIconShown(uint8_t button);
const RaymanPose* RaymanItems_ChooseDrawnPose(const Player* player, const RaymanPose* pose);

#endif
