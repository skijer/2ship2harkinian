#ifndef SAVE_SECTIONS_H
#define SAVE_SECTIONS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
// Every save section follows the save variant that was read last, as on a load.
void SaveSections_RereadLast(int16_t fileNum);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus

#include <functional>
#include <string>
#include <nlohmann/json.hpp>

using SaveSectionWrite = std::function<nlohmann::json()>;
using SaveSectionRead = std::function<void(const nlohmann::json& section)>;

void SaveSections_Register(const std::string& name, SaveSectionWrite write, SaveSectionRead read);

// fileName only matters at File Select, where only the slot just created may take the sections in memory.
void SaveSections_Write(nlohmann::json& saveFile, bool isOwlSave, const std::string& fileName = "");
void SaveSections_RememberRead(const std::string& fileName, const nlohmann::json& saveFile, bool isOwlSave);
void SaveSections_ForgetCreated(const std::string& fileName);

#endif

#endif // SAVE_SECTIONS_H
