#include "mario_bullet.h"

#include "mario_models.h"

#define EXPLOSIVE_MAX 3
// On top of the bombchu's own 0.01.
#define BULLET_SCALE 6.0f
#define BULLET_HEIGHT 1200.0f

static ActorFunc sDrawBombchu;

static void DrawBullet(Actor* actor, PlayState* play) {
    bool hasModel;

    Matrix_Push();
    Matrix_Translate(0.0f, BULLET_HEIGHT, 0.0f, MTXMODE_APPLY);
    Matrix_Scale(BULLET_SCALE, BULLET_SCALE, BULLET_SCALE, MTXMODE_APPLY);
    hasModel = MarioModels_Draw(play, MARIO_MODEL_BULLET);
    Matrix_Pop();
    if (!hasModel) {
        sDrawBombchu(actor, play);
    }
}

// Without a parent the bombchu releases itself where the player stands.
bool MarioBullet_Launch(PlayState* play, Player* player) {
    const Vec3f* position = &player->actor.world.pos;
    const bool canLaunch = AMMO(ITEM_BOMBCHU) > 0 && (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) &&
                           play->actorCtx.actorLists[ACTORCAT_EXPLOSIVES].length < EXPLOSIVE_MAX;
    Actor* bombchu = canLaunch ? Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM_CHU, position->x, position->y,
                                             position->z, 0, player->actor.shape.rot.y, 0, 0)
                               : NULL;

    if (bombchu == NULL) {
        Audio_PlaySfx(NA_SE_SY_ERROR);
        return false;
    }
    sDrawBombchu = bombchu->draw;
    bombchu->draw = DrawBullet;
    Inventory_ChangeAmmo(ITEM_BOMBCHU, -1);
    return true;
}
