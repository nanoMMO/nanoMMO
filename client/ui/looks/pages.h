#ifndef NANOMMO_CLIENT_UI_LOOKS_PAGES_H_
#define NANOMMO_CLIENT_UI_LOOKS_PAGES_H_

#include <cstdint>
#include <string>
#include <string_view>

#include <imgui.h>

#include "common/content/items.pb.h"

namespace nanommo::looks {

/// Background of an item slot, a paper tile on a dark page. edge fills the slot
/// on paper and frames the tile, 0 for none.
void DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge,
               bool empty);

/// Dash in an empty slot on paper.
void DrawNothing(ImDrawList* draw, ImVec2 min, ImVec2 max);

/// Item preview, with the count at the bottom right if above 1.
void DrawItem(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
              float alpha = 1.0f, uint32_t count = 1);

/// DrawItem() on a slot background.
void DrawItemTile(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
                  uint32_t count = 1);

/// Faint preview of an item for an empty equipment slot.
void DrawWanting(ImDrawList* draw, ImVec2 min, ImVec2 max, items::Slot slot);

/// Coin at the start of a line of text.
void DrawCoin();

/// Coin and amount, centered in wide by tall.
void DrawGold(ImDrawList* draw, ImVec2 at, float wide, float tall,
              uint64_t gold);

/// One mark per wanted, filled up to done. Returns the width,
/// 0 if there are too many.
float DrawTally(ImDrawList* draw, ImVec2 at, uint32_t done, uint32_t wanted);

/// Text with a drop cap. Returns the height.
float DrawStory(ImDrawList* draw, ImVec2 at, float width,
                const std::string& text);

/// One option of a group. Returns true on a click.
bool DrawOption(const char* name, bool picked);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_PAGES_H_
