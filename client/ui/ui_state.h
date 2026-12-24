#ifndef NANOMMO_CLIENT_UI_UI_STATE_H_
#define NANOMMO_CLIENT_UI_UI_STATE_H_

#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/platform/text_bar.h"
#include "client/platform/text_field.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/sight.h"
#include "client/ui/theme.h"
#include "common/content/items.pb.h"

namespace nanommo {

/// Triangles of a shape cut for an earlier frame, see looks::PrintStamp().
struct Stamp {
  std::vector<ImDrawVert> vertices;
  std::vector<ImDrawIdx> indices;
  /// The frame that drew it last.
  int used = 0;
};

/// Vertices of a draw list that looks::Reink() skips.
struct AsDrawnRange {
  const ImDrawList* draw;
  int from;
  int to;
};

struct ItemPrint {
  items::Slot slot;
  Texture2D picture;
};

/// What the interface keeps between frames and shares between windows.
///
/// ```
///  ImGui::CreateContext()
///    |
///  State()           makes it at the first call, in ImGuiIO::UserData
///    |
///  ImGui::DestroyContext()    deletes it, by a hook
/// ```
struct UiState {
  Fonts fonts;
  /// Used without the font files.
  Fonts fallback;
  float scale = 1.0f;

  /// By item, filled by ItemPreviews.
  std::map<uint32_t, ItemPrint> prints;

  /// Of the panels that are open around the current code, the innermost last.
  std::vector<looks::Ground> grounds;
  looks::Ground next_ground = looks::Ground::kSlab;

  /// Alpha of idle windows, and the time of the last use of each.
  float faded = 1.0f;
  std::unordered_map<ImGuiID, double> touched;

  /// The HUD brightens in a fight. Seconds without one, and the share, [0, 1].
  float quiet_for = 0.0f;
  float stirred = 1.0f;

  int as_drawn_frame = 0;
  std::vector<AsDrawnRange> as_drawn;
  std::unordered_map<uint64_t, Stamp> stamps;

  /// Nameplates fade behind walls.
  looks::Seen seen;
  int seen_frame = 0;

  TextFields fields;
  /// Shown on Android alone.
  TextBar bar;
};

/// Of the current ImGui context, which has to exist.
UiState& State();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_UI_STATE_H_
