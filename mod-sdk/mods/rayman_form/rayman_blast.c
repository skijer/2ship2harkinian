#include "rayman_blast.h"

#include "objects/gameplay_keep/gameplay_keep.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"

// Marks Rayman 2's bombs in the one rotation EnBom leaves alone (x picks the powder keg, z adds damage), so their
// sounds stay quiet under Rayman 2's own.
#define BLAST_MARK 0x5245
#define BLAST_HEIGHT 10.0f
#define ANY_DAMAGE 0xFFCFFFFF

static ColliderCylinderInit sStrikeInit = {
    { COL_MATERIAL_NONE, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEM_MATERIAL_UNK0,
      { ANY_DAMAGE, 0x00, 0x00 },
      { 0, 0x00, 0 },
      ATELEM_ON | ATELEM_SFX_NORMAL,
      ACELEM_NONE,
      OCELEM_NONE },
    { 0, 0, 0, { 0, 0, 0 } },
};

ColliderCylinderInit* RaymanBlast_GetStrikeInit(void) {
    return &sStrikeInit;
}

void RaymanBlast_Spawn(PlayState* play, Vec3f at) {
    EnBom* bomb = (EnBom*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, at.x, at.y + BLAST_HEIGHT, at.z, 0,
                                      BLAST_MARK, 0, BOMB_TYPE_BODY);

    if (bomb == NULL) {
        return;
    }
    // EnBom places its blast sphere where it spawned; a timer of 1 blasts on its first update.
    bomb->timer = 1;
    bomb->collider2.elements[0].dim.worldSphere.center.x = (s16)at.x;
    bomb->collider2.elements[0].dim.worldSphere.center.y = (s16)(at.y + BLAST_HEIGHT);
    bomb->collider2.elements[0].dim.worldSphere.center.z = (s16)at.z;
    bomb->collider2.base.atFlags &= ~AT_TYPE_ENEMY;
}

void RaymanBlast_Strike(PlayState* play, ColliderCylinder* strike, Vec3f at, float radiusMetres, uint8_t damage) {
    Cylinder16* dim = &strike->dim;

    dim->radius = (int16_t)(radiusMetres * RAYMAN_GAME_UNITS_PER_METRE);
    dim->height = (int16_t)(dim->radius * 2);
    dim->pos.x = (int16_t)at.x;
    dim->pos.y = (int16_t)(at.y - dim->radius);
    dim->pos.z = (int16_t)at.z;
    strike->elem.atDmgInfo.damage = damage;
    CollisionCheck_SetAT(play, &play->colChkCtx, &strike->base);
}

static void MuteBlastSounds(Actor* actor, s32 kind, u16* sfxId, bool* handled) {
    if (actor->home.rot.y == BLAST_MARK) {
        *handled = true;
    }
}

void RaymanBlast_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorPlaySfx, ACTOR_EN_BOM, MuteBlastSounds);
}
