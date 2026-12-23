#include "rayman_mask.h"

#include <stdarg.h>

#include "rayman_link_hands.h"
#include "rayman_model.h"
#include "rayman_parts.h"

// z_player.c's run with the Bunny Hood on.
#define BUNNY_HOOD_RUN_FACTOR 1.5f

typedef enum HeadFit {
    HEAD_FIT_FACE,
    HEAD_FIT_HOOD,
    HEAD_FIT_COUNT,
} HeadFit;

// Link's head-limb vertex units to Rayman's head channel metres: Link's head at rest scaled onto Rayman's at rest, both
// facing ahead (rayman2-spike/tools/mk_mask_render.py, out/mask/mk_profile_*.png). Majora's Mask's human head rests
// where OoT's child head does, in the same limb frame and size (tools/mmlh_mm.py), so SoH's fit holds. A face mask
// stands clear of his nose, which would poke through it; a hood or hat sits back over his skull.
static const float kHeadFits[HEAD_FIT_COUNT][3][4] = {
    {
        { 0.0000223f, -0.0000012f, 0.0005395f, -0.0018604f },
        { -0.0005388f, -0.0000289f, 0.0000222f, -0.1597696f },
        { 0.0000288f, -0.0005392f, -0.0000024f, 0.0742550f },
    },
    {
        { 0.0000198f, -0.0000011f, 0.0004796f, -0.0016514f },
        { -0.0004789f, -0.0000257f, 0.0000197f, 0.1090859f },
        { 0.0000256f, -0.0004793f, -0.0000022f, 0.1271878f },
    },
};

// Where a mask sits on Rayman's head, in the channel the head is drawn on.
typedef struct HeadPlacement {
    const RaymanPose* pose;
    uint32_t channel;
    Vec3f position;
    int16_t yaw;
    HeadFit fit;
} HeadPlacement;

static const SOHModApi* sApi;
static MtxF sHeadMatrix;
static bool sHasHeadMatrix;

static Vec3f FitToHead(HeadFit fit, Vec3f linkPoint) {
    const float(*rows)[4] = kHeadFits[fit];
    float out[3];

    for (int32_t row = 0; row < 3; row++) {
        out[row] = rows[row][0] * linkPoint.x + rows[row][1] * linkPoint.y + rows[row][2] * linkPoint.z + rows[row][3];
    }
    return (Vec3f){ out[0], out[1], out[2] };
}

static int32_t FindHeadChannel(const RaymanPose* pose) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const int16_t object = pose->objectIndex[channel];

        if (object != RAYMAN_NO_OBJECT && RaymanParts_GetGroup(object) == RAYMAN_PART_HEAD &&
            RaymanParts_IsAnchor(object)) {
            return (int32_t)channel;
        }
    }
    return -1;
}

static Vec3f Subtract(Vec3f a, Vec3f b) {
    return (Vec3f){ a.x - b.x, a.y - b.y, a.z - b.z };
}

static HeadFit ChooseFit(uint8_t mask) {
    switch (mask) {
        case PLAYER_MASK_BUNNY:
        case PLAYER_MASK_POSTMAN:
        case PLAYER_MASK_ROMANI:
        case PLAYER_MASK_CAPTAIN:
            return HEAD_FIT_HOOD;
        default:
            return HEAD_FIT_FACE;
    }
}

static Vec3f PlaceOnHead(const HeadPlacement* head, Vec3f linkPoint) {
    const Vec3f onHead = FitToHead(head->fit, linkPoint);

    return RaymanModel_GetChannelPoint(head->pose, head->channel, onHead, head->position, head->yaw);
}

// The head channel's placement is affine, so Link's head axes and origin carried through it give the whole matrix.
static void BuildHeadMatrix(const HeadPlacement* head, MtxF* out) {
    static const Vec3f kAxes[3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
    const Vec3f origin = PlaceOnHead(head, (Vec3f){ 0.0f, 0.0f, 0.0f });

    for (int32_t column = 0; column < 3; column++) {
        const Vec3f axis = Subtract(PlaceOnHead(head, kAxes[column]), origin);

        out->mf[column][0] = axis.x;
        out->mf[column][1] = axis.y;
        out->mf[column][2] = axis.z;
        out->mf[column][3] = 0.0f;
    }
    out->mf[3][0] = origin.x;
    out->mf[3][1] = origin.y;
    out->mf[3][2] = origin.z;
    out->mf[3][3] = 1.0f;
}

// A transformation mask is a body of its own: Rayman never wears one.
bool RaymanMask_IsWorn(const Player* player) {
    return player->currentMask != PLAYER_MASK_NONE && player->currentMask < PLAYER_MASK_FIERCE_DEITY;
}

void RaymanMask_Place(const Player* player, const RaymanPose* pose, Vec3f position, int16_t yaw) {
    const int32_t channel = FindHeadChannel(pose);

    sHasHeadMatrix = RaymanMask_IsWorn(player) && channel >= 0;
    if (!sHasHeadMatrix) {
        return;
    }

    const HeadPlacement head = { pose, (uint32_t)channel, position, yaw, ChooseFit(player->currentMask) };

    BuildHeadMatrix(&head, &sHeadMatrix);
}

float RaymanMask_GetRunFactor(const Player* player) {
    return (player->currentMask == PLAYER_MASK_BUNNY) ? BUNNY_HOOD_RUN_FACTOR : 1.0f;
}

// Runs inside Player_PostLimbDrawGameplay's head limb, right before the mask is drawn with the current matrix; the
// head's children (Link's hidden hat) are drawn from the swapped matrix too.
static void FitMaskOnRayman(bool* should, va_list args) {
    if (!sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        return;
    }
    if (!RaymanLinkHands_IsDrawingLink() || !sHasHeadMatrix) {
        *should = false;
        return;
    }
    Matrix_Put(&sHeadMatrix);
}

void RaymanMask_Register(const SOHModApi* api) {
    sApi = api;
    if (SOH_MOD_API_HAS(api, RegisterVBByName)) {
        api->RegisterVBByName("VB_DRAW_PLAYER_MASK", FitMaskOnRayman);
    }
}
