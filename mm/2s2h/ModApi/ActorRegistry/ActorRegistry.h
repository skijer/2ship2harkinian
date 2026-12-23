#ifndef S2H_MOD_API_ACTOR_REGISTRY_H
#define S2H_MOD_API_ACTOR_REGISTRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct Actor;
struct PlayState;

typedef void (*S2HActorFunc)(struct Actor* actor, struct PlayState* play);
typedef void (*S2HActorResetFunc)(void);

#define S2H_ACTOR_ENEMY (1 << 0)
#define S2H_ACTOR_ENEMY_NOT_IN_CLEAR_ROOMS (1 << 1)
#define S2H_ACTOR_ENEMY_NOT_IN_TIMED_ROOMS (1 << 2)
#define S2H_ACTOR_ENEMY_MINIBOSS (1 << 3)
#define S2H_ACTOR_ENEMY_NEEDS_WATER (1 << 4)
#define S2H_ACTOR_ENEMY_NOT_IN_WATER (1 << 5)
#define S2H_ACTOR_ENEMY_NEEDS_CEILING (1 << 6)
#define S2H_ACTOR_ENEMY_UNDERWATER (1 << 7)

typedef enum {
    S2H_ENEMY_CATEGORY_REGULAR,
    S2H_ENEMY_CATEGORY_MINIBOSS,
    S2H_ENEMY_CATEGORY_BOSS,
} S2HEnemyCategory;

// The game whose vanilla roster has the family; AUTO reads the soul key's "oot." or "mm." prefix. Labels only.
typedef enum {
    S2H_ENEMY_ORIGIN_AUTO,
    S2H_ENEMY_ORIGIN_CUSTOM,
    S2H_ENEMY_ORIGIN_OOT,
    S2H_ENEMY_ORIGIN_MM,
} S2HEnemyOrigin;

// The enemy idling inside its soul flame. A null skeleton leaves the soul item to the mod.
typedef struct {
    const char* skeleton;
    const char* idleAnimation;
    uint8_t isFlex;
    uint8_t limbCount;
    float scale;
    float yOffset;
    uint8_t flameRed;
    uint8_t flameGreen;
    uint8_t flameBlue;
} S2HSoulModel;

typedef bool (*S2HLogicKillFunc)(void* userData);

// Ship's fields after reset, which 2Ship shipped first: same names, appended so older mods keep their layout.
typedef struct {
    uint32_t structSize;
    const char* key;
    const char* description;
    uint8_t category;
    uint32_t actorFlags;
    int16_t objectId;
    uint32_t instanceSize;
    S2HActorFunc init;
    S2HActorFunc destroy;
    S2HActorFunc update;
    S2HActorFunc draw;
    S2HActorResetFunc reset;
    uint32_t enemyFlags;
    int16_t enemyParams;
    int16_t enemySpawnHeight;
    const char* naviHint;
    const char* soulKey;
    S2HLogicKillFunc logicKill;
    void* logicKillUserData;
    uint8_t enemyCategory;
    uint8_t enemyOrigin;
    // Ignored: every non-boss enemy gets a drop check. Kept so the layout stays the same.
    uint8_t dropOnKill;
    S2HSoulModel soulModel;
    // Non-zero when soulModel's skeleton and idleAnimation point at headers built into the mod, not resource paths.
    uint8_t isSoulModelInMemory;
} S2HActorDefinition;

#define S2H_ACTOR_DEFINITION_MIN_SIZE (offsetof(S2HActorDefinition, draw) + sizeof(((S2HActorDefinition*)0)->draw))
#define S2H_ACTOR_DEFINITION_RESET_SIZE (offsetof(S2HActorDefinition, reset) + sizeof(((S2HActorDefinition*)0)->reset))
#define S2H_ACTOR_DEFINITION_ENEMY_SIZE \
    (offsetof(S2HActorDefinition, enemySpawnHeight) + sizeof(((S2HActorDefinition*)0)->enemySpawnHeight))
#define S2H_ACTOR_DEFINITION_HINT_SIZE \
    (offsetof(S2HActorDefinition, naviHint) + sizeof(((S2HActorDefinition*)0)->naviHint))
#define S2H_ACTOR_DEFINITION_SOUL_SIZE \
    (offsetof(S2HActorDefinition, logicKillUserData) + sizeof(((S2HActorDefinition*)0)->logicKillUserData))
#define S2H_ACTOR_DEFINITION_GENERIC_SOUL_SIZE \
    (offsetof(S2HActorDefinition, soulModel) + sizeof(((S2HActorDefinition*)0)->soulModel))
#define S2H_ACTOR_DEFINITION_SOUL_MEMORY_SIZE \
    (offsetof(S2HActorDefinition, isSoulModelInMemory) + sizeof(((S2HActorDefinition*)0)->isSoulModelInMemory))

typedef struct {
    const char* key;
    const char* name;
    int16_t actorId;
    int16_t params;
    uint32_t flags;
    int16_t spawnHeight;
    const char* soulKey;
    S2HLogicKillFunc logicKill;
    void* logicKillUserData;
    // The soul's category, set by the first definition naming the soul; it picks the soul shuffle option.
    uint8_t soulCategory;
    // The enemy's drop check, or -1 for a boss.
    int32_t dropCheck;
} S2HCustomEnemy;

int16_t ActorRegistry_Register(const S2HActorDefinition* definition);
int16_t ActorRegistry_GetId(const char* key);
int16_t ActorRegistry_FindCustomId(const char* key);
uint32_t ActorRegistry_GetEnemyCount(void);
const S2HCustomEnemy* ActorRegistry_GetEnemyAt(uint32_t index);
const S2HCustomEnemy* ActorRegistry_FindEnemyById(int16_t actorId);

#ifdef __cplusplus
}

#include <string>
#include <vector>

struct S2HRegisteredActor {
    std::string key;
    std::string owner;
    int16_t actorId;
};

std::vector<S2HRegisteredActor> ActorRegistry_List();
#endif

#endif
