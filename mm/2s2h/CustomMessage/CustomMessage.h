#ifndef CUSTOM_MESSAGE_H
#define CUSTOM_MESSAGE_H

// Not really sure what the best ID is for this, but it needs to be between 0-255
// because it's used as a u8 somewhere in the chain
#define CUSTOM_MESSAGE_ID 0x004B
#define BUFFER_SIZE 8192
#define MESSAGE_HEADER_SIZE 11

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif
const char* CustomMessage_GetActiveIconPath(void);
bool CustomMessage_IsActiveIconQuestSized(void);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus

extern "C" {
#include "variables.h"
}

#include <string>

namespace CustomMessage {
struct Entry {
    uint8_t textboxType = 0;
    uint8_t textboxYPos = 0;
    uint8_t icon = 0xFE; // No Icon
    uint16_t nextMessageID = 0xFFFF;
    uint16_t firstItemCost = 0xFFFF;
    uint16_t secondItemCost = 0xFFFF;
    bool autoFormat = true;
    std::string msg = "";
    std::string iconPath;
    bool isItemText = false;
};

void RegisterHooks();
void StartTextbox(std::string msg, Entry options = {});
void SetActiveCustomMessage(std::string msg, Entry options = {});

// Helpers
std::string RemoveColorCodes(const std::string& input);
void Replace(std::string* msg, const std::string& placeholder, const std::string& value);
void AddLineBreaks(std::string* msg, float maxWidth = 300.0f, bool isItemText = false);
void ReplaceColorChars(std::string* msg);
void EnsureMessageEnd(std::string* msg);
Entry LoadVanillaMessageTableEntry(u16 textId);
void LoadCustomMessageIntoFont(Entry entry);
} // namespace CustomMessage

#endif // __cplusplus
#endif // CUSTOM_MESSAGE_H
