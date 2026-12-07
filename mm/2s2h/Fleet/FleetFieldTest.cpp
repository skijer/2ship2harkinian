#include "FleetFieldTest.h"
#include "FleetForeignItems.h"
#include "FleetPortal.h"
#include "FleetItemDraw.h"
#include "FleetRuntime.h"

#include <algorithm>
#include <iterator>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>

#include "2s2h/CustomItem/CustomItem.h"
#include "2s2h/Enhancements/Saving/SavingEnhancements.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "2s2h/ModApi/RandoItems/RandoItems.h"
#include "2s2h/Rando/Rando.h"
#include "2s2h/SaveManager/SaveSections.h"
#include "2s2h/ShipInit.hpp"

extern "C" {
#include "z64.h"
#include "functions.h"
#include "variables.h"
#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
extern PlayState* gPlayState;
}

#include "CrossEntranceMmGrottos.h"

namespace {

struct Travel {
    std::string mode;
    int32_t entrance;
    std::string passage;
};

constexpr int32_t kGrottoHoleExit = 0xFFFF;
constexpr int kRainOnLinkEvery = 3;
constexpr float kRainRadius = 220.0f;
constexpr float kRainHeight = 160.0f;
constexpr float kOnLinkHeight = 20.0f;
constexpr int kMessageCloseFrames = 600;
constexpr size_t kShowcaseBatch = 24;
constexpr int kShowcaseDrawFrames = 45;
constexpr int kShowcaseTextFrames = 30;
constexpr u16 kNoShownSlot = 0xFF;
constexpr const char* kItemUnequipCvar = "gEnhancements.Equipment.ItemUnequip";

enum class ShowcasePhase { NotStarted, Drawing, Texts, Done };

// Draws every foreign item in a real frame next to Link, then opens each one's get-item text until its icon draws.
struct Showcase {
    ShowcasePhase phase = ShowcasePhase::NotStarted;
    std::vector<std::string> keys;
    std::set<std::string> shownIcons;
    size_t next = 0;
    size_t texts = 0;
    int frames = 0;
};

std::optional<Travel> sTravel;
Showcase sShowcase;
bool sIsButtonCheckQueued = false;
nlohmann::json sButtonCheck;
std::string sTravelResult = "idle";
std::optional<std::string> sSave;
std::string sSaveResult = "idle";
std::optional<int> sRainCount;
std::vector<Actor*> sRainDrops;
std::set<RandoCheckId> sRained;
int sMessageCloseFrames = 0;
int sNudgeFrames = 0;
s8 sNudgeStickX = 0;
s8 sNudgeStickY = 0;
bool sIsDriving = false;

bool IsPlaying() {
    return gPlayState != nullptr && gGameState == &gPlayState->state && gSaveContext.gameMode == GAMEMODE_NORMAL;
}

void HoldStick() {
    if (sNudgeFrames <= 0) {
        return;
    }
    --sNudgeFrames;
    Input& input = gPlayState->state.input[0];
    input.cur.stick_x = sNudgeStickX;
    input.cur.stick_y = sNudgeStickY;
    input.rel.stick_x = sNudgeStickX;
    input.rel.stick_y = sNudgeStickY;
}

// Runs after the pad is read and before Play. Walks drive Link into water and voids on purpose, so he keeps a full
// heart bar every frame instead of reaching a game over.
void DriveTestFrame() {
    if (!IsPlaying()) {
        return;
    }
    gSaveContext.save.saveInfo.playerData.health = gSaveContext.save.saveInfo.playerData.healthCapacity;
    HoldStick();
}

void StartDriving() {
    if (sIsDriving) {
        return;
    }
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameStateMainStart>(DriveTestFrame);
    sIsDriving = true;
}

void Nudge(const nlohmann::json& input) {
    sNudgeStickX = static_cast<s8>(input.value("x", 0));
    sNudgeStickY = static_cast<s8>(input.value("y", 0));
    sNudgeFrames = input.value("frames", 0);
}

bool IsTransitioning(const PlayState* play) {
    return play->transitionTrigger != TRANS_TRIGGER_OFF || play->transitionMode != TRANS_MODE_OFF;
}

// Mirrors the player's scene-exit code: an exit of 0xFFFF climbs out of a grotto through its hole.
void TakeSceneExit(PlayState* play, int32_t exit) {
    if (exit == kGrottoHoleExit) {
        gSaveContext.respawnFlag = 4;
        play->nextEntrance = gSaveContext.respawn[RESPAWN_MODE_UNK_3].entrance;
        play->transitionType = TRANS_TYPE_FADE_WHITE;
        gSaveContext.nextTransitionType = TRANS_TYPE_FADE_WHITE;
    } else {
        play->nextEntrance = static_cast<u16>(exit);
        gSaveContext.retainWeatherMode = true;
        Scene_SetExitFade(play);
    }
    play->transitionTrigger = TRANS_TRIGGER_START;
}

int32_t SceneExitFor(int32_t logicalExit) {
    const auto* grotto = ComboCrossMmCatalogue::FindGrottoByExit(logicalExit);
    if (grotto == nullptr) {
        return logicalExit;
    }
    return grotto->holeReturn ? kGrottoHoleExit : ComboCrossMmCatalogue::GrottoSeasonEntrance(grotto->nativeReturn);
}

void Warp(PlayState* play, int32_t entrance) {
    gSaveContext.respawnFlag = 0;
    play->transitionType = TRANS_TYPE_FADE_BLACK;
    gSaveContext.nextTransitionType = TRANS_TYPE_FADE_BLACK;
    FleetRuntime_SkipNextRoute();
    play->nextEntrance = static_cast<u16>(FleetRuntime_Materialize(entrance));
    play->transitionTrigger = TRANS_TRIGGER_START;
}

// Falling into a hole stores the hole as the way back and loads the grotto, as Door_Ana does.
void Enter(PlayState* play, int32_t entrance) {
    if (ComboCrossMmCatalogue::FindGrottoByEntry(entrance) == nullptr) {
        TakeSceneExit(play, entrance);
        return;
    }
    play->nextEntrance = static_cast<u16>(FleetRuntime_Materialize(entrance));
    play->transitionTrigger = TRANS_TRIGGER_START;
}

bool RunTravel(PlayState* play, const Travel& travel) {
    if (travel.mode == "field") {
        Warp(play, ENTRANCE(TERMINA_FIELD, 0));
        return true;
    }
    if (travel.mode == "warp") {
        Warp(play, travel.entrance);
        return true;
    }
    if (travel.mode == "enter") {
        Enter(play, travel.entrance);
        return true;
    }
    if (travel.mode == "exit") {
        TakeSceneExit(play, SceneExitFor(travel.entrance));
        return true;
    }
    if (travel.mode == "passage") {
        FleetPortal_RequestDeparture(travel.passage.c_str());
        return true;
    }
    return false;
}

bool IsForeignItem(RandoItemId item) {
    const char* key = RandoItems_GetKey(item);
    return key != nullptr && std::strncmp(key, "fleet:", 6) == 0;
}

std::vector<RandoCheckId> ListRainChecks() {
    std::vector<RandoCheckId> foreign;
    std::vector<RandoCheckId> native;
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const auto check = static_cast<RandoCheckId>(id);
        const RandoSaveCheck& saved = RANDO_SAVE_CHECKS[check];
        if (!saved.shuffled || saved.obtained || saved.eligible || sRained.contains(check)) {
            continue;
        }
        (IsForeignItem(saved.randoItemId) ? foreign : native).push_back(check);
    }
    foreign.insert(foreign.end(), native.begin(), native.end());
    return foreign;
}

void CollectRainDrop(Actor* actor, PlayState* play) {
    RANDO_SAVE_CHECKS[CUSTOM_ITEM_PARAM].eligible = true;
}

void DrawRainDrop(Actor* actor, PlayState* play) {
    const auto check = static_cast<RandoCheckId>(CUSTOM_ITEM_PARAM);
    Matrix_Scale(30.0f, 30.0f, 30.0f, MTXMODE_APPLY);
    Rando::DrawItem(Rando::ConvertItem(RANDO_SAVE_CHECKS[check].randoItemId, check), check, actor);
}

void ClearRain(PlayState* play) {
    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_MISC].first; actor != nullptr; actor = actor->next) {
        if (std::find(sRainDrops.begin(), sRainDrops.end(), actor) != sRainDrops.end()) {
            Actor_Kill(actor);
        }
    }
    sRainDrops.clear();
}

// Drops seed checks the way shuffled grass does: every third lands on Link and is collected, the rest only draw.
void RainItems(PlayState* play, int count) {
    ClearRain(play);
    const Vec3f feet = GET_PLAYER(play)->actor.world.pos;
    const std::vector<RandoCheckId> checks = ListRainChecks();
    const int total = std::min<int>(count, static_cast<int>(checks.size()));
    for (int i = 0; i < total; i++) {
        const bool isOnLink = i % kRainOnLinkEvery == 0;
        const s16 angle = static_cast<s16>(i * 0x10000 / std::max(total, 1));
        const float radius = isOnLink ? 0.0f : kRainRadius;
        const s16 flags = CustomItem::KILL_ON_TOUCH | (isOnLink ? 0 : CustomItem::TOSS_ON_SPAWN);
        EnItem00* drop = CustomItem::Spawn(feet.x + Math_SinS(angle) * radius,
                                           feet.y + (isOnLink ? kOnLinkHeight : kRainHeight),
                                           feet.z + Math_CosS(angle) * radius, 0, flags, static_cast<s16>(checks[i]),
                                           CollectRainDrop, DrawRainDrop);
        if (drop != nullptr) {
            sRainDrops.push_back(&drop->actor);
            sRained.insert(checks[i]);
        }
    }
    sMessageCloseFrames = kMessageCloseFrames;
}

void CloseRainMessages(PlayState* play) {
    if (sMessageCloseFrames <= 0) {
        return;
    }
    --sMessageCloseFrames;
    const u8 state = Message_GetState(&play->msgCtx);
    if (play->msgCtx.msgMode != MSGMODE_NONE && state != TEXT_STATE_CLOSING && state != TEXT_STATE_NONE) {
        Message_CloseTextbox(play);
    }
}

int CountCollected() {
    return static_cast<int>(std::count_if(sRained.begin(), sRained.end(), [](RandoCheckId check) {
        return RANDO_SAVE_CHECKS[check].obtained;
    }));
}

void DrawShowcaseDrop(Actor* actor, PlayState* play) {
    const size_t index = static_cast<size_t>(CUSTOM_ITEM_PARAM);
    if (index >= sShowcase.keys.size()) {
        return;
    }
    Matrix_Scale(30.0f, 30.0f, 30.0f, MTXMODE_APPLY);
    CustomItemRegistry_DrawAcquisition(sShowcase.keys[index].c_str(), play);
}

void DrawNextShowcaseBatch(PlayState* play) {
    ClearRain(play);
    if (sShowcase.next == sShowcase.keys.size()) {
        sShowcase.phase = ShowcasePhase::Texts;
        sShowcase.next = 0;
        return;
    }
    const Vec3f feet = GET_PLAYER(play)->actor.world.pos;
    const size_t end = std::min(sShowcase.next + kShowcaseBatch, sShowcase.keys.size());
    for (size_t index = sShowcase.next; index < end; index++) {
        const s16 angle = static_cast<s16>((index - sShowcase.next) * 0x10000 / kShowcaseBatch);
        EnItem00* drop = CustomItem::Spawn(feet.x + Math_SinS(angle) * kRainRadius, feet.y + kRainHeight,
                                           feet.z + Math_CosS(angle) * kRainRadius, 0, CustomItem::TOSS_ON_SPAWN,
                                           static_cast<s16>(index), nullptr, DrawShowcaseDrop);
        if (drop != nullptr) {
            sRainDrops.push_back(&drop->actor);
        }
    }
    sShowcase.next = end;
    sShowcase.frames = kShowcaseDrawFrames;
}

void ShowNextShowcaseText(PlayState* play) {
    if (play->msgCtx.msgMode != MSGMODE_NONE) {
        if (Message_GetState(&play->msgCtx) != TEXT_STATE_CLOSING) {
            Message_CloseTextbox(play);
        }
        return;
    }
    while (sShowcase.next < sShowcase.keys.size()) {
        const std::string& key = sShowcase.keys[sShowcase.next++];
        const char* icon = CustomItemRegistry_ResolveTexture(key.c_str(), S2H_ITEM_ICON_TEXTBOX);
        if (icon == nullptr || !sShowcase.shownIcons.insert(icon).second) {
            continue;
        }
        if (CustomItemRegistry_ShowGetItemText(play, key.c_str())) {
            ++sShowcase.texts;
            sShowcase.frames = kShowcaseTextFrames;
            return;
        }
    }
    sShowcase.phase = ShowcasePhase::Done;
}

void AdvanceShowcase(PlayState* play) {
    if (sShowcase.frames > 0) {
        --sShowcase.frames;
        return;
    }
    switch (sShowcase.phase) {
        case ShowcasePhase::Drawing:
            DrawNextShowcaseBatch(play);
            break;
        case ShowcasePhase::Texts:
            ShowNextShowcaseText(play);
            break;
        default:
            break;
    }
}

const char* ShowcasePhaseName() {
    switch (sShowcase.phase) {
        case ShowcasePhase::NotStarted:
            return "notStarted";
        case ShowcasePhase::Drawing:
            return "drawing";
        case ShowcasePhase::Texts:
            return "texts";
        case ShowcasePhase::Done:
            return "done";
        default:
            return "unknown";
    }
}

bool IsOnAnyButton(const std::string& key) {
    for (uint8_t button = 0; button < S2H_ITEM_BUTTON_COUNT; button++) {
        const char* equipped = CustomItemRegistry_GetEquippedKey(button);
        if (equipped != nullptr && key == equipped) {
            return true;
        }
    }
    return false;
}

// Owns the first C-button custom item that is free and usable now; the caller restores ownership.
std::string BorrowCButtonItem(bool* wasOwned) {
    for (const std::string& key : CustomItemRegistry_ListKeys()) {
        const S2HCustomItemDefinition* definition = CustomItemRegistry_Find(key.c_str());
        const uint32_t needed = S2H_CUSTOM_ITEM_EQUIPPABLE | S2H_CUSTOM_ITEM_C_BUTTON;
        if (definition == nullptr || (definition->flags & needed) != needed || IsOnAnyButton(key)) {
            continue;
        }
        *wasOwned = CustomItemRegistry_IsOwned(key.c_str());
        CustomItemRegistry_SetOwned(key.c_str(), true);
        if (CustomItemRegistry_IsUsableNow(key.c_str())) {
            return key;
        }
        CustomItemRegistry_SetOwned(key.c_str(), *wasOwned);
    }
    return "";
}

bool IsKeySavedOnButton(const nlohmann::json& saveFile, const std::string& key, uint8_t button) {
    const nlohmann::json equipped = saveFile.value(nlohmann::json::json_pointer("/sections/owl/customItems/equipped"),
                                                   nlohmann::json::array());
    return std::any_of(equipped.begin(), equipped.end(), [&](const nlohmann::json& entry) {
        return entry.value("button", -1) == button && entry.value("key", "") == key;
    });
}

void SetItemUnequip(int value) {
    CVarSetInteger(kItemUnequipCvar, value);
    // Fleet's settings sync re-registers the hook after the ModApi's, which is the order that cleared the button.
    ShipInit::Init(kItemUnequipCvar);
}

// Item Unequip must not undo a custom equip, and a key whose button was overwritten must not reach the save.
nlohmann::json CheckCustomButtons(PlayState* play) {
    constexpr uint8_t button = S2H_ITEM_BUTTON_C_FIRST;
    bool wasOwned = false;
    const std::string key = BorrowCButtonItem(&wasOwned);
    if (key.empty()) {
        return { { "passed", true }, { "skipped", "no free C-button custom item" } };
    }
    const char* previous = CustomItemRegistry_GetEquippedKey(button);
    const std::string previousKey = previous != nullptr ? previous : "";
    const u8 previousItem = BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT);
    const u8 previousSlot = C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT);
    const int previousUnequip = CVarGetInteger(kItemUnequipCvar, 0);

    SetItemUnequip(1);
    const bool isEquipped = CustomItemRegistry_Equip(button, key.c_str());
    play->pauseCtx.equipTargetCBtn = PAUSE_EQUIP_C_LEFT;
    GameInteractor_Should(VB_KALEIDO_EQUIP_ITEM_TO_BUTTON, true, kNoShownSlot, ITEM_CUSTOM);
    const char* kept = CustomItemRegistry_GetEquippedKey(button);
    const bool isKept = kept != nullptr && key == kept;

    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_NONE;
    nlohmann::json saveFile;
    SaveSections_Write(saveFile, true);
    const bool isGhostSaved = IsKeySavedOnButton(saveFile, key, button);

    CustomItemRegistry_Unequip(button);
    if (previousKey.empty()) {
        BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = previousItem;
        C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) = previousSlot;
        Interface_LoadItemIconImpl(play, EQUIP_SLOT_C_LEFT);
    } else {
        CustomItemRegistry_Equip(button, previousKey.c_str());
    }
    CustomItemRegistry_SetOwned(key.c_str(), wasOwned);
    SetItemUnequip(previousUnequip);
    return { { "passed", isEquipped && isKept && !isGhostSaved },
             { "key", key },
             { "equipped", isEquipped },
             { "keptAfterItemUnequip", isKept },
             { "ghostSaved", isGhostSaved } };
}

constexpr float kPhotoDistance = 60.0f;
constexpr float kPhotoScale = 0.25f;
constexpr int kPhotoSettleFrames = 2;

// One item at a time in front of the camera, drawn by Fleet's own item drawing, for fleet-test to photograph.
struct Photo {
    std::string owner;
    std::string item;
    bool isQueued = false;
    int frames = 0;
    u32 serial = 0;
};

Photo sPhoto;
bool sIsPhotoHooked = false;

Vec3f FindPhotoSpot(PlayState* play) {
    const Vec3f& eye = play->view.eye;
    const Vec3f& at = play->view.at;
    const Vec3f toward = { at.x - eye.x, at.y - eye.y, at.z - eye.z };
    const float length = std::max(1.0f, sqrtf(toward.x * toward.x + toward.y * toward.y + toward.z * toward.z));
    return { eye.x + toward.x / length * kPhotoDistance, eye.y + toward.y / length * kPhotoDistance,
             eye.z + toward.z / length * kPhotoDistance };
}

// OPEN_DISPS redeclares these inside the function; repeating them here as C keeps the link undecorated.
extern "C" {
void FrameInterpolation_RecordOpenChild(const void* a, int b);
void FrameInterpolation_RecordCloseChild(void);
}

// The corner square tells fleet-test which request this frame shows: in turbo the framebuffer can lag behind.
void DrawPhotoMarker(PlayState* play) {
    const u8 red = static_cast<u8>((sPhoto.serial & 31) << 3);
    const u8 green = static_cast<u8>(((sPhoto.serial >> 5) & 31) << 3);
    const u16 colour = GPACK_RGBA5551(red, green, 248, 1);
    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCycleType(OVERLAY_DISP++, G_CYC_FILL);
    gDPSetRenderMode(OVERLAY_DISP++, G_RM_NOOP, G_RM_NOOP2);
    gDPSetFillColor(OVERLAY_DISP++, (colour << 16) | colour);
    gDPFillRectangle(OVERLAY_DISP++, 0, 0, 7, 7);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCycleType(OVERLAY_DISP++, G_CYC_1CYCLE);
    CLOSE_DISPS(play->state.gfxCtx);
}

// Drawn with the world and not as an actor, so nothing can collect it or open a textbox.
// Lit like an actor at the spot; the lights left by the last drawn actor could be anything.
void LightPhotoSpot(PlayState* play, Vec3f& spot) {
    Lights* lights = LightContext_NewLights(&play->lightCtx, play->state.gfxCtx);
    Lights_BindAll(lights, play->lightCtx.listHead, &spot, play);
    Lights_Draw(lights, play->state.gfxCtx);
}

void DrawPhotoItemInWorld() {
    if (sPhoto.item.empty() || !IsPlaying()) {
        return;
    }
    PlayState* play = gPlayState;
    Vec3f spot = FindPhotoSpot(play);
    LightPhotoSpot(play, spot);
    Matrix_Push();
    Matrix_Translate(spot.x, spot.y, spot.z, MTXMODE_NEW);
    Matrix_Scale(kPhotoScale, kPhotoScale, kPhotoScale, MTXMODE_APPLY);
    FleetItemDraw_DrawForeign(play, sPhoto.owner.c_str(), sPhoto.item.c_str());
    Matrix_Pop();
    DrawPhotoMarker(play);
}

// The camera looks at Link's head, so he would stand right behind every photographed item.
void HidePlayerDuringPhoto(PlayState* play) {
    static ActorFunc hiddenDraw = nullptr;
    Player* player = GET_PLAYER(play);
    if (player == nullptr) {
        return;
    }
    const bool isPhotographing = !sPhoto.item.empty();
    if (isPhotographing && player->actor.draw != nullptr) {
        hiddenDraw = player->actor.draw;
        player->actor.draw = nullptr;
    } else if (!isPhotographing && hiddenDraw != nullptr && player->actor.draw == nullptr) {
        player->actor.draw = hiddenDraw;
        hiddenDraw = nullptr;
    }
}

// A textbox left open by a delivery would cover every photo, and a hidden game has nobody to close it.
void AdvancePhoto(PlayState* play) {
    const bool isTextboxOpen = play->msgCtx.msgMode != MSGMODE_NONE;
    if (!sPhoto.item.empty() && isTextboxOpen && Message_GetState(&play->msgCtx) != TEXT_STATE_CLOSING) {
        Message_CloseTextbox(play);
    }
    if (!sIsPhotoHooked) {
        GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayDrawEnd>(DrawPhotoItemInWorld);
        sIsPhotoHooked = true;
    }
    HidePlayerDuringPhoto(play);
    if (sPhoto.isQueued) {
        sPhoto.isQueued = false;
        sPhoto.frames = 0;
    } else if (!sPhoto.item.empty()) {
        sPhoto.frames++;
    }
}

enum class ShowPhase { Idle, Queued, Started, Showing, Done, Unknown };

// A real get-item for fleet-test's review: Link holds the item up with its own textbox, as from a chest.
struct GetItemShow {
    std::string item;
    std::string owner;
    std::string label;
    ShowPhase phase = ShowPhase::Idle;
    int quietFrames = 0;
};

constexpr int kShowQuietFrames = 10;
constexpr const char* kShowGame = "mm";
constexpr RandoCheckId kShowCheck = RC_CLOCK_TOWN_EAST_UPPER_CHEST;

GetItemShow sShow;
// Each item is shown against the save as it stood before, so earlier gifts cannot turn later ones into junk.
Save sSaveBeforeShow;

bool IsShowingGetItem(PlayState* play) {
    const Player* player = GET_PLAYER(play);
    return (player->stateFlags1 & PLAYER_STATE1_400) || play->msgCtx.msgMode != MSGMODE_NONE ||
           RANDO_SAVE_CHECKS[kShowCheck].eligible;
}

// Owned items, starting ones included, would turn their own get-item into junk; the save comes back afterwards.
void EmptyInventory() {
    Inventory& inventory = gSaveContext.save.saveInfo.inventory;
    std::fill(std::begin(inventory.items), std::end(inventory.items), ITEM_NONE);
    std::fill(std::begin(inventory.ammo), std::end(inventory.ammo), 0);
    std::fill(std::begin(inventory.dungeonItems), std::end(inventory.dungeonItems), 0);
    inventory.upgrades = 0;
    inventory.questItems = 0;
    gSaveContext.save.saveInfo.equips.equipment = 0;
}

// The randomizer's own check queue hands it over, so the model and text are the ones a chest would show.
void StartGetItemShow(PlayState* play) {
    // The other game's items come as a check holding them would hand them over, through Fleet.
    const RandoItemId item =
        sShow.owner == kShowGame
            ? FleetItemDraw_FindItem(sShow.item.c_str())
            : static_cast<RandoItemId>(RandoItems_GetRandoGet(
                  FleetForeignItems_RegisterLoose(sShow.owner, sShow.item, sShow.label).c_str()));
    if (item <= RI_UNKNOWN) {
        sShow.phase = ShowPhase::Unknown;
        return;
    }
    if (IsShowingGetItem(play) || Player_InCsMode(play)) {
        return;
    }
    sSaveBeforeShow = gSaveContext.save;
    EmptyInventory();
    RandoSaveCheck& check = RANDO_SAVE_CHECKS[kShowCheck];
    check.randoItemId = item;
    check.obtained = false;
    check.cycleObtained = false;
    check.eligible = true;
    sShow.phase = ShowPhase::Started;
}

// The review reads each get-item text whole: what pressing B does while the text is still crawling.
void FillTextBox(PlayState* play) {
    MessageContext* msgCtx = &play->msgCtx;
    if (msgCtx->msgMode != MSGMODE_TEXT_DISPLAYING || msgCtx->textUnskippable || msgCtx->textboxSkipped) {
        return;
    }
    msgCtx->textboxSkipped = true;
    msgCtx->textDrawPos = msgCtx->decodedTextLen;
}

// The clock keeps running: a save restored with an earlier time breaks schedules (Kafei divides by zero).
void RestoreSaveKeepingTime() {
    const Save now = gSaveContext.save;
    gSaveContext.save = sSaveBeforeShow;
    gSaveContext.save.time = now.time;
    gSaveContext.save.isNight = now.isNight;
    gSaveContext.save.day = now.day;
    gSaveContext.save.eventDayCount = now.eventDayCount;
}

// Finished once Link has been free of the item and its textbox for a moment.
void AdvanceGetItemShow(PlayState* play) {
    switch (sShow.phase) {
        case ShowPhase::Queued:
            StartGetItemShow(play);
            break;
        case ShowPhase::Started:
        case ShowPhase::Showing:
            if (IsShowingGetItem(play)) {
                FillTextBox(play);
                sShow.phase = ShowPhase::Showing;
                sShow.quietFrames = 0;
            } else if (++sShow.quietFrames >= kShowQuietFrames) {
                RestoreSaveKeepingTime();
                sShow.phase = ShowPhase::Done;
            }
            break;
        case ShowPhase::Idle:
        case ShowPhase::Done:
        case ShowPhase::Unknown:
            break;
        default:
            sShow.phase = ShowPhase::Unknown;
            break;
    }
}

const char* ShowPhaseName() {
    switch (sShow.phase) {
        case ShowPhase::Idle:
            return "idle";
        case ShowPhase::Queued:
            return "queued";
        case ShowPhase::Started:
            return "started";
        case ShowPhase::Showing:
            return "showing";
        case ShowPhase::Done:
            return "done";
        case ShowPhase::Unknown:
            return "unknown";
        default:
            return "invalid";
    }
}

nlohmann::json Status() {
    const bool isPlaying = IsPlaying();
    nlohmann::json status = { { "playing", isPlaying },
                              { "scene", isPlaying ? static_cast<int>(gPlayState->sceneId) : -1 },
                              { "transitioning", isPlaying && IsTransitioning(gPlayState) },
                              { "travel", sTravel ? "queued" : sTravelResult },
                              { "save", sSave ? "queued" : sSaveResult },
                              { "rained", sRained.size() },
                              { "collected", CountCollected() },
                              { "showcase",
                                { { "phase", ShowcasePhaseName() },
                                  { "keys", sShowcase.keys.size() },
                                  { "texts", sShowcase.texts } } },
                              { "photo",
                                { { "item", sPhoto.item },
                                  { "marked", true },
                                  { "ready", !sPhoto.isQueued && sPhoto.frames >= kPhotoSettleFrames && IsPlaying() &&
                                                gPlayState->msgCtx.msgMode == MSGMODE_NONE } } },
                              { "getItem", { { "item", sShow.item }, { "phase", ShowPhaseName() } } },
                              { "slowestSaveMs", FleetRuntime_SlowestSaveMilliseconds() } };
    if (!sButtonCheck.is_null()) {
        status["buttons"] = sButtonCheck;
    }
    if (isPlaying) {
        const Player* player = GET_PLAYER(gPlayState);
        const Vec3f& pos = player->actor.world.pos;
        status["player"] = { pos.x, pos.y, pos.z };
        status["grounded"] = (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
        status["free"] = !Player_InCsMode(gPlayState) && gPlayState->csCtx.state == CS_STATE_IDLE;
        status["nudging"] = sNudgeFrames > 0;
        status["msgMode"] = gPlayState->msgCtx.msgMode;
        status["pause"] = gPlayState->pauseCtx.state;
    }
    return status;
}

// The owl save the pause menu and autosave make.
bool SaveAtOwl(PlayState* play) {
    if (!SavingEnhancements_CanSave()) {
        return false;
    }
    const bool wasOwlSave = gSaveContext.save.isOwlSave;
    const int32_t file = gSaveContext.fileNum * FLASH_SAVE_MAIN_MULTIPLIER;
    gSaveContext.save.isOwlSave = true;
    SavingEnhancements_PersistSaveEntranceInfo();
    Play_SaveCycleSceneFlags(play);
    gSaveContext.save.saveInfo.playerData.savedSceneId = play->sceneId;
    func_8014546C(&play->sramCtx);
    Sram_SetFlashPagesOwlSave(&play->sramCtx, gFlashOwlSaveStartPages[file], gFlashOwlSaveNumPages[file]);
    Sram_StartWriteToFlashOwlSave(&play->sramCtx);
    gSaveContext.save.isOwlSave = wasOwlSave;
    SavingEnhancements_ClearSaveEntranceInfo();
    return true;
}

// The save the Song of Time makes before its cutscene: Link stays where he is, on the clock he had.
void SaveEndOfCycle(PlayState* play) {
    const int32_t cutsceneIndex = gSaveContext.save.cutsceneIndex;
    const int32_t day = gSaveContext.save.day;
    const uint16_t time = CURRENT_TIME;
    const int32_t file = gSaveContext.fileNum * FLASH_SAVE_MAIN_MULTIPLIER;
    Sram_SaveEndOfCycle(play);
    gSaveContext.timerStates[TIMER_ID_MOON_CRASH] = TIMER_STATE_OFF;
    func_8014546C(&play->sramCtx);
    gSaveContext.save.day = day;
    gSaveContext.save.time = time;
    gSaveContext.save.cutsceneIndex = cutsceneIndex;
    Sram_SetFlashPagesDefault(&play->sramCtx, gFlashSaveStartPages[file], gFlashSpecialSaveNumPages[file]);
    Sram_StartWriteToFlashDefault(&play->sramCtx);
}

bool RunSave(PlayState* play, const std::string& mode) {
    if (mode == "owl") {
        return SaveAtOwl(play);
    }
    if (mode == "cycle") {
        SaveEndOfCycle(play);
        return true;
    }
    if (mode == "moonCrash") {
        Sram_ResetSaveFromMoonCrash(&play->sramCtx);
        return true;
    }
    return false;
}

} // namespace

// Local probe runs ask for turbo from the environment; Fleet's field tests toggle it with TestTurbo.
static bool sIsTurbo = std::getenv("S2H_TEST_TURBO") != nullptr;

bool FleetFieldTest_IsTurbo() {
    return sIsTurbo;
}

std::optional<std::string> FleetFieldTest_Request(const std::string& request, const nlohmann::json& input) {
    if (request == "TestTurbo") {
        sIsTurbo = input.value("on", false);
        return nlohmann::json{ { "turbo", sIsTurbo } }.dump();
    }
    if (request == "TestItemPhoto") {
        sPhoto = { input.value("owner", std::string{}), input.value("item", std::string{}), true, 0,
                   input.value("serial", 0u) };
        return nlohmann::json{ { "queued", sPhoto.item } }.dump();
    }
    if (request == "TestGetItem") {
        const std::string item = input.value("item", std::string{});
        sShow = { item, input.value("owner", std::string(kShowGame)), input.value("label", item), ShowPhase::Queued, 0 };
        return Status().dump();
    }
    if (request == "TestItemAssets") {
        auto assets = nlohmann::json::object();
        for (const auto& item : input.value("items", nlohmann::json::array())) {
            if (item.is_string()) {
                assets[item.get<std::string>()] = FleetItemDraw_DescribeIcon(item.get<std::string>().c_str());
            }
        }
        return nlohmann::json{ { "assets", assets } }.dump();
    }
    if (request == "TestOwns") {
        return nlohmann::json{ { "owned", FleetRuntime_ReadOwnership(input.value("items", nlohmann::json::array())) } }
            .dump();
    }
    if (request == "TestTravel") {
        sTravel = Travel{ input.value("mode", ""), input.value("entrance", -1), input.value("passage", "") };
        sTravelResult = "queued";
    } else if (request == "TestSave") {
        sSave = input.value("mode", "owl");
        sSaveResult = "queued";
    } else if (request == "TestItemRain") {
        sRainCount = input.value("count", 24);
    } else if (request == "TestNudge") {
        Nudge(input);
    } else if (request == "TestForeignShowcase") {
        sShowcase = { ShowcasePhase::Drawing, FleetForeignItems_ListKeys() };
    } else if (request == "TestCustomButtons") {
        sButtonCheck = nullptr;
        sIsButtonCheckQueued = true;
    } else if (request != "TestStatus") {
        return std::nullopt;
    }
    if (request != "TestStatus") {
        StartDriving();
    }
    return Status().dump();
}

void FleetFieldTest_FrameEnd() {
    if (!IsPlaying()) {
        return;
    }
    PlayState* play = gPlayState;
    CloseRainMessages(play);
    if (IsTransitioning(play) || play->pauseCtx.state != PAUSE_STATE_OFF) {
        return;
    }
    AdvancePhoto(play);
    AdvanceGetItemShow(play);
    if (sShowcase.phase == ShowcasePhase::Drawing || sShowcase.phase == ShowcasePhase::Texts) {
        AdvanceShowcase(play);
        return;
    }
    if (play->msgCtx.msgMode != MSGMODE_NONE) {
        return;
    }
    if (sIsButtonCheckQueued) {
        sButtonCheck = CheckCustomButtons(play);
        sIsButtonCheckQueued = false;
    }
    if (sTravel) {
        sTravelResult = RunTravel(play, *sTravel) ? "started" : "unknown mode " + sTravel->mode;
        sTravel.reset();
    }
    if (sSave && play->sramCtx.status == 0) {
        sSaveResult = RunSave(play, *sSave) ? "done " + *sSave : "refused " + *sSave;
        sSave.reset();
    }
    if (sRainCount) {
        RainItems(play, *sRainCount);
        sRainCount.reset();
    }
}
