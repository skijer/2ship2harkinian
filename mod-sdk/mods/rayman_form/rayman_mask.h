// Link's mask worn on Rayman's head: Player_Draw puts it on Link's head, which Rayman's draw hides, so the head's
// matrix is swapped for one fitted to Rayman's head right before the game draws the mask (ears, tears, sparkles and
// all). The Bunny Hood speeds his run as it speeds Link's.
#ifndef RAYMAN_MASK_H
#define RAYMAN_MASK_H

#include "rayman_anim.h"

void RaymanMask_Register(const SOHModApi* api);
bool RaymanMask_IsWorn(const Player* player);
// Call from Rayman's draw with the pose drawn this frame, before Link's own draw; a pose without his head (first
// person) shows no mask.
void RaymanMask_Place(const Player* player, const RaymanPose* pose, Vec3f position, int16_t yaw);
float RaymanMask_GetRunFactor(const Player* player);

#endif
