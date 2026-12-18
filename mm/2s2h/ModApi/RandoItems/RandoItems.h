#ifndef S2H_MOD_API_RANDO_ITEMS_H
#define S2H_MOD_API_RANDO_ITEMS_H

#include <stdbool.h>
#include <stdint.h>

#include "2s2h/ModApi/RandoInfCustom/RandoInfCustom.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Actor;

// A mod item's randoItem is a RandoItemId above RI_MAX, derived from its key so saves survive a changed mod order.
int32_t RandoItems_GetRandoGet(const char* key);
const char* RandoItems_GetKey(int32_t randoItem);
bool RandoItems_IsModItem(int32_t randoItem);
uint32_t RandoItems_GetCount(void);
int32_t RandoItems_GetAt(uint32_t index);

bool RandoItems_IsOwned(int32_t randoItem, S2HRandoInfBank bank);
void RandoItems_SetOwned(int32_t randoItem, S2HRandoInfBank bank, bool state);
// Draws any item, built-in or a mod's, as a check holding it shows it, at the current matrix.
void RandoItems_DrawAny(int32_t randoItem, struct Actor* actor);

#ifdef __cplusplus
}
#ifndef S2H_MOD
#include <vector>

#include "2s2h/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "2s2h/Rando/Types.h"

int32_t RandoItems_Register(const char* key);
void RandoItems_RebuildRow(const char* key);
void RandoItems_BuildItemTable();
// extraCopies are Plentiful's: the pool takes only those that fit.
void RandoItems_AddToPool(const RandoSaveInfo& save, std::vector<RandoItemId>& itemPool,
                          std::vector<RandoItemId>& extraCopies);
void RandoItems_OwnNativeTwin(RandoItemId nativeItem);

void RandoItems_Give(RandoItemId randoItemId);
void RandoItems_Remove(RandoItemId randoItemId);
void RandoItems_SeedLogicBank();
const S2HKeyRing* RandoItems_GetKeyRing(RandoItemId randoItemId);
// Only Container Style Matches Contents reads this; logic and pools keep randoItemType.
RandoItemType RandoItems_GetContainerType(RandoItemId randoItemId);
S2HContainerStyle RandoItems_GetDeclaredContainerStyle(RandoItemId randoItemId);
const char* RandoItems_GetContainerSet(RandoItemId randoItemId);
const char* RandoItems_GetIconPath(RandoItemId randoItemId);
void RandoItems_Draw(RandoItemId randoItemId);
#endif
#endif

#endif
