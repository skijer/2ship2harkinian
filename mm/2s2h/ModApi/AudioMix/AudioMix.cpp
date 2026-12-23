#include "AudioMix.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>

#include "2s2h/GameInteractor/GameInteractor.h"

namespace {

constexpr const char* MasterVolumeCvar = "gSettings.Audio.MasterVolume";

struct Registration {
    S2HAudioMixFunc callback;
    std::string volumeCvar;
    const char* groupCvar;
    float gain;
};

const char* GroupCvar(uint8_t group) {
    switch (group) {
        case S2H_AUDIO_GROUP_MUSIC:
            return "gSettings.Audio.MainMusicVolume";
        case S2H_AUDIO_GROUP_SUB_MUSIC:
            return "gSettings.Audio.SubMusicVolume";
        case S2H_AUDIO_GROUP_FANFARE:
            return "gSettings.Audio.FanfareVolume";
        default:
            return "gSettings.Audio.SoundEffectsVolume";
    }
}

// The game thread registers and refreshes gains while the audio thread mixes, so both hold this lock.
std::mutex sRegistrationsLock;
std::deque<Registration> sRegistrations;
std::vector<int16_t> sScratch;

float ReadVolume(const char* cvar) {
    return std::clamp(CVarGetFloat(cvar, 1.0f), 0.0f, 1.0f);
}

void RefreshGains() {
    const float master = ReadVolume(MasterVolumeCvar);
    const std::lock_guard<std::mutex> lock(sRegistrationsLock);

    for (Registration& registration : sRegistrations) {
        float gain = master * ReadVolume(registration.groupCvar);
        if (!registration.volumeCvar.empty()) {
            gain *= ReadVolume(registration.volumeCvar.c_str());
        }
        registration.gain = gain;
    }
}

int16_t AddSaturating(int16_t mixed, int32_t addition) {
    return static_cast<int16_t>(std::clamp<int32_t>(mixed + addition, INT16_MIN, INT16_MAX));
}

} // namespace

bool AudioMix_RegisterInGroup(S2HAudioMixFunc callback, uint8_t group, const char* volumeCvar) {
    if (callback == nullptr || group >= S2H_AUDIO_GROUP_MAX) {
        return false;
    }
    {
        const std::lock_guard<std::mutex> lock(sRegistrationsLock);
        sRegistrations.push_back(
            Registration{ callback, volumeCvar != nullptr ? volumeCvar : "", GroupCvar(group), 1.0f });
    }
    RefreshGains();
    return true;
}

bool AudioMix_Register(S2HAudioMixFunc callback) {
    return AudioMix_RegisterInGroup(callback, S2H_AUDIO_GROUP_SFX, nullptr);
}

void AudioMix_Run(int16_t* samples, uint32_t frameCount) {
    const std::lock_guard<std::mutex> lock(sRegistrationsLock);
    if (sRegistrations.empty() || frameCount == 0) {
        return;
    }

    const size_t needed = static_cast<size_t>(frameCount) * 2;
    if (sScratch.size() < needed) {
        sScratch.resize(needed);
    }

    for (const Registration& registration : sRegistrations) {
        if (registration.gain <= 0.0f) {
            continue;
        }

        std::fill_n(sScratch.begin(), needed, static_cast<int16_t>(0));
        registration.callback(sScratch.data(), frameCount);

        for (size_t sample = 0; sample < needed; ++sample) {
            if (sScratch[sample] != 0) {
                samples[sample] =
                    AddSaturating(samples[sample], static_cast<int32_t>(sScratch[sample] * registration.gain));
            }
        }
    }
}

void AudioMix_Init(void) {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameStateUpdate>(RefreshGains);
}
