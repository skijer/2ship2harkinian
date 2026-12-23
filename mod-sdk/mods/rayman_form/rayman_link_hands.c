#include "rayman_link_hands.h"

#include "rayman_held_item_mesh.h"
#include "rayman_items.h"
#include "rayman_limb_trace.h"
#include "rayman_mask.h"
#include "rayman_model.h"
#include "rayman_parts.h"
#include "rayman_retarget.h"

typedef struct LimbAnchor {
    RaymanPartGroup group;
    int32_t limb;
} LimbAnchor;

static const LimbAnchor kLimbAnchors[] = {
    { RAYMAN_PART_HEAD, PLAYER_LIMB_HEAD },           { RAYMAN_PART_RIGHT_HAND, PLAYER_LIMB_RIGHT_HAND },
    { RAYMAN_PART_LEFT_HAND, PLAYER_LIMB_LEFT_HAND }, { RAYMAN_PART_RIGHT_FOOT, PLAYER_LIMB_RIGHT_FOOT },
    { RAYMAN_PART_LEFT_FOOT, PLAYER_LIMB_LEFT_FOOT },
};

// Drawn in place of a bare hand or head: Player_PostLimbDrawGameplay draws a held bottle, a Deku Stick and a mask only
// on a limb that still has a display list.
static Gfx sNothing[] = { gsSPEndDisplayList() };

static Vec3f sAnchors[PLAYER_LIMB_MAX];
static bool sHasAnchor[PLAYER_LIMB_MAX];
// Where Player_Draw would have put each moved limb, for the limb trace.
static Vec3f sLinkOrigins[PLAYER_LIMB_MAX];
static bool sIsDrawingLink;

static int32_t FindAnchorChannel(const RaymanPose* pose, RaymanPartGroup group) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const int16_t object = pose->objectIndex[channel];

        if (RaymanParts_GetGroup(object) == group && RaymanParts_IsAnchor(object)) {
            return (int32_t)channel;
        }
    }
    return -1;
}

void RaymanLinkHands_Place(const RaymanPose* pose, Vec3f position, int16_t yaw) {
    for (int32_t index = 0; index < ARRAY_COUNT(kLimbAnchors); index++) {
        const int32_t limb = kLimbAnchors[index].limb;
        const int32_t channel = FindAnchorChannel(pose, kLimbAnchors[index].group);

        sHasAnchor[limb] = channel >= 0;
        if (!sHasAnchor[limb]) {
            continue;
        }

        const Vec3f limbInPart = RaymanRetarget_GetLinkLimbInPart(pose->objectIndex[channel]);

        sAnchors[limb] = RaymanModel_GetChannelPoint(pose, (uint32_t)channel, limbInPart, position, yaw);
    }
    if (RaymanLimbTrace_IsOn()) {
        RaymanLimbTrace_LogPose(gPlayState, GET_PLAYER(gPlayState), pose, yaw);
    }
}

static bool IsLeftItemShown(const Player* player) {
    return player->leftHandType == PLAYER_MODELTYPE_LH_TWO_HAND_SWORD;
}

static bool IsRightItemShown(const Player* player) {
    switch (player->rightHandType) {
        case PLAYER_MODELTYPE_RH_BOW:
        case PLAYER_MODELTYPE_RH_INSTRUMENT:
        case PLAYER_MODELTYPE_RH_HOOKSHOT:
            return true;
        default:
            return false;
    }
}

// Cutscenes put the ocarina or a bottle in Link's hand without an item of Rayman's in use.
static bool ShouldDrawLinkItems(const Player* player) {
    return RaymanItems_IsLinkUsingItem() || IsLeftItemShown(player) || IsRightItemShown(player) ||
           player->leftHandType == PLAYER_MODELTYPE_LH_BOTTLE || player->itemAction == PLAYER_IA_DEKU_STICK ||
           RaymanMask_IsWorn(player);
}

void RaymanLinkHands_DrawLinkItems(PlayState* play, Player* player) {
    if (!ShouldDrawLinkItems(player)) {
        return;
    }
    // Rayman's own draw holds up the item Link shows or gets (rayman_item_get.c); Link's would draw it a second time.
    const s8 shownItem = player->getItemDrawIdPlusOne;

    player->getItemDrawIdPlusOne = GID_NONE + 1;
    sIsDrawingLink = true;
    player->actor.draw(&player->actor, play);
    sIsDrawingLink = false;
    player->getItemDrawIdPlusOne = shownItem;
}

// The limb hangs from its parent's matrix, current here; its joint offset is solved so its origin lands on Rayman.
static void MoveOntoRayman(int32_t limb, Vec3f* jointPosition) {
    MtxF parent;
    MtxF inverse;

    if (!sHasAnchor[limb]) {
        return;
    }
    Matrix_Get(&parent);
    SkinMatrix_Vec3fMtxFMultXYZ(&parent, jointPosition, &sLinkOrigins[limb]);
    if (SkinMatrix_Invert(&parent, &inverse) != 0) {
        return;
    }
    SkinMatrix_Vec3fMtxFMultXYZ(&inverse, &sAnchors[limb], jointPosition);
}

// The engine's own pick for the hand, its item kept and Link's fingers stripped; a bare hand leaves nothing.
static Gfx* KeepHeldItem(Gfx* handList, bool isItemShown) {
    if (!isItemShown || handList == NULL) {
        return sNothing;
    }
    return RaymanHeldItemMesh_RemoveLinkHand(gPlayState, handList);
}

static void ShowOnlyHeldItems(Player* player, s32 limbIndex, Gfx** dList, Gfx* limbDList, Vec3f* pos) {
    if (!sIsDrawingLink) {
        return;
    }
    const bool isFirstPerson = (player->stateFlags1 & PLAYER_STATE1_100000) != 0;

    switch (limbIndex) {
        case PLAYER_LIMB_LEFT_HAND:
            *dList = KeepHeldItem(*dList, IsLeftItemShown(player));
            MoveOntoRayman(limbIndex, pos);
            break;
        case PLAYER_LIMB_RIGHT_HAND:
            *dList = KeepHeldItem(*dList, IsRightItemShown(player) || isFirstPerson);
            MoveOntoRayman(limbIndex, pos);
            break;
        case PLAYER_LIMB_HEAD:
            *dList = sNothing;
            MoveOntoRayman(limbIndex, pos);
            break;
        case PLAYER_LIMB_LEFT_FOOT:
        case PLAYER_LIMB_RIGHT_FOOT:
            *dList = NULL;
            MoveOntoRayman(limbIndex, pos);
            break;
        default:
            *dList = NULL;
            break;
    }
}

static void TraceLinkLimb(Player* player, s32 limbIndex) {
    const bool isTraced = limbIndex == PLAYER_LIMB_LEFT_HAND || limbIndex == PLAYER_LIMB_RIGHT_HAND ||
                          limbIndex == PLAYER_LIMB_LEFT_FOOT || limbIndex == PLAYER_LIMB_RIGHT_FOOT;

    if (sIsDrawingLink && isTraced && sHasAnchor[limbIndex] && RaymanLimbTrace_IsOn()) {
        RaymanLimbTrace_LogDrawnLimb(gPlayState, limbIndex, sLinkOrigins[limbIndex]);
    }
}

bool RaymanLinkHands_IsDrawingLink(void) {
    return sIsDrawingLink;
}

void RaymanLinkHands_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK(api, OnPlayerResolveLimbDraw, ShowOnlyHeldItems);
    SOH_REGISTER_HOOK(api, OnPlayerPostLimbDraw, TraceLinkLimb);
}
