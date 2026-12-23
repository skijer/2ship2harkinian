// Rayman's Emblem: the mask-like item that turns human Link into Rayman and back, with the forms' flash. Any
// transformation mask ends Rayman as it ends another mask's form. A randomizer seed hides it; other files get it at
// once.
#ifndef RAYMAN_EMBLEM_H
#define RAYMAN_EMBLEM_H

#include "rayman_host.h"

#define RAYMAN_EMBLEM_ITEM_KEY "rayman_form.item.emblem"

void RaymanEmblem_Register(const SOHModApi* api);
// The randomizer column's emblem options.
void RaymanEmblem_RegisterMenu(const SOHModApi* api);
bool RaymanEmblem_IsOwned(void);
// Gives or takes the emblem in the loaded save; taking it turns Rayman back into Link and clears its C button.
void RaymanEmblem_SetOwned(bool isOwned);
// The RAYMAN_ICON_SIZE square RGBA32 icon painted from the ROM, or NULL until the ROM is in.
const uint8_t* RaymanEmblem_GetIcon(void);
// The form's onEnter: Rayman materialises when the emblem called him.
void RaymanEmblem_EnterForm(PlayState* play, Player* player);
bool RaymanEmblem_IsEmblemKey(const char* key);
// The C buttons are Rayman's while he is out: the emblem's turns him back into Link and its press is cleared from
// `input`; a transformation mask's ends Rayman at once and returns true, leaving the press for Link to put it on.
bool RaymanEmblem_TakeButtonPress(PlayState* play, Player* player, Input* input);

#endif
