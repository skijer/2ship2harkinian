#include <math.h>
#include <string.h>

#include "z64items.h"
#include "z64logic.h"
#include "z64aiming.h"

#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "objects/gameplay_keep/gameplay_keep.h"

#define WHIP_KEY "nei.whip"
#define WHIP_DAMAGE 2
#define WHIP_COLLIDER_RADIUS 12
#define WHIP_COLLIDER_HEIGHT 8
#define WHIP_EXTEND_SPEED 20.0f
#define WHIP_RETRACT_SPEED 25.0f
#define WHIP_LASH_FRAMES 26
#define WHIP_REACH (WHIP_EXTEND_SPEED * WHIP_LASH_FRAMES)
#define WHIP_SELECT_CONE 0x1800
#define WHIP_SELECT_MIN_DISTANCE 30.0f
#define WHIP_ARRIVE_DISTANCE 30.0f
#define WHIP_TORCH_REACH 40.0f
#define WHIP_TORCH_GRIP_HEIGHT 30.0f
#define WHIP_TARGET_REACH 30.0f
#define WHIP_STUN_FRAMES 60
#define WHIP_PULL_SPEED 15.0f
#define WHIP_PULL_ARRIVE_DISTANCE 50.0f
#define WHIP_PULL_HEIGHT 30.0f
#define WHIP_RAGE_FRAMES 90
#define WHIP_RAGE_EXTRA_STRIDE 0.5f
#define WHIP_ROPE_LENGTH 136.0f
#define WHIP_MIN_ROPE_LENGTH 40.0f
#define WHIP_HANG_CLEARANCE 20.0f
#define WHIP_SWING_GRAVITY 0.018f
#define WHIP_SWING_DAMPING 0.998f
#define WHIP_PUMP_FORCE 0.006f
#define WHIP_MAX_SWING_ANGLE 1.2f
#define WHIP_SWING_BOUNCE 0.3f
#define WHIP_STEER_RATE 1536
#define WHIP_RELEASE_BOOST 2.0f
#define WHIP_MAX_RELEASE_SPEED 25.0f
#define WHIP_MIN_LAUNCH_LIFT 1.0f
#define WHIP_FORWARD_RELEASE_LIFT 0.25f
#define WHIP_FLOOR_TOLERANCE 5.0f
#define WHIP_SWING_MIDDLE_FRAME 13.0f
#define WHIP_CAMERA_DISTANCE 200.0f
#define WHIP_CAMERA_HEIGHT 60.0f
#define WHIP_CAMERA_AT_HEIGHT 20.0f
#define WHIP_CAMERA_FOLLOW_STEP 0x400
#define WHIP_CAMERA_FOLLOW_SCALE 8
#define WHIP_BEAM_MIN_LENGTH 30.0f
#define WHIP_BEAM_MAX_CROSS 200.0f
#define WHIP_BEAM_MIN_THICKNESS 2.0f
#define WHIP_BEAM_MAX_CROSS_SUM 350.0f
#define WHIP_BEAM_ASPECT 1.5f
#define WHIP_BEAM_NEIGHBOR_DISTANCE 50.0f
#define WHIP_BEAM_NORMAL_SIMILARITY 0.85f
#define WHIP_LASH_SEGMENT_LENGTH 8.0f
#define WHIP_LASH_MAX_SEGMENTS 72
#define WHIP_TIP_SCALE 0.8f
#define WHIP_LASH_THICKNESS 0.5f
#define WHIP_HAND_ROT_X 109.655f
#define WHIP_HAND_ROT_Y 72.414f
#define WHIP_HAND_OFFSET_Y 5.0f
#define WHIP_HAND_OFFSET_Z -3.0f
#define WHIP_HELD_SCALE 0.2f
#define WHIP_SWING_ROPE_SAG 15.0f
#define WHIP_GIVE_SCALE 0.5f
#define WHIP_DEGREES_TO_RADIANS 0.0174532925f

typedef enum {
    WHIP_IDLE,
    WHIP_COILED,
    WHIP_AIMING,
    WHIP_LASHING,
    WHIP_PULLING,
    WHIP_RETRACTING,
    WHIP_SWINGING,
} WhipPhase;

typedef enum {
    WHIP_RELEASE_PLAIN,
    WHIP_RELEASE_FORWARD,
    WHIP_RELEASE_JUMPSLASH,
} WhipRelease;

typedef struct {
    Vec3f origin;
    Vec3f target;
    f32 scale;
    f32 thickness;
} WhipPart;

static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__textures/icon_item_custom/gItemIconWhipTex";
static const ALIGN_ASSET(2) char sNameTex[] = "__OTR__textures/item_name_custom/gWhipNameTex";
static const ALIGN_ASSET(2) char sItemDL[] = "__OTR__objects/object_nei_whip/whip_item_opaque_dl";
static const ALIGN_ASSET(2) char sGripDL[] = "__OTR__objects/object_nei_whip/whip_grip_opaque_dl";
static const ALIGN_ASSET(2) char sLashDL[] = "__OTR__objects/object_nei_whip/whip_lash_opaque_dl";
static const ALIGN_ASSET(2) char sTipDL[] = "__OTR__objects/object_nei_whip/whip_tip_opaque_dl";
static const ALIGN_ASSET(2) char sSwingAnim[] = "__OTR__objects/object_nei_whip/gPlayerAnim_nei_whip_swing";
static const ALIGN_ASSET(2) char sThrowAnim[] = "__OTR__objects/oot_gameplay_keep/gPlayerAnim_link_boom_throwR";

static const u32 sItemButtons[S2H_ITEM_BUTTON_COUNT] = { BTN_B,      BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, 0,
                                                         BTN_DRIGHT, BTN_DLEFT, BTN_DDOWN, BTN_DUP };

static ColliderCylinderInit sLashColliderInit = {
    {
        COL_MATERIAL_NONE,
        AT_ON | AT_TYPE_PLAYER,
        AC_NONE,
        OC1_NONE,
        OC2_TYPE_PLAYER,
        COLSHAPE_CYLINDER,
    },
    {
        ELEM_MATERIAL_UNK2,
        { DMG_HOOKSHOT, 0x00, WHIP_DAMAGE },
        { 0, 0, 0 },
        ATELEM_ON | ATELEM_SFX_NORMAL,
        ACELEM_NONE,
        OCELEM_NONE,
    },
    { WHIP_COLLIDER_RADIUS, WHIP_COLLIDER_HEIGHT, 0, { 0, 0, 0 } },
};

static const char* const sRequiredHooks[] = { "OnGameFrameUpdate",
                                              "OnPlayerUpdate",
                                              "OnActorDrawEnd",
                                              "OnSceneInit",
                                              "OnPlayerFilterInput",
                                              "OnPlayerPostLimbDraw",
                                              "OnPlayerResolveItemActionInit" };
static const S2HModRequirements sRequirements = { sizeof(S2HModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };

static const S2HModApi* sApi;
#define REMOTE_VISUAL_INTERVAL 5u

typedef struct {
    int16_t scene;
    uint8_t active;
    uint8_t adult;
    uint8_t flags[8];
    float values[12];
} RemoteVisualState;

static bool ReadRemoteVisual(Player* player, RemoteVisualState* visual);
static void InitRemoteVisuals(void);
static uint32_t CaptureRemoteLimbEnv(PlayState* play);
static void RestoreRemoteLimbEnv(PlayState* play, uint32_t color);
static void DrawRemoteWhip(Actor* actor, PlayState* play);
static void DrawRemoteLimb(Player* player, int32_t limb);

static ColliderCylinder sLashCollider;
static bool sIsColliderReady;
static bool sIsLashPending;
static u8 sPhase;
static u8 sAnimatedPhase;
static s16 sLashTimer;
static s16 sLashYaw;
static Vec3f sLashStep;
static u32 sAimButtons;
static Vec3f sTipPos;
static Vec3f sAnchorPos;
static Vec3f sAutoAnchor;
static bool sHasAutoAnchor;
static f32 sSwingAngle;
static f32 sSwingVelocity;
static f32 sRopeLength;
static s16 sSwingYaw;
static s16 sCameraId = CAM_ID_NONE;
static s16 sCameraYaw;
static Actor* sPulledEnemy;
static Actor* sEnragedEnemy;
static Actor* sSelection;
static Actor* sLashTarget;
static s16 sRageTimer;
static MtxF sHandMatrix;
static bool sHasHandMatrix;

bool Player_UpdateUpperBody(Player* player, PlayState* play);
bool Player_IsZTargeting(Player* player);
s32 Player_SetAction(PlayState* play, Player* player, PlayerActionFunc actionFunc, s32 flags);
void Player_StopHorizontalMovement(Player* player);
void func_8083B1A0(Player* player, PlayState* play);
s32 Player_UpperAction_ChangeHeldItem(Player* player, PlayState* play);
void func_80834DB8(Player* player, PlayerAnimationHeader* anim, f32 lift, PlayState* play);
void func_808395F0(PlayState* play, Player* player, PlayerMeleeWeaponAnimation meleeWeaponAnim, f32 xzVelocity,
                   f32 yVelocity);
PlayerItemAction Player_ItemToItemAction(Player* player, ItemId item);
void Player_InitItemActionWithAnim(PlayState* play, Player* player, PlayerItemAction itemAction);
void Player_Anim_PlayLoop(PlayState* play, Player* player, PlayerAnimationHeader* anim);
PlayerAnimationHeader* Player_GetIdleAnim(Player* player);

static u32 FindEquippedButtonMask(void) {
    u32 mask = 0;
    for (u8 button = 0; button < S2H_ITEM_BUTTON_COUNT; button++) {
        const char* equipped = sApi->GetEquippedCustomItem(button);
        if (equipped != NULL && strcmp(equipped, WHIP_KEY) == 0) {
            mask |= sItemButtons[button];
        }
    }
    return mask;
}

static void ExpandBounds(Vec3f* min, Vec3f* max, Vec3i* vertex) {
    min->x = MIN(min->x, vertex->x);
    min->y = MIN(min->y, vertex->y);
    min->z = MIN(min->z, vertex->z);
    max->x = MAX(max->x, vertex->x);
    max->y = MAX(max->y, vertex->y);
    max->z = MAX(max->z, vertex->z);
}

static void GetPolyCenter(Vec3i* vertices, CollisionPoly* poly, Vec3f* center) {
    Vec3i* a = &vertices[COLPOLY_VTX_INDEX(poly->flags_vIA)];
    Vec3i* b = &vertices[COLPOLY_VTX_INDEX(poly->flags_vIB)];
    Vec3i* c = &vertices[COLPOLY_VTX_INDEX(poly->vIC)];

    center->x = (a->x + b->x + c->x) / 3.0f;
    center->y = (a->y + b->y + c->y) / 3.0f;
    center->z = (a->z + b->z + c->z) / 3.0f;
}

static bool ArePolysFacingAlike(CollisionPoly* poly, CollisionPoly* other) {
    f32 dot = COLPOLY_GET_NORMAL(poly->normal.x) * COLPOLY_GET_NORMAL(other->normal.x) +
              COLPOLY_GET_NORMAL(poly->normal.y) * COLPOLY_GET_NORMAL(other->normal.y) +
              COLPOLY_GET_NORMAL(poly->normal.z) * COLPOLY_GET_NORMAL(other->normal.z);

    return dot > WHIP_BEAM_NORMAL_SIMILARITY;
}

static bool SharesVertex(CollisionPoly* poly, CollisionPoly* other) {
    u32 polyVertices[3] = { COLPOLY_VTX_INDEX(poly->flags_vIA), COLPOLY_VTX_INDEX(poly->flags_vIB), poly->vIC };
    u32 otherVertices[3] = { COLPOLY_VTX_INDEX(other->flags_vIA), COLPOLY_VTX_INDEX(other->flags_vIB), other->vIC };

    for (u32 i = 0; i < 3; i++) {
        for (u32 j = 0; j < 3; j++) {
            if (polyVertices[i] == otherVertices[j]) {
                return true;
            }
        }
    }
    return false;
}

static void SortAscending(f32* dims) {
    for (u32 i = 0; i < 2; i++) {
        for (u32 j = 0; j < 2 - i; j++) {
            if (dims[j] > dims[j + 1]) {
                f32 swap = dims[j];
                dims[j] = dims[j + 1];
                dims[j + 1] = swap;
            }
        }
    }
}

static bool IsGraspable(PlayState* play, CollisionPoly* poly, s32 bgId) {
    bool isHookshotSurface = SurfaceType_IsHookshotSurface(&play->colCtx, poly, bgId);
    CollisionHeader* header = BgCheck_GetCollisionHeader(&play->colCtx, bgId);

    if (bgId != BGCHECK_SCENE || header == NULL || header->vtxList == NULL) {
        return isHookshotSurface;
    }
    bool isCeiling = COLPOLY_GET_NORMAL(poly->normal.y) < -0.5f;
    f32 neighborDistance = isCeiling ? WHIP_BEAM_NEIGHBOR_DISTANCE * 2.0f : WHIP_BEAM_NEIGHBOR_DISTANCE;
    Vec3f min = { 99999.0f, 99999.0f, 99999.0f };
    Vec3f max = { -99999.0f, -99999.0f, -99999.0f };
    Vec3f hitCenter;

    GetPolyCenter(header->vtxList, poly, &hitCenter);
    for (u32 i = 0; i < header->numPolygons; i++) {
        CollisionPoly* other = &header->polyList[i];
        Vec3f otherCenter;

        if (other != poly && !ArePolysFacingAlike(poly, other)) {
            continue;
        }
        GetPolyCenter(header->vtxList, other, &otherCenter);
        if (other != poly && !SharesVertex(poly, other) &&
            Math_Vec3f_DistXYZ(&hitCenter, &otherCenter) > neighborDistance) {
            continue;
        }
        ExpandBounds(&min, &max, &header->vtxList[COLPOLY_VTX_INDEX(other->flags_vIA)]);
        ExpandBounds(&min, &max, &header->vtxList[COLPOLY_VTX_INDEX(other->flags_vIB)]);
        ExpandBounds(&min, &max, &header->vtxList[COLPOLY_VTX_INDEX(other->vIC)]);
    }
    f32 dims[3] = { max.x - min.x, max.y - min.y, max.z - min.z };

    SortAscending(dims);
    f32 aspect = dims[1] > 0.1f ? dims[2] / dims[1] : 10.0f;

    if (isCeiling) {
        return isHookshotSurface || (dims[2] >= WHIP_BEAM_MIN_LENGTH * 0.5f &&
                                     (dims[0] <= WHIP_BEAM_MAX_CROSS * 1.5f || aspect >= WHIP_BEAM_ASPECT * 0.75f));
    }
    bool isBar = dims[0] >= WHIP_BEAM_MIN_THICKNESS && dims[0] <= WHIP_BEAM_MAX_CROSS &&
                 dims[1] <= WHIP_BEAM_MAX_CROSS && dims[0] + dims[1] <= WHIP_BEAM_MAX_CROSS_SUM;
    bool isElongated = aspect >= WHIP_BEAM_ASPECT && dims[0] <= WHIP_BEAM_MAX_CROSS;

    return dims[2] >= WHIP_BEAM_MIN_LENGTH && (isBar || isElongated);
}

static void DestroySwingCamera(PlayState* play) {
    if (sCameraId == CAM_ID_NONE) {
        return;
    }
    Camera_ChangeMode(Play_GetCamera(play, CAM_ID_MAIN), CAM_MODE_NORMAL);
    Play_ChangeCameraStatus(play, CAM_ID_MAIN, CAM_STATUS_ACTIVE);
    Play_ClearCamera(play, sCameraId);
    sCameraId = CAM_ID_NONE;
}

static void CreateSwingCamera(PlayState* play) {
    if (sCameraId != CAM_ID_NONE) {
        return;
    }
    sCameraId = Play_CreateSubCamera(play);
    Play_ChangeCameraStatus(play, CAM_ID_MAIN, CAM_STATUS_WAIT);
    Play_ChangeCameraStatus(play, sCameraId, CAM_STATUS_ACTIVE);
    sCameraYaw = sSwingYaw;
}

static void FollowSwingWithCamera(Player* player, PlayState* play) {
    Vec3f at = { player->actor.world.pos.x, player->actor.world.pos.y + WHIP_CAMERA_AT_HEIGHT,
                 player->actor.world.pos.z };
    Vec3f eye;

    Math_SmoothStepToS(&sCameraYaw, sSwingYaw, WHIP_CAMERA_FOLLOW_SCALE, WHIP_CAMERA_FOLLOW_STEP, 0x10);
    eye.x = player->actor.world.pos.x + Math_SinS(sCameraYaw) * WHIP_CAMERA_DISTANCE;
    eye.y = player->actor.world.pos.y + WHIP_CAMERA_HEIGHT;
    eye.z = player->actor.world.pos.z + Math_CosS(sCameraYaw) * WHIP_CAMERA_DISTANCE;
    Play_SetCameraAtEye(play, sCameraId, &at, &eye);
}

static void FaceYaw(Player* player, s16 yaw) {
    player->actor.shape.rot.y = player->actor.world.rot.y = player->yaw = yaw;
}

static void HoldStill(Player* player) {
    player->speedXZ = 0.0f;
    player->actor.speed = 0.0f;
}

static void StartLash(Player* player, PlayState* play, s16 yaw, s16 pitch) {
    sLashYaw = yaw;
    f32 horizontalSpeed = Math_CosS(pitch) * WHIP_EXTEND_SPEED;
    sLashStep = (Vec3f){ Math_SinS(yaw) * horizontalSpeed, -Math_SinS(pitch) * WHIP_EXTEND_SPEED,
                         Math_CosS(yaw) * horizontalSpeed };
    FaceYaw(player, sLashYaw);
    sTipPos = player->bodyPartsPos[PLAYER_BODYPART_RIGHT_HAND];
    sLashTimer = WHIP_LASH_FRAMES;
    sPhase = WHIP_LASHING;
    sAnimatedPhase = WHIP_IDLE;
    sLashCollider.base.atFlags &= ~(AT_HIT | AT_BOUNCED);
    Actor_PlaySfx(&player->actor, NA_SE_IT_SWORD_SWING);
}

static bool IsWhipTarget(Actor* actor) {
    if (actor->update == NULL) {
        return false;
    }
    return actor->category == ACTORCAT_ENEMY || actor->id == ACTOR_OBJ_SYOKUDAI;
}

static Actor* ScanForSelection(Player* player, PlayState* play) {
    static const u8 sTargetCategories[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    Actor* best = NULL;
    s16 bestError = WHIP_SELECT_CONE;

    for (u32 i = 0; i < ARRAY_COUNT(sTargetCategories); i++) {
        for (Actor* actor = play->actorCtx.actorLists[sTargetCategories[i]].first; actor != NULL;
             actor = actor->next) {
            f32 distance = Math_Vec3f_DistXZ(&player->actor.world.pos, &actor->world.pos);

            if (!IsWhipTarget(actor) || distance < WHIP_SELECT_MIN_DISTANCE || distance > WHIP_REACH) {
                continue;
            }
            s16 error = ABS((s16)(Math_Vec3f_Yaw(&player->actor.world.pos, &actor->world.pos) -
                                  player->actor.shape.rot.y));
            if (error < bestError) {
                bestError = error;
                best = actor;
            }
        }
    }
    return best;
}

static void MarkSelection(Player* player, PlayState* play) {
    if (sPhase != WHIP_COILED) {
        sSelection = NULL;
        return;
    }
    Actor* focus = player->focusActor;
    bool isLockedOn = Player_IsZTargeting(player) && focus != NULL && focus->update != NULL;
    sSelection = isLockedOn ? focus : ScanForSelection(player, play);
    if (sSelection != NULL) {
        Actor_SetColorFilter(sSelection, COLORFILTER_COLORFLAG_BLUE, 255, COLORFILTER_BUFFLAG_OPA, 4);
    }
}

// Beams and bars are geometry, not actors, so the lash probes a few climbs ahead for one it can bite into.
static bool FindAutoAnchor(Player* player, PlayState* play, s16* pitch, Vec3f* anchor) {
    static const s16 sProbePitches[] = { -0x2000, -0x2C00, -0x1400, -0x3800 };
    Vec3f hand = player->bodyPartsPos[PLAYER_BODYPART_RIGHT_HAND];
    s16 yaw = player->actor.shape.rot.y;

    for (u32 i = 0; i < ARRAY_COUNT(sProbePitches); i++) {
        Vec3f end = { hand.x + Math_SinS(yaw) * Math_CosS(sProbePitches[i]) * WHIP_REACH,
                      hand.y - Math_SinS(sProbePitches[i]) * WHIP_REACH,
                      hand.z + Math_CosS(yaw) * Math_CosS(sProbePitches[i]) * WHIP_REACH };
        CollisionPoly* poly = NULL;
        s32 bgId = BGCHECK_SCENE;
        Vec3f hit;

        if (BgCheck_EntityLineTest1(&play->colCtx, &hand, &end, &hit, &poly, true, true, true, true, &bgId) &&
            IsGraspable(play, poly, bgId)) {
            *pitch = sProbePitches[i];
            if (anchor != NULL) {
                *anchor = hit;
            }
            return true;
        }
    }
    return false;
}

static void AdvanceTip(Player* player) {
    Actor* target = sLashTarget;

    if (target != NULL && target->update != NULL) {
        f32 distance = Math_Vec3f_DistXYZ(&sTipPos, &target->focus.pos);

        if (distance > 1.0f) {
            f32 step = MIN(1.0f, WHIP_EXTEND_SPEED / distance);
            sTipPos.x += (target->focus.pos.x - sTipPos.x) * step;
            sTipPos.y += (target->focus.pos.y - sTipPos.y) * step;
            sTipPos.z += (target->focus.pos.z - sTipPos.z) * step;
        }
        sLashYaw = Math_Vec3f_Yaw(&player->actor.world.pos, &target->world.pos);
        return;
    }
    sTipPos.x += sLashStep.x;
    sTipPos.y += sLashStep.y;
    sTipPos.z += sLashStep.z;
}

static void AimAction(Player* player, PlayState* play);

static void StartAiming(Player* player, PlayState* play) {
    if (!Z64Aiming_Request(player, play)) {
        return;
    }
    sPhase = WHIP_AIMING;
    Player_SetAction(play, player, AimAction, 1);
    Player_StopHorizontalMovement(player);
    Player_Anim_PlayLoop(play, player, Player_GetIdleAnim(player));
}

static void StopAiming(Player* player, PlayState* play) {
    Z64Aiming_Release(player, play);
    if (sPhase == WHIP_AIMING) {
        sPhase = WHIP_COILED;
    }
}

static void AimAction(Player* player, PlayState* play) {
    Player_StopHorizontalMovement(player);
    PlayerAnimation_Update(play, &player->skelAnime);
    Player_UpdateUpperBody(player, play);
}

static void HoldSwingAnimation(Player* player, PlayState* play);

static bool HasRoomToHang(Player* player, const Vec3f* anchor) {
    return anchor->y - player->actor.floorHeight >= WHIP_HANG_CLEARANCE + WHIP_MIN_ROPE_LENGTH;
}

static bool FindAimedSurface(Player* player, PlayState* play, Vec3f* point, bool* canHang) {
    s16 yaw;
    s16 pitch;
    Z64Aiming_GetDirection(player, &yaw, &pitch);
    Vec3f start = player->actor.focus.pos;
    f32 horizontalReach = Math_CosS(pitch) * WHIP_REACH;
    Vec3f end = { start.x + Math_SinS(yaw) * horizontalReach,
                  start.y - Math_SinS(pitch) * WHIP_REACH,
                  start.z + Math_CosS(yaw) * horizontalReach };
    CollisionPoly* poly = NULL;
    s32 bgId;
    if (!BgCheck_EntityLineTest1(&play->colCtx, &start, &end, point, &poly, true, true, true, true, &bgId)) {
        return false;
    }
    if (canHang == NULL) {
        return true;
    }

    Vec3f hand = player->bodyPartsPos[PLAYER_BODYPART_RIGHT_HAND];
    f32 distance = Math_Vec3f_DistXYZ(&hand, point);
    *canHang = false;
    if (distance <= 0.0f || distance >= WHIP_REACH || !HasRoomToHang(player, point)) {
        return true;
    }
    // Check from the hand as well as the view so the blue marker can't promise a latch through an obstacle.
    f32 step = WHIP_REACH / distance;
    end = (Vec3f){ hand.x + (point->x - hand.x) * step, hand.y + (point->y - hand.y) * step,
                   hand.z + (point->z - hand.z) * step };
    Vec3f handHit;
    if (BgCheck_EntityLineTest1(&play->colCtx, &hand, &end, &handHit, &poly, true, true, true, true, &bgId) &&
        Math_Vec3f_DistXYZ(&handHit, point) < 2.0f && IsGraspable(play, poly, bgId)) {
        *canHang = true;
    }
    return true;
}

static bool StartSwing(Player* player, PlayState* play, Vec3f* anchor) {
    f32 dx = player->actor.world.pos.x - anchor->x;
    f32 dz = player->actor.world.pos.z - anchor->z;
    f32 drop = anchor->y - player->actor.world.pos.y;
    f32 reach = sqrtf(SQ(dx) + SQ(dz));
    f32 room = anchor->y - player->actor.floorHeight - WHIP_HANG_CLEARANCE;

    if (!HasRoomToHang(player, anchor)) {
        return false;
    }
    sRopeLength = MIN(WHIP_ROPE_LENGTH, room);
    sSwingAngle = drop > 0.1f ? Math_Atan2F_XY(drop, reach) : WHIP_MAX_SWING_ANGLE * 0.5f;
    sAnchorPos = *anchor;
    sSwingYaw = Math_Atan2S_XY(dz, dx);
    sSwingVelocity = 0.0f;
    sPhase = WHIP_SWINGING;
    HoldSwingAnimation(player, play);
    Audio_PlaySfx_AtPos(anchor, NA_SE_IT_HOOKSHOT_STICK_OBJ);
    CreateSwingCamera(play);
    return true;
}

static Actor* FindTorchStandAt(PlayState* play, Vec3f* pos) {
    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_PROP].first; actor != NULL; actor = actor->next) {
        if (actor->update != NULL && actor->id == ACTOR_OBJ_SYOKUDAI &&
            Math_Vec3f_DistXYZ(pos, &actor->world.pos) < WHIP_TORCH_REACH) {
            return actor;
        }
    }
    return NULL;
}

static bool IsLightEnoughToReelIn(Actor* enemy) {
    return enemy->id == ACTOR_EN_FIREFLY || enemy->id == ACTOR_EN_BB;
}

static bool IsArmored(Actor* enemy) {
    return enemy->id == ACTOR_EN_IK || enemy->id == ACTOR_EN_DINOFOS;
}

static void StrikeEnemy(Actor* enemy) {
    Audio_PlaySfx_AtPos(&enemy->world.pos, NA_SE_IT_SHIELD_BOUND);
    if (IsLightEnoughToReelIn(enemy)) {
        enemy->colorFilterTimer = WHIP_STUN_FRAMES;
        enemy->colorFilterParams = 0x0028;
        enemy->speed = 0.0f;
        sPulledEnemy = enemy;
        sPhase = WHIP_PULLING;
        return;
    }
    sPhase = WHIP_RETRACTING;
    if (!IsArmored(enemy)) {
        sEnragedEnemy = enemy;
        sRageTimer = WHIP_RAGE_FRAMES + WHIP_STUN_FRAMES;
    }
}

static bool CatchOnGeometry(Player* player, PlayState* play, Vec3f* previousTip) {
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;
    Vec3f hitPos;

    if (!BgCheck_EntityLineTest1(&play->colCtx, previousTip, &sTipPos, &hitPos, &poly, true, true, true, true, &bgId)) {
        return false;
    }
    sTipPos = hitPos;
    if (!IsGraspable(play, poly, bgId)) {
        sPhase = WHIP_RETRACTING;
        return true;
    }
    if (!StartSwing(player, play, &hitPos)) {
        sPhase = WHIP_RETRACTING;
    }
    return true;
}

static bool CatchOnTorchStand(Player* player, PlayState* play) {
    Actor* torch = FindTorchStandAt(play, &sTipPos);

    if (torch == NULL) {
        return false;
    }
    Vec3f grip = { torch->world.pos.x, torch->world.pos.y + WHIP_TORCH_GRIP_HEIGHT, torch->world.pos.z };

    if (!StartSwing(player, play, &grip)) {
        sPhase = WHIP_RETRACTING;
    }
    return true;
}

static bool ResolveLashHit(void) {
    u8 flags = sLashCollider.base.atFlags;
    if (!(flags & AT_HIT)) {
        return false;
    }
    Actor* hit = sLashCollider.base.at;
    sLashCollider.base.atFlags &= ~(AT_HIT | AT_BOUNCED);
    if (!(flags & AT_BOUNCED) && hit != NULL && hit->update != NULL &&
        (hit->category == ACTORCAT_ENEMY || hit->category == ACTORCAT_BOSS)) {
        StrikeEnemy(hit);
    } else {
        sPhase = WHIP_RETRACTING;
    }
    return true;
}

// The tip homes on the target's focus, which sits well above the feet the generic catches measure from.
static bool CatchLashTarget(Player* player, PlayState* play) {
    if (sLashTarget == NULL || sLashTarget->update == NULL || sLashTarget->id != ACTOR_OBJ_SYOKUDAI ||
        Math_Vec3f_DistXYZ(&sTipPos, &sLashTarget->focus.pos) > WHIP_TARGET_REACH) {
        return false;
    }
    Vec3f grip = { sLashTarget->world.pos.x, sLashTarget->world.pos.y + WHIP_TORCH_GRIP_HEIGHT,
                   sLashTarget->world.pos.z };
    if (!StartSwing(player, play, &grip)) {
        sPhase = WHIP_RETRACTING;
    }
    return true;
}

static void UpdateLashing(Player* player, PlayState* play) {
    Vec3f previousTip = sTipPos;

    HoldStill(player);
    if (ResolveLashHit()) {
        return;
    }
    if (sLashTimer <= 0) {
        sPhase = WHIP_RETRACTING;
        return;
    }
    AdvanceTip(player);
    FaceYaw(player, sLashYaw);
    sLashCollider.dim.pos.x = (s16)sTipPos.x;
    sLashCollider.dim.pos.y = (s16)(sTipPos.y - WHIP_COLLIDER_HEIGHT / 2);
    sLashCollider.dim.pos.z = (s16)sTipPos.z;
    sLashCollider.base.atFlags |= AT_ON | AT_TYPE_PLAYER;
    if (CatchLashTarget(player, play) || CatchOnGeometry(player, play, &previousTip) ||
        CatchOnTorchStand(player, play)) {
        return;
    }
    CollisionCheck_SetAT(play, &play->colChkCtx, &sLashCollider.base);
    --sLashTimer;
}

static void UpdatePulling(Player* player) {
    HoldStill(player);
    if (sPulledEnemy == NULL || sPulledEnemy->update == NULL) {
        sPulledEnemy = NULL;
        sPhase = WHIP_RETRACTING;
        return;
    }
    Vec3f destination = { player->actor.world.pos.x, player->actor.world.pos.y + WHIP_PULL_HEIGHT,
                          player->actor.world.pos.z };
    f32 distance = Math_Vec3f_DistXYZ(&sPulledEnemy->world.pos, &destination);

    sTipPos = sPulledEnemy->world.pos;
    if (distance < WHIP_PULL_ARRIVE_DISTANCE) {
        sPulledEnemy = NULL;
        sPhase = WHIP_RETRACTING;
        return;
    }
    f32 step = WHIP_PULL_SPEED / distance;

    sPulledEnemy->world.pos.x += (destination.x - sPulledEnemy->world.pos.x) * step;
    sPulledEnemy->world.pos.y += (destination.y - sPulledEnemy->world.pos.y) * step;
    sPulledEnemy->world.pos.z += (destination.z - sPulledEnemy->world.pos.z) * step;
    sPulledEnemy->speed = 0.0f;
    Audio_PlaySfx_AtPos(&player->actor.projectedPos, NA_SE_IT_HOOKSHOT_CHAIN - SFX_FLAG);
}

static void StopWhipChain(Player* player) {
    AudioSfx_StopByPosAndId(&player->actor.projectedPos, NA_SE_IT_HOOKSHOT_CHAIN - SFX_FLAG);
}

static void UpdateRetracting(Player* player) {
    Vec3f* hand = &player->bodyPartsPos[PLAYER_BODYPART_RIGHT_HAND];
    f32 distance = Math_Vec3f_DistXYZ(&sTipPos, hand);

    if (distance < WHIP_ARRIVE_DISTANCE) {
        sTipPos = *hand;
        sPhase = WHIP_COILED;
        StopWhipChain(player);
        Audio_PlaySfx_AtPos(&player->actor.world.pos, NA_SE_PL_CATCH_BOOMERANG);
        return;
    }
    f32 step = WHIP_RETRACT_SPEED / distance;

    sTipPos.x += (hand->x - sTipPos.x) * step;
    sTipPos.y += (hand->y - sTipPos.y) * step;
    sTipPos.z += (hand->z - sTipPos.z) * step;
    Audio_PlaySfx_AtPos(&player->actor.projectedPos, NA_SE_IT_HOOKSHOT_CHAIN - SFX_FLAG);
}

static void AnimateArm(Player* player, PlayState* play) {
    if (sPhase == WHIP_SWINGING) {
        return;
    }
    if (sAnimatedPhase == sPhase) {
        PlayerAnimation_Update(play, &player->skelAnimeUpper);
        return;
    }
    sAnimatedPhase = sPhase;
    if (sPhase == WHIP_AIMING) {
        PlayerAnimation_PlayOnce(play, &player->skelAnimeUpper,
                                 (PlayerAnimationHeader*)dgPlayerAnim_link_hook_shot_ready);
    } else if (sPhase == WHIP_LASHING) {
        PlayerAnimation_PlayOnce(play, &player->skelAnimeUpper, (PlayerAnimationHeader*)sThrowAnim);
    } else {
        PlayerAnimation_PlayLoop(play, &player->skelAnimeUpper,
                                 (PlayerAnimationHeader*)dgPlayerAnim_link_boom_throw_waitR);
    }
}

static int32_t UpdateWhipInHand(Player* player, PlayState* play) {
    if (sPhase == WHIP_IDLE || sPhase == WHIP_COILED) {
        return 0;
    }
    AnimateArm(player, play);
    return 1;
}

static bool HasSwordOnB(Player* player) {
    PlayerItemAction action = Player_ItemToItemAction(player, CUR_FORM_EQUIP(EQUIP_SLOT_B));

    return Player_BButtonSwordFromIA(player, action) != PLAYER_B_SWORD_NONE;
}

static void ReleaseIntoJumpSlash(Player* player, PlayState* play, f32 forwardSpeed, f32 lift) {
    ItemId swordItem = CUR_FORM_EQUIP(EQUIP_SLOT_B);
    PlayerItemAction swordAction = Player_ItemToItemAction(player, swordItem);

    player->heldItemId = swordItem;
    player->nextModelGroup = Player_ActionToModelGroup(player, swordAction);
    Player_InitItemActionWithAnim(play, player, swordAction);
    func_808395F0(play, player, PLAYER_MWA_JUMPSLASH_START, MIN(fabsf(forwardSpeed), WHIP_MAX_RELEASE_SPEED),
                  MAX(lift, WHIP_MIN_LAUNCH_LIFT));
}

static void ReleaseIntoJump(Player* player, PlayState* play, WhipRelease release, f32 forwardSpeed, f32 lift) {
    func_80834DB8(player, (PlayerAnimationHeader*)dgPlayerAnim_link_normal_jump, 1.0f, play);
    player->speedXZ = MIN(fabsf(forwardSpeed), WHIP_MAX_RELEASE_SPEED);
    player->actor.speed = player->speedXZ;
    player->actor.velocity.y =
        release == WHIP_RELEASE_FORWARD ? lift * WHIP_FORWARD_RELEASE_LIFT : MAX(lift, WHIP_MIN_LAUNCH_LIFT);
}

static void ReleaseSwing(Player* player, PlayState* play, WhipRelease release, f32 angularVelocity) {
    f32 tangentialSpeed = angularVelocity * sRopeLength * WHIP_RELEASE_BOOST;
    f32 forwardSpeed = Math_CosF(sSwingAngle) * tangentialSpeed;
    f32 lift = Math_SinF(sSwingAngle) * tangentialSpeed;

    FaceYaw(player, forwardSpeed >= 0.0f ? sSwingYaw : (s16)(sSwingYaw + 0x8000));
    player->actor.gravity = -1.0f;
    sPhase = WHIP_COILED;
    DestroySwingCamera(play);
    StopWhipChain(player);
    if (release == WHIP_RELEASE_JUMPSLASH && HasSwordOnB(player)) {
        sPhase = WHIP_IDLE;
        ReleaseIntoJumpSlash(player, play, forwardSpeed, lift);
        return;
    }
    ReleaseIntoJump(player, play, release, forwardSpeed, lift);
}

static bool TryReleaseSwing(Player* player, PlayState* play, f32 angularVelocity) {
    u32 pressed = play->state.input[0].press.button;

    if (pressed & BTN_B) {
        ReleaseSwing(player, play, WHIP_RELEASE_JUMPSLASH, angularVelocity);
        return true;
    }
    if (pressed & BTN_A) {
        ReleaseSwing(player, play, WHIP_RELEASE_FORWARD, angularVelocity);
        return true;
    }
    if (pressed & (BTN_CLEFT | BTN_CDOWN | BTN_CRIGHT | BTN_CUP | FindEquippedButtonMask())) {
        ReleaseSwing(player, play, WHIP_RELEASE_PLAIN, angularVelocity);
        return true;
    }
    return false;
}

static void PumpAndSteer(PlayState* play, f32* angularAcceleration) {
    f32 stickX = play->state.input[0].cur.stick_x / 127.0f;
    f32 stickY = play->state.input[0].cur.stick_y / 127.0f;
    f32 side = Math_SinF(sSwingAngle) < 0.0f ? -1.0f : 1.0f;

    if (sqrtf(SQ(stickX) + SQ(stickY)) <= 0.1f) {
        return;
    }
    *angularAcceleration -= stickY * WHIP_PUMP_FORCE;
    sSwingYaw += (s16)(stickX * side * WHIP_STEER_RATE);
}

static void ClampSwingAngle(void) {
    if (sSwingAngle > WHIP_MAX_SWING_ANGLE) {
        sSwingAngle = WHIP_MAX_SWING_ANGLE;
        if (sSwingVelocity > 0.0f) {
            sSwingVelocity *= -WHIP_SWING_BOUNCE;
        }
    } else if (sSwingAngle < -WHIP_MAX_SWING_ANGLE) {
        sSwingAngle = -WHIP_MAX_SWING_ANGLE;
        if (sSwingVelocity < 0.0f) {
            sSwingVelocity *= -WHIP_SWING_BOUNCE;
        }
    }
}

static void HoldSwingAnimation(Player* player, PlayState* play) {
    PlayerAnimationHeader* swing = (PlayerAnimationHeader*)sSwingAnim;

    if (!BEN_ANIM_EQUAL(player->skelAnime.animation, sSwingAnim)) {
        PlayerAnimation_Change(play, &player->skelAnime, swing, 0.0f, 0.0f, Animation_GetLastFrame(swing),
                               ANIMMODE_LOOP, -4.0f);
    }
    if (!BEN_ANIM_EQUAL(player->skelAnimeUpper.animation, sSwingAnim)) {
        PlayerAnimation_Change(play, &player->skelAnimeUpper, swing, 0.0f, 0.0f, Animation_GetLastFrame(swing),
                               ANIMMODE_LOOP, -4.0f);
    }
}

static void PoseForSwingAngle(Player* player, PlayState* play) {
    f32 frame = WHIP_SWING_MIDDLE_FRAME * (1.0f - sSwingAngle / WHIP_MAX_SWING_ANGLE);

    player->skelAnime.playSpeed = 0.0f;
    player->skelAnimeUpper.playSpeed = 0.0f;
    player->skelAnime.curFrame = frame;
    player->skelAnimeUpper.curFrame = frame;
    PlayerAnimation_Update(play, &player->skelAnime);
    PlayerAnimation_Update(play, &player->skelAnimeUpper);
}

static void HangFromRope(Player* player) {
    f32 reach = Math_SinF(sSwingAngle) * sRopeLength;

    player->actor.world.pos.x = sAnchorPos.x + reach * Math_SinS(sSwingYaw);
    player->actor.world.pos.y = sAnchorPos.y - Math_CosF(sSwingAngle) * sRopeLength;
    player->actor.world.pos.z = sAnchorPos.z + reach * Math_CosS(sSwingYaw);
    FaceYaw(player, sSwingYaw + 0x8000);
}

static void DropFromSwing(Player* player, PlayState* play) {
    player->actor.world.pos.y = player->actor.floorHeight;
    player->actor.gravity = -1.0f;
    sPhase = WHIP_COILED;
    DestroySwingCamera(play);
    StopWhipChain(player);
    player->skelAnime.playSpeed = 1.0f;
    Player_Anim_PlayLoop(play, player, Player_GetIdleAnim(player));
}

static bool IsSwingInterrupted(Player* player) {
    return player->invincibilityTimer < 0 || (player->stateFlags1 & PLAYER_STATE1_8000000);
}

static void UpdateSwinging(Player* player, PlayState* play) {
    f32 angularAcceleration = -WHIP_SWING_GRAVITY * Math_SinF(sSwingAngle);
    f32 previousAngle = sSwingAngle;

    if (IsSwingInterrupted(player)) {
        DropFromSwing(player, play);
        return;
    }
    player->actor.gravity = 0.0f;
    player->actor.velocity.y = 0.0f;
    HoldStill(player);
    PumpAndSteer(play, &angularAcceleration);
    sSwingVelocity = (sSwingVelocity + angularAcceleration) * WHIP_SWING_DAMPING;

    f32 launchVelocity = sSwingVelocity;

    sSwingAngle += sSwingVelocity;
    ClampSwingAngle();
    if (TryReleaseSwing(player, play, launchVelocity)) {
        return;
    }
    HoldSwingAnimation(player, play);
    PoseForSwingAngle(player, play);
    HangFromRope(player);
    sTipPos = sAnchorPos;
    if ((previousAngle > 0.0f) != (sSwingAngle > 0.0f)) {
        Audio_PlaySfx_AtPos(&player->actor.world.pos, NA_SE_IT_SWORD_SWING);
    }
    FollowSwingWithCamera(player, play);
    if (player->actor.world.pos.y <= player->actor.floorHeight + WHIP_FLOOR_TOLERANCE) {
        DropFromSwing(player, play);
    }
}

static void TakeOutWhip(PlayState* play, Player* player) {
    if (!sIsColliderReady) {
        Collider_InitCylinder(play, &sLashCollider);
        sIsColliderReady = true;
    }
    Collider_SetCylinder(play, &sLashCollider, &player->actor, &sLashColliderInit);
    sPhase = WHIP_COILED;
    sAnimatedPhase = WHIP_IDLE;
    sIsLashPending = false;
    Audio_PlaySfx_AtPos(&player->actor.world.pos, NA_SE_PL_CHANGE_ARMS);
}

static void LashAtWill(Player* player, PlayState* play) {
    s16 pitch = 0;

    sLashTarget = (sSelection != NULL && sSelection->update != NULL) ? sSelection : NULL;
    if (sLashTarget != NULL) {
        StartLash(player, play, Math_Vec3f_Yaw(&player->actor.world.pos, &sLashTarget->world.pos), 0);
        return;
    }
    FindAutoAnchor(player, play, &pitch, NULL);
    StartLash(player, play, player->actor.shape.rot.y, pitch);
}

static void PutWhipAway(Player* player, PlayState* play) {
    if (sPhase == WHIP_AIMING) {
        StopAiming(player, play);
    }
    if (sPhase == WHIP_SWINGING) {
        DropFromSwing(player, play);
    }
    if (player->actionFunc == AimAction) {
        func_8083B1A0(player, play);
    }
    DestroySwingCamera(play);
    sLashCollider.base.atFlags &= ~(AT_ON | AT_HIT);
    sAimButtons = 0;
    sPulledEnemy = NULL;
    sSelection = NULL;
    sLashTarget = NULL;
    sIsLashPending = false;
    sPhase = WHIP_IDLE;
    StopWhipChain(player);
}

static bool IsChangingHeldItem(Player* player) {
    return (player->stateFlags3 & PLAYER_STATE3_START_CHANGING_HELD_ITEM) ||
           player->upperActionFunc == Player_UpperAction_ChangeHeldItem;
}

// Presses are answered at the end of the player's update: an action func set from the item-button pass is overwritten
// the same frame.
static void RunPendingWhipAction(Player* player, PlayState* play) {
    if (!sIsLashPending || IsChangingHeldItem(player)) {
        return;
    }
    sIsLashPending = false;
    if (player->heldItemAction != PLAYER_IA_CUSTOM) {
        return;
    }
    if (sPhase == WHIP_COILED) {
        LashAtWill(player, play);
    }
}

static void RequestWhipAction(Player* player, PlayState* play) {
    sIsLashPending = true;
}

static void UpdateWhipAim(Player* player, PlayState* play, u32 buttons) {
    if (player->actionFunc != AimAction) {
        StopAiming(player, play);
        return;
    }
    if (player->invincibilityTimer < 0 || Player_IsZTargeting(player) ||
        (player->stateFlags1 & PLAYER_STATE1_8000000)) {
        StopAiming(player, play);
        func_8083B1A0(player, play);
        return;
    }

    Z64Aiming_Update(player, play);
    if (buttons & FindEquippedButtonMask()) {
        s16 yaw;
        s16 pitch;
        Vec3f point;
        bool hit = FindAimedSurface(player, play, &point, NULL);
        Z64Aiming_GetDirection(player, &yaw, &pitch);
        StopAiming(player, play);
        func_8083B1A0(player, play);
        sLashTarget = NULL;
        StartLash(player, play, yaw, pitch);
        if (hit) {
            f32 distance = Math_Vec3f_DistXYZ(&sTipPos, &point);
            if (distance > 0.0f) {
                f32 step = WHIP_EXTEND_SPEED / distance;
                sLashStep = (Vec3f){ (point.x - sTipPos.x) * step, (point.y - sTipPos.y) * step,
                                     (point.z - sTipPos.z) * step };
            }
        }
    } else if (buttons & (BTN_CUP | BTN_B | BTN_A)) {
        StopAiming(player, play);
        func_8083B1A0(player, play);
    }
}

static void DriveEnragedEnemy(void) {
    if (sEnragedEnemy == NULL) {
        return;
    }
    if (sEnragedEnemy->update == NULL || --sRageTimer <= 0) {
        sEnragedEnemy = NULL;
        return;
    }
    if (sRageTimer > WHIP_RAGE_FRAMES) {
        return;
    }
    sEnragedEnemy->colorFilterTimer = 2;
    sEnragedEnemy->colorFilterParams = 0x4028;
    // The extra stride skips collision, so floaters would drift through walls.
    bool isOnOpenFloor = (sEnragedEnemy->bgCheckFlags & BGCHECKFLAG_GROUND) &&
                         !(sEnragedEnemy->bgCheckFlags & BGCHECKFLAG_WALL);
    if (isOnOpenFloor && sEnragedEnemy->speed > 0.1f) {
        sEnragedEnemy->world.pos.x +=
            Math_SinS(sEnragedEnemy->world.rot.y) * sEnragedEnemy->speed * WHIP_RAGE_EXTRA_STRIDE;
        sEnragedEnemy->world.pos.z +=
            Math_CosS(sEnragedEnemy->world.rot.y) * sEnragedEnemy->speed * WHIP_RAGE_EXTRA_STRIDE;
    }
}

static void UpdateWhipWorld(Player* player) {
    PlayState* play = gPlayState;

    if (play == NULL || player != GET_PLAYER(play)) {
        return;
    }
    u32 buttons = sAimButtons;
    sAimButtons = 0;
    DriveEnragedEnemy();
    if (sPhase == WHIP_AIMING) {
        Z64Items_KeepHeld(sApi);
        UpdateWhipAim(player, play, buttons);
        return;
    }
    if (player->invincibilityTimer < 0 && sPhase >= WHIP_LASHING && sPhase != WHIP_SWINGING) {
        StopWhipChain(player);
        sPhase = WHIP_COILED;
    }
    if (sPhase == WHIP_COILED && (buttons & BTN_CUP) &&
        player->heldItemAction == PLAYER_IA_CUSTOM && !IsChangingHeldItem(player)) {
        sIsLashPending = false;
        StartAiming(player, play);
        return;
    }
    RunPendingWhipAction(player, play);
    MarkSelection(player, play);
    s16 autoPitch;
    sHasAutoAnchor = sPhase == WHIP_COILED && sSelection == NULL &&
                     player->heldItemAction == PLAYER_IA_CUSTOM && !IsChangingHeldItem(player) &&
                     FindAutoAnchor(player, play, &autoPitch, &sAutoAnchor) &&
                     HasRoomToHang(player, &sAutoAnchor);
    if (sPhase >= WHIP_LASHING) {
        Z64Items_KeepHeld(sApi);
    }
    switch (sPhase) {
        case WHIP_LASHING:
            UpdateLashing(player, play);
            break;
        case WHIP_PULLING:
            UpdatePulling(player);
            break;
        case WHIP_RETRACTING:
            UpdateRetracting(player);
            break;
        case WHIP_SWINGING:
            UpdateSwinging(player, play);
            break;
        default:
            break;
    }
}

static void FilterWhipButtons(Player* player, Input* input) {
    if (sPhase == WHIP_COILED || sPhase == WHIP_AIMING) {
        sAimButtons = input->press.button;
        u32 handled = sPhase == WHIP_AIMING ? FindEquippedButtonMask() | BTN_CUP | BTN_A | BTN_B : BTN_CUP;
        input->press.button &= ~handled;
    } else if (sPhase == WHIP_SWINGING) {
        input->cur.button &= ~(BTN_A | BTN_B | BTN_R);
        input->press.button &= ~(BTN_A | BTN_B | BTN_R);
    }
}

static void ForgetScene(s16 sceneId, s8 spawnNum) {
    AudioSfx_StopById(NA_SE_IT_HOOKSHOT_CHAIN - SFX_FLAG);
    Z64Aiming_Drop();
    sCameraId = CAM_ID_NONE;
    sPulledEnemy = NULL;
    sSelection = NULL;
    sLashTarget = NULL;
    sEnragedEnemy = NULL;
    sIsLashPending = false;
    sAimButtons = 0;
    sHasHandMatrix = false;
    sHasAutoAnchor = false;
    sPhase = WHIP_IDLE;
}

static void CaptureHandMatrix(Player* player, s32 limbIndex) {
    if (gPlayState == NULL || player != GET_PLAYER(gPlayState) || limbIndex != PLAYER_LIMB_RIGHT_HAND) {
        return;
    }
    Matrix_Get(&sHandMatrix);
    sHasHandMatrix = true;
}

static void DrawPart(PlayState* play, WhipPart* part, Gfx* displayList) {
    f32 dx = part->target.x - part->origin.x;
    f32 dy = part->target.y - part->origin.y;
    f32 dz = part->target.z - part->origin.z;

    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Translate(part->origin.x, part->origin.y, part->origin.z, MTXMODE_NEW);
    Matrix_RotateYF(Math_Atan2F_XY(dz, dx), MTXMODE_APPLY);
    Matrix_RotateXF(Math_Atan2F_XY(sqrtf(SQ(dx) + SQ(dz)), -dy), MTXMODE_APPLY);
    Matrix_Scale(part->thickness, part->thickness, part->scale, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, displayList);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawLash(PlayState* play, Vec3f* from, Vec3f* to, f32 sag) {
    f32 dx = to->x - from->x;
    f32 dy = to->y - from->y;
    f32 dz = to->z - from->z;
    s32 segments = CLAMP((s32)(sqrtf(SQ(dx) + SQ(dy) + SQ(dz)) / WHIP_LASH_SEGMENT_LENGTH), 1, WHIP_LASH_MAX_SEGMENTS);
    WhipPart part = { *from, *from, 1.0f, WHIP_LASH_THICKNESS };

    for (s32 i = 1; i <= segments; i++) {
        f32 t = (f32)i / segments;

        part.origin = part.target;
        part.target.x = from->x + dx * t;
        part.target.y = from->y + dy * t - sag * 4.0f * t * (1.0f - t);
        part.target.z = from->z + dz * t;
        part.scale = Math_Vec3f_DistXYZ(&part.origin, &part.target) / WHIP_LASH_SEGMENT_LENGTH;
        DrawPart(play, &part, (Gfx*)sLashDL);
    }
    part.origin = part.target;
    part.target.x += dx;
    part.target.y += dy;
    part.target.z += dz;
    part.scale = WHIP_TIP_SCALE;
    DrawPart(play, &part, (Gfx*)sTipDL);
}

static void DrawWhipInHand(PlayState* play, Player* player) {
    Gfx* displayList = (sPhase == WHIP_COILED || sPhase == WHIP_AIMING) ? (Gfx*)sItemDL : (Gfx*)sGripDL;
    f32 unscale = player->actor.scale.x != 0.0f ? 1.0f / player->actor.scale.x : 1.0f;

    if (!sHasHandMatrix) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Put(&sHandMatrix);
    Matrix_Scale(unscale, unscale, unscale, MTXMODE_APPLY);
    Matrix_RotateYF(WHIP_HAND_ROT_Y * WHIP_DEGREES_TO_RADIANS, MTXMODE_APPLY);
    Matrix_RotateXF(WHIP_HAND_ROT_X * WHIP_DEGREES_TO_RADIANS, MTXMODE_APPLY);
    Matrix_Translate(0.0f, WHIP_HAND_OFFSET_Y, WHIP_HAND_OFFSET_Z, MTXMODE_APPLY);
    Matrix_Scale(WHIP_HELD_SCALE, WHIP_HELD_SCALE, WHIP_HELD_SCALE, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, displayList);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawAutoAnchor(PlayState* play) {
    // Four beveled arms leave the exact grab point visible at the center.
    static Vtx arms[] = {
        { { { 3, 2, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { 9, 7, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { 10, 11, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { 2, 4, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { -3, 2, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { -9, 7, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { -10, 11, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { -2, 4, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { -3, -2, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { -9, -7, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { -10, -11, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { -2, -4, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { 3, -2, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { 9, -7, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { 10, -11, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
        { { { 2, -4, 0 }, 0, { 0, 0 }, { 0, 0, 0, 0 } } },
    };

    Vec3f projected;
    f32 depth;
    SkinMatrix_Vec3fMtxFMultXYZW(&play->viewProjectionMtxF, &sAutoAnchor, &projected, &depth);
    if (depth <= 0.0f) {
        return;
    }
    f32 scale = MAX(1.0f, depth / 200.0f);

    OPEN_DISPS(play->state.gfxCtx);
    OVERLAY_DISP = Gfx_SetupDL(OVERLAY_DISP, SETUPDL_7);
    Matrix_Push();
    Matrix_Translate(sAutoAnchor.x, sAutoAnchor.y, sAutoAnchor.z, MTXMODE_NEW);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(OVERLAY_DISP++, play->state.gfxCtx);
    Matrix_Pop();
    gSPClearGeometryMode(OVERLAY_DISP++, G_CULL_BOTH | G_LIGHTING | G_FOG | G_ZBUFFER);
    gDPSetRenderMode(OVERLAY_DISP++, G_RM_AA_XLU_SURF, G_RM_AA_XLU_SURF2);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 48, 159, 255, 255);
    gSPVertex(OVERLAY_DISP++, (uintptr_t)arms, ARRAY_COUNT(arms), 0);
    gSP2Triangles(OVERLAY_DISP++, 0, 1, 2, 0, 0, 2, 3, 0);
    gSP2Triangles(OVERLAY_DISP++, 4, 5, 6, 0, 4, 6, 7, 0);
    gSP2Triangles(OVERLAY_DISP++, 8, 9, 10, 0, 8, 10, 11, 0);
    gSP2Triangles(OVERLAY_DISP++, 12, 13, 14, 0, 12, 14, 15, 0);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawAimedReticle(Player* player, PlayState* play) {
    Vec3f point;
    bool canHang;
    if (!FindAimedSurface(player, play, &point, &canHang)) {
        return;
    }
    Gfx* reticle = Z64AimingImpl_GetUntintedReticleDL();
    if (reticle == NULL) {
        return;
    }
    Vec3f projected;
    f32 depth;
    SkinMatrix_Vec3fMtxFMultXYZW(&play->viewProjectionMtxF, &point, &projected, &depth);
    if (depth <= 0.0f) {
        return;
    }
    f32 scale = MAX(1.0f, depth / 200.0f) * 0.08f;
    const u8* color = sZ64AimingTintColors[canHang ? Z64AIMING_TINT_ATTRACT : Z64AIMING_TINT_LAUNCH];

    OPEN_DISPS(play->state.gfxCtx);
    OVERLAY_DISP = Gfx_SetupDL(OVERLAY_DISP, SETUPDL_7);
    Matrix_Push();
    Matrix_Translate(point.x, point.y, point.z, MTXMODE_NEW);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(OVERLAY_DISP++, play->state.gfxCtx);
    Matrix_Pop();
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, color[0], color[1], color[2], 255);
    gSPDisplayList(OVERLAY_DISP++, reticle);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawWhip(Actor* actor, PlayState* play) {
    Player* player = (Player*)actor;
    s32 bodyPart = sPhase == WHIP_SWINGING ? PLAYER_BODYPART_LEFT_HAND : PLAYER_BODYPART_RIGHT_HAND;
    Vec3f hand = player->bodyPartsPos[bodyPart];

    if (gPlayState == NULL || actor != &GET_PLAYER(gPlayState)->actor) {
        return;
    }
    if (sPhase == WHIP_IDLE || (player->stateFlags2 & PLAYER_STATE2_20000000)) {
        return;
    }
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    if (sPhase == WHIP_SWINGING) {
        DrawLash(play, &hand, &sAnchorPos, WHIP_SWING_ROPE_SAG);
        return;
    }
    DrawWhipInHand(play, player);
    if (sPhase == WHIP_AIMING) {
        DrawAimedReticle(player, play);
        return;
    }
    if (sPhase != WHIP_COILED) {
        DrawLash(play, &hand, &sTipPos, 0.0f);
    } else if (sHasAutoAnchor) {
        DrawAutoAnchor(play);
    }
}

static void DrawGetItem(PlayState* play, S2HGetItemEntry* getItemEntry) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    Matrix_Scale(WHIP_GIVE_SCALE, WHIP_GIVE_SCALE, WHIP_GIVE_SCALE, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sItemDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static const S2HCustomItemRandomizer sRandomizerItem = {
    sizeof(S2HCustomItemRandomizer), 0, S2H_CUSTOM_ITEM_TYPE_ITEM, 0, 1, WHIP_KEY, WHIP_KEY, "",
};

static bool sRemoteVisualReady;
static bool sRemoteVisualSent;
static uint32_t sRemoteVisualFrame;
static RemoteVisualState sLastRemoteVisual;

static void ReceiveRemoteVisual(const S2HNetMessage* message) {
    (void)message;
}

static bool ReadRemoteVisual(Player* player, RemoteVisualState* visual) {
    if (!sRemoteVisualReady || gPlayState == NULL || player == GET_PLAYER(gPlayState)) {
        return false;
    }
    uint32_t peerId = sApi->GetNetPeerIdForActor(&player->actor);
    if (peerId == 0 || sApi->GetNetPeerState(peerId, "nei.whip.visual", visual, sizeof(*visual)) != sizeof(*visual)) {
        return false;
    }
    if (visual->active != 1 || visual->adult > 1 || visual->scene != gPlayState->sceneId ||
        visual->flags[0] > WHIP_SWINGING || (player->stateFlags2 & PLAYER_STATE2_20000000)) {
        return false;
    }
    for (uint32_t i = 0; i < ARRAY_COUNT(visual->values); i++) {
        if (!isfinite(visual->values[i]) || fabsf(visual->values[i]) > 10000000.0f) {
            return false;
        }
    }
    return true;
}

static void PublishRemoteVisual(void) {
    if (!sRemoteVisualReady) {
        return;
    }
    RemoteVisualState visual = { 0 };
    PlayState* play = gPlayState;
    visual.scene = -1;
    if (play != NULL) {
        Player* player = GET_PLAYER(play);
        visual.scene = play->sceneId;
        visual.adult = 0;
        visual.active = (sPhase != WHIP_IDLE);
        if (visual.active) {
            visual.flags[0] = sPhase;
            Vec3f tip = sPhase == WHIP_SWINGING ? sAnchorPos : sTipPos;
            visual.values[0] = tip.x;
            visual.values[1] = tip.y;
            visual.values[2] = tip.z;
        }
        if (sRemoteVisualSent && (uint32_t)(play->gameplayFrames - sRemoteVisualFrame) < REMOTE_VISUAL_INTERVAL) {
            return;
        }
    }
    if (!sRemoteVisualSent || memcmp(&visual, &sLastRemoteVisual, sizeof(visual)) != 0) {
        if (sApi->SetNetPeerState("nei.whip.visual", &visual, sizeof(visual))) {
            sLastRemoteVisual = visual;
            sRemoteVisualSent = true;
            sRemoteVisualFrame = play != NULL ? play->gameplayFrames : 0;
        }
    }
}

static void InitRemoteVisuals(void) {
    if (!S2H_MOD_API_HAS(sApi, RegisterNetChannel) || !S2H_MOD_API_HAS(sApi, SetNetPeerState) ||
        !S2H_MOD_API_HAS(sApi, GetNetPeerState) || !S2H_MOD_API_HAS(sApi, GetNetPeerIdForActor)) {
        return;
    }
    sRemoteVisualReady = sApi->RegisterNetChannel("nei.whip.visual", 1, ReceiveRemoteVisual);
    if (sRemoteVisualReady) {
        S2H_REGISTER_HOOK(sApi, OnGameFrameUpdate, PublishRemoteVisual);
        S2H_REGISTER_HOOK(sApi, OnActorDrawEnd, DrawRemoteWhip);
        S2H_REGISTER_HOOK(sApi, OnPlayerPostLimbDraw, DrawRemoteLimb);
    }
}

static void DrawRemoteLimb(Player* player, int32_t limb) {
    PlayState* play = gPlayState;
    RemoteVisualState visual;
    if (limb != PLAYER_LIMB_RIGHT_HAND || !ReadRemoteVisual(player, &visual) || visual.flags[0] == WHIP_SWINGING) {
        return;
    }
    MtxF localHand = sHandMatrix;
    bool localReady = sHasHandMatrix;
    int32_t phase = sPhase;
    uint32_t savedRemoteEnv = CaptureRemoteLimbEnv(play);
    Matrix_Push();
    Matrix_Get(&sHandMatrix);
    sHasHandMatrix = true;
    sPhase = visual.flags[0];
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    DrawWhipInHand(play, player);
    sPhase = phase;
    sHasHandMatrix = localReady;
    sHandMatrix = localHand;
    Matrix_Pop();

    RestoreRemoteLimbEnv(play, savedRemoteEnv);
}

static void DrawRemoteWhip(Actor* actor, PlayState* play) {
    if (actor->id == ACTOR_PLAYER || !sRemoteVisualReady || sApi->GetNetPeerIdForActor(actor) == 0) {
        return;
    }
    Player* player = (Player*)actor;
    RemoteVisualState visual;
    if (!ReadRemoteVisual(player, &visual) || visual.flags[0] == WHIP_COILED || visual.flags[0] == WHIP_AIMING) {
        return;
    }
    bool swinging = visual.flags[0] == WHIP_SWINGING;
    Vec3f hand = player->bodyPartsPos[swinging ? PLAYER_BODYPART_LEFT_HAND : PLAYER_BODYPART_RIGHT_HAND];
    Vec3f tip = { visual.values[0], visual.values[1], visual.values[2] };
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    DrawLash(play, &hand, &tip, swinging ? WHIP_SWING_ROPE_SAG : 0.0f);
}

static uint32_t CaptureRemoteLimbEnv(PlayState* play) {
    Gfx* begin = play->state.gfxCtx->polyOpa.start;
    Gfx* cursor = play->state.gfxCtx->polyOpa.p;
    while (cursor > begin) {
        cursor--;
        if (((cursor->words.w0 >> 24) & 255) == G_SETENVCOLOR) {
            return (uint32_t)cursor->words.w1;
        }
    }
    return UINT32_MAX;
}

static void RestoreRemoteLimbEnv(PlayState* play, uint32_t color) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    gDPPipeSync(POLY_OPA_DISP++);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(POLY_OPA_DISP++, color >> 24, (color >> 16) & 255, (color >> 8) & 255, color & 255);
    gSPLoadGeometryMode(POLY_OPA_DISP++, G_ZBUFFER | G_SHADE | G_CULL_BACK | G_LIGHTING | G_SHADING_SMOOTH);
    CLOSE_DISPS(play->state.gfxCtx);
}

S2H_MOD_EXPORT void ModSetApi(const S2HModApi* api) {
    sApi = api;
}

S2H_MOD_EXPORT const S2HModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

static void GrantWhipLogic(void) {
    static const Z64LogicSource sWhip = { WHIP_KEY };
    static const char* const sLashing[] = { "CanHitSwitch", "CanAttack", "CanDamage", NULL };

    if (Z64Logic_Init(sApi)) {
        Z64Logic_GrantCapabilities(&sWhip, sLashing);
    }
}

S2H_MOD_EXPORT void ModInit(void) {
    GrantWhipLogic();
    InitRemoteVisuals();
    if (!S2H_MOD_API_HAS(sApi, GetEquippedCustomItem)) {
        return;
    }

    S2HCustomItemDefinition whip = Z64Items_Define(WHIP_KEY, sIconTex, sNameTex);

    Z64Items_SetButtons(&whip, S2H_CUSTOM_ITEM_C_BUTTON | S2H_CUSTOM_ITEM_DPAD);
    Z64Items_SetForms(&whip, S2H_CUSTOM_ITEM_FORM_BIT(PLAYER_FORM_HUMAN));
    Z64Items_SetPlacement(&whip, 0, 2, 0);
    Z64Items_SetTextbox(&whip, "You got the %rWhip%w! A&snake-headed lash from the&"
                               "land of spirit tracks, and its&fangs still bite.^"
                               "Ready it with %y\xB2%w and the %yfoe%w&or %ytorch stand%w ahead glows&"
                               "blue: press %y\xB2%w to crack it.&%y\xB6%w aims it by hand.^"
                               "It bites into %ybeams%w, %ybars%w and&%ytorch stands%w so you can swing&"
                               "where you cannot jump,^"
                               "and it drags %bKeese%w and %bBubbles%w&to your feet.");
    Z64Items_SetPauseText(&whip, "%rWhip&%wPress %y\xB2%w to lash the blue target.&"
                                 "%y\xB6%w aims by hand. Tilt the stick&to swing, let go with %y\xB0%w or %y\xB1%w.");
    Z64Items_SetAction(&whip, TakeOutWhip, UpdateWhipInHand);
    Z64Items_SetHeldCallbacks(&whip, RequestWhipAction, PutWhipAway, NULL);
    whip.modelGroup = PLAYER_MODELGROUP_DEFAULT;
    whip.getItemEntry.drawFunc = DrawGetItem;
    Z64Items_SetLogic(&whip, &sRandomizerItem);
    if (!Z64Items_Register(sApi, &whip)) {
        return;
    }
    S2H_REGISTER_HOOK(sApi, OnPlayerUpdate, UpdateWhipWorld);
    S2H_REGISTER_HOOK(sApi, OnSceneInit, ForgetScene);
    S2H_REGISTER_HOOK(sApi, OnPlayerFilterInput, FilterWhipButtons);
    S2H_REGISTER_HOOK(sApi, OnPlayerPostLimbDraw, CaptureHandMatrix);
    S2H_REGISTER_HOOK_FOR_ID(sApi, OnActorDrawEnd, ACTOR_PLAYER, DrawWhip);
}
