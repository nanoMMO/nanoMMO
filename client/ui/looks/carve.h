#ifndef NANOMMO_CLIENT_UI_LOOKS_CARVE_H_
#define NANOMMO_CLIENT_UI_LOOKS_CARVE_H_

#include <cstdint>
#include <string>
#include <string_view>

#include <imgui.h>

#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"

namespace nanommo::looks {

inline constexpr ImU32 kInk = IM_COL32(22, 17, 14, 255);
inline constexpr ImU32 kUncut = IM_COL32(78, 64, 54, 255);
inline constexpr ImU32 kWaiting = IM_COL32(150, 128, 106, 255);
inline constexpr ImU32 kBone = IM_COL32(236, 224, 198, 255);
inline constexpr ImU32 kSheet = IM_COL32(229, 214, 181, 255);
inline constexpr ImU32 kUnder = IM_COL32(176, 156, 120, 255);
inline constexpr ImU32 kRed = IM_COL32(196, 58, 34, 255);
inline constexpr ImU32 kOchre = IM_COL32(219, 164, 66, 255);
inline constexpr ImU32 kGreen = IM_COL32(150, 166, 84, 255);

/// What cut draws round at, kept for the next frames under the key. It may
/// only Fill, Stroke and Hatch, whose colors are the font picture's white.
template <typename Cut>
void Stamped(ImDrawList* draw, ImVec2 at, uint64_t key, const Cut& cut);

/// For Stamped.
bool PrintStamp(ImDrawList* draw, ImVec2 at, uint64_t key);
struct StampStart {
  int vertices = 0;
  int indices = 0;
  unsigned int first = 0;
};
StampStart StartStamp(const ImDrawList* draw);
void KeepStamp(const ImDrawList* draw, ImVec2 at, uint64_t key,
               const StampStart& start);
uint64_t StampKey(std::string_view kind, uint32_t seed, ImU32 color,
                  float a = 0.0f, float b = 0.0f, float c = 0.0f,
                  float d = 0.0f);

template <typename Cut>
void Stamped(ImDrawList* draw, ImVec2 at, uint64_t key, const Cut& cut) {
  if (PrintStamp(draw, at, key)) {
    return;
  }
  const StampStart start = StartStamp(draw);
  cut(at);
  KeepStamp(draw, at, key, start);
}

/// Another for each place in a window, wherever that's dragged or scrolled.
uint32_t SeedAt(ImVec2 min);

/// A block of ink with a knife's edge, turned by lean radians.
void Block(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed,
           ImU32 color = kInk, float lean = 0.0f);

/// Ridges the gouge left standing round a block, which print with it.
void Chatter(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed);

/// Full color to the share, whose end runs out into the ink in wedges. What was
/// there before it fell is in bone.
void Meter(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, uint32_t seed,
           ImU32 color, float before = 0.0f);

/// A strip of ink no longer than its words. Returns its far corner.
ImVec2 Ribbon(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
              const std::string& text, uint32_t seed, ImU32 color = kBone,
              ImU32 block = kInk);
ImVec2 RibbonSize(ImFont* font, float size, const std::string& text);

/// A sheet of paper over another.
void Paper(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed);

/// A line of ink across a sheet.
void Rule(ImDrawList* draw, float left, float right, float y, uint32_t seed,
          ImU32 color = kInk);

/// A line of ink down a sheet.
void Plumb(ImDrawList* draw, ImVec2 top, float height, ImU32 color = kInk);

/// A cut that runs out to a point.
void Wedge(ImDrawList* draw, ImVec2 from, ImVec2 to, float width, ImU32 color);

/// An icon of icons.cc in bone on ink.
void Carved(ImDrawList* draw, std::string_view icon, ImVec2 centre, float size,
            const IconInks& inks, float turn = 0.0f);
IconInks OnInk(float hatched);

/// With the block left standing round it, for one straight over the world.
void CarvedOver(ImDrawList* draw, std::string_view icon, ImVec2 centre,
                float size, const IconInks& inks, float reach,
                float turn = 0.0f);

/// A Font Awesome glyph, for what icons.cc doesn't have.
void Glyph(ImDrawList* draw, const char* glyph, ImVec2 centre, float size,
           ImU32 color);

/// Text whose middle is at the place.
void WriteMiddle(ImDrawList* draw, ImFont* font, float size, ImVec2 middle,
                 ImU32 color, const std::string& text);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CARVE_H_
