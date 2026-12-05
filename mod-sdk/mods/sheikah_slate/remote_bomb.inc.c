// The Remote Bomb is an actor of the slate's own: MM's EnBom burns its fuse for as long as it exists.
// It rolls and is carried like a bomb; detonating swaps it for a vanilla bomb that blows up at once.

#define REMOTE_BOMB_KEY "nei.slate.remote_bomb"
#define REMOTE_BOMB_SCALE 0.01f
#define REMOTE_BOMB_GRAVITY -1.2f
#define REMOTE_BOMB_Y_OFFSET 700.0f
#define REMOTE_BOMB_SHADOW 16.0f
#define REMOTE_BOMB_FOCUS_HEIGHT 20.0f
#define REMOTE_BOMB_WALL_REBOUND 0.7f
#define REMOTE_BOMB_AIR_DRAG 0.08f
#define REMOTE_BOMB_GROUND_DRAG 2.0f
#define REMOTE_BOMB_BOUNCE_MIN_SPEED -6.0f
#define REMOTE_BOMB_BOUNCE_DAMPING -0.3f
#define REMOTE_BOMB_ROOM_HELD -1
#define REMOTE_BOMB_TINT_R 95
#define REMOTE_BOMB_TINT_G 220
#define REMOTE_BOMB_TINT_B 235

typedef struct {
    Actor actor;
    ColliderCylinder collider;
} RemoteBomb;

static ColliderCylinderInit sRemoteBombColliderInit = {
    {
        COL_MATERIAL_HIT0,
        AT_NONE,
        AC_ON | AC_TYPE_PLAYER | AC_TYPE_OTHER,
        OC1_ON | OC1_TYPE_ALL,
        OC2_TYPE_2,
        COLSHAPE_CYLINDER,
    },
    {
        ELEM_MATERIAL_UNK2,
        { 0x00000000, 0x00, 0x00 },
        { 0x00013828, 0x00, 0x00 },
        ATELEM_NONE | ATELEM_SFX_NORMAL,
        ACELEM_ON,
        OCELEM_ON,
    },
    { 6, 11, 14, { 0, 0, 0 } },
};

static s16 sRemoteBombId = -1;

static void ForgetRemoteBomb(void) {
    sRemoteBomb = NULL;
}

static bool DetonateRemoteBomb(PlayState* play) {
    if (sRemoteBomb == NULL) {
        return false;
    }
    Actor* bomb = sRemoteBomb;
    Actor* blast = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, bomb->world.pos.x, bomb->world.pos.y,
                               bomb->world.pos.z, BOMB_EXPLOSIVE_TYPE_BOMB, 0, 0, BOMB_TYPE_BODY);

    if (blast != NULL) {
        ((EnBom*)blast)->timer = 1;
    }
    Actor_Kill(bomb);
    ForgetRemoteBomb();
    return true;
}

static void RemoteBomb_Init(Actor* thisx, PlayState* play) {
    RemoteBomb* this = (RemoteBomb*)thisx;

    ActorShape_Init(&thisx->shape, REMOTE_BOMB_Y_OFFSET, ActorShadow_DrawCircle, REMOTE_BOMB_SHADOW);
    Actor_SetScale(thisx, REMOTE_BOMB_SCALE);
    thisx->gravity = REMOTE_BOMB_GRAVITY;
    thisx->colChkInfo.mass = 200;
    thisx->colChkInfo.cylRadius = 5;
    thisx->colChkInfo.cylHeight = 10;
    thisx->flags |= ACTOR_FLAG_FREEZE_EXCEPTION;
    thisx->room = REMOTE_BOMB_ROOM_HELD;
    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, thisx, &sRemoteBombColliderInit);
}

static void RemoteBomb_Destroy(Actor* thisx, PlayState* play) {
    Collider_DestroyCylinder(play, &((RemoteBomb*)thisx)->collider);
}

// As EnBom does, the carrier's last position (kept in home.rot) becomes prevPos so the first bg check sweeps from
// Link and the bomb cannot start inside a wall.
static void ReleaseRemoteBomb(Actor* actor, PlayState* play) {
    actor->room = play->roomCtx.curRoom.num;
    actor->flags &= ~ACTOR_FLAG_FREEZE_EXCEPTION;
    actor->bgCheckFlags &= ~BGCHECKFLAG_GROUND;
    Math_Vec3s_ToVec3f(&actor->prevPos, &actor->home.rot);
}

// EnBom_Move without the powder keg and slope cases.
static void RollRemoteBomb(Actor* actor, PlayState* play) {
    if ((actor->velocity.y > 0.0f) && (actor->bgCheckFlags & BGCHECKFLAG_CEILING)) {
        actor->velocity.y = -actor->velocity.y;
    }
    if ((actor->speed != 0.0f) && (actor->bgCheckFlags & BGCHECKFLAG_WALL)) {
        s16 wallDiff = BINANG_SUB(actor->wallYaw, actor->world.rot.y);

        if (ABS_ALT(wallDiff) > 0x4000) {
            actor->world.rot.y = BINANG_SUB(actor->wallYaw - actor->world.rot.y + actor->wallYaw, 0x8000);
        }
        Actor_PlaySfx(actor, NA_SE_EV_BOMB_BOUND);
        Actor_MoveWithGravity(actor);
        actor->speed *= REMOTE_BOMB_WALL_REBOUND;
        actor->bgCheckFlags &= ~BGCHECKFLAG_WALL;
    }
    if (!(actor->bgCheckFlags & BGCHECKFLAG_GROUND)) {
        Math_StepToF(&actor->speed, 0.0f, REMOTE_BOMB_AIR_DRAG);
    } else {
        Math_StepToF(&actor->speed, 0.0f, REMOTE_BOMB_GROUND_DRAG);
        if (!(actor->bgCheckFlags & BGCHECKFLAG_GROUND_TOUCH)) {
            Actor_OfferCarry(actor, play);
        } else {
            Actor_PlaySfx(actor, NA_SE_EV_BOMB_BOUND);
            if (actor->velocity.y < REMOTE_BOMB_BOUNCE_MIN_SPEED) {
                actor->velocity.y *= REMOTE_BOMB_BOUNCE_DAMPING;
                actor->bgCheckFlags &= ~BGCHECKFLAG_GROUND;
            }
        }
    }
    Actor_MoveWithGravity(actor);
}

static void RemoteBomb_Update(Actor* thisx, PlayState* play) {
    RemoteBomb* this = (RemoteBomb*)thisx;
    bool isHeld = Actor_HasParent(thisx, play);

    if (isHeld) {
        Math_Vec3f_ToVec3s(&thisx->home.rot, &thisx->parent->world.pos);
    } else {
        if (thisx->room == REMOTE_BOMB_ROOM_HELD) {
            ReleaseRemoteBomb(thisx, play);
        }
        RollRemoteBomb(thisx, play);
    }
    Actor_UpdateBgCheckInfo(play, thisx, 35.0f, 10.0f, 36.0f,
                            UPDBGCHECKINFO_FLAG_1 | UPDBGCHECKINFO_FLAG_2 | UPDBGCHECKINFO_FLAG_4 |
                                UPDBGCHECKINFO_FLAG_8 | UPDBGCHECKINFO_FLAG_10);
    Actor_SetFocus(thisx, REMOTE_BOMB_FOCUS_HEIGHT);

    if ((this->collider.base.acFlags & AC_HIT) && (thisx == sRemoteBomb)) {
        DetonateRemoteBomb(play);
        return;
    }
    Collider_UpdateCylinder(thisx, &this->collider);
    if (!isHeld) {
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    }
    CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
}

// EnBom_Draw's body and cap; the tint comes from TintRemoteBomb's grayscale.
static void RemoteBomb_Draw(Actor* thisx, PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    func_800B8050(thisx, play, 0);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, gBombCapDL);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_RotateXS(0x4000, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, play->state.gfxCtx);
    gDPPipeSync(POLY_OPA_DISP++);
    gDPSetEnvColor(POLY_OPA_DISP++, 0, 0, 40, 255);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 0, 0, 40, 255);
    gSPDisplayList(POLY_OPA_DISP++, gBombBodyDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void TintRemoteBomb(Actor* actor, PlayState* play, Color_RGBA8* grayscale) {
    grayscale->r = REMOTE_BOMB_TINT_R;
    grayscale->g = REMOTE_BOMB_TINT_G;
    grayscale->b = REMOTE_BOMB_TINT_B;
    grayscale->a = 255;
}

static bool RegisterRemoteBomb(void) {
    S2HActorDefinition definition = { 0 };

    if (!S2H_MOD_API_HAS(sApi, RegisterActor)) {
        return false;
    }
    definition.structSize = sizeof(definition);
    definition.key = REMOTE_BOMB_KEY;
    definition.description = "Sheikah Slate remote bomb";
    definition.category = ACTORCAT_EXPLOSIVES;
    definition.objectId = GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(RemoteBomb);
    definition.init = RemoteBomb_Init;
    definition.destroy = RemoteBomb_Destroy;
    definition.update = RemoteBomb_Update;
    definition.draw = RemoteBomb_Draw;
    sRemoteBombId = sApi->RegisterActor(&definition);
    if (sRemoteBombId < 0) {
        return false;
    }
    S2H_REGISTER_HOOK_FOR_ID(sApi, OnActorResolveGrayscale, sRemoteBombId, TintRemoteBomb);
    return true;
}

static bool LiftRemoteBomb(PlayState* play, Player* player) {
    if ((sRemoteBombId < 0) || (player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR)) {
        return false;
    }
    Actor* bomb = Actor_SpawnAsChild(&play->actorCtx, &player->actor, play, sRemoteBombId, player->actor.world.pos.x,
                                     player->actor.world.pos.y, player->actor.world.pos.z, 0,
                                     player->actor.shape.rot.y, 0, 0);

    if (bomb == NULL) {
        return false;
    }
    func_8082F5FC(player, bomb);
    // Raise it overhead as the bomb item does; without the carry upper action Link keeps the slate pose.
    func_808313F0(player, play);
    sRemoteBomb = bomb;
    return true;
}

static bool CastRemoteBomb(PlayState* play, Player* player) {
    if (sRemoteBomb == NULL) {
        return LiftRemoteBomb(play, player);
    }
    return DetonateRemoteBomb(play);
}

static void HoldOntoRemoteBomb(bool* should, va_list args) {
    Input* input = va_arg(args, Input*);

    if (!*should || sRemoteBomb == NULL || input == NULL) {
        return;
    }
    if (input->press.button & EquippedButtonMask()) {
        *should = false;
    }
}

static void RunRemoteBomb(PlayState* play, Player* player) {
    if (sRemoteBomb == NULL) {
        return;
    }
    if (sRemoteBomb->update == NULL) {
        ForgetRemoteBomb();
        return;
    }
    Z64Items_KeepHeld(sApi);
    if (play->state.frames == sCastFrame) {
        return;
    }
    if (play->state.input[0].press.button & EquippedButtonMask()) {
        DetonateRemoteBomb(play);
    }
}
