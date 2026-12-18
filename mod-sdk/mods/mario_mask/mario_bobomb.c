#include "mario_bobomb.h"

#include "mario_models.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"

#define EXPLOSIVE_MAX 3
#define PLACE_FORWARD 30.0f
#define PLACE_HEIGHT 10.0f
#define BOBOMB_SCALE 0.25f
#define KING_SCALE 0.6f
#define KEG_FUSE_FRAMES 200
// SM64 scales everything but the billboarded body.
#define PART_SCALE 0.375f
#define BODY_HEIGHT 58.0f
#define FOOT_FORWARD 10.0f
#define FOOT_DOWN 127.0f
#define FOOT_SPREAD 60.0f
#define FUSE_HEIGHT 28.0f

static ActorFunc sDrawBomb;

// Only the first half turns: the parts lie with forward on x and down on y.
static void DrawPart(PlayState* play, MarioModel part, float forward, float down, float side) {
    Matrix_Push();
    Matrix_RotateYS(0x4000, MTXMODE_APPLY);
    Matrix_RotateZS((s16)0x8000, MTXMODE_APPLY);
    Matrix_Scale(PART_SCALE, PART_SCALE, PART_SCALE, MTXMODE_APPLY);
    Matrix_Translate(forward, down, side, MTXMODE_APPLY);
    MarioModels_Draw(play, part);
    Matrix_Pop();
}

bool MarioBobomb_DrawModel(PlayState* play, float scale) {
    bool hasBody;

    Matrix_Push();
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_Translate(0.0f, BODY_HEIGHT, 0.0f, MTXMODE_APPLY);
    DrawPart(play, MARIO_MODEL_BOBOMB_RIGHT_FOOT, FOOT_FORWARD, FOOT_DOWN, -FOOT_SPREAD);
    DrawPart(play, MARIO_MODEL_BOBOMB_LEFT_FOOT, FOOT_FORWARD, FOOT_DOWN, FOOT_SPREAD);
    DrawPart(play, MARIO_MODEL_BOBOMB_LID, 0.0f, 0.0f, 0.0f);
    DrawPart(play, MARIO_MODEL_BOBOMB_EYES, 0.0f, 0.0f, 0.0f);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    hasBody = MarioModels_Draw(play, MARIO_MODEL_BOBOMB_BODY);
    Matrix_Pop();
    return hasBody;
}

// The vanilla draw also moves the blast collider and the fuse spark, so this one has to.
static void DrawBobomb(Actor* actor, PlayState* play) {
    EnBom* bomb = (EnBom*)actor;

    if (actor->params != BOMB_TYPE_BODY) {
        sDrawBomb(actor, play);
        return;
    }
    Collider_UpdateSpheres(0, &bomb->collider2);
    Matrix_Push();
    Matrix_Translate(actor->world.pos.x, actor->world.pos.y, actor->world.pos.z, MTXMODE_NEW);
    Matrix_RotateYS(actor->shape.rot.y, MTXMODE_APPLY);
    if (MarioBobomb_DrawModel(play, bomb->isPowderKeg ? KING_SCALE : BOBOMB_SCALE)) {
        actor->home.pos = actor->world.pos;
        actor->home.pos.y += FUSE_HEIGHT;
        Matrix_Pop();
        return;
    }
    Matrix_Pop();
    sDrawBomb(actor, play);
}

static bool Place(PlayState* play, Player* player, uint8_t ammoItem, BombExplosiveType type) {
    const int16_t yaw = player->actor.shape.rot.y;
    const Vec3f* position = &player->actor.world.pos;
    Actor* bomb = NULL;

    if (AMMO(ammoItem) > 0 && play->actorCtx.actorLists[ACTORCAT_EXPLOSIVES].length < EXPLOSIVE_MAX) {
        bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, position->x + Math_SinS(yaw) * PLACE_FORWARD,
                           position->y + PLACE_HEIGHT, position->z + Math_CosS(yaw) * PLACE_FORWARD, type, yaw, 0,
                           BOMB_TYPE_BODY);
    }
    if (bomb == NULL) {
        Audio_PlaySfx(NA_SE_SY_ERROR);
        return false;
    }
    sDrawBomb = bomb->draw;
    bomb->draw = DrawBobomb;
    bomb->shape.rot.y = yaw;
    Inventory_ChangeAmmo(ammoItem, -1);
    return true;
}

bool MarioBobomb_Place(PlayState* play, Player* player) {
    return Place(play, player, ITEM_BOMB, BOMB_EXPLOSIVE_TYPE_BOMB);
}

// The keg takes its fuse from the save as it spawns.
bool MarioBobomb_PlaceKing(PlayState* play, Player* player) {
    gSaveContext.powderKegTimer = KEG_FUSE_FRAMES;
    if (Place(play, player, ITEM_POWDER_KEG, BOMB_EXPLOSIVE_TYPE_POWDER_KEG)) {
        return true;
    }
    gSaveContext.powderKegTimer = 0;
    return false;
}
