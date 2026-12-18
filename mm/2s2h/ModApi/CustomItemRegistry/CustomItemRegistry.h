#ifndef S2H_CUSTOM_ITEM_REGISTRY_H
#define S2H_CUSTOM_ITEM_REGISTRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "2s2h/ModApi/VanillaItems/VanillaItems.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Actor;
struct Player;
struct PlayState;

typedef enum {
    S2H_CUSTOM_ITEM_RANDO_ADVANCEMENT = 1 << 0,
    S2H_CUSTOM_ITEM_RANDO_PROGRESSIVE = 1 << 1,
    // Plentiful pools hold no extra copy of it.
    S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY = 1 << 2,
    // Scarce pools hold one copy less, so its chain never reaches the last level.
    S2H_CUSTOM_ITEM_RANDO_SCARCE_DROP = 1 << 3,
    // Plentiful pools hold an extra copy only while boss remains can be anywhere.
    S2H_CUSTOM_ITEM_RANDO_DUNGEON_REWARD = 1 << 4,
    // MM has no song locations to confine songs to, so a song never gets an extra copy.
    S2H_CUSTOM_ITEM_RANDO_SONG = 1 << 5,
} S2HCustomItemRandomizerFlags;

// Container Style Matches Contents classes. Mods read them through the "rando.container_style" service.
typedef enum {
    S2H_CONTAINER_STYLE_NONE,
    S2H_CONTAINER_STYLE_JUNK,
    S2H_CONTAINER_STYLE_LESSER,
    S2H_CONTAINER_STYLE_MAJOR,
    S2H_CONTAINER_STYLE_HEALTH,
    S2H_CONTAINER_STYLE_SMALL_KEY,
    S2H_CONTAINER_STYLE_BOSS_KEY,
    S2H_CONTAINER_STYLE_TOKEN,
    S2H_CONTAINER_STYLE_MASK,
    S2H_CONTAINER_STYLE_STRAY_FAIRY,
    S2H_CONTAINER_STYLE_SOUL,
} S2HContainerStyle;

// The container part VB_DRAW_CONTAINER_STYLE asks about, numbered as in Ship of Harkinian so one mod set fits both.
// A marker part is a vanilla model; a mod's display list for it is drawn in the actor's model space on top of it.
typedef enum {
    S2H_CONTAINER_PART_CHEST_BODY,
    S2H_CONTAINER_PART_CHEST_LID,
    S2H_CONTAINER_PART_LARGE_CRATE,
    S2H_CONTAINER_PART_SMALL_CRATE,
    S2H_CONTAINER_PART_POT,
    S2H_CONTAINER_PART_GRASS,
    S2H_CONTAINER_PART_BUSH,
    S2H_CONTAINER_PART_SMALL_ROCK,
    S2H_CONTAINER_PART_SILVER_BOULDER,
    S2H_CONTAINER_PART_BRONZE_BOULDER,
    S2H_CONTAINER_PART_BOMB_BOULDER,
    S2H_CONTAINER_PART_ICICLE_MARKER,
    S2H_CONTAINER_PART_RED_ICE_MARKER,
    S2H_CONTAINER_PART_SIGN_MARKER,
    S2H_CONTAINER_PART_TREE_MARKER,
    S2H_CONTAINER_PART_BARREL,
    S2H_CONTAINER_PART_SNOWBALL_MARKER,
    S2H_CONTAINER_PART_BEEHIVE_MARKER,
    S2H_CONTAINER_PART_BUSH_LEAVES,
} S2HContainerPart;

union Gfx;

typedef struct {
    uint32_t structSize;
    uint8_t part;
    uint8_t style;
    // The contents' container set (S2HCustomItemRandomizer.containerSet), NULL when they declare none.
    const char* set;
    // The host's display list for the part, NULL for a marker part. A mod that turns the result false puts its own.
    union Gfx* displayList;
} S2HContainerStyleDraw;

typedef enum {
    S2H_CUSTOM_ITEM_EQUIPPABLE = 1 << 0,
    S2H_CUSTOM_ITEM_INSTANT = 1 << 1,
    S2H_CUSTOM_ITEM_C_BUTTON = 1 << 2,
    S2H_CUSTOM_ITEM_DPAD = 1 << 3,
    S2H_CUSTOM_ITEM_B_BUTTON = 1 << 4,
    S2H_CUSTOM_ITEM_REPLACES_VANILLA = 1 << 5,
    S2H_CUSTOM_ITEM_WEARABLE = 1 << 6,
} S2HCustomItemFlags;

#define S2H_CUSTOM_ITEM_FORM_BIT(form) (1u << (form))

typedef enum {
    S2H_CUSTOM_ITEM_AGE_ANY = 0,
    S2H_CUSTOM_ITEM_AGE_CHILD = 1,
    S2H_CUSTOM_ITEM_AGE_ADULT = 2,
} S2HCustomItemAge;

typedef enum {
    S2H_ITEM_ICON_TEXTBOX = 1 << 0,
    S2H_ITEM_ICON_SAVE_EDITOR = 1 << 1,
    S2H_ITEM_ICON_INVENTORY = 1 << 2,
    S2H_ITEM_ICON_B_BUTTON = 1 << 3,
    S2H_ITEM_ICON_C_BUTTON = 1 << 4,
    S2H_ITEM_ICON_DPAD = 1 << 5,
    S2H_ITEM_NAME_TEXTURE = 1 << 6,
} S2HItemIconSurface;

typedef enum {
    S2H_ITEM_HIDE_FROM_SAVE_EDITOR = 1 << 0,
    S2H_ITEM_HIDE_FROM_KALEIDO = 1 << 1,
} S2HItemPresentationFlags;

typedef enum {
    S2H_ITEM_TEXT_GET_ITEM = 0,
    S2H_ITEM_TEXT_PAUSE = 1,
} S2HItemTextKind;

#define S2H_ITEM_BUTTON_B 0
#define S2H_ITEM_BUTTON_C_FIRST 1
#define S2H_ITEM_BUTTON_C_LAST 3
#define S2H_ITEM_BUTTON_DPAD_FIRST 5
#define S2H_ITEM_BUTTON_DPAD_LAST 8
#define S2H_ITEM_BUTTON_COUNT 9

typedef bool (*S2HCustomItemCanUseFunc)(struct Player* player, struct PlayState* play);
typedef void (*S2HCustomItemInitFunc)(struct PlayState* play, struct Player* player);
typedef int32_t (*S2HCustomItemUpdateFunc)(struct Player* player, struct PlayState* play);
typedef void (*S2HCustomItemPlayerFunc)(struct Player* player, struct PlayState* play);
typedef void (*S2HCustomItemStateFunc)(const char* key);
typedef int32_t (*S2HCustomItemAmmoFunc)(const char* key);

typedef enum {
    S2H_CUSTOM_ITEM_TYPE_ITEM = 0,
    S2H_CUSTOM_ITEM_TYPE_EQUIP = 1,
    S2H_CUSTOM_ITEM_TYPE_SONG = 11,
    S2H_CUSTOM_ITEM_TYPE_SHOP = 12,
} S2HCustomItemPoolType;

typedef struct S2HGetItemEntry S2HGetItemEntry;
typedef void (*S2HGetItemDrawFunc)(struct PlayState* play, S2HGetItemEntry* entry);

// Ship's GetItemEntry layout. MM reads textId, gid (a GID_* draw id) and drawFunc; the rest is the mod's own data.
struct S2HGetItemEntry {
    uint16_t itemId;
    uint16_t field;
    int16_t gi;
    uint16_t textId;
    uint16_t objectId;
    uint16_t modIndex;
    uint16_t tableId;
    int16_t getItemId;
    uint16_t gid;
    uint16_t collectable;
    int32_t getItemFrom;
    int32_t getItemCategory;
    uint16_t drawItemId;
    uint16_t drawModIndex;
    S2HGetItemDrawFunc drawFunc;
};

typedef struct {
    uint32_t structSize;
    uint8_t dungeon;
    uint8_t count;
    bool (*isShuffled)(const char* key, uint32_t seed);
} S2HKeyRing;

#define S2H_KEY_RING_MIN_SIZE (offsetof(S2HKeyRing, count) + sizeof(((S2HKeyRing*)0)->count))

typedef struct {
    uint32_t structSize;
    uint32_t flags;
    uint32_t type;
    uint16_t price;
    uint16_t poolCount;
    const char* logicKey;
    const char* hintKey;
    const char* progressionGroup;
    const char* poolCountOption;
    const char* poolModeOption;
    int32_t poolModeValue;
    bool poolModeInvert;
    const int32_t* poolSources;
    uint16_t poolSourceCount;
    const S2HKeyRing* keyRing;
    // S2HContainerStyle; NONE derives it from the advancement flag.
    uint8_t containerStyle;
    // The RandoItemId that is this same item: a pool holding it takes no copy of this one, and receiving it owns both.
    int32_t nativeTwin;
    // A mod's container set, handed to VB_DRAW_CONTAINER_STYLE so that mod can draw the container its own way.
    const char* containerSet;
} S2HCustomItemRandomizer;

typedef void (*S2HPickupVariantReceiveFunc)(const char* itemKey, const char* variantKey);
typedef struct {
    uint32_t structSize;
    const char* key;     // Stable acquisition identity, written into the seed.
    const char* itemKey; // The single equipable inventory item.
    const char* variantKey;
    const char* iconPath;
    const char* getItemModelPath;
    const char* getItemText;
    float getItemScale;
    S2HPickupVariantReceiveFunc onReceive;
    const S2HCustomItemRandomizer* randomizer;
    bool drawSoulFlame;
    uint8_t flameRed;
    uint8_t flameGreen;
    uint8_t flameBlue;
    // Draws the acquisition model; with drawSoulFlame, after the flame.
    S2HGetItemDrawFunc drawFunc;
} S2HCustomPickupVariant;

#define S2H_CUSTOM_PICKUP_VARIANT_MIN_SIZE offsetof(S2HCustomPickupVariant, drawSoulFlame)

typedef struct {
    const char* modelPath;
    uint8_t limb;      // PLAYER_LIMB_*; 0 = left hand when held, head when worn
    float rotation[3]; // degrees, applied Y, then X, then Z
    float offset[3];   // along the rotated axes, in world units
    float scale;       // 0 = draw the model in the limb's own space, untransformed
} S2HCustomItemAppearance;

bool CustomItemRegistry_RegisterPickupVariant(const S2HCustomPickupVariant* variant);
const S2HCustomPickupVariant* CustomItemRegistry_GetPickupVariant(const char* key);
const char* CustomItemRegistry_FindPickupKey(const char* itemKey, const char* variantKey);
void CustomItemRegistry_DrawAcquisition(const char* key, struct PlayState* play);
void CustomItemRegistry_PrepareAcquisitionMessage(const char* key);
bool CustomItemRegistry_ShowGetItemText(struct PlayState* play, const char* key);

typedef struct {
    uint32_t structSize;
    const char* key;
    const char* iconPath;
    const char* namePath;
    const char* pauseText;
    uint32_t flags;
    int32_t priority;
    uint8_t preferredPage;
    uint8_t preferredSlot;
    uint8_t formMask;
    uint8_t modelGroup;
    S2HGetItemEntry getItemEntry;
    S2HCustomItemCanUseFunc canUse;
    S2HCustomItemInitFunc init;
    S2HCustomItemUpdateFunc update;
    S2HCustomItemPlayerFunc drawHeld;
    S2HCustomItemStateFunc onAcquire;
    S2HCustomItemStateFunc onRemove;
    const S2HCustomItemRandomizer* randomizer;
    uint32_t disabledIconSurfaces;
    uint32_t presentationFlags;
    uint16_t replacesItem;
    const char* getItemText;
    const char* heldModelPath;
    const char* getItemModelPath;
    S2HCustomItemPlayerFunc use;
    S2HCustomItemPlayerFunc putAway;
    uint8_t vanillaMode;
    int32_t randoItem;
    const char* firstPersonModelPath;
    S2HCustomItemStateFunc onReceive;
    uint8_t meleeWeapon;
    S2HCustomItemAmmoFunc getAmmo;
    S2HCustomItemStateFunc onPauseToggle;
    bool (*isPauseActive)(const char* key);
    float getItemScale;
    S2HCustomItemAppearance appearance;
    const char* displayName;
    uint8_t ageRequirement;
    const char* const* allowedForms;
    uint32_t allowedFormCount;
} S2HCustomItemDefinition;

#define S2H_CUSTOM_ITEM_RANDOMIZER_MIN_SIZE \
    (offsetof(S2HCustomItemRandomizer, progressionGroup) + sizeof(((S2HCustomItemRandomizer*)0)->progressionGroup))
#define S2H_CUSTOM_ITEM_DEFINITION_MIN_SIZE \
    (offsetof(S2HCustomItemDefinition, randomizer) + sizeof(((S2HCustomItemDefinition*)0)->randomizer))
#define S2H_CUSTOM_ITEM_REPLACEMENT_MIN_SIZE \
    (offsetof(S2HCustomItemDefinition, replacesItem) + sizeof(((S2HCustomItemDefinition*)0)->replacesItem))

static inline bool CustomItemRegistry_IsVanillaUpgrade(const S2HCustomItemDefinition* definition) {
    return definition != NULL && (definition->flags & S2H_CUSTOM_ITEM_REPLACES_VANILLA) != 0 &&
           definition->vanillaMode == S2H_VANILLA_ITEM_UPGRADE;
}

bool CustomItemRegistry_Register(const S2HCustomItemDefinition* definition);
// For an item a host registers per seed: the next seed rewrites what changes with it, keeping its runtime id.
bool CustomItemRegistry_UpdateSeedPresentation(const char* key, const char* getItemText, uint32_t randomizerFlags,
                                               uint8_t containerStyle);
const S2HCustomItemDefinition* CustomItemRegistry_FindReplacement(uint16_t vanillaItem);
bool CustomItemRegistry_IsAgeMet(uint8_t ageRequirement);
bool CustomItemRegistry_IsFormInMask(uint8_t formMask);
bool CustomItemRegistry_IsAgeAllowed(const char* key);
bool CustomItemRegistry_IsFormAllowed(const char* key);
bool CustomItemRegistry_IsUsableNow(const char* key);
bool CustomItemRegistry_IsPauseItemFormAllowed(void);
const char* CustomItemRegistry_ResolveTexture(const char* key, S2HItemIconSurface surface);
bool CustomItemRegistry_IsEditorVisible(const char* key);

typedef struct {
    uint16_t vanillaItem;
    const char* customKey;
} S2HItemPoolEntry;

#define S2H_ITEM_PAGE_VANILLA 0xFF
#define S2H_ITEM_PAGE_QUEST_VANILLA 0xE0
#define S2H_ITEM_PAGE_MASK_VANILLA 0xDF
#define S2H_ITEM_PAGE_EQUIPMENT_FIRST 0x100

static inline bool CustomItemRegistry_IsQuestPage(uint16_t page) {
    return page >= S2H_ITEM_PAGE_QUEST_VANILLA && page < S2H_ITEM_PAGE_VANILLA;
}

typedef struct {
    uint16_t page;
    uint8_t slot;
} S2HCustomItemPlacement;

bool KaleidoItemManager_RegisterPool(const char* key, const S2HItemPoolEntry* entries, uint32_t count);
uint32_t KaleidoItemManager_GetPoolCount(void);
const char* KaleidoItemManager_GetPoolKey(uint32_t index);
uint32_t KaleidoItemManager_GetPoolSize(const char* key);
bool KaleidoItemManager_GetPoolEntry(const char* key, uint32_t index, S2HItemPoolEntry* entry);
bool KaleidoItemManager_GetPlacement(const char* key, S2HCustomItemPlacement* placement);
bool KaleidoItemManager_SetPlacement(const char* key, const S2HCustomItemPlacement* placement);
void KaleidoItemManager_ResetPlacement(const char* key);
uint32_t KaleidoItemManager_GetSlotItemCount(uint16_t page, uint8_t slot);
const char* KaleidoItemManager_GetSlotItemAt(uint16_t page, uint8_t slot, uint32_t index);
bool KaleidoItemManager_IsVanillaPageShown(void);
uint16_t KaleidoItemManager_GetSlotItem(uint8_t slot);
uint8_t KaleidoItemManager_GetVanillaSlot(uint8_t cell);

bool KaleidoQuestManager_IsVanillaPageShown(void);
bool KaleidoQuestManager_IsPointClaimed(uint8_t point);
bool KaleidoQuestManager_CycleQuestPage(struct PlayState* play);
bool KaleidoQuestManager_EquipPoint(struct PlayState* play);
void KaleidoQuestManager_DrawPoints(struct PlayState* play);
void KaleidoQuestManager_Init(void);
void* KaleidoItemManager_GetSlotIcon(uint8_t slot);
bool KaleidoItemManager_IsSlotFormAllowed(uint8_t slot);
bool KaleidoItemManager_CycleItemPage(struct PlayState* play);
void KaleidoItemManager_HandleWheel(struct PlayState* play);
void KaleidoItemManager_DrawWheels(struct PlayState* play);

const S2HCustomItemDefinition* CustomItemRegistry_Find(const char* key);
const S2HGetItemEntry* CustomItemRegistry_FindGetItemEntry(const char* key);
uint16_t CustomItemRegistry_GetRuntimeId(const char* key);
const S2HCustomItemDefinition* CustomItemRegistry_FindByRuntimeId(uint16_t runtimeId);
uint32_t CustomItemRegistry_GetCount(void);
const S2HCustomItemDefinition* CustomItemRegistry_GetAt(uint32_t index);
bool CustomItemRegistry_SetOwned(const char* key, bool owned);
void CustomItemRegistry_ReceiveGetItem(const char* key);
bool CustomItemRegistry_IsOwned(const char* key);
bool CustomItemRegistry_SetWorn(const char* key, bool worn);
bool CustomItemRegistry_IsWorn(const char* key);
bool CustomItemRegistry_CanEquip(uint8_t button, const char* key);
bool CustomItemRegistry_Equip(uint8_t button, const char* key);
void CustomItemRegistry_Unequip(uint8_t button);
void CustomItemRegistry_CopyEquippedKey(uint8_t fromButton, uint8_t toButton);
uint8_t CustomItemRegistry_GetButtonVanillaItem(uint8_t button);
void CustomItemRegistry_EquipVanilla(uint8_t button, uint8_t item, uint8_t slot);
const char* CustomItemRegistry_GetEquippedKey(uint8_t button);
uint16_t CustomItemRegistry_GetEquippedRuntimeId(uint8_t button);
bool CustomItemRegistry_PressButtonItem(struct PlayState* play, struct Player* player, uint8_t button);
bool CustomItemRegistry_SelectPauseItem(const char* key);
const S2HCustomItemDefinition* CustomItemRegistry_GetPauseItem(void);
void CustomItemRegistry_PreparePauseMessage(void);
const S2HCustomItemDefinition* CustomItemRegistry_GetMessageItem(void);
const S2HCustomItemDefinition* CustomItemRegistry_GetActive(void);
const char* CustomItemRegistry_GetHeldKey(void);
bool CustomItemRegistry_SetIconPath(const char* key, const char* path);
bool CustomItemRegistry_SetNamePath(const char* key, const char* path);
bool CustomItemRegistry_SetText(const char* key, S2HItemTextKind kind, const char* text);
int32_t CustomItemRegistry_GetAmmo(const char* key);
uint8_t CustomItemRegistry_GetActiveMeleeWeapon(void);
uint8_t CustomItemRegistry_GetHeldMeleeWeapon(void);
uint8_t CustomItemRegistry_GetActiveModelGroup(void);
void CustomItemRegistry_InitHeld(struct PlayState* play, struct Player* player);
int32_t CustomItemRegistry_UpdateHeld(struct Player* player, struct PlayState* play);
void CustomItemRegistry_DrawHeld(struct Player* player, struct PlayState* play);
const char* CustomItemRegistry_GetFirstPersonModel(void);
void CustomItemRegistry_HoldHeld(void);
bool CustomItemRegistry_BindActor(struct Actor* actor, const char* key);
void CustomItemRegistry_UnbindActor(struct Actor* actor);
const char* CustomItemRegistry_GetActorItem(struct Actor* actor);
bool CustomItemRegistry_Give(struct PlayState* play, const char* key);
bool CustomItemRegistry_ShowTextbox(struct PlayState* play, const char* text, bool autoFormat);

#ifdef __cplusplus
}

#include <string>
#include <vector>

void CustomItemRegistry_Init();
void CustomItemRegistry_RegisterAppearanceDrawing();
std::string CustomItemRegistry_GetOwner(const char* key);
std::vector<std::string> CustomItemRegistry_ListWorn();
std::vector<std::string> CustomItemRegistry_ListOwned();
std::vector<std::string> CustomItemRegistry_ListKeys();
std::string CustomItemRegistry_GetDisplayName(const char* key);
std::vector<const S2HCustomPickupVariant*> CustomItemRegistry_ListPickupVariants(const char* itemKey);
void CustomItemRegistry_SetDrawingPlayer(Player* player);
Player* CustomItemRegistry_GetDrawingPlayer();
void KaleidoItemManager_Init();
void CustomItemRegistry_SetCurrentMod(const std::string& name);
void CustomItemRegistry_ClearCurrentMod();
#endif

#endif
