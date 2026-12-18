#include "mario_story.h"

#include <string.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "mario_item.h"
#include "mario_menu.h"
#include "mario_powers.h"
#include "mario_rando.h"

#define LINK_CVAR(name) "gMods.MarioMask.Links." name
#define LINKS_ENABLED_CVAR LINK_CVAR("Enabled")

typedef struct StoryLink {
    const char* itemKey;
    const char* shuffleOption;
    uint8_t linkItem;
    const char* cvar;
    const char* label;
} StoryLink;

// The mask leads, so a save owning several linked items receives it first.
static const StoryLink kStoryLinks[] = {
    { MARIO_MASK_KEY, MARIO_SHUFFLE_MASK, ITEM_MASK_DEKU, LINK_CVAR("Mask"), "Mario Mask: Deku Mask" },
    { MARIO_CAPPY_KEY, MARIO_SHUFFLE_ITEMS, ITEM_BOW, LINK_CVAR("Cappy"), "Cappy: Hero's Bow" },
    { MARIO_FIRE_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, ITEM_ARROW_FIRE, LINK_CVAR("FireFlower"), "Fire Flower: Fire Arrow" },
    { MARIO_ICE_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, ITEM_ARROW_ICE, LINK_CVAR("IceFlower"), "Ice Flower: Ice Arrow" },
    { MARIO_GOLD_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, ITEM_ARROW_LIGHT, LINK_CVAR("GoldFlower"),
      "Golden Flower: Light Arrow" },
    { MARIO_BOBOMB_KEY, MARIO_SHUFFLE_ITEMS, ITEM_BOMB, LINK_CVAR("Bobomb"), "Bob-omb: Bombs" },
    { MARIO_SHELL_KEY, MARIO_SHUFFLE_ITEMS, ITEM_MAGIC_BEANS, LINK_CVAR("Shell"), "Green Shell: Magic Beans" },
    { MARIO_HAMMER_KEY, MARIO_SHUFFLE_ITEMS, ITEM_DEKU_STICK, LINK_CVAR("Hammer"), "Super Hammer: Deku Stick" },
    { MARIO_POW_KEY, MARIO_SHUFFLE_ITEMS, ITEM_DEKU_NUT, LINK_CVAR("Pow"), "POW Block: Deku Nut" },
    { MARIO_BULLET_KEY, MARIO_SHUFFLE_ITEMS, ITEM_BOMBCHU, LINK_CVAR("Bullet"), "Bullet Bill: Bombchu" },
    { MARIO_KING_KEY, MARIO_SHUFFLE_ITEMS, ITEM_POWDER_KEG, LINK_CVAR("King"), "King Bob-omb: Powder Keg" },
    { MARIO_CAMERA_KEY, MARIO_SHUFFLE_ITEMS, ITEM_PICTOGRAPH_BOX, LINK_CVAR("Camera"), "Lakitu Camera: Pictograph Box" },
    { MARIO_BOO_KEY, MARIO_SHUFFLE_ITEMS, ITEM_LENS_OF_TRUTH, LINK_CVAR("Boo"), "Boo Mushroom: Lens of Truth" },
    { MARIO_CAPE_KEY, MARIO_SHUFFLE_ITEMS, ITEM_HOOKSHOT, LINK_CVAR("Cape"), "Cape Feather: Hookshot" },
    { MARIO_STAR_KEY, MARIO_SHUFFLE_ITEMS, ITEM_SWORD_GREAT_FAIRY, LINK_CVAR("Star"), "Super Star: Great Fairy's Sword" },
    { MARIO_WING_CAP_KEY, MARIO_SHUFFLE_ITEMS, ITEM_MASK_DEKU, LINK_CVAR("WingCap"), "Wing Cap: Deku Mask" },
    { MARIO_METAL_CAP_KEY, MARIO_SHUFFLE_ITEMS, ITEM_MASK_GORON, LINK_CVAR("MetalCap"), "Metal Cap: Goron Mask" },
    { MARIO_VANISH_CAP_KEY, MARIO_SHUFFLE_ITEMS, ITEM_MASK_ZORA, LINK_CVAR("VanishCap"), "Vanish Cap: Zora Mask" },
};

static const SOHModApi* sApi;

static void RegisterSwitch(const char* label, const char* cvar, const char* tooltip, bool isOnByDefault) {
    SOHModMenuWidget widget = MarioMenu_MakeWidget(MARIO_COLUMN_CONFIGURATION, SOH_MOD_MENU_CHECKBOX, label);

    widget.cvar = cvar;
    widget.tooltip = tooltip;
    widget.defaultInt = isOnByDefault;
    sApi->RegisterMenuWidget(&widget);
}

void MarioStory_Register(const SOHModApi* api) {
    sApi = api;
    RegisterSwitch("Sync Mario with 2Ship", LINKS_ENABLED_CVAR,
                   "Once you own an item of the game, Mario owns the one linked to it. Off gives them all with the "
                   "mask. Whatever the randomizer shuffles is only found in the seed.",
                   false);
    for (int32_t index = 0; index < ARRAY_COUNT(kStoryLinks); index++) {
        RegisterSwitch(kStoryLinks[index].label, kStoryLinks[index].cvar,
                       "Off gives this one with the mask; the mask itself is then not given.", true);
    }
}

static bool IsOn(const StoryLink* link) {
    return CVarGetInteger(LINKS_ENABLED_CVAR, 0) != 0 && CVarGetInteger(link->cvar, 1) != 0;
}

bool MarioStory_IsLinked(const char* itemKey) {
    for (int32_t index = 0; index < ARRAY_COUNT(kStoryLinks); index++) {
        if (strcmp(kStoryLinks[index].itemKey, itemKey) == 0) {
            return IsOn(&kStoryLinks[index]);
        }
    }
    return false;
}

static bool CanReceiveItem(PlayState* play) {
    return play != NULL && gSaveContext.gameMode == GAMEMODE_NORMAL && play->pauseCtx.state == 0 &&
           play->msgCtx.msgMode == MSGMODE_NONE && play->transitionTrigger == TRANS_TRIGGER_OFF && !Play_InCsMode(play);
}

// Switching the links on takes back what came with the mask; the mask itself is never taken.
static bool IsTakenBack(const StoryLink* link) {
    return strcmp(link->itemKey, MARIO_MASK_KEY) != 0;
}

// One item per call: its textbox holds the next one back.
void MarioStory_Update(PlayState* play) {
    if (!CanReceiveItem(play)) {
        return;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kStoryLinks); index++) {
        const StoryLink* link = &kStoryLinks[index];
        const bool isOwned = sApi->IsCustomItemOwned(link->itemKey);
        const bool isEarned = INV_CONTENT(link->linkItem) == link->linkItem;

        if (isOwned == isEarned || !IsOn(link) || MarioRando_IsShuffled(link->shuffleOption)) {
            continue;
        }
        if (isEarned) {
            sApi->GiveCustomItem(play, link->itemKey);
            return;
        }
        if (IsTakenBack(link)) {
            sApi->SetCustomItemOwned(link->itemKey, false);
        }
    }
}
