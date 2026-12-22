#ifndef NANOMMO_CLIENT_UI_LOOKS_PAGES_H_
#define NANOMMO_CLIENT_UI_LOOKS_PAGES_H_

#include <cstdint>
#include <string>
#include <string_view>

#include <imgui.h>

#include "common/content/items.pb.h"

namespace nanommo::looks {

/// Where an item goes, which is a tile of paper if it's on a dark page. An edge
/// fills it, or goes round the tile, in that color.
void DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge,
               bool empty);

/// A nick in an empty place on paper.
void DrawNothing(ImDrawList* draw, ImVec2 min, ImVec2 max);

/// An item's print, and how many there are of it beside its foot.
void DrawItem(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
              float alpha = 1.0f, uint32_t count = 1);

/// The same on a place of its own.
void DrawItemTile(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
                  uint32_t count = 1);

/// What goes in an empty place, as a faint print of an item that does.
void DrawWanting(ImDrawList* draw, ImVec2 min, ImVec2 max, items::Slot slot);

/// A coin and how many, in the middle of a space.
void DrawGold(ImDrawList* draw, ImVec2 at, float wide, float tall,
              uint64_t gold);

/// The picture over a quest, of what it asks to be killed.
void DrawHeadpiece(ImDrawList* draw, ImVec2 min, ImVec2 max);

/// A cut for each one wanted, and those done in ink. Returns its width, or 0
/// for more than it has room for.
float DrawTally(ImDrawList* draw, ImVec2 at, uint32_t done, uint32_t wanted);

/// The text from its first letter in a block, as a page starts. Returns the
/// height.
float DrawStory(ImDrawList* draw, ImVec2 at, float width,
                const std::string& text);

/// The key of a skill in a list, in bone on ink.
void DrawRowKey(ImDrawList* draw, ImVec2 right_middle, const std::string& key);

/// One of a few to pick from, by its name alone. True when it's clicked.
bool DrawOption(const char* name, bool picked);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_PAGES_H_
