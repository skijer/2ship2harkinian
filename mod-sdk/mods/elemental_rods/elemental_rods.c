#include <math.h>
#include <string.h>

#include "z64items.h"
#include "z64aiming.h"
#include "z64logic.h"

#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "objects/object_link_child/object_link_child.h"
#include "overlays/actors/ovl_Obj_Ice_Poly/z_obj_ice_poly.h"

#define FIRE_ROD_KEY "nei.rod_fire"
#define ICE_ROD_KEY "nei.rod_ice"
#define LIGHT_ROD_KEY "nei.rod_light"

#define ROD_MAX_SETS 5
#define ROD_SET_BOLTS 3
#define ROD_TRAIL_POINTS 6
#define ROD_LINE_COUNT 6
#define ROD_LINE_SPACING 40.0f
#define ROD_BOLT_HIT_RADIUS 10.0f
#define ROD_BOLT_HIT_HEIGHT 20.0f
#define ROD_LINE_FRAMES 30
#define ROD_SPIN_HEIGHT 80
#define ROD_SPIN_START_RADIUS 50.0f
#define ROD_SPIN_GROW_SMALL 15.0f
#define ROD_SPIN_GROW_BIG 30.0f
#define ROD_BOLT_TARGET_SCALE 2.0f
#define ROD_BOLT_MIN_FRAMES 10
#define ROD_BOLT_SPARK_SCALE 0.4f
#define ROD_BOLT_COLLIDER_SCALE 0.6f
#define ROD_FREEZE_FRAMES 60
#define ROD_ICE_ARROW_DAMAGE_INDEX 12
#define ROD_STUN_FRAMES 60
#define ROD_BACKFIRE_INVINCIBILITY 20
#define ROD_HELD_SCALE 0.05f
#define ROD_HELD_ROT_Z (-90.0f)
#define ROD_GIVE_SCALE 0.2f
#define ROD_ORB_BOLT_SCALE 5.5f
#define ROD_ICEFLOE_PARAMS 300
#define REMOTE_VISUAL_INTERVAL 5u
#define ROD_RED_ICE_MARGIN 15.0f
#define ROD_ICE_SHARD_SCALE 0.01f
#define ROD_FLAME_BOLT_MIN 0.001f
#define ROD_TRAIL_FRAMES 8
#define ROD_BOLT_SPAWN_HEIGHT 40.0f
#define ROD_BOLT_SPAWN_DISTANCE 30.0f

#define ROD_HIT_RESPONSE_FROZEN 3
#define ROD_HIT_RESPONSE_SHOCKED 4

typedef struct {
    Color_RGBA8 prim;
    Color_RGBA8 env;
} RodColors;

typedef struct {
    Vec3f pos[ROD_SET_BOLTS];
    Vec3f vel[ROD_SET_BOLTS];
    Vec3f trail[ROD_TRAIL_POINTS];
    ColliderCylinder colliders[ROD_SET_BOLTS];
    s16 timer;
    s16 rotZ;
    f32 scale;
    f32 targetScale;
    u8 count;
    u8 active;
    u8 collidersReady;
} RodBoltSet;

typedef struct {
    RodBoltSet sets[ROD_MAX_SETS];
    ColliderCylinder line[ROD_LINE_COUNT];
    Vec3f linePos[ROD_LINE_COUNT];
    ColliderCylinder spin;
    s16 lineTimer;
    s16 chargeTimer;
    s16 holdFrames;
    f32 chargeLevel;
    f32 spinRadius;
    f32 spinMaxRadius;
    s32 blureIdx;
    u8 lineReady;
    u8 lineActive;
    u8 spinReady;
    u8 spinActive;
    u8 spinIsBig;
    u8 charging;
    u8 chargeReady;
    u8 buttonHeld;
    u8 lastSwing;
    u8 jumpSpawned;
    u8 aiming;
    u8 aimRequested;
} RodState;

typedef struct RodConfig RodConfig;

struct RodConfig {
    const char* key;
    const char* iconPath;
    const char* namePath;
    const char* opaqueDL;
    const char* xluDL;
    const RodColors* colors;
    f32 boltSpeed;
    s16 boltLifetime;
    s16 boltMaxFrames;
    f32 slashRange;
    s16 slashSpread;
    s16 boltSpin;
    f32 boltGrowth;
    s16 magicBolt;
    s16 magicLine;
    s16 magicSpinSmall;
    s16 magicSpinBig;
    u8 backfireBolt;
    u8 backfireLine;
    u8 backfireSpin;
    f32 chargeRate;
    f32 chargeMin;
    f32 chargeBig;
    s16 chargeHoldFrames;
    f32 spinSmallRadius;
    f32 spinBigRadius;
    u16 sfxSwing;
    u16 sfxCharge;
    u16 sfxLoop;
    u16 sfxIgnite;
    u16 sfxHit;
    u16 sfxCast;
    u16 sfxLine;
    u8 ignitePeriod;
    f32 lineBaseScale;
    f32 lineScaleGrow;
    f32 lineRadiusScale;
    f32 lineRadiusBase;
    f32 lineHeightScale;
    f32 lineHeightBase;
    ColliderCylinderInit* boltCollider;
    ColliderCylinderInit* spinCollider;
    ColliderCylinderInit* lineCollider;
    void (*onBoltTrail)(PlayState* play, Vec3f* pos, f32 scale);
    void (*onHit)(PlayState* play, Player* player, Actor* hitActor, Vec3f* pos);
    void (*onLineSpawn)(PlayState* play, Player* player, Vec3f* pos, f32 scale);
    void (*onBoltsAlive)(PlayState* play, const RodConfig* cfg);
    f32 boltDrawScale;
    s16 boltScrollStep;
    void (*onBoltsDrawBegin)(PlayState* play, const RodConfig* cfg);
    void (*onBoltDraw)(PlayState* play, const RodConfig* cfg, Vec3f* pos, f32 scale, s32 index);
    void (*onBackfire)(PlayState* play, Player* player);
    const RodColors* (*chargeColors)(const RodState* state, const RodConfig* cfg);
    RodState* state;
};

static const ALIGN_ASSET(2) char sFireIconTex[] = "__OTR__textures/icon_item_custom/gItemIconFireRodTex";
static const ALIGN_ASSET(2) char sFireNameTex[] = "__OTR__textures/item_name_custom/gFireRodNameTex";
static const ALIGN_ASSET(2) char sIceIconTex[] = "__OTR__textures/icon_item_custom/gItemIconIceRodTex";
static const ALIGN_ASSET(2) char sIceNameTex[] = "__OTR__textures/item_name_custom/gIceRodNameTex";
static const ALIGN_ASSET(2) char sLightIconTex[] = "__OTR__textures/icon_item_custom/gItemIconLightRodTex";
static const ALIGN_ASSET(2) char sLightNameTex[] = "__OTR__textures/item_name_custom/gLightRodNameTex";

static const ALIGN_ASSET(2) char sFireRodDL[] = "__OTR__objects/object_nei_fire_rod/Cylinder_001_opaque_dl";
static const ALIGN_ASSET(2) char sIceRodDL[] = "__OTR__objects/object_nei_ice_rod/ice_rod_opaque_dl";
static const ALIGN_ASSET(2) char sIceRodXluDL[] = "__OTR__objects/object_nei_ice_rod/ice_rod_transparent_dl";
static const ALIGN_ASSET(2) char sLightRodDL[] = "__OTR__objects/object_nei_light_rod/Cylinder_002_opaque_dl";
static const ALIGN_ASSET(2) char sLightRodXluDL[] = "__OTR__objects/object_nei_light_rod/Cylinder_002_transparent_dl";
static const ALIGN_ASSET(2) char sBoltDL[] = "__OTR__objects/gameplay_keep/gEffFire1DL";
static const ALIGN_ASSET(2) char sOrbDL[] = "__OTR__objects/oot_object_fhg/gPhantomEnergyBallDL";
static const ALIGN_ASSET(2) char sRingDL[] = "__OTR__objects/oot_gameplay_keep/gEffFireCircleDL";

static const u16 sItemButtons[S2H_ITEM_BUTTON_COUNT] = { BTN_B,      BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, 0,
                                                         BTN_DRIGHT, BTN_DLEFT, BTN_DDOWN, BTN_DUP };

static const char* const sRequiredHooks[] = { "OnGameFrameUpdate",       "OnPlayerUpdate",     "OnPlayDrawEnd",
                                              "OnPlayerResolveLimbDraw", "OnActorDrawEnd",     "OnSceneInit",
                                              "OnPlayerPostLimbDraw",    "OnPlayerFilterInput" };
static const S2HModRequirements sRequirements = { sizeof(S2HModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };

static const S2HModApi* sApi;
static const RodConfig* sRodInHand;

typedef struct {
    int16_t scene;
    uint8_t active;
    uint8_t adult;
    uint8_t flags[8];
    float values[12];
} RemoteVisualState;

static bool ReadRemoteVisual(Player* player, RemoteVisualState* visual);

void func_80833864(PlayState* play, Player* player, s32 meleeWeaponAnim);
s32 func_80833B18(PlayState* play, Player* player, s32 hitResponse, f32 speed, f32 velocityY, s16 yaw,
                  s32 invincibility);
s32 func_808344C0(PlayState* play, Player* player);
void Player_AnimSfx_PlayVoice(Player* player, u16 sfxId);
bool Player_IsZTargeting(Player* player);

static const RodColors sFireColors = { { 255, 255, 0, 255 }, { 255, 80, 0, 255 } };
static const RodColors sIceColors = { { 200, 255, 255, 255 }, { 0, 100, 255, 255 } };
static const RodColors sLightColors = { { 255, 255, 200, 255 }, { 255, 255, 0, 255 } };

static const RodColors sLightMaxChargeColors = { { 255, 255, 0, 255 }, { 255, 255, 100, 255 } };

static void FreezeActor(PlayState* play, Actor* hitActor) {
    hitActor->freezeTimer = ROD_FREEZE_FRAMES;
    Actor_SetColorFilter(hitActor, COLORFILTER_COLORFLAG_RED, 255, COLORFILTER_BUFFLAG_XLU, ROD_FREEZE_FRAMES);
    EffectSsIcePiece_SpawnBurst(play, &hitActor->world.pos, 1.0f);
    Actor_PlaySfx(hitActor, NA_SE_PL_FREEZE_S);
}

static u8 IsUndeadActor(Actor* actor) {
    switch (actor->id) {
        case ACTOR_EN_RD:
        case ACTOR_EN_POH:
        case ACTOR_EN_PO_SISTERS:
        case ACTOR_EN_BIGPO:
        case ACTOR_EN_SKB:
        case ACTOR_EN_WALLMAS:
        case ACTOR_EN_FLOORMAS:
            return true;
        default:
            return false;
    }
}

static void SpawnSparkles(PlayState* play, Vec3f* pos, const RodColors* colors, f32 spread, s32 count, s16 scale,
                          s32 life) {
    Color_RGBA8 prim = colors->prim;
    Color_RGBA8 env = colors->env;
    Vec3f vel = { 0.0f, 0.0f, 0.0f };
    Vec3f accel = { 0.0f, 0.0f, 0.0f };

    for (s32 i = 0; i < count; i++) {
        Vec3f sparkPos = { pos->x + Rand_CenteredFloat(spread), pos->y + Rand_CenteredFloat(spread),
                           pos->z + Rand_CenteredFloat(spread) };

        EffectSsKirakira_SpawnDispersed(play, &sparkPos, &vel, &accel, &prim, &env, scale, life);
    }
}

static void TrailFire(PlayState* play, Vec3f* pos, f32 scale) {
    SpawnSparkles(play, pos, &sFireColors, scale * 20.0f, 10, 1000, 10);
}

static void TrailIce(PlayState* play, Vec3f* pos, f32 scale) {
    Color_RGBA8 prim = sIceColors.prim;
    Color_RGBA8 env = sIceColors.env;
    Vec3f accel = { 0.0f, -0.5f, 0.0f };

    for (s32 i = 0; i < 6; i++) {
        Vec3f icePos = { pos->x + Rand_CenteredFloat(scale * 15.0f), pos->y + Rand_CenteredFloat(scale * 15.0f),
                         pos->z + Rand_CenteredFloat(scale * 15.0f) };
        Vec3f vel = { Rand_CenteredFloat(3.0f), Rand_ZeroOne() * 2.0f, Rand_CenteredFloat(3.0f) };

        EffectSsEnIce_Spawn(play, &icePos, scale * 0.3f, &vel, &accel, &prim, &env, 15);
    }
}

static void TrailLight(PlayState* play, Vec3f* pos, f32 scale) {
    s32 count = CLAMP((s32)(scale * 3.0f), 2, 8);

    SpawnSparkles(play, pos, &sLightColors, scale * 10.0f, count, 1200, 12);
}

static void HitFire(PlayState* play, Player* player, Actor* hitActor, Vec3f* pos) {
    Vec3f zero = { 0.0f, 0.0f, 0.0f };

    EffectSsBomb2_SpawnLayered(play, pos, &zero, &zero, 10, 5);
}

// The generic freeze would stop the update of actors that freeze through their own ice-arrow effect.
static bool HasNativeIceReaction(Actor* actor) {
    const DamageTable* table = actor->colChkInfo.damageTable;

    return table != NULL && (table->attack[ROD_ICE_ARROW_DAMAGE_INDEX] >> 4) != 0;
}

static void HitIce(PlayState* play, Player* player, Actor* hitActor, Vec3f* pos) {
    EffectSsIcePiece_SpawnBurst(play, pos, 1.0f);
    if (hitActor != NULL && !HasNativeIceReaction(hitActor)) {
        FreezeActor(play, hitActor);
    }
}

static void HitLight(PlayState* play, Player* player, Actor* hitActor, Vec3f* pos) {
    SpawnSparkles(play, pos, &sLightColors, 30.0f, 20, 1200, 12);
    if (hitActor == NULL) {
        return;
    }
    if (IsUndeadActor(hitActor)) {
        Actor_SetColorFilter(hitActor, COLORFILTER_COLORFLAG_GRAY, 0xC8, COLORFILTER_BUFFLAG_OPA, ROD_STUN_FRAMES);
        SpawnSparkles(play, &hitActor->world.pos, &sLightColors, 50.0f, 25, 1200, 12);
    } else {
        Actor_SetColorFilter(hitActor, COLORFILTER_COLORFLAG_BLUE, 0xFF, COLORFILTER_BUFFLAG_OPA, ROD_STUN_FRAMES);
    }
    hitActor->freezeTimer = ROD_STUN_FRAMES;
    Actor_PlaySfx(hitActor, NA_SE_EN_LIGHT_ARROW_HIT);
}

static void LineFire(PlayState* play, Player* player, Vec3f* pos, f32 scale) {
    EffectSsEnFire_SpawnVec3f(play, &player->actor, pos, (s16)scale, 0, 0, -1);
}

// EffectSsEnFire wants a scale in the thousands; the shard burst takes an actor-sized one.
static void LineIce(PlayState* play, Player* player, Vec3f* pos, f32 scale) {
    EffectSsIcePiece_SpawnBurst(play, pos, scale * ROD_ICE_SHARD_SCALE);
}

static void LineLight(PlayState* play, Player* player, Vec3f* pos, f32 scale) {
    Color_RGBA8 prim = sLightColors.prim;
    Color_RGBA8 env = sLightColors.env;
    Vec3f accel = { 0.0f, -0.05f, 0.0f };
    s32 count = CLAMP((s32)(scale * 0.05f), 3, 15);

    for (s32 i = 0; i < count; i++) {
        Vec3f sparkPos = { pos->x + Rand_CenteredFloat(20.0f), pos->y + Rand_CenteredFloat(15.0f),
                           pos->z + Rand_CenteredFloat(20.0f) };
        Vec3f vel = { Rand_CenteredFloat(2.0f), 1.0f, Rand_CenteredFloat(2.0f) };

        EffectSsKirakira_SpawnDispersed(play, &sparkPos, &vel, &accel, &prim, &env, 1500, 15);
    }
}

static void BackfireFire(PlayState* play, Player* player) {
    Player_AnimSfx_PlayVoice(player, NA_SE_VO_LI_FALL_L);
    func_808344C0(play, player);
    func_800B8D98(play, &player->actor, 4.0f, player->actor.shape.rot.y + 0x8000, 6.0f);
}

static void BackfireIce(PlayState* play, Player* player) {
    Player_AnimSfx_PlayVoice(player, NA_SE_VO_LI_FREEZE);
    func_80833B18(play, player, ROD_HIT_RESPONSE_FROZEN, 0.0f, 0.0f, 0, ROD_BACKFIRE_INVINCIBILITY);
}

static void BackfireLight(PlayState* play, Player* player) {
    Vec3f shockPos = player->actor.world.pos;

    Player_AnimSfx_PlayVoice(player, NA_SE_VO_LI_DAMAGE_S);
    func_80833B18(play, player, ROD_HIT_RESPONSE_SHOCKED, 0.0f, 0.0f, 0, ROD_BACKFIRE_INVINCIBILITY);
    shockPos.y += 50.0f;
    SpawnSparkles(play, &shockPos, &sLightColors, 40.0f, 15, 1200, 12);
}

static const RodColors* ChargeColorsLight(const RodState* state, const RodConfig* cfg) {
    return state->chargeLevel >= cfg->chargeBig ? &sLightMaxChargeColors : cfg->colors;
}

#define ROD_BOLT_COLLIDER_INIT(damageFlags)                                                                          \
    {                                                                                                                \
        { COL_MATERIAL_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },               \
            { ELEM_MATERIAL_UNK2, { damageFlags, 0x01, 4 }, { 0, 0, 0 }, ATELEM_ON | ATELEM_SFX_NORMAL, ACELEM_NONE, \
              OCELEM_NONE },                                                                                         \
            { 10, 20, 0, { 0, 0, 0 } },                                                                              \
    }

#define ROD_SPIN_COLLIDER_INIT(damageFlags)                                                                          \
    {                                                                                                                \
        { COL_MATERIAL_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },               \
            { ELEM_MATERIAL_UNK2, { damageFlags, 0x01, 8 }, { 0, 0, 0 }, ATELEM_ON | ATELEM_SFX_NORMAL, ACELEM_NONE, \
              OCELEM_NONE },                                                                                         \
            { 50, ROD_SPIN_HEIGHT, 0, { 0, 0, 0 } },                                                                 \
    }

#define ROD_LINE_COLLIDER_INIT(damageFlags)                                                                          \
    {                                                                                                                \
        { COL_MATERIAL_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },               \
            { ELEM_MATERIAL_UNK2, { damageFlags, 0x01, 4 }, { 0, 0, 0 }, ATELEM_ON | ATELEM_SFX_NORMAL, ACELEM_NONE, \
              OCELEM_NONE },                                                                                         \
            { 5, 10, 0, { 0, 0, 0 } },                                                                               \
    }

static ColliderCylinderInit sFireBoltCollider = ROD_BOLT_COLLIDER_INIT(DMG_FIRE_ARROW);
static ColliderCylinderInit sFireSpinCollider = ROD_SPIN_COLLIDER_INIT(DMG_SWORD);
static ColliderCylinderInit sFireLineCollider = ROD_LINE_COLLIDER_INIT(DMG_FIRE_ARROW);
static ColliderCylinderInit sIceBoltCollider = ROD_BOLT_COLLIDER_INIT(DMG_ICE_ARROW);
static ColliderCylinderInit sIceSpinCollider = ROD_SPIN_COLLIDER_INIT(DMG_SWORD);
static ColliderCylinderInit sIceLineCollider = ROD_LINE_COLLIDER_INIT(DMG_ICE_ARROW);
static ColliderCylinderInit sLightBoltCollider = ROD_BOLT_COLLIDER_INIT(DMG_LIGHT_ARROW);
static ColliderCylinderInit sLightSpinCollider = ROD_SPIN_COLLIDER_INIT(DMG_SWORD);
static ColliderCylinderInit sLightLineCollider = ROD_LINE_COLLIDER_INIT(DMG_LIGHT_ARROW);

static void MeltRedIce(PlayState* play, const RodConfig* cfg);
static void BeginFlameBolts(PlayState* play, const RodConfig* cfg);
static void DrawFlameBolt(PlayState* play, const RodConfig* cfg, Vec3f* pos, f32 scale, s32 index);
static void BeginOrbBolts(PlayState* play, const RodConfig* cfg);
static void DrawOrbBolt(PlayState* play, const RodConfig* cfg, Vec3f* pos, f32 scale, s32 index);

static RodState sFireState;
static RodState sIceState;
static RodState sLightState;

static const RodConfig sFireRod = {
    .key = FIRE_ROD_KEY,
    .iconPath = sFireIconTex,
    .namePath = sFireNameTex,
    .opaqueDL = sFireRodDL,
    .xluDL = NULL,
    .colors = &sFireColors,
    .boltSpeed = 15.0f,
    .boltLifetime = 30,
    .boltMaxFrames = 30,
    .slashRange = 200.0f,
    .slashSpread = 30,
    .boltSpin = 5000,
    .boltGrowth = 0.4f,
    .magicBolt = 3,
    .magicLine = 6,
    .magicSpinSmall = 6,
    .magicSpinBig = 12,
    .backfireBolt = 10,
    .backfireLine = 20,
    .backfireSpin = 50,
    .chargeRate = 0.02f,
    .chargeMin = 0.1f,
    .chargeBig = 0.85f,
    .chargeHoldFrames = 10,
    .spinSmallRadius = 100.0f,
    .spinBigRadius = 500.0f,
    .sfxSwing = NA_SE_IT_SWORD_SWING,
    .sfxCharge = NA_SE_PL_SWORD_CHARGE,
    .sfxLoop = NA_SE_EV_FLAME_IGNITION,
    .sfxIgnite = NA_SE_IT_BOMB_IGNIT,
    .sfxHit = NA_SE_IT_BOMB_EXPLOSION,
    .sfxCast = NA_SE_PL_MAGIC_FIRE,
    .sfxLine = NA_SE_PL_MAGIC_FIRE,
    .ignitePeriod = 0,
    .lineBaseScale = 50.0f,
    .lineScaleGrow = 30.0f,
    .lineRadiusScale = 0.12f,
    .lineRadiusBase = 3.0f,
    .lineHeightScale = 0.2f,
    .lineHeightBase = 5.0f,
    .boltCollider = &sFireBoltCollider,
    .spinCollider = &sFireSpinCollider,
    .lineCollider = &sFireLineCollider,
    .onBoltTrail = TrailFire,
    .onHit = HitFire,
    .onLineSpawn = LineFire,
    .onBoltsAlive = NULL,
    .boltDrawScale = 0.0015f,
    .boltScrollStep = 20,
    .onBoltsDrawBegin = BeginFlameBolts,
    .onBoltDraw = DrawFlameBolt,
    .onBackfire = BackfireFire,
    .chargeColors = NULL,
    .state = &sFireState,
};

static const RodConfig sIceRod = {
    .key = ICE_ROD_KEY,
    .iconPath = sIceIconTex,
    .namePath = sIceNameTex,
    .opaqueDL = sIceRodDL,
    .xluDL = sIceRodXluDL,
    .colors = &sIceColors,
    .boltSpeed = 15.0f,
    .boltLifetime = 30,
    .boltMaxFrames = 30,
    .slashRange = 200.0f,
    .slashSpread = 30,
    .boltSpin = 5000,
    .boltGrowth = 0.4f,
    .magicBolt = 3,
    .magicLine = 6,
    .magicSpinSmall = 6,
    .magicSpinBig = 12,
    .backfireBolt = 10,
    .backfireLine = 20,
    .backfireSpin = 50,
    .chargeRate = 0.02f,
    .chargeMin = 0.1f,
    .chargeBig = 0.85f,
    .chargeHoldFrames = 10,
    .spinSmallRadius = 100.0f,
    .spinBigRadius = 500.0f,
    .sfxSwing = NA_SE_IT_SWORD_SWING,
    .sfxCharge = NA_SE_PL_SWORD_CHARGE,
    .sfxLoop = NA_SE_EV_ICE_FREEZE,
    .sfxIgnite = NA_SE_EV_ICE_MELT,
    .sfxHit = NA_SE_EV_ICE_BROKEN,
    .sfxCast = NA_SE_PL_FREEZE_S,
    .sfxLine = NA_SE_EV_ICE_FREEZE,
    .ignitePeriod = 8,
    .lineBaseScale = 0.15f,
    .lineScaleGrow = 0.05f,
    .lineRadiusScale = 80.0f,
    .lineRadiusBase = 20.0f,
    .lineHeightScale = 100.0f,
    .lineHeightBase = 40.0f,
    .boltCollider = &sIceBoltCollider,
    .spinCollider = &sIceSpinCollider,
    .lineCollider = &sIceLineCollider,
    .onBoltTrail = TrailIce,
    .onHit = HitIce,
    .onLineSpawn = LineIce,
    .onBoltsAlive = MeltRedIce,
    .boltDrawScale = 0.002f,
    .boltScrollStep = 10,
    .onBoltsDrawBegin = BeginFlameBolts,
    .onBoltDraw = DrawFlameBolt,
    .onBackfire = BackfireIce,
    .chargeColors = NULL,
    .state = &sIceState,
};

static const RodConfig sLightRod = {
    .key = LIGHT_ROD_KEY,
    .iconPath = sLightIconTex,
    .namePath = sLightNameTex,
    .opaqueDL = sLightRodDL,
    .xluDL = sLightRodXluDL,
    .colors = &sLightColors,
    .boltSpeed = 18.0f,
    .boltLifetime = 25,
    .boltMaxFrames = 25,
    .slashRange = 200.0f,
    .slashSpread = 30,
    .boltSpin = 6000,
    .boltGrowth = 0.5f,
    .magicBolt = 3,
    .magicLine = 6,
    .magicSpinSmall = 6,
    .magicSpinBig = 12,
    .backfireBolt = 10,
    .backfireLine = 20,
    .backfireSpin = 50,
    .chargeRate = 0.02f,
    .chargeMin = 0.1f,
    .chargeBig = 0.85f,
    .chargeHoldFrames = 10,
    .spinSmallRadius = 100.0f,
    .spinBigRadius = 500.0f,
    .sfxSwing = NA_SE_IT_SWORD_SWING,
    .sfxCharge = NA_SE_PL_SWORD_CHARGE,
    .sfxLoop = NA_SE_PL_MAGIC_SOUL_BALL,
    .sfxIgnite = NA_SE_EV_FLAME_IGNITION,
    .sfxHit = NA_SE_IT_SWORD_REFLECT_MG,
    .sfxCast = NA_SE_IT_LASH,
    .sfxLine = NA_SE_PL_MAGIC_SOUL_BALL,
    .ignitePeriod = 8,
    .lineBaseScale = 50.0f,
    .lineScaleGrow = 30.0f,
    .lineRadiusScale = 0.12f,
    .lineRadiusBase = 3.0f,
    .lineHeightScale = 0.2f,
    .lineHeightBase = 5.0f,
    .boltCollider = &sLightBoltCollider,
    .spinCollider = &sLightSpinCollider,
    .lineCollider = &sLightLineCollider,
    .onBoltTrail = TrailLight,
    .onHit = HitLight,
    .onLineSpawn = LineLight,
    .onBoltsAlive = NULL,
    .onBoltsDrawBegin = BeginOrbBolts,
    .onBoltDraw = DrawOrbBolt,
    .onBackfire = BackfireLight,
    .chargeColors = ChargeColorsLight,
    .state = &sLightState,
};

static const RodConfig* const sRods[] = { &sFireRod, &sIceRod, &sLightRod };

static u16 FindButtonMask(const RodConfig* cfg) {
    for (u8 button = 0; button < S2H_ITEM_BUTTON_COUNT; button++) {
        const char* equipped = sApi->GetEquippedCustomItem(button);

        if (equipped != NULL && strcmp(equipped, cfg->key) == 0) {
            return sItemButtons[button];
        }
    }
    return 0;
}

static bool IsButtonHeld(const RodConfig* cfg, PlayState* play) {
    u16 mask = FindButtonMask(cfg);

    return mask != 0 && (play->state.input[0].cur.button & mask) != 0;
}

static bool WasButtonPressed(const RodConfig* cfg, PlayState* play) {
    u16 mask = FindButtonMask(cfg);

    return mask != 0 && (play->state.input[0].press.button & mask) != 0;
}

static bool HasLockOn(Player* player) {
    return Player_IsZTargeting(player) && player->focusActor != NULL && player->focusActor->update != NULL;
}

static bool SpendMagic(const RodConfig* cfg, Player* player, PlayState* play, s16 cost, u8 backfireChance) {
    if (Magic_Consume(play, cost, MAGIC_CONSUME_NOW)) {
        // CONSUME_NOW leaves the meter flashing, refusing all magic until the item resets it; a reset before the
        // drain cancels it, so settle the resolved cost (0 after Chateau Romani) first.
        gSaveContext.save.saveInfo.playerData.magic -= gSaveContext.magicToConsume;
        gSaveContext.magicToConsume = 0;
        Magic_Reset(play);
        return true;
    }
    if ((u8)(Rand_ZeroOne() * 100.0f) < backfireChance) {
        Actor_PlaySfx(&player->actor, NA_SE_PL_BODY_HIT);
        cfg->onBackfire(play, player);
    } else {
        Audio_PlaySfx(NA_SE_SY_ERROR);
    }
    return false;
}

static void PlayIgniteSfx(const RodConfig* cfg, Player* player, PlayState* play, u8 period) {
    if (cfg->ignitePeriod == 0) {
        Actor_PlaySfx(&player->actor, cfg->sfxIgnite - SFX_FLAG);
        return;
    }
    if ((play->gameplayFrames % period) == 0) {
        Actor_PlaySfx(&player->actor, cfg->sfxIgnite);
    }
}

static void SilenceRod(const RodConfig* cfg) {
    AudioSfx_StopById(cfg->sfxLoop);
    AudioSfx_StopById(cfg->sfxCharge);
    AudioSfx_StopById(cfg->sfxCast);
    AudioSfx_StopById(cfg->sfxLine);
}

static void AimVelocity(const RodConfig* cfg, Vec3f* outVel, s16 yaw, s16 pitch) {
    Vec3f forward = { 0.0f, 0.0f, cfg->boltSpeed };

    Matrix_Push();
    Matrix_RotateYS(yaw, MTXMODE_NEW);
    Matrix_RotateXS(pitch, MTXMODE_APPLY);
    Matrix_MultVec3f(&forward, outVel);
    Matrix_Pop();
}

// Without this teardown the global AT pool fills with dead bolt colliders and hit registration dies.
static void DropSetColliders(RodBoltSet* set, PlayState* play) {
    if (!set->collidersReady) {
        return;
    }
    for (s32 i = 0; i < ROD_SET_BOLTS; i++) {
        Collider_DestroyCylinder(play, &set->colliders[i]);
    }
    set->collidersReady = false;
}

static RodBoltSet* TakeFreeSet(const RodConfig* cfg, PlayState* play) {
    RodState* state = cfg->state;
    RodBoltSet* oldest = &state->sets[0];

    for (s32 i = 0; i < ROD_MAX_SETS; i++) {
        if (!state->sets[i].active) {
            return &state->sets[i];
        }
        if (state->sets[i].timer < oldest->timer) {
            oldest = &state->sets[i];
        }
    }
    DropSetColliders(oldest, play);
    return oldest;
}

static void ReadySetColliders(const RodConfig* cfg, RodBoltSet* set, Player* player, PlayState* play) {
    if (set->collidersReady) {
        return;
    }
    for (s32 i = 0; i < ROD_SET_BOLTS; i++) {
        Collider_InitCylinder(play, &set->colliders[i]);
        Collider_SetCylinder(play, &set->colliders[i], &player->actor, cfg->boltCollider);
    }
    set->collidersReady = true;
}

static void LaunchBolts(const RodConfig* cfg, Player* player, PlayState* play, Vec3f* startPos, s16 yaw, s16 pitch,
                        u8 count, f32 range) {
    RodBoltSet* set = TakeFreeSet(cfg, play);
    s16 spread = (s16)(cfg->slashSpread * (0x10000 / 360));

    ReadySetColliders(cfg, set, player, play);
    set->active = true;
    set->count = count;
    set->scale = 0.0f;
    set->targetScale = ROD_BOLT_TARGET_SCALE;
    set->rotZ = 0;
    set->timer = (s16)(range / cfg->boltSpeed);
    if (set->timer < ROD_BOLT_MIN_FRAMES) {
        set->timer = ROD_BOLT_MIN_FRAMES;
    }
    if (count == 1 && set->timer > cfg->boltMaxFrames) {
        set->timer = cfg->boltMaxFrames;
    }

    for (s32 i = 0; i < ROD_TRAIL_POINTS; i++) {
        set->trail[i] = *startPos;
    }
    for (s32 i = 0; i < count; i++) {
        s16 boltYaw = yaw + (i == 0 ? 0 : (i == 1 ? -spread : spread));

        set->pos[i] = *startPos;
        AimVelocity(cfg, &set->vel[i], boltYaw, pitch);
    }
    Actor_PlaySfx(&player->actor, cfg->sfxSwing);
}

static void SizeBoltCollider(const RodConfig* cfg, ColliderCylinder* collider, Vec3f* pos, f32 scale, PlayState* play) {
    collider->dim.radius = (s16)(scale * 5.0f + ROD_BOLT_HIT_RADIUS);
    collider->dim.height = (s16)(scale * 8.0f + ROD_BOLT_HIT_HEIGHT);
    collider->dim.yShift = -collider->dim.height / 2;
    collider->dim.pos.x = (s16)pos->x;
    collider->dim.pos.y = (s16)pos->y;
    collider->dim.pos.z = (s16)pos->z;
    CollisionCheck_SetAT(play, &play->colChkCtx, &collider->base);
}

static Actor* TakeHitActor(ColliderCylinder* collider) {
    Actor* hit = collider->base.at;

    if (hit == NULL || hit->update == NULL) {
        return NULL;
    }
    return (hit->category == ACTORCAT_ENEMY || hit->category == ACTORCAT_BOSS) ? hit : NULL;
}

static bool ResolveHit(const RodConfig* cfg, ColliderCylinder* collider, Vec3f* pos, Player* player, PlayState* play) {
    if (!(collider->base.atFlags & AT_HIT)) {
        return false;
    }
    Actor_PlaySfx(&player->actor, cfg->sfxHit);
    cfg->onHit(play, player, TakeHitActor(collider), pos);
    collider->base.atFlags &= ~AT_HIT;
    return true;
}

// A bolt crossing the water surface downward leaves the native ice floe an ice arrow would.
static bool FreezeWaterUnderBolt(PlayState* play, Vec3f* previous, Vec3f* current) {
    WaterBox* waterBox;
    f32 surface;
    if (current->y >= previous->y ||
        !WaterBox_GetSurface1(play, &play->colCtx, current->x, current->z, &surface, &waterBox) ||
        previous->y < surface || current->y >= surface) {
        return false;
    }
    f32 t = (surface - previous->y) / (current->y - previous->y);
    return Actor_Spawn(&play->actorCtx, play, ACTOR_BG_ICEFLOE, previous->x + t * (current->x - previous->x), surface,
                       previous->z + t * (current->z - previous->z), 0, 0, 0, ROD_ICEFLOE_PARAMS) != NULL;
}

static void UpdateBoltSet(const RodConfig* cfg, RodBoltSet* set, Player* player, PlayState* play) {
    bool anyHit = false;

    set->rotZ += cfg->boltSpin;
    if (set->timer > 0) {
        set->timer--;
    }
    if (set->timer == 0) {
        set->targetScale = 0.0f;
    }
    Math_ApproachF(&set->scale, set->targetScale, 0.2f, cfg->boltGrowth);

    if (set->timer == 0 && set->scale < 0.1f) {
        set->active = false;
        DropSetColliders(set, play);
        return;
    }

    for (s32 i = 0; i < set->count; i++) {
        Vec3f previous = set->pos[i];
        set->pos[i].x += set->vel[i].x;
        set->pos[i].y += set->vel[i].y;
        set->pos[i].z += set->vel[i].z;
        if (cfg == &sIceRod && FreezeWaterUnderBolt(play, &previous, &set->pos[i])) {
            set->vel[i] = (Vec3f){ 0.0f, 0.0f, 0.0f };
            set->timer = 0;
        }
    }
    for (s32 i = ROD_TRAIL_POINTS - 2; i >= 0; i--) {
        set->trail[i + 1] = set->trail[i];
    }
    set->trail[0] = set->pos[0];

    if (set->scale >= ROD_BOLT_SPARK_SCALE) {
        for (s32 i = 0; i < set->count; i++) {
            cfg->onBoltTrail(play, &set->pos[i], set->scale);
        }
        Actor_PlaySfx(&player->actor, cfg->sfxLoop - SFX_FLAG);
    }
    if (set->scale >= ROD_BOLT_COLLIDER_SCALE) {
        for (s32 i = 0; i < set->count; i++) {
            SizeBoltCollider(cfg, &set->colliders[i], &set->pos[i], set->scale, play);
        }
    }
    for (s32 i = 0; i < set->count; i++) {
        anyHit |= ResolveHit(cfg, &set->colliders[i], &set->pos[i], player, play);
    }
    if (!anyHit) {
        return;
    }
    for (s32 i = 0; i < ROD_SET_BOLTS; i++) {
        set->vel[i].x = set->vel[i].y = set->vel[i].z = 0.0f;
    }
    set->timer = 0;
    set->targetScale = 0.0f;
}

static void UpdateBolts(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;
    bool anyAlive = false;

    for (s32 i = 0; i < ROD_MAX_SETS; i++) {
        if (!state->sets[i].active) {
            continue;
        }
        UpdateBoltSet(cfg, &state->sets[i], player, play);
        anyAlive |= state->sets[i].active;
    }
    if (!anyAlive) {
        AudioSfx_StopById(cfg->sfxLoop);
        return;
    }
    if (cfg->onBoltsAlive != NULL) {
        cfg->onBoltsAlive(play, cfg);
    }
}

static void MeltRedIce(PlayState* play, const RodConfig* cfg) {
    RodState* state = cfg->state;

    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_ITEMACTION].first; actor != NULL; actor = actor->next) {
        ObjIcePoly* ice = (ObjIcePoly*)actor;
        RodBoltSet* spentSet = NULL;
        f32 reach;
        f32 height;
        bool touched = false;

        if (actor->id != ACTOR_OBJ_ICE_POLY || ice->switchFlag == OBJICEPOLY_SWITCH_FLAG_NONE) {
            continue;
        }
        reach = (f32)ice->colliders1[0].dim.radius + ROD_RED_ICE_MARGIN;
        height = (f32)ice->colliders1[0].dim.height;

        for (s32 i = 0; i < ROD_MAX_SETS && !touched; i++) {
            RodBoltSet* set = &state->sets[i];

            if (!set->active) {
                continue;
            }
            for (s32 bolt = 0; bolt < set->count && !touched; bolt++) {
                f32 dx = set->pos[bolt].x - actor->world.pos.x;
                f32 dy = set->pos[bolt].y - actor->world.pos.y;
                f32 dz = set->pos[bolt].z - actor->world.pos.z;

                touched =
                    sqrtf(SQ(dx) + SQ(dz)) < reach && dy > -ROD_RED_ICE_MARGIN && dy < height + ROD_RED_ICE_MARGIN;
                if (touched) {
                    spentSet = set;
                }
            }
        }
        if (touched) {
            Flags_SetSwitch(play, ice->switchFlag);
            spentSet->active = false;
            DropSetColliders(spentSet, play);
        }
    }
}

static f32 LineScaleAt(const RodConfig* cfg, s32 index) {
    return cfg->lineBaseScale + index * cfg->lineScaleGrow;
}

static void StartLine(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;
    Vec3f groundPos = player->actor.world.pos;
    s16 facing = player->actor.shape.rot.y;

    if (!state->lineReady) {
        for (s32 i = 0; i < ROD_LINE_COUNT; i++) {
            Collider_InitCylinder(play, &state->line[i]);
            Collider_SetCylinder(play, &state->line[i], &player->actor, cfg->lineCollider);
        }
        state->lineReady = true;
    }
    groundPos.y = player->actor.floorHeight + 5.0f;
    state->lineActive = true;
    state->lineTimer = ROD_LINE_FRAMES;

    for (s32 i = 0; i < ROD_LINE_COUNT; i++) {
        f32 distance = (i + 1) * ROD_LINE_SPACING;

        state->linePos[i].x = groundPos.x + distance * Math_SinS(facing);
        state->linePos[i].y = groundPos.y + 10.0f;
        state->linePos[i].z = groundPos.z + distance * Math_CosS(facing);
        cfg->onLineSpawn(play, player, &state->linePos[i], LineScaleAt(cfg, i));
    }
    Actor_PlaySfx(&player->actor, cfg->sfxLine);
    Actor_PlaySfx(&player->actor, cfg->sfxLoop);
}

static void UpdateLine(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;

    if (!state->lineActive) {
        return;
    }
    if (state->lineTimer <= 0) {
        state->lineActive = false;
        AudioSfx_StopById(cfg->sfxLoop);
        AudioSfx_StopById(cfg->sfxLine);
        return;
    }
    state->lineTimer--;

    for (s32 i = 0; i < ROD_LINE_COUNT; i++) {
        f32 scale = LineScaleAt(cfg, i);

        state->line[i].dim.radius = (s16)(scale * cfg->lineRadiusScale + cfg->lineRadiusBase);
        state->line[i].dim.height = (s16)(scale * cfg->lineHeightScale + cfg->lineHeightBase);
        state->line[i].dim.pos.x = (s16)state->linePos[i].x;
        state->line[i].dim.pos.y = (s16)state->linePos[i].y;
        state->line[i].dim.pos.z = (s16)state->linePos[i].z;
        CollisionCheck_SetAT(play, &play->colChkCtx, &state->line[i].base);
        ResolveHit(cfg, &state->line[i], &state->linePos[i], player, play);
    }
}

static void StartSpin(const RodConfig* cfg, Player* player, PlayState* play, u8 isBigSpin) {
    RodState* state = cfg->state;
    s16 cost = isBigSpin ? cfg->magicSpinBig : cfg->magicSpinSmall;

    if (!SpendMagic(cfg, player, play, cost, cfg->backfireSpin)) {
        return;
    }
    if (!state->spinReady) {
        Collider_InitCylinder(play, &state->spin);
        Collider_SetCylinder(play, &state->spin, &player->actor, cfg->spinCollider);
        state->spinReady = true;
    }
    state->spinActive = true;
    state->spinIsBig = isBigSpin;
    state->spinRadius = ROD_SPIN_START_RADIUS;
    state->spinMaxRadius = isBigSpin ? cfg->spinBigRadius : cfg->spinSmallRadius;
    Actor_PlaySfx(&player->actor, cfg->sfxCast);
}

static void UpdateSpin(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;

    if (!state->spinActive) {
        return;
    }
    state->spinRadius += state->spinIsBig ? ROD_SPIN_GROW_BIG : ROD_SPIN_GROW_SMALL;
    if (state->spinRadius > state->spinMaxRadius) {
        state->spinRadius = state->spinMaxRadius;
    }
    state->spin.dim.radius = (s16)state->spinRadius;
    state->spin.dim.height = ROD_SPIN_HEIGHT;
    state->spin.dim.pos.x = (s16)player->actor.world.pos.x;
    state->spin.dim.pos.y = (s16)player->actor.world.pos.y;
    state->spin.dim.pos.z = (s16)player->actor.world.pos.z;
    CollisionCheck_SetAT(play, &play->colChkCtx, &state->spin.base);
    ResolveHit(cfg, &state->spin, &player->actor.world.pos, player, play);
    PlayIgniteSfx(cfg, player, play, 6);
}

static void StopSpin(const RodConfig* cfg) {
    cfg->state->spinActive = false;
    cfg->state->spinRadius = 0.0f;
    AudioSfx_StopById(cfg->sfxCast);
}

static bool IsSpinAnim(u8 weaponAnim) {
    return weaponAnim == PLAYER_MWA_SPIN_ATTACK_1H || weaponAnim == PLAYER_MWA_SPIN_ATTACK_2H ||
           weaponAnim == PLAYER_MWA_BIG_SPIN_1H || weaponAnim == PLAYER_MWA_BIG_SPIN_2H;
}

static void SpawnSwingSparks(const RodConfig* cfg, Player* player, PlayState* play) {
    Vec3f* tip = &player->meleeWeaponInfo[0].tip;
    Vec3f* base = &player->meleeWeaponInfo[0].base;
    Color_RGBA8 prim = cfg->colors->prim;
    Color_RGBA8 env = { cfg->colors->env.r, cfg->colors->env.g, cfg->colors->env.b, 0 };
    Vec3f vel = { 0.0f, 0.5f, 0.0f };
    Vec3f accel = { 0.0f, 0.0f, 0.0f };

    if ((play->gameplayFrames % 2) == 0) {
        EffectSsGSpk_SpawnAccel(play, &player->actor, tip, &vel, &accel, &prim, &env, 100, 10);
    }
    if (cfg->state->blureIdx >= 0) {
        EffectBlure* blure = Effect_GetByIndex(cfg->state->blureIdx);

        if (blure != NULL) {
            EffectBlure_AddVertex(blure, tip, base);
        }
    }
    PlayIgniteSfx(cfg, player, play, 8);
}

static Vec3f GetBoltOrigin(Player* player, s16 yaw, f32 distance) {
    Vec3f origin = player->actor.world.pos;

    origin.x += distance * Math_SinS(yaw);
    origin.y += ROD_BOLT_SPAWN_HEIGHT;
    origin.z += distance * Math_CosS(yaw);
    return origin;
}

static void ThrowSwingBolts(const RodConfig* cfg, Player* player, PlayState* play, u8 count, f32 range) {
    if (!SpendMagic(cfg, player, play, cfg->magicBolt, cfg->backfireBolt)) {
        return;
    }
    s16 yaw = player->actor.shape.rot.y;
    s16 pitch = 0;
    f32 distance = ROD_BOLT_SPAWN_DISTANCE;
    Vec3f* target = HasLockOn(player) ? &player->focusActor->focus.pos : NULL;
    if (target != NULL) {
        yaw = Math_Vec3f_Yaw(&player->actor.world.pos, target);
        distance = MIN(distance, Math_Vec3f_DistXZ(&player->actor.world.pos, target) * 0.5f);
    }
    Vec3f origin = GetBoltOrigin(player, yaw, distance);
    if (target != NULL) {
        pitch = Math_Vec3f_Pitch(&origin, target);
    }
    LaunchBolts(cfg, player, play, &origin, yaw, pitch, count, range);
}

static void ThrowLine(const RodConfig* cfg, Player* player, PlayState* play) {
    if (!SpendMagic(cfg, player, play, cfg->magicLine, cfg->backfireLine)) {
        return;
    }
    StartLine(cfg, player, play);
}

static void CastForSwing(const RodConfig* cfg, Player* player, PlayState* play, u8 weaponAnim) {
    RodState* state = cfg->state;

    switch (weaponAnim) {
        case PLAYER_MWA_SPIN_ATTACK_1H:
        case PLAYER_MWA_SPIN_ATTACK_2H:
            StartSpin(cfg, player, play, false);
            break;
        case PLAYER_MWA_BIG_SPIN_1H:
        case PLAYER_MWA_BIG_SPIN_2H:
            StartSpin(cfg, player, play, true);
            break;
        case PLAYER_MWA_FORWARD_SLASH_1H:
        case PLAYER_MWA_FORWARD_SLASH_2H:
        case PLAYER_MWA_FORWARD_COMBO_1H:
        case PLAYER_MWA_FORWARD_COMBO_2H:
        case PLAYER_MWA_RIGHT_SLASH_1H:
        case PLAYER_MWA_RIGHT_SLASH_2H:
        case PLAYER_MWA_RIGHT_COMBO_1H:
        case PLAYER_MWA_RIGHT_COMBO_2H:
        case PLAYER_MWA_LEFT_SLASH_1H:
        case PLAYER_MWA_LEFT_SLASH_2H:
        case PLAYER_MWA_LEFT_COMBO_1H:
        case PLAYER_MWA_LEFT_COMBO_2H:
        case PLAYER_MWA_BACKSLASH_RIGHT:
        case PLAYER_MWA_BACKSLASH_LEFT:
            ThrowSwingBolts(cfg, player, play, ROD_SET_BOLTS, cfg->slashRange);
            break;
        case PLAYER_MWA_STAB_1H:
        case PLAYER_MWA_STAB_2H:
        case PLAYER_MWA_STAB_COMBO_1H:
        case PLAYER_MWA_STAB_COMBO_2H:
            ThrowSwingBolts(cfg, player, play, 1, cfg->boltLifetime * cfg->boltSpeed);
            break;
        case PLAYER_MWA_FLIPSLASH_START:
        case PLAYER_MWA_JUMPSLASH_START:
            state->jumpSpawned = false;
            break;
        case PLAYER_MWA_FLIPSLASH_FINISH:
        case PLAYER_MWA_JUMPSLASH_FINISH:
            if (!state->jumpSpawned) {
                ThrowLine(cfg, player, play);
                state->jumpSpawned = true;
            }
            break;
        default:
            break;
    }
}

// Each swing casts once: a spin that failed to pay must not roll its backfire again on every frame.
static void ProcessSwing(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;
    u8 weaponAnim = player->meleeWeaponAnimation;

    SpawnSwingSparks(cfg, player, play);
    if (!IsSpinAnim(weaponAnim) && state->spinActive) {
        StopSpin(cfg);
    }
    if (weaponAnim != state->lastSwing) {
        state->lastSwing = weaponAnim;
        CastForSwing(cfg, player, play, weaponAnim);
    }
    UpdateSpin(cfg, player, play);
}

static bool CanCharge(Player* player, PlayState* play) {
    if (player->meleeWeaponState != PLAYER_MELEE_WEAPON_STATE_0 || Player_InCsMode(play)) {
        return false;
    }
    if (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_TALKING | PLAYER_STATE1_20000000 |
                               PLAYER_STATE1_4000000 | PLAYER_STATE1_1)) {
        return false;
    }
    if (player->stateFlags2 & PLAYER_STATE2_80000) {
        return false;
    }
    return (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
}

// The engine owns Link in these states: the rod stops charging and falls silent until they end.
static bool IsRodStolenByEngine(Player* player, PlayState* play) {
    const u32 stolenByEngine = PLAYER_STATE1_DEAD | PLAYER_STATE1_20000000 | PLAYER_STATE1_1 | PLAYER_STATE1_10000000 |
                               PLAYER_STATE1_TALKING | PLAYER_STATE1_400 | PLAYER_STATE1_4000000 | PLAYER_STATE1_2000 |
                               PLAYER_STATE1_4000 | PLAYER_STATE1_200000 | PLAYER_STATE1_800000;
    return Player_InCsMode(play) || (player->stateFlags1 & stolenByEngine) ||
           (player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT);
}

static void ClearCharge(const RodConfig* cfg) {
    RodState* state = cfg->state;

    state->charging = false;
    state->chargeReady = false;
    state->chargeLevel = 0.0f;
    state->chargeTimer = 0;
    state->buttonHeld = false;
    state->holdFrames = 0;
    AudioSfx_StopById(cfg->sfxCharge);
}

static void StartCharge(const RodConfig* cfg, Player* player) {
    RodState* state = cfg->state;

    state->charging = true;
    state->chargeReady = false;
    state->chargeLevel = 0.0f;
    state->chargeTimer = 0;
    Actor_PlaySfx(&player->actor, cfg->sfxCharge);
}

static void UpdateCharge(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;

    state->chargeTimer++;
    if (state->chargeLevel < 1.0f) {
        state->chargeLevel += cfg->chargeRate;
        if (state->chargeLevel > 1.0f) {
            state->chargeLevel = 1.0f;
        }
    }
    if (!state->chargeReady && state->chargeLevel >= cfg->chargeMin) {
        state->chargeReady = true;
        Actor_PlaySfx(&player->actor, cfg->sfxCharge);
    }
    if (state->chargeLevel >= cfg->chargeBig && state->chargeTimer == (s16)(cfg->chargeBig / cfg->chargeRate)) {
        Actor_PlaySfx(&player->actor, cfg->sfxCharge);
    }
    if ((play->gameplayFrames % 3) == 0) {
        Color_RGBA8 prim = cfg->colors->prim;
        Color_RGBA8 env = { cfg->colors->env.r, cfg->colors->env.g, cfg->colors->env.b, 0 };
        Vec3f vel = { 0.0f, 0.5f, 0.0f };
        Vec3f accel = { 0.0f, 0.0f, 0.0f };

        EffectSsGSpk_SpawnAccel(play, &player->actor, &player->bodyPartsPos[PLAYER_BODYPART_LEFT_HAND], &vel, &accel,
                                &prim, &env, 100, 10);
    }
    PlayIgniteSfx(cfg, player, play, 12);
}

static void ReleaseCharge(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;
    s32 spinAnim;

    if (state->chargeLevel >= cfg->chargeBig) {
        spinAnim = PLAYER_MWA_BIG_SPIN_1H;
    } else if (state->chargeLevel >= cfg->chargeMin) {
        spinAnim = PLAYER_MWA_SPIN_ATTACK_1H;
    } else {
        ClearCharge(cfg);
        return;
    }
    ClearCharge(cfg);
    func_80833864(play, player, spinAnim);
    Actor_PlaySfx(&player->actor, cfg->sfxSwing);
}

static void EnterAim(const RodConfig* cfg, Player* player, PlayState* play) {
    cfg->state->aiming = true;
    Z64Aiming_Request(player, play);
}

static void ExitAim(const RodConfig* cfg, Player* player, PlayState* play) {
    cfg->state->aiming = false;
    Z64Aiming_Release(player, play);
}

static void FireAimedBolt(const RodConfig* cfg, Player* player, PlayState* play) {
    s16 yaw;
    s16 pitch;

    if (!SpendMagic(cfg, player, play, cfg->magicBolt, cfg->backfireBolt)) {
        return;
    }
    Z64Aiming_GetDirection(player, &yaw, &pitch);
    Vec3f startPos = GetBoltOrigin(player, yaw, ROD_BOLT_SPAWN_DISTANCE);
    LaunchBolts(cfg, player, play, &startPos, yaw, pitch, 1, cfg->boltLifetime * cfg->boltSpeed);
}

// Mirrors Player_ActionHandler_0: while Tatl has something to say, C-Up is hers, not the rod's.
static bool IsTatlWaitingForCUp(Player* player) {
    Actor* focus = player->focusActor;

    if (player->tatlTextId != 0) {
        return true;
    }
    return focus != NULL && (CHECK_FLAG_ALL(focus->flags, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_TALK_WITH_C_UP) ||
                             focus->hintId != TATL_HINT_ID_NONE);
}

static bool CanEnterAim(const RodConfig* cfg, Player* player, PlayState* play) {
    return player->meleeWeaponState == PLAYER_MELEE_WEAPON_STATE_0 && !cfg->state->charging &&
           !IsTatlWaitingForCUp(player) && !IsRodStolenByEngine(player, play);
}

// Vanilla reads C-Up as its own first-person look and the rod button as a sword swing; the rod reads the raw pad.
static void FilterRodButtons(Player* player, Input* input) {
    const RodConfig* cfg = sRodInHand;

    if (cfg == NULL || gPlayState == NULL || player->heldItemAction != PLAYER_IA_CUSTOM) {
        return;
    }
    if (cfg->state->aiming) {
        u16 claimed = FindButtonMask(cfg) | BTN_A | BTN_B | BTN_CUP;

        input->cur.button &= ~claimed;
        input->press.button &= ~claimed;
        return;
    }
    if (CHECK_BTN_ALL(input->press.button, BTN_CUP) && CanEnterAim(cfg, player, gPlayState)) {
        cfg->state->aimRequested = true;
        input->press.button &= ~BTN_CUP;
    }
}

static void UpdateAim(const RodConfig* cfg, Player* player, PlayState* play) {
    u16 exitButtons = BTN_A | BTN_B | BTN_CLEFT | BTN_CRIGHT | BTN_CDOWN;

    Z64Aiming_Update(player, play);
    if (WasButtonPressed(cfg, play)) {
        FireAimedBolt(cfg, player, play);
    }
    if (CHECK_BTN_ALL(play->state.input[0].press.button, BTN_CUP)) {
        ExitAim(cfg, player, play);
        return;
    }
    exitButtons &= ~FindButtonMask(cfg);
    if (CHECK_BTN_ANY(play->state.input[0].press.button, exitButtons) ||
        (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_TALKING)) || Player_InCsMode(play)) {
        ExitAim(cfg, player, play);
    }
}

static void ResetRod(const RodConfig* cfg, PlayState* play) {
    RodState* state = cfg->state;

    ClearCharge(cfg);
    state->aimRequested = false;
    state->lastSwing = PLAYER_MWA_MAX;
    state->jumpSpawned = false;
    state->lineActive = false;
    state->lineTimer = 0;
    for (s32 i = 0; i < ROD_MAX_SETS; i++) {
        DropSetColliders(&state->sets[i], play);
        state->sets[i].active = false;
    }
    if (state->spinActive) {
        StopSpin(cfg);
    }
    SilenceRod(cfg);
}

static void StartTrail(const RodConfig* cfg, PlayState* play) {
    EffectBlureInit1 blureInit = { 0 };
    s32 index = -1;

    for (s32 i = 0; i < 4; i++) {
        blureInit.p1StartColor[i] = ((const u8*)&cfg->colors->prim)[i];
        blureInit.p2StartColor[i] = ((const u8*)&cfg->colors->env)[i];
        blureInit.p1EndColor[i] = ((const u8*)&cfg->colors->prim)[i];
        blureInit.p2EndColor[i] = ((const u8*)&cfg->colors->env)[i];
    }
    blureInit.p1EndColor[3] = 0;
    blureInit.p2EndColor[3] = 0;
    blureInit.elemDuration = ROD_TRAIL_FRAMES;
    blureInit.calcMode = 2;

    Effect_Add(play, &index, EFFECT_BLURE1, 0, 0, &blureInit);
    cfg->state->blureIdx = index;
}

static void EndTrail(const RodConfig* cfg, PlayState* play) {
    if (cfg->state->blureIdx < 0) {
        return;
    }
    Effect_Destroy(play, cfg->state->blureIdx);
    cfg->state->blureIdx = -1;
}

static void TakeOutRod(const RodConfig* cfg, PlayState* play) {
    if (sRodInHand != NULL && sRodInHand != cfg) {
        ResetRod(sRodInHand, play);
        EndTrail(sRodInHand, play);
    }
    sRodInHand = cfg;
    ResetRod(cfg, play);
    StartTrail(cfg, play);
}

static void StowRod(const RodConfig* cfg, Player* player, PlayState* play) {
    if (cfg->state->aiming) {
        ExitAim(cfg, player, play);
    }
    cfg->state->aimRequested = false;
    ClearCharge(cfg);
    SilenceRod(cfg);
    EndTrail(cfg, play);
    if (cfg->state->spinActive) {
        StopSpin(cfg);
    }
    if (sRodInHand == cfg) {
        sRodInHand = NULL;
    }
}

static int32_t HoldRod(Player* player, PlayState* play) {
    return 0;
}

static void RunRodInHand(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;
    bool isAimRequested = state->aimRequested;

    // Without this the host's watchdog reads four idle frames as an item that left the hand.
    Z64Items_KeepHeld(sApi);
    state->aimRequested = false;

    if (state->aiming) {
        UpdateAim(cfg, player, play);
        return;
    }
    if (IsRodStolenByEngine(player, play)) {
        ClearCharge(cfg);
        SilenceRod(cfg);
        return;
    }
    if (isAimRequested) {
        EnterAim(cfg, player, play);
        return;
    }

    if (state->charging) {
        if (IsButtonHeld(cfg, play)) {
            UpdateCharge(cfg, player, play);
        } else {
            ReleaseCharge(cfg, player, play);
        }
    } else if (IsButtonHeld(cfg, play) && CanCharge(player, play)) {
        state->holdFrames++;
        if (state->holdFrames >= cfg->chargeHoldFrames) {
            StartCharge(cfg, player);
        }
    } else {
        state->holdFrames = 0;
    }

    if (player->meleeWeaponState != PLAYER_MELEE_WEAPON_STATE_0) {
        ProcessSwing(cfg, player, play);
        if (state->charging) {
            ClearCharge(cfg);
        }
        return;
    }
    if (!state->charging) {
        state->lastSwing = PLAYER_MWA_MAX;
    }
    if (state->spinActive) {
        StopSpin(cfg);
    }
}

static void TickRods(Player* player) {
    PlayState* play = gPlayState;

    if (play == NULL) {
        return;
    }
    for (s32 i = 0; i < ARRAY_COUNT(sRods); i++) {
        const RodConfig* cfg = sRods[i];

        UpdateBolts(cfg, player, play);
        UpdateLine(cfg, player, play);
        if (cfg == sRodInHand && player->heldItemAction == PLAYER_IA_CUSTOM) {
            RunRodInHand(cfg, player, play);
        }
    }
}

static void DropRodsOnSceneInit(s16 sceneId, s8 spawnNum) {
    for (s32 i = 0; i < ARRAY_COUNT(sRods); i++) {
        RodState* state = sRods[i]->state;

        state->blureIdx = -1;
        state->lineReady = false;
        state->spinReady = false;
        state->lineActive = false;
        state->spinActive = false;
        state->aiming = false;
        state->aimRequested = false;
        for (s32 set = 0; set < ROD_MAX_SETS; set++) {
            state->sets[set].active = false;
            state->sets[set].collidersReady = false;
        }
        ClearCharge(sRods[i]);
    }
    sRodInHand = NULL;
    Z64Aiming_Drop();
}

static MtxF sWeaponHand;
static bool sWeaponHandReady;

static bool IsRodInLocalHand(Player* player) {
    return gPlayState != NULL && player == GET_PLAYER(gPlayState) && sRodInHand != NULL &&
           player->heldItemAction == PLAYER_IA_CUSTOM;
}

// The sword model group would draw the vanilla blade in the left hand; a bare fist holds the rod instead.
static void ReplaceSwordHand(Player* player, s32 limbIndex, Gfx** dList, Gfx* limbDList, Vec3f* pos) {
    RemoteVisualState visual;
    if (limbIndex != PLAYER_LIMB_LEFT_HAND) {
        return;
    }
    if (IsRodInLocalHand(player) || ReadRemoteVisual(player, &visual)) {
        *dList = (Gfx*)gLinkHumanLeftHandClosedDL;
    }
}

static void CaptureSwordHand(Player* player, s32 limbIndex) {
    if (limbIndex != PLAYER_LIMB_LEFT_HAND || !IsRodInLocalHand(player)) {
        return;
    }
    Matrix_Get(&sWeaponHand);
    sWeaponHandReady = true;
}

// Assumes the current matrix is the left hand bone's, which still carries Link's body scale.
static void DrawRodAtHand(PlayState* play, Player* player, const RodConfig* cfg) {
    f32 unscale = player->actor.scale.x != 0.0f ? 1.0f / player->actor.scale.x : 1.0f;
    Matrix_Scale(unscale, unscale, unscale, MTXMODE_APPLY);
    Matrix_RotateZF(DEG_TO_RAD(ROD_HELD_ROT_Z), MTXMODE_APPLY);
    Matrix_Scale(ROD_HELD_SCALE, ROD_HELD_SCALE, ROD_HELD_SCALE, MTXMODE_APPLY);
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)cfg->opaqueDL);
    if (cfg->xluDL != NULL) {
        Gfx_SetupDL25_Xlu(play->state.gfxCtx);
        MATRIX_FINALIZE_AND_LOAD(POLY_XLU_DISP++, play->state.gfxCtx);
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)cfg->xluDL);
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

static void ForgetSwordHand(Actor* actor, bool* should) {
    if (gPlayState != NULL && actor == &GET_PLAYER(gPlayState)->actor) {
        sWeaponHandReady = false;
    }
}

static void DrawSwordReplacement(Actor* actor, PlayState* play) {
    Player* player = (Player*)actor;
    if (!IsRodInLocalHand(player) || !sWeaponHandReady || (player->stateFlags2 & PLAYER_STATE2_20000000)) {
        return;
    }
    Matrix_Push();
    Matrix_Put(&sWeaponHand);
    DrawRodAtHand(play, player, sRodInHand);
    Matrix_Pop();
}

static void DrawRodModel(PlayState* play, const RodConfig* cfg) {
    Matrix_Scale(ROD_GIVE_SCALE, ROD_GIVE_SCALE, ROD_GIVE_SCALE, MTXMODE_APPLY);
    Matrix_RotateYF((s16)(play->gameplayFrames * 2) * 0.01f, MTXMODE_APPLY);
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)cfg->opaqueDL);
    if (cfg->xluDL != NULL) {
        Gfx_SetupDL25_Xlu(play->state.gfxCtx);
        MATRIX_FINALIZE_AND_LOAD(POLY_XLU_DISP++, play->state.gfxCtx);
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)cfg->xluDL);
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawFireRodGive(PlayState* play, S2HGetItemEntry* entry) {
    DrawRodModel(play, &sFireRod);
}

static void DrawIceRodGive(PlayState* play, S2HGetItemEntry* entry) {
    DrawRodModel(play, &sIceRod);
}

static void DrawLightRodGive(PlayState* play, S2HGetItemEntry* entry) {
    DrawRodModel(play, &sLightRod);
}

// Every function that emits commands opens its own OPEN_DISPS scope, or __gfxCtx is unresolved at link time.
static void BeginFlameBolts(PlayState* play, const RodConfig* cfg) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Xlu(play->state.gfxCtx);
    gSPSegment(POLY_XLU_DISP++, 0x08,
               (uintptr_t)Gfx_TwoTexScroll(play->state.gfxCtx, 0, 0, 0, 0x20, 0x40, 1, 0,
                                           (play->gameplayFrames * -cfg->boltScrollStep) & 0x1FF, 0x20, 0x80));
    gDPSetPrimColor(POLY_XLU_DISP++, 0x80, 0x80, cfg->colors->prim.r, cfg->colors->prim.g, cfg->colors->prim.b,
                    cfg->colors->prim.a);
    gDPSetEnvColor(POLY_XLU_DISP++, cfg->colors->env.r, cfg->colors->env.g, cfg->colors->env.b, 0);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawFlameBolt(PlayState* play, const RodConfig* cfg, Vec3f* pos, f32 scale, s32 index) {
    f32 drawScale = scale * cfg->boltDrawScale;

    if (drawScale < ROD_FLAME_BOLT_MIN) {
        drawScale = ROD_FLAME_BOLT_MIN;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Translate(pos->x, pos->y, pos->z, MTXMODE_NEW);
    Matrix_RotateYS(Camera_GetCamDirYaw(GET_ACTIVE_CAM(play)) + 0x8000, MTXMODE_APPLY);
    Matrix_Scale(drawScale, drawScale, drawScale, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(POLY_XLU_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)sBoltDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawBolts(const RodConfig* cfg, PlayState* play) {
    RodState* state = cfg->state;
    bool anyAlive = false;

    for (s32 i = 0; i < ROD_MAX_SETS && !anyAlive; i++) {
        anyAlive = state->sets[i].active;
    }
    if (!anyAlive) {
        return;
    }
    cfg->onBoltsDrawBegin(play, cfg);

    for (s32 i = 0; i < ROD_MAX_SETS; i++) {
        RodBoltSet* set = &state->sets[i];

        if (!set->active) {
            continue;
        }
        for (s32 bolt = 0; bolt < set->count; bolt++) {
            cfg->onBoltDraw(play, cfg, &set->pos[bolt], set->scale, bolt);
        }
        for (s32 point = 1; point < 4; point++) {
            cfg->onBoltDraw(play, cfg, &set->trail[point], set->scale * (1.0f - point * 0.25f), point);
        }
    }
}

static void BeginOrbBolts(PlayState* play, const RodConfig* cfg) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Xlu(play->state.gfxCtx);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, 200);
    gDPSetEnvColor(POLY_XLU_DISP++, 255, 255, 50, 0);
    gDPPipeSync(POLY_XLU_DISP++);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawOrbBolt(PlayState* play, const RodConfig* cfg, Vec3f* pos, f32 scale, s32 index) {
    s16 spin = (s16)(play->gameplayFrames * 0x1000 + index * 0x5555);
    f32 drawScale = ROD_ORB_BOLT_SCALE * (scale / ROD_BOLT_TARGET_SCALE);
    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Translate(pos->x, pos->y, pos->z, MTXMODE_NEW);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_Scale(drawScale, drawScale, drawScale, MTXMODE_APPLY);
    Matrix_RotateZS(spin, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(POLY_XLU_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)sOrbDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawRing(PlayState* play, Player* player, const RodColors* colors, Vec3f* scale, u8 alpha, bool faceLink) {
    u32 scroll = play->gameplayFrames;
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Xlu(play->state.gfxCtx);
    gSPSegment(POLY_XLU_DISP++, 0x08,
               (uintptr_t)Gfx_TwoTexScroll(play->state.gfxCtx, 0, scroll & 0x7F, 0, 0x20, 0x40, 1, 0,
                                           (scroll * -15) & 0xFF, 0x20, 0x40));
    gDPSetPrimColor(POLY_XLU_DISP++, 0x80, 0x80, colors->prim.r, colors->prim.g, colors->prim.b, alpha);
    gDPSetEnvColor(POLY_XLU_DISP++, colors->env.r, colors->env.g, colors->env.b, 0);
    Matrix_Translate(player->actor.world.pos.x, player->actor.world.pos.y + 5.0f, player->actor.world.pos.z,
                     MTXMODE_NEW);
    if (faceLink) {
        Matrix_RotateYS(player->actor.shape.rot.y, MTXMODE_APPLY);
    }
    Matrix_Scale(scale->x, scale->y, scale->z, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(POLY_XLU_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)sRingDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawChargeAura(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;
    const RodColors* colors = cfg->chargeColors != NULL ? cfg->chargeColors(state, cfg) : cfg->colors;
    f32 pulse = 1.0f + 0.1f * Math_SinS((s16)(play->gameplayFrames * 0x800));
    f32 scaleXZ = (0.02f + state->chargeLevel * 0.04f) * pulse;
    Vec3f scale = { scaleXZ, 0.025f + state->chargeLevel * 0.015f, scaleXZ };
    u8 alpha = state->chargeLevel < cfg->chargeBig ? (u8)(100 + state->chargeLevel / cfg->chargeBig * 100.0f) : 220;

    DrawRing(play, player, colors, &scale, alpha, true);
}

static void DrawSpinCylinder(const RodConfig* cfg, Player* player, PlayState* play) {
    RodState* state = cfg->state;
    f32 pulse = 1.0f + 0.05f * Math_SinS((s16)(play->gameplayFrames * 0x1000));
    f32 scaleXZ = (state->spinRadius / 1000.0f) * pulse;
    Vec3f scale = { scaleXZ, 0.08f, scaleXZ };

    DrawRing(play, player, cfg->colors, &scale, state->spinIsBig ? 220 : 200, false);
}

static void DrawRodEffects(void) {
    PlayState* play = gPlayState;
    Player* player;

    if (play == NULL) {
        return;
    }
    player = GET_PLAYER(play);

    for (s32 i = 0; i < ARRAY_COUNT(sRods); i++) {
        const RodConfig* cfg = sRods[i];

        DrawBolts(cfg, play);
        if (cfg != sRodInHand) {
            continue;
        }
        if (cfg->state->charging) {
            DrawChargeAura(cfg, player, play);
        }
        if (cfg->state->spinActive) {
            DrawSpinCylinder(cfg, player, play);
        }
        if (cfg->state->aiming) {
            Z64Aiming_DrawReticle(play, player, cfg->boltSpeed * cfg->boltLifetime,
                                  (Z64AimingReticleStyle){ Z64AIMING_TOGGLE_HOOKSHOT, Z64AIMING_TINT_LAUNCH });
        }
    }
}

static void TakeOutFireRod(PlayState* play, Player* player) {
    TakeOutRod(&sFireRod, play);
}

static void TakeOutIceRod(PlayState* play, Player* player) {
    TakeOutRod(&sIceRod, play);
}

static void TakeOutLightRod(PlayState* play, Player* player) {
    TakeOutRod(&sLightRod, play);
}

static void StowFireRod(Player* player, PlayState* play) {
    StowRod(&sFireRod, player, play);
}

static void StowIceRod(Player* player, PlayState* play) {
    StowRod(&sIceRod, player, play);
}

static void StowLightRod(Player* player, PlayState* play) {
    StowRod(&sLightRod, player, play);
}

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
    if (peerId == 0 ||
        sApi->GetNetPeerState(peerId, "nei.elemental_rods.visual", visual, sizeof(*visual)) != sizeof(*visual)) {
        return false;
    }
    if (visual->active != 1 || visual->scene != gPlayState->sceneId || visual->flags[0] >= ARRAY_COUNT(sRods) ||
        (player->stateFlags2 & PLAYER_STATE2_20000000)) {
        return false;
    }
    for (uint32_t i = 0; i < ARRAY_COUNT(visual->values); i++) {
        if (!isfinite(visual->values[i]) || fabsf(visual->values[i]) > 10000000.0f) {
            return false;
        }
    }
    return true;
}

static u8 GetRodIndex(const RodConfig* cfg) {
    for (u8 i = 0; i < ARRAY_COUNT(sRods); i++) {
        if (sRods[i] == cfg) {
            return i;
        }
    }
    return 0;
}

static void PublishRemoteVisual(void) {
    if (!sRemoteVisualReady) {
        return;
    }
    RemoteVisualState visual = { 0 };
    PlayState* play = gPlayState;
    visual.scene = -1;
    if (play != NULL) {
        visual.scene = play->sceneId;
        visual.active = IsRodInLocalHand(GET_PLAYER(play));
        if (visual.active) {
            visual.flags[0] = GetRodIndex(sRodInHand);
        }
        if (sRemoteVisualSent && (uint32_t)(play->gameplayFrames - sRemoteVisualFrame) < REMOTE_VISUAL_INTERVAL) {
            return;
        }
    }
    if (sRemoteVisualSent && memcmp(&visual, &sLastRemoteVisual, sizeof(visual)) == 0) {
        return;
    }
    if (sApi->SetNetPeerState("nei.elemental_rods.visual", &visual, sizeof(visual))) {
        sLastRemoteVisual = visual;
        sRemoteVisualSent = true;
        sRemoteVisualFrame = play != NULL ? play->gameplayFrames : 0;
    }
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

static void DrawRemoteLimb(Player* player, s32 limbIndex) {
    PlayState* play = gPlayState;
    RemoteVisualState visual;
    if (limbIndex != PLAYER_LIMB_LEFT_HAND || !ReadRemoteVisual(player, &visual)) {
        return;
    }
    uint32_t savedRemoteEnv = CaptureRemoteLimbEnv(play);
    Matrix_Push();
    DrawRodAtHand(play, player, sRods[visual.flags[0]]);
    Matrix_Pop();
    RestoreRemoteLimbEnv(play, savedRemoteEnv);
}

static void InitRemoteVisuals(void) {
    if (!S2H_MOD_API_HAS(sApi, RegisterNetChannel) || !S2H_MOD_API_HAS(sApi, SetNetPeerState) ||
        !S2H_MOD_API_HAS(sApi, GetNetPeerState) || !S2H_MOD_API_HAS(sApi, GetNetPeerIdForActor)) {
        return;
    }
    sRemoteVisualReady = sApi->RegisterNetChannel("nei.elemental_rods.visual", 1, ReceiveRemoteVisual);
    if (sRemoteVisualReady) {
        S2H_REGISTER_HOOK(sApi, OnGameFrameUpdate, PublishRemoteVisual);
        S2H_REGISTER_HOOK(sApi, OnPlayerPostLimbDraw, DrawRemoteLimb);
    }
}

S2H_MOD_EXPORT void ModSetApi(const S2HModApi* api) {
    sApi = api;
}

S2H_MOD_EXPORT const S2HModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

static bool RegisterRod(const RodConfig* cfg, u8 slot, S2HCustomItemInitFunc takeOut, S2HCustomItemPlayerFunc stow,
                        S2HGetItemDrawFunc drawGive, const char* getItemText, const char* pauseText) {
    S2HCustomItemDefinition rod = Z64Items_Define(cfg->key, cfg->iconPath, cfg->namePath);
    const S2HCustomItemRandomizer randomizer = {
        sizeof(S2HCustomItemRandomizer), 0, S2H_CUSTOM_ITEM_TYPE_ITEM, 0, 1, cfg->key, cfg->key, "",
    };

    Z64Items_SetButtons(&rod, S2H_CUSTOM_ITEM_C_BUTTON | S2H_CUSTOM_ITEM_DPAD);
    Z64Items_SetForms(&rod, S2H_CUSTOM_ITEM_FORM_BIT(PLAYER_FORM_HUMAN));
    Z64Items_SetPlacement(&rod, 0, slot, 0);
    Z64Items_SetAction(&rod, takeOut, HoldRod);
    Z64Items_SetHeldCallbacks(&rod, NULL, stow, NULL);
    Z64Items_SetTextbox(&rod, getItemText);
    Z64Items_SetPauseText(&rod, pauseText);
    // A Deku Stick measures zero in the blade-length table, so its quad would never touch anything.
    Z64Items_SetMeleeWeapon(&rod, Z64ITEMS_MELEE_KOKIRI_SWORD);
    Z64Items_SetGetItemModel(&rod, cfg->opaqueDL);
    rod.getItemScale = 0.15f;
    rod.getItemEntry.drawFunc = drawGive;
    rod.modelGroup = PLAYER_MODELGROUP_ONE_HAND_SWORD;
    Z64Items_SetLogic(&rod, &randomizer);
    return Z64Items_Register(sApi, &rod);
}

static void GrantRodLogic(void) {
    static const Z64LogicSource sFire = { FIRE_ROD_KEY, 0, true };
    static const Z64LogicSource sIce = { ICE_ROD_KEY, 0, true };
    static const Z64LogicSource sLight = { LIGHT_ROD_KEY, 0, true };
    static const char* const sFireCasting[] = { "CanUseFireArrow",
                                                "HasFireSource",
                                                "HasFireSourceWithTorch",
                                                "CanUseProjectile",
                                                "CanHitSwitch",
                                                "CanAttack",
                                                "CanDamage",
                                                NULL };
    static const char* const sIceCasting[] = { "CanUseIceArrow", "CanUseProjectile", "CanHitSwitch",
                                               "CanAttack",      "CanDamage",        NULL };
    static const char* const sLightCasting[] = { "CanUseLightArrow", "CanUseProjectile", "CanHitSwitch",
                                                 "CanAttack",        "CanDamage",        NULL };

    if (!Z64Logic_Init(sApi)) {
        return;
    }
    Z64Logic_GrantCapabilities(&sFire, sFireCasting);
    Z64Logic_GrantCapabilities(&sIce, sIceCasting);
    Z64Logic_GrantCapabilities(&sLight, sLightCasting);
}

S2H_MOD_EXPORT void ModInit(void) {
    InitRemoteVisuals();
    if (!S2H_MOD_API_HAS(sApi, KeepCustomItemHeld)) {
        return;
    }

    if (!RegisterRod(&sFireRod, 4, TakeOutFireRod, StowFireRod, DrawFireRodGive,
                     "You got the %rFire Rod%w! A magic&weapon that channels fire.^"
                     "%ySwing%w for three fireballs, %ystab%w&for one long shot, %yjump%w to lay&a flame trail.^"
                     "%rHold%w %y\xB2%w to charge a fire wave, %b\xB6%w&to aim in first person. Without&"
                     "magic the fire burns %rYOU%w.",
                     "%rFire Rod&%wSwing to cast, hold %y\xB2%w to charge, %b\xB6%w&to aim.")) {
        return;
    }
    if (!RegisterRod(&sIceRod, 10, TakeOutIceRod, StowIceRod, DrawIceRodGive,
                     "You got the %bIce Rod%w! A magic&weapon that channels ice.^"
                     "%ySwing%w for three iceballs, %ystab%w&for one long shot, %yjump%w to lay&an ice trail.^"
                     "%rHold%w %y\xB2%w to charge an ice wave, %b\xB6%w&to aim in first person. It&"
                     "freezes what it hits, and melts&the ice blocks in its way.",
                     "%bIce Rod&%wSwing to cast, hold %y\xB2%w to charge, %b\xB6%w&to aim.")) {
        return;
    }
    if (!RegisterRod(&sLightRod, 16, TakeOutLightRod, StowLightRod, DrawLightRodGive,
                     "You got the %yLight Rod%w! A&magic weapon that channels&light.^"
                     "%ySwing%w for three light balls,&%ystab%w for one long shot, %yjump%w&"
                     "to lay a trail of light.^%rHold%w %y\xB2%w to charge a light wave,&"
                     "%b\xB6%w to aim in first person. The&undead freeze where they&stand.",
                     "%yLight Rod&%wSwing to cast, hold %y\xB2%w to charge, %b\xB6%w&to aim.")) {
        return;
    }

    for (s32 i = 0; i < ARRAY_COUNT(sRods); i++) {
        sRods[i]->state->blureIdx = -1;
    }
    GrantRodLogic();
    S2H_REGISTER_HOOK(sApi, OnPlayerUpdate, TickRods);
    S2H_REGISTER_HOOK(sApi, OnPlayDrawEnd, DrawRodEffects);
    S2H_REGISTER_HOOK(sApi, OnSceneInit, DropRodsOnSceneInit);
    S2H_REGISTER_HOOK(sApi, OnPlayerFilterInput, FilterRodButtons);
    S2H_REGISTER_HOOK_FOR_ID(sApi, ShouldActorDraw, ACTOR_PLAYER, ForgetSwordHand);
    S2H_REGISTER_HOOK(sApi, OnPlayerResolveLimbDraw, ReplaceSwordHand);
    S2H_REGISTER_HOOK(sApi, OnPlayerPostLimbDraw, CaptureSwordHand);
    S2H_REGISTER_HOOK_FOR_ID(sApi, OnActorDrawEnd, ACTOR_PLAYER, DrawSwordReplacement);
}
