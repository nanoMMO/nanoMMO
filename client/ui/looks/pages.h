#ifndef NANOMMO_CLIENT_UI_LOOKS_PAGES_H_
#define NANOMMO_CLIENT_UI_LOOKS_PAGES_H_

#include <cstdint>
#include <string>
#include <string_view>

#include <imgui.h>

#include "common/content/items.pb.h"

namespace nanommo::looks {

/// A hollow for an item, lit unless it's empty. edge is a color of theme.h that
/// frames it, 0 for none.
void DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge,
               bool empty);

void DrawItem(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
              float alpha = 1.0f, uint32_t count = 1);

void DrawItemTile(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
                  uint32_t count = 1);

/// An arrow in the upper right corner, on gear better than what is worn.
void DrawBetter(ImDrawList* draw, ImVec2 min, ImVec2 max);

/// Faint preview of an item for an empty equipment slot.
void DrawWanting(ImDrawList* draw, ImVec2 min, ImVec2 max, items::Slot slot);

void DrawCoin();

void DrawGold(ImDrawList* draw, ImVec2 at, float wide, float tall,
              uint64_t gold);

float StoryHeight(float width, const std::string& text);

/// Text with a drop cap. Returns the height.
float DrawStory(ImDrawList* draw, ImVec2 at, float width,
                const std::string& text);

bool DrawOption(const char* name, bool picked);

float OptionWidth(const char* name);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_PAGES_H_
