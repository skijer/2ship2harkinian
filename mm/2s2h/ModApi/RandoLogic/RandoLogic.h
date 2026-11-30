#ifndef S2H_MOD_API_RANDO_LOGIC_H
#define S2H_MOD_API_RANDO_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

#define RANDO_LOGIC_CAPABILITIES(X)                           \
    X(BlastOrSmash, "CAN_USE_EXPLOSIVE")                      \
    X(HasExplosives, "CAN_USE_EXPLOSIVE")                     \
    X(HasFireSource, "CAN_USE_MAGIC_ARROW(FIRE)")             \
    X(HasFireSourceWithTorch, "CAN_LIGHT_TORCH_NEAR_ANOTHER") \
    X(CanUseFireArrow, "CAN_USE_MAGIC_ARROW(FIRE)")           \
    X(CanUseIceArrow, "CAN_USE_MAGIC_ARROW(ICE)")             \
    X(CanUseLightArrow, "CAN_USE_MAGIC_ARROW(LIGHT)")         \
    X(CanHitSwitch, "")                                       \
    X(CanUseSword, "CAN_USE_SWORD")                           \
    X(CanUseHumanSword, "CAN_USE_HUMAN_SWORD")                \
    X(CanAttack, "")                                          \
    X(CanDamage, "")                                          \
    X(CanShield, "EQUIP_TYPE_SHIELD")                         \
    X(CanReflectLight, "HAS_MIRROR_SHIELD")                   \
    X(CanUseProjectile, "CAN_USE_PROJECTILE")                 \
    X(HookshotOrBoomerang, "ITEM_HOOKSHOT")                   \
    X(SummonEpona, "CAN_RIDE_EPONA")                          \
    X(ScarecrowsSong, "CAN_HOOK_SCARECROW")                   \
    X(CanOpenUnderwaterChest, "CAN_USE_ABILITY(SWIM)")        \
    X(HasMagic, "HAS_MAGIC")                                  \
    X(CanBeHuman, "CAN_BE_HUMAN")                             \
    X(CanBeDeku, "CAN_BE_DEKU")                               \
    X(CanBeGoron, "CAN_BE_GORON")                             \
    X(CanBeZora, "CAN_BE_ZORA")                               \
    X(CanBeFierceDeity, "CAN_BE_DEITY")

typedef enum {
#define RANDO_LOGIC_CAPABILITY_ID(name, token) RLC_##name,
    RANDO_LOGIC_CAPABILITIES(RANDO_LOGIC_CAPABILITY_ID)
#undef RANDO_LOGIC_CAPABILITY_ID
        RLC_MAX,
} RandoLogicCapability;

typedef enum {
    S2H_LOGIC_ALLOW,
    S2H_LOGIC_REQUIRE,
    S2H_LOGIC_DENY,
    S2H_LOGIC_REPLACE,
} S2HLogicEffect;

#define S2H_LOGIC_TARGET_LOCATIONS (1 << 0)
#define S2H_LOGIC_TARGET_ENTRANCES (1 << 1)
#define S2H_LOGIC_TARGET_EVENTS (1 << 2)
#define S2H_LOGIC_TARGET_ALL 0
#define S2H_LOGIC_ANY (-1)

typedef struct {
    uint32_t structSize;
    uint32_t targets;
    const char* capability;
    const char* conditionText;
    int32_t checkType;
    int32_t region;
    int32_t scene;
    int32_t entranceTo;
    int32_t logicEvent;
    const int32_t* checks;
    uint32_t checkCount;
} S2HLogicSelector;

typedef bool (*S2HLogicCondition)(void* userData);

typedef struct {
    uint32_t structSize;
    const char* name;
    S2HLogicEffect effect;
    S2HLogicCondition condition;
    void* userData;
    const S2HLogicSelector* include;
    uint32_t includeCount;
    const S2HLogicSelector* exclude;
    uint32_t excludeCount;
} S2HLogicRule;

typedef enum {
    S2H_LOGIC_GRANT_CAPABILITY,
    S2H_LOGIC_GRANT_ITEM,
    S2H_LOGIC_GRANT_ENEMY_KILL,
} S2HLogicGrantKind;

typedef struct {
    uint32_t structSize;
    const char* owner;
    S2HLogicGrantKind kind;
    const char* capability;
    int32_t value;
    S2HLogicCondition condition;
    void* userData;
    const S2HLogicSelector* include;
    uint32_t includeCount;
    const S2HLogicSelector* exclude;
    uint32_t excludeCount;
} S2HLogicGrant;

#ifdef __cplusplus
extern "C" {
#endif

bool RandoLogic_Grant(const S2HLogicGrant* grant);
bool RandoLogic_IsItemGranted(int32_t item);
bool RandoLogic_IsNativeItemGranted(uint16_t item);
bool RandoLogic_IsEnemyGranted(int32_t enemy);
bool RandoLogic_GrantCapability(const char* owner, const char* capability, S2HLogicCondition condition, void* userData);
bool RandoLogic_RegisterRule(const S2HLogicRule* rule);
void RandoLogic_RemoveOwner(const char* name);

bool RandoLogic_CanUseItem(int32_t randoItem);
bool RandoLogic_HasLogicItem(int32_t randoItem);
bool RandoLogic_IsChild(void);
bool RandoLogic_IsAdult(void);
bool RandoLogic_IsAtDay(void);
bool RandoLogic_IsAtNight(void);
bool RandoLogic_HasCapability(const char* capability);

extern bool gRandoLogicHasCapabilityGrants;
bool RandoLogic_IsCapabilityGranted(RandoLogicCapability capability);
bool RandoLogic_ResolveLocation(int32_t check, bool vanillaResult);
bool RandoLogic_ResolveEntrance(int32_t fromRegion, int32_t toRegion, bool vanillaResult);
bool RandoLogic_ResolveEvent(int32_t logicEvent, bool vanillaResult);

#ifdef __cplusplus
}

class RandoSeedGenerationScope {
  public:
    RandoSeedGenerationScope();
    ~RandoSeedGenerationScope();
    RandoSeedGenerationScope(const RandoSeedGenerationScope&) = delete;
    RandoSeedGenerationScope& operator=(const RandoSeedGenerationScope&) = delete;
};

// Inside a RandoSeedGenerationScope the world's conditions are wrapped in place, so any change to Regions goes
// through here: the world is unwrapped around the edit and wrapped again after it.
void RandoLogic_EditWorld(void (*edit)());
// While held, the wrapped world outlives each scope, so repeated queries on one seed index and wrap it only once.
void RandoLogic_HoldWorld();
void RandoLogic_ReleaseWorld();
// Prepares a held world again at the next scope, after Regions changed outside RandoLogic_EditWorld.
void RandoLogic_InvalidateWorld();
#endif

#define LOGIC_MOD_GRANTS(name)                                                          \
    if (gRandoLogicHasCapabilityGrants && RandoLogic_IsCapabilityGranted(RLC_##name)) { \
        return true;                                                                    \
    }

#define LOGIC_GRANTED(name) (gRandoLogicHasCapabilityGrants && RandoLogic_IsCapabilityGranted(RLC_##name))

#endif
