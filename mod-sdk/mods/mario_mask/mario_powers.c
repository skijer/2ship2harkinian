#include "mario_powers.h"

#include <string.h>

#include "libsm64/libsm64.h"
#include "mario_attacks.h"
#include "mario_bobomb.h"
#include "mario_body.h"
#include "mario_boosts.h"
#include "mario_bullet.h"
#include "mario_cappy.h"
#include "mario_fireballs.h"
#include "mario_form.h"
#include "mario_item.h"
#include "mario_models.h"
#include "mario_native_items.h"
#include "mario_page.h"
#include "mario_rando.h"
#include "mario_shell.h"
#include "mario_story.h"
#include "z64items.h"

#define CAP_MAGIC_COST 12
#define BOBOMB_GET_ITEM_SCALE 0.3f
#define KING_GET_ITEM_SCALE 0.4f
#define ITEM_TEXTURE(folder, name) "__OTR__textures/" folder "/" name

typedef struct MarioPower MarioPower;

struct MarioPower {
    const char* key;
    const char* shuffleOption;
    uint32_t capFlag;
    // SM64's own cap durations, in its 30 Hz ticks.
    uint16_t capTicks;
    // The inventory slot of its counterpart: the Mario page mirrors the game's.
    uint8_t cell;
    const char* iconTexture;
    const char* nameTexture;
    const char* textbox;
    const char* pauseText;
    void (*drawGetItem)(PlayState* play, MARIO_GET_ITEM_ENTRY* entry);
    // NULL for an ability, which needs no button.
    bool (*use)(PlayState* play, Player* player, const MarioPower* power);
};

// SM64 animation ids of the get-item figures, as the decomp's mario_animation_ids.h names them.
#define FIGURE_ANIM_WING_CAP_FLY 0x2A
#define FIGURE_ANIM_FIRST_PUNCH 0x67
#define FIGURE_ANIM_CROUCHING 0x98
#define FIGURE_ANIM_IDLE_HEAD_LEFT 0xC3

// Each power's get-item is a small Mario showing it.
#define POWER_FIGURE(name, animation, capFlag)                             \
    static void Draw##name(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) { \
        MarioBody_DrawFigure(play, animation, capFlag);                    \
    }

// A cap's get-item is SM64's own box of it; a Mario wearing the cap stands in while the ROM is missing.
#define CAP_BOX(name, animation, capFlag, model)                           \
    static void Draw##name(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) { \
        if (!MarioModels_DrawGetItem(play, model)) {                       \
            MarioBody_DrawFigure(play, animation, capFlag);                \
        }                                                                  \
    }

CAP_BOX(WingCap, FIGURE_ANIM_WING_CAP_FLY, SM64_MARIO_WING_CAP, MARIO_MODEL_WING_CAP_BOX)
CAP_BOX(MetalCap, FIGURE_ANIM_IDLE_HEAD_LEFT, SM64_MARIO_METAL_CAP, MARIO_MODEL_METAL_CAP_BOX)
CAP_BOX(VanishCap, FIGURE_ANIM_IDLE_HEAD_LEFT, SM64_MARIO_VANISH_CAP, MARIO_MODEL_VANISH_CAP_BOX)
POWER_FIGURE(Punch, FIGURE_ANIM_FIRST_PUNCH, 0)
POWER_FIGURE(Crouch, FIGURE_ANIM_CROUCHING, 0)

static void DrawCappy(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) {
    MarioModels_DrawGetItem(play, MARIO_MODEL_CAP);
}

static void DrawShell(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) {
    MarioModels_DrawGetItem(play, MARIO_MODEL_SHELL);
}

static void DrawBobomb(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) {
    MarioBobomb_DrawModel(play, BOBOMB_GET_ITEM_SCALE);
}

static void DrawKing(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) {
    MarioBobomb_DrawModel(play, KING_GET_ITEM_SCALE);
}

static void DrawBullet(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) {
    MarioModels_DrawGetItem(play, MARIO_MODEL_BULLET);
}

static bool UseCap(PlayState* play, Player* player, const MarioPower* power) {
    if (!MARIO_CONSUME_MAGIC(play, CAP_MAGIC_COST)) {
        return false;
    }
    MarioBody_PutOnCap(power->capFlag, power->capTicks);
    return true;
}

static bool UseCappy(PlayState* play, Player* player, const MarioPower* power) {
    return MarioCappy_Throw(play, player);
}

static bool UseFireFlower(PlayState* play, Player* player, const MarioPower* power) {
    return MarioFireballs_Throw(play, player, MARIO_FLOWER_FIRE);
}

static bool UseIceFlower(PlayState* play, Player* player, const MarioPower* power) {
    return MarioFireballs_Throw(play, player, MARIO_FLOWER_ICE);
}

static bool UseGoldFlower(PlayState* play, Player* player, const MarioPower* power) {
    return MarioFireballs_Throw(play, player, MARIO_FLOWER_GOLD);
}

static bool UseBobomb(PlayState* play, Player* player, const MarioPower* power) {
    return MarioBobomb_Place(play, player);
}

static bool UseShell(PlayState* play, Player* player, const MarioPower* power) {
    return MarioShell_Toggle(play, player);
}

static bool UseHammer(PlayState* play, Player* player, const MarioPower* power) {
    return MarioAttacks_SwingHammer(play, player);
}

static bool UsePow(PlayState* play, Player* player, const MarioPower* power) {
    return MarioBoosts_UsePow(play, player);
}

static bool UseBullet(PlayState* play, Player* player, const MarioPower* power) {
    return MarioBullet_Launch(play, player);
}

static bool UseKing(PlayState* play, Player* player, const MarioPower* power) {
    return MarioBobomb_PlaceKing(play, player);
}

static bool UseCamera(PlayState* play, Player* player, const MarioPower* power) {
    return MarioNativeItems_TakePicture(play, player);
}

static bool UseBoo(PlayState* play, Player* player, const MarioPower* power) {
    return MarioBoosts_UseBoo(play, player);
}

static bool UseCape(PlayState* play, Player* player, const MarioPower* power) {
    return MarioBoosts_UseCape(play, player);
}

static bool UseStar(PlayState* play, Player* player, const MarioPower* power) {
    return MarioBoosts_UseStar(play, player);
}

static const MarioPower kPowers[] = {
    { MARIO_WING_CAP_KEY, MARIO_SHUFFLE_ITEMS, SM64_MARIO_WING_CAP, 1800, SLOT_TRADE_DEED,
      ITEM_TEXTURE("icon_item_custom", "gItemIconMarioWingCapTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioWingCapNameTex"),
      "You got the %rWing Cap%w!^As Mario, press it on %y\xB2%w and then&triple jump to soar through the sky.",
      "%rWing Cap&%wPress %y\xB2%w as Mario to wear it for&some magic. Triple jump to fly.", DrawWingCap, UseCap },
    { MARIO_METAL_CAP_KEY, MARIO_SHUFFLE_ITEMS, SM64_MARIO_METAL_CAP, 600, SLOT_TRADE_KEY_MAMA,
      ITEM_TEXTURE("icon_item_custom", "gItemIconMarioMetalCapTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioMetalCapNameTex"),
      "You got the %rMetal Cap%w!^As Mario, press it on %y\xB2%w to turn&to heavy, unbreakable metal.",
      "%rMetal Cap&%wPress %y\xB2%w as Mario to turn to&metal for some magic. He sinks.", DrawMetalCap, UseCap },
    { MARIO_VANISH_CAP_KEY, MARIO_SHUFFLE_ITEMS, SM64_MARIO_VANISH_CAP, 600, SLOT_TRADE_COUPLE,
      ITEM_TEXTURE("icon_item_custom", "gItemIconMarioVanishCapTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioVanishCapNameTex"),
      "You got the %rVanish Cap%w!^As Mario, press it on %y\xB2%w to fade&and walk through walls.",
      "%rVanish Cap&%wPress %y\xB2%w as Mario to vanish for&some magic, through walls.", DrawVanishCap, UseCap },
    { MARIO_CAPPY_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_BOW, ITEM_TEXTURE("icon_item_custom", "gItemIconMarioMaskTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioCappyNameTex"),
      "You got %rCappy%w!^As Mario, press %y\xB2%w to throw your&cap, then jump on it to bounce.",
      "%rCappy&%wPress %y\xB2%w as Mario to throw your&cap. Touch it to bounce.", DrawCappy, UseCappy },
    { MARIO_FIRE_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_ARROW_FIRE,
      ITEM_TEXTURE("icon_item_custom", "gItemIconMarioFireFlowerTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioFireFlowerNameTex"),
      "You got the %rFire Flower%w!^As Mario, press %y\xB2%w to throw a&bouncing fireball.",
      "%rFire Flower&%wPress %y\xB2%w as Mario to throw&a fireball for some magic.", NULL, UseFireFlower },
    { MARIO_ICE_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_ARROW_ICE,
      ITEM_TEXTURE("icon_item_custom", "gItemIconMarioIceFlowerTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioIceFlowerNameTex"),
      "You got the %rIce Flower%w!^As Mario, press %y\xB2%w to throw a&bouncing ball of ice.",
      "%rIce Flower&%wPress %y\xB2%w as Mario to throw&an ice ball for some magic.", NULL, UseIceFlower },
    { MARIO_GOLD_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_ARROW_LIGHT,
      ITEM_TEXTURE("icon_item_custom", "gItemIconMarioGoldFlowerTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioGoldFlowerNameTex"),
      "You got the %rGolden Flower%w!^As Mario, press %y\xB2%w to throw a&bouncing ball of light.",
      "%rGolden Flower&%wPress %y\xB2%w as Mario to throw&a light ball for some magic.", NULL, UseGoldFlower },
    { MARIO_BOBOMB_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_BOMB, "__OTR__icon_item_static_yar/gItemIconBombTex",
      ITEM_TEXTURE("item_name_custom", "gMarioBobombNameTex"),
      "You got the %rBob-omb%w!^As Mario, press %y\xB2%w to set one down.&It uses up your bombs.",
      "%rBob-omb&%wPress %y\xB2%w as Mario to set down&a Bob-omb from your bombs.", DrawBobomb, UseBobomb },
    { MARIO_SHELL_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_MAGIC_BEANS,
      "__OTR__icon_item_static_yar/gItemIconMagicBeansTex", ITEM_TEXTURE("item_name_custom", "gMarioShellNameTex"),
      "You got the %rGreen Shell%w!^As Mario, press %y\xB2%w to ride it on&land or swim fast with it.",
      "%rGreen Shell&%wPress %y\xB2%w as Mario to ride it or&swim with it. Again to stop.", DrawShell, UseShell },
    { MARIO_HAMMER_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_DEKU_STICK, "__OTR__icon_item_static_yar/gItemIconDekuStickTex",
      ITEM_TEXTURE("item_name_custom", "gMarioHammerNameTex"),
      "You got the %rSuper Hammer%w!^As Mario, press %y\xB2%w to swing it&much harder than his fists.",
      "%rSuper Hammer&%wPress %y\xB2%w as Mario to swing it.", NULL, UseHammer },
    { MARIO_POW_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_DEKU_NUT, "__OTR__icon_item_static_yar/gItemIconDekuNutTex",
      ITEM_TEXTURE("item_name_custom", "gMarioPowNameTex"),
      "You got the %rPOW Block%w!^As Mario, press %y\xB2%w to shake the&ground and stun your foes.",
      "%rPOW Block&%wPress %y\xB2%w as Mario to stun your&foes for a Deku Nut.", NULL, UsePow },
    { MARIO_BULLET_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_BOMBCHU, "__OTR__icon_item_static_yar/gItemIconBombchuTex",
      ITEM_TEXTURE("item_name_custom", "gMarioBulletNameTex"),
      "You got the %rBullet Bill%w!^As Mario, press %y\xB2%w to launch one.&It uses up your bombchu.",
      "%rBullet Bill&%wPress %y\xB2%w as Mario to launch&one of your bombchu.", DrawBullet, UseBullet },
    { MARIO_KING_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_POWDER_KEG, "__OTR__icon_item_static_yar/gItemIconPowderKegTex",
      ITEM_TEXTURE("item_name_custom", "gMarioKingNameTex"),
      "You got the %rKing Bob-omb%w!^As Mario, press %y\xB2%w to set it down.&It uses up your powder keg.",
      "%rKing Bob-omb&%wPress %y\xB2%w as Mario to set down&your powder keg.", DrawKing, UseKing },
    { MARIO_CAMERA_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_PICTOGRAPH_BOX,
      "__OTR__icon_item_static_yar/gItemIconPictographBoxTex", ITEM_TEXTURE("item_name_custom", "gMarioCameraNameTex"),
      "You got the %rLakitu Camera%w!^As Mario, press %y\xB2%w to take a&pictograph.",
      "%rLakitu Camera&%wPress %y\xB2%w as Mario to take a&pictograph.", NULL, UseCamera },
    { MARIO_BOO_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_LENS_OF_TRUTH,
      "__OTR__icon_item_static_yar/gItemIconLensofTruthTex", ITEM_TEXTURE("item_name_custom", "gMarioBooNameTex"),
      "You got the %rBoo Mushroom%w!^As Mario, press %y\xB2%w to see what&hides from the eye.",
      "%rBoo Mushroom&%wPress %y\xB2%w as Mario to see the&unseen for some magic.", NULL, UseBoo },
    { MARIO_CAPE_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_HOOKSHOT, "__OTR__icon_item_static_yar/gItemIconHookshotTex",
      ITEM_TEXTURE("item_name_custom", "gMarioCapeNameTex"),
      "You got the %rCape Feather%w!^As Mario, press %y\xB2%w to leap, then&hold %y\xB0%w to glide.",
      "%rCape Feather&%wPress %y\xB2%w as Mario to leap.&Hold %y\xB0%w to glide.", NULL, UseCape },
    { MARIO_STAR_KEY, MARIO_SHUFFLE_ITEMS, 0, 0, SLOT_SWORD_GREAT_FAIRY,
      "__OTR__icon_item_static_yar/gItemIconGreatFairysSwordTex", ITEM_TEXTURE("item_name_custom", "gMarioStarNameTex"),
      "You got the %rSuper Star%w!^As Mario, press %y\xB2%w to become&invincible for a while.",
      "%rSuper Star&%wPress %y\xB2%w as Mario to be&invincible for some magic.", NULL, UseStar },
    { MARIO_PUNCH_KEY, MARIO_SHUFFLE_PUNCH, 0, 0, 0, ITEM_TEXTURE("icon_item_custom", "gItemIconMarioMaskTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioPunchNameTex"),
      "You learned to %rPunch%w!^As Mario, press %y\xB1%w to punch, kick&and dive at your foes.",
      "%rPunch&%wMario punches and kicks with %y\xB1%w.", DrawPunch, NULL },
    { MARIO_CROUCH_KEY, MARIO_SHUFFLE_CROUCH, 0, 0, 0, ITEM_TEXTURE("icon_item_custom", "gItemIconMarioMaskTex"),
      ITEM_TEXTURE("item_name_custom", "gMarioCrouchNameTex"),
      "You learned to %rCrouch%w!^As Mario, hold %y\xB5%w to crouch, long&jump and ground pound.",
      "%rCrouch&%wHold %y\xB5%w as Mario to crouch, long jump&and ground pound.", DrawCrouch, NULL },
};

static const SOHModApi* sApi;
static SOHCustomItemRandomizer sPowerLogic[ARRAY_COUNT(kPowers)];

static bool CanUse(Player* player, PlayState* play) {
    return sApi->IsFormActive(MARIO_FORM_KEY);
}

static void RegisterPower(const MarioPower* power, SOHCustomItemRandomizer* logic) {
    SOHCustomItemDefinition item = Z64Items_Define(power->key, power->iconTexture, power->nameTexture);

    logic->structSize = sizeof(*logic);
    logic->type = SOH_CUSTOM_ITEM_TYPE_ITEM;
    logic->poolCount = 1;
    logic->logicKey = power->key;
    logic->hintKey = power->key;
    logic->progressionGroup = "";
    logic->poolModeOption = power->shuffleOption;
    logic->poolModeValue = 1;
    if (power->use != NULL) {
        Z64Items_SetButtons(&item, SOH_CUSTOM_ITEM_C_BUTTON | SOH_CUSTOM_ITEM_DPAD);
        item.flags |= SOH_CUSTOM_ITEM_INSTANT;
        Z64Items_SetCanUse(&item, CanUse);
    } else {
        item.presentationFlags = S2H_ITEM_HIDE_FROM_KALEIDO;
    }
    Z64Items_SetTextbox(&item, power->textbox);
    Z64Items_SetPauseText(&item, power->pauseText);
    item.getItemEntry.drawFunc = power->drawGetItem;
    Z64Items_SetLogic(&item, logic);
    Z64Items_Register(sApi, &item);
    if (power->use != NULL) {
        MarioPage_Place(sApi, power->key, power->cell);
    }
}

void MarioPowers_Register(const SOHModApi* api) {
    sApi = api;
    for (int32_t index = 0; index < ARRAY_COUNT(kPowers); index++) {
        RegisterPower(&kPowers[index], &sPowerLogic[index]);
    }
}

static bool ComesWithMask(const MarioPower* power) {
    return !MarioStory_IsLinked(power->key) && !MarioRando_IsShuffled(power->shuffleOption);
}

void MarioPowers_GrantWithMask(void) {
    if (!sApi->IsCustomItemOwned(MARIO_MASK_KEY)) {
        return;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kPowers); index++) {
        const MarioPower* power = &kPowers[index];

        if (ComesWithMask(power) && !sApi->IsCustomItemOwned(power->key)) {
            sApi->SetCustomItemOwned(power->key, true);
        }
    }
}

bool MarioPowers_CanPunch(void) {
    return sApi->IsCustomItemOwned(MARIO_PUNCH_KEY);
}

bool MarioPowers_CanCrouch(void) {
    return sApi->IsCustomItemOwned(MARIO_CROUCH_KEY);
}

bool MarioPowers_Use(PlayState* play, Player* player, const char* itemKey) {
    for (int32_t index = 0; index < ARRAY_COUNT(kPowers); index++) {
        const MarioPower* power = &kPowers[index];

        if (power->use != NULL && strcmp(itemKey, power->key) == 0) {
            return power->use(play, player, power);
        }
    }
    return false;
}
