#ifndef NANOMMO_CLIENT_UI_LOOKS_PAGES_H_
#define NANOMMO_CLIENT_UI_LOOKS_PAGES_H_

#include <cstdint>
#include <string>
#include <string_view>

#include <imgui.h>
#include <raylib.h>

namespace nanommo::looks {

/// A place for an item on a sheet. An edge fills it with that color, and an
/// empty one has a nick to show where it is.
void DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge,
               bool empty);

/// An item's preview, printed in its own colors.
ImTextureID PrintItem(const Texture2D& preview, bool moves = false);
void DrawItem(ImDrawList* draw, ImVec2 min, ImVec2 max,
              const Texture2D& preview, float alpha = 1.0f);

/// What goes in an empty place, by an icon of icons.cc.
void DrawWanting(ImDrawList* draw, ImVec2 min, ImVec2 max,
                 std::string_view icon);

/// How many of it there are, in the place's corner.
void DrawCount(ImDrawList* draw, ImVec2 max, uint32_t count);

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
