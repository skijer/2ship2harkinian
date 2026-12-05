#include "2s2h/ModApi/Network/ModNetwork.h"
#include "2s2h/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "Anchor.h"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/BenPort.h"
#include "2s2h/BenGui/UIWidgets.hpp"
#include "2s2h/NameTag/NameTag.h"
#include "2s2h/BenGui/CosmeticEditor.h"
#include "2s2h/ShipUtils.h"
#include "2s2h/Rando/Spoiler/Spoiler.h"
#include "2s2h/Rando/MiscBehavior/MiscBehavior.h"
#include "2s2h/Fleet/FleetGame.h"

extern "C" {
#include "variables.h"
#include "functions.h"
extern PlayState* gPlayState;
}

static const std::string sOcarinaGlobalRoomId = "soh-global";

bool Anchor::IsGlobalRoom() {
    const std::string room = CVarGetString("gNetwork.Anchor.RoomId", "");
    if (room == GLOBAL_ROOM_ID) {
        return true;
    }
    return FleetGame_IsHosted() && room == sOcarinaGlobalRoomId;
}

std::string Anchor::RoomToJoin() {
    if (IsGlobalRoom()) {
        return GLOBAL_ROOM_ID;
    }
    return FleetGame_NetworkRoom(CVarGetString("gNetwork.Anchor.RoomId", ""));
}

void Anchor::Enable() {
    if (isEnabled) {
        return;
    }
    ownClientId = CVarGetInteger("gNetwork.Anchor.LastClientId", 0);
    roomState.ownerClientId = 0;
    Network::Enable(CVarGetString("gNetwork.Anchor.Host", "anchor.hm64.org"),
                    CVarGetInteger("gNetwork.Anchor.Port", 43383));
}

void Anchor::Disable() {
    Network::Disable();

    clients.clear();
    RefreshClientActors();
}

void Anchor::OnConnected() {
    connectedAt = std::chrono::steady_clock::now();
    SendPacket_Handshake();
    connectionChanged = true;
}

void Anchor::OnDisconnected() {
    // A shared config can make another session take over this client ID.
    constexpr auto TakeoverWindow = std::chrono::seconds(10);
    if (std::chrono::steady_clock::now() - connectedAt < TakeoverWindow) {
        SPDLOG_WARN("[Anchor] Closed right after connecting; another client may be using id {}", ownClientId);
        ownClientId = 0;
    }
    connectionChanged = true;
}

void Anchor::QueueOutgoingPacket(nlohmann::json payload) {
    if (!isConnected) {
        return;
    }

    payload["clientId"] = ownClientId;

    Network::QueueOutgoingPacket(payload);
}

void Anchor::ProcessIncomingPacket(nlohmann::json payload) {
    const bool previous = isProcessingIncomingPacket;
    isProcessingIncomingPacket = true;
    struct Guard {
        bool& value;
        bool previous;
        ~Guard() {
            value = previous;
        }
    } guard{ isProcessingIncomingPacket, previous };
    if (payload.value("type", std::string()) == CUSTOM_PROGRESS) {
        HandlePacket_CustomProgress(std::move(payload));
        return;
    }
    if (payload.value("type", std::string()) == MOD_PACKET) {
        const uint32_t from = payload.value("clientId", 0u);
        if (clients.contains(from) && clients[from].online) {
            ModNetwork_Deliver(from, payload.at("channel").get<std::string>(), payload.value("ver", uint16_t(0)),
                               payload.at("kind").get<std::string>(), payload.value("data", std::string()));
        }
        return;
    }
    if (!payload.contains("type")) {
        return;
    }

    std::string packetType = payload["type"].get<std::string>();

    if (packetType != ALL_CLIENT_STATE && packetType != UPDATE_CLIENT_STATE && packetType != PLAYER_UPDATE) {
        if (payload.contains("clientId")) {
            uint32_t clientId = payload["clientId"].get<uint32_t>();
            if (clients.contains(clientId) && clients[clientId].clientVersion != clientVersion) {
                return;
            }
        }
    }

    if (packetType == ALL_CLIENT_STATE)
        HandlePacket_AllClientState(payload);
    else if (packetType == DAMAGE_PLAYER)
        HandlePacket_DamagePlayer(payload);
    else if (packetType == DISABLE_ANCHOR)
        HandlePacket_DisableAnchor(payload);
    else if (packetType == GAME_COMPLETE)
        HandlePacket_GameComplete(payload);
    else if (packetType == GIVE_ITEM)
        HandlePacket_GiveItem(payload);
    else if (packetType == PLAYER_SFX)
        HandlePacket_PlayerSfx(payload);
    else if (packetType == PLAYER_UPDATE)
        HandlePacket_PlayerUpdate(payload);
    else if (packetType == UPDATE_TEAM_STATE)
        HandlePacket_UpdateTeamState(payload);
    else if (packetType == REQUEST_TEAM_STATE)
        HandlePacket_RequestTeamState(payload);
    else if (packetType == REQUEST_TELEPORT)
        HandlePacket_RequestTeleport(payload);
    else if (packetType == SERVER_MESSAGE)
        HandlePacket_ServerMessage(payload);
    else if (packetType == SET_CHECK_STATUS)
        HandlePacket_SetCheckStatus(payload);
    else if (packetType == SET_FLAG)
        HandlePacket_SetFlag(payload);
    else if (packetType == TELEPORT_TO)
        HandlePacket_TeleportTo(payload);
    else if (packetType == UNSET_FLAG)
        HandlePacket_UnsetFlag(payload);
    else if (packetType == UPDATE_CLIENT_STATE)
        HandlePacket_UpdateClientState(payload);
    else if (packetType == UPDATE_ROOM_STATE)
        HandlePacket_UpdateRoomState(payload);
    else if (packetType == UPDATE_DUNGEON_ITEMS)
        HandlePacket_UpdateDungeonItems(payload);
}

static bool justReset = false;

void Anchor::RegisterHooks() {
    COND_HOOK(OnSceneSpawnActors, isConnected, [&]() {
        SendPacket_UpdateClientState();
        justReset = false;
        shouldRefreshActors = true;
    });

    COND_ID_HOOK(ShouldActorInit, ACTOR_PLAYER, isConnected, [&](void* actorRef, bool* should) {
        Actor* actor = (Actor*)actorRef;

        if (refreshingActors) {
            // By the time we get here, the actor was already added to the ACTORCAT_PLAYER list, so we need to move it
            Actor_ChangeCategory(gPlayState, &gPlayState->actorCtx, actor, ACTORCAT_NPC);
            actor->id = ACTOR_ITEM_INBOX;
            actor->category = ACTORCAT_NPC;
            actor->init = DummyPlayer_Init;
            actor->update = DummyPlayer_Update;
            actor->draw = DummyPlayer_Draw;
            actor->destroy = DummyPlayer_Destroy;
        }
    });

    COND_ID_HOOK(OnActorUpdate, ACTOR_PLAYER, isConnected, [&](Actor* actor) {
        SendPacket_PlayerUpdate();

        if (shouldRefreshActors) {
            shouldRefreshActors = false;
            RefreshClientActors();
        }
    });

    COND_VB_SHOULD(VB_APPLY_TUNIC_COLOR, isConnected, {
        Actor* actor = va_arg(args, Actor*);
        Color_RGB8* color = va_arg(args, Color_RGB8*);
        Anchor::Instance->GetPlayerColor(actor, color);
    });

    COND_HOOK(OnPlayerSfx, isConnected, [&](u16 sfxId) { SendPacket_PlayerSfx(sfxId); });

    COND_HOOK(OnSaveLoad, isConnected, [&](s16 fileNum) { SendPacket_RequestTeamState(); });

    COND_HOOK(OnConsoleLogoUpdate, isConnected, [&]() {
        if (!justReset) {
            SendPacket_UpdateClientState();
            justReset = true;
        }
    });

    COND_HOOK(AfterOwlSave, isConnected, [&]() {
        if (gPlayState != NULL) {
            SendPacket_UpdateTeamState(CVarGetString("gNetwork.Anchor.TeamId", "default"));
        }
    });

    COND_HOOK(AfterEndOfCycleSave, isConnected, [&]() {
        if (gPlayState != NULL) {
            SendPacket_UpdateTeamState(CVarGetString("gNetwork.Anchor.TeamId", "default"));
        }
    });

    COND_HOOK(OnGameStateMainStart, isConnected, [&]() {
        std::queue<nlohmann::json> packetQueue;
        Anchor::Instance->SwapIncomingPacketQueue(packetQueue);

        if (!queuedPacketsFromTeamState.empty() && IsSaveLoaded()) {
            while (!queuedPacketsFromTeamState.empty()) {
                packetQueue.push(std::move(queuedPacketsFromTeamState.front()));
                queuedPacketsFromTeamState.pop();
            }
        }

        while (!packetQueue.empty()) {
            nlohmann::json payload = packetQueue.front();
            packetQueue.pop();
            try {
                Anchor::Instance->ProcessIncomingPacket(payload);
            } catch (const std::exception& e) {
                SPDLOG_ERROR("[Anchor] Exception while processing incoming packet {}", e.what());
                SPDLOG_ERROR("[Anchor] Packet: {}", payload.dump());
            }
        }
    });
}

void Anchor::RefreshClientActors() {
    if (!IsSaveLoaded()) {
        return;
    }

    Actor* actor = gPlayState->actorCtx.actorLists[ACTORCAT_NPC].first;

    while (actor != NULL) {
        if (actor->id == ACTOR_ITEM_INBOX && actor->update == DummyPlayer_Update) {
            NameTag_RemoveAllForActor(actor);
            Actor_Kill(actor);
        }
        actor = actor->next;
    }

    actorIndexToClientId.clear();
    refreshingActors = true;
    for (auto& [clientId, client] : clients) {
        if (!client.online || client.self) {
            continue;
        }

        actorIndexToClientId.push_back(clientId);
        auto dummy = Actor_Spawn(&gPlayState->actorCtx, gPlayState, ACTOR_PLAYER, client.posRot.pos.x,
                                 client.posRot.pos.y, client.posRot.pos.z, client.posRot.rot.x, client.posRot.rot.y,
                                 client.posRot.rot.z, actorIndexToClientId.size() - 1);
        client.player = (Player*)dummy;
    }
    refreshingActors = false;
}

void Anchor::RefreshPlayerNameTags() {
    if (!IsSaveLoaded()) {
        return;
    }

    for (Actor* actor = gPlayState->actorCtx.actorLists[ACTORCAT_NPC].first; actor != NULL; actor = actor->next) {
        if (actor->id != ACTOR_ITEM_INBOX || actor->update != DummyPlayer_Update) {
            continue;
        }
        const auto client = clients.find(GetDummyPlayerClientId(actor));
        if (client != clients.end()) {
            DummyPlayer_RefreshNameTag(actor, client->second);
        }
    }
}

bool Anchor::IsSaveLoaded() {
    if (gPlayState == nullptr) {
        return false;
    }

    if (GET_PLAYER(gPlayState) == nullptr) {
        return false;
    }

    if (gSaveContext.fileNum < 0 || gSaveContext.fileNum > 2) {
        return false;
    }

    if (gSaveContext.gameMode != GAMEMODE_NORMAL) {
        return false;
    }

    return true;
}

void Anchor::Init() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnItemGive>([this](u8 item) {
        if (item >= ITEM_KEY_BOSS && item <= ITEM_KEY_SMALL)
            SendPacket_UpdateDungeonItems();
    });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnFlagSet>(
        [this](FlagType type, u32 flag) { SendPacket_SetFlag(SCENE_MAX, type, flag); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnFlagUnset>(
        [this](FlagType type, u32 flag) { SendPacket_UnsetFlag(SCENE_MAX, type, flag); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSceneFlagSet>(
        [this](s16 scene, FlagType type, u32 flag) { SendPacket_SetFlag(scene, type, flag); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSceneFlagUnset>(
        [this](s16 scene, FlagType type, u32 flag) { SendPacket_UnsetFlag(scene, type, flag); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameCompletion>([this] { SendPacket_GameComplete(); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnCustomItemOwnedChange>(
        [this](const char* key, bool owned) { SendPacket_CustomProgress("item", key, owned); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnCustomItemReceive>(
        [this](const char* key) { SendPacket_CustomProgress("receive", key, true); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnCustomEquipOwnedChange>(
        [this](const char* key, bool owned) { SendPacket_CustomProgress("equipment", key, owned); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnRandoInfCustomChange>(
        [this](const char* key, bool state) { SendPacket_CustomProgress("flag", key, state); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerResolveForm>(
        [this](Player* player, const char** key) {
            const auto client = clients.find(GetDummyPlayerClientId(&player->actor));
            if (client != clients.end())
                *key = client->second.formKey.empty() ? nullptr : client->second.formKey.c_str();
        });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerResolveHeldCustomItem>(
        [this](Player* player, const char** key) {
            const auto client = clients.find(GetDummyPlayerClientId(&player->actor));
            if (client != clients.end())
                *key = client->second.heldCustomItemKey.empty() ? nullptr : client->second.heldCustomItemKey.c_str();
        });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerResolveWornCustomItems>(
        [this](Player* player, const char* const** keys, uint32_t* count) {
            const auto client = clients.find(GetDummyPlayerClientId(&player->actor));
            if (client == clients.end())
                return;
            *keys = client->second.wornCustomItemKeyPointers.data();
            *count = static_cast<uint32_t>(client->second.wornCustomItemKeyPointers.size());
        });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameFrameUpdate>([this] {
        static std::set<uint32_t> online;
        std::set<uint32_t> current;
        if (isConnected)
            for (const auto& [id, client] : clients) {
                if (!client.self && client.online)
                    current.insert(id);
            }
        for (uint32_t id : current)
            if (!online.contains(id))
                ModNetwork_OnPeerOnlineChange(id, true);
        for (uint32_t id : online)
            if (!current.contains(id))
                ModNetwork_OnPeerOnlineChange(id, false);
        online = std::move(current);
    });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayDrawBegin>(
        [this] { PlayerTunic_SetPerPlayerTint(isConnected); });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameStateMainStart>([this] {
        if (connectionChanged.exchange(false)) {
            RegisterHooks();
            if (isConnected && IsSaveLoaded())
                SendPacket_RequestTeamState();
        }
    });
}

uint32_t Anchor::GetDummyPlayerClientId(const Actor* actor) {
    if (actor == nullptr || actor->update != DummyPlayer_Update)
        return 0;
    return static_cast<const Player*>(static_cast<const void*>(actor))->zTargetActiveTimer;
}

bool Anchor::GetPlayerColor(const Actor* actor, Color_RGB8* color) {
    if (!isConnected || actor == nullptr || color == nullptr || gPlayState == nullptr) {
        return false;
    }
    if (actor == &GET_PLAYER(gPlayState)->actor) {
        *color = CVarGetColor24("gNetwork.Anchor.Color", { 100, 255, 100 });
        return true;
    }
    const auto client = clients.find(GetDummyPlayerClientId(actor));
    if (client == clients.end()) {
        return false;
    }
    *color = client->second.color;
    return true;
}

extern "C" bool Anchor_GetPlayerColor(const Actor* actor, Color_RGB8* color) {
    return Anchor::Instance != nullptr && Anchor::Instance->GetPlayerColor(actor, color);
}
