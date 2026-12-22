#include "client/ui/looks/carve.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/base/no_destructor.h"
#include "absl/hash/hash.h"

#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/woodcut.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

struct Stamp {
  std::vector<ImDrawVert> vertices;
  std::vector<ImDrawIdx> indices;
  int used = 0;
};

// A stamp nobody has printed for this many frames goes once there are kMost.
constexpr int kIdle = 240;
constexpr std::size_t kMost = 1500;

std::unordered_map<uint64_t, Stamp>& Stamps() {
  static absl::NoDestructor<std::unordered_map<uint64_t, Stamp>> stamps;
  return *stamps;
}

float Steps(float share) { return std::round(share * 200.0f) / 200.0f; }

ImVec2 Plus(ImVec2 a, ImVec2 b) { return {a.x + b.x, a.y + b.y}; }

ImVec2 Whole(ImVec2 at) { return {std::floor(at.x), std::floor(at.y)}; }

// EndPanel gives a window's colors later, and the world has no window.
ImU32 Lit(ImU32 color) {
  return GroundNow() == Ground::kInk ? InkFor(color, Ground::kInk) : color;
}

}  // namespace

uint64_t StampKey(std::string_view kind, uint32_t seed, ImU32 color, float a,
                  float b, float c, float d) {
  return absl::HashOf(kind, seed, color, a, b, c, d, UiScale());
}

bool PrintStamp(ImDrawList* draw, ImVec2 at, uint64_t key) {
  const auto found = Stamps().find(key);
  if (found == Stamps().end()) {
    return false;
  }
  Stamp& stamp = found->second;
  stamp.used = ImGui::GetFrameCount();
  const int vertices = static_cast<int>(stamp.vertices.size());
  const int indices = static_cast<int>(stamp.indices.size());
  if (vertices == 0) {
    return true;
  }
  draw->PrimReserve(indices, vertices);
  const unsigned int first = draw->_VtxCurrentIdx;
  const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
  for (int i = 0; i < vertices; ++i) {
    const ImDrawVert& from = stamp.vertices[static_cast<std::size_t>(i)];
    draw->_VtxWritePtr[i] = {Plus(from.pos, at), white, from.col};
  }
  for (int i = 0; i < indices; ++i) {
    draw->_IdxWritePtr[i] = static_cast<ImDrawIdx>(
        stamp.indices[static_cast<std::size_t>(i)] + first);
  }
  draw->_VtxWritePtr += vertices;
  draw->_IdxWritePtr += indices;
  draw->_VtxCurrentIdx += static_cast<unsigned int>(vertices);
  return true;
}

StampStart StartStamp(const ImDrawList* draw) {
  return {.vertices = draw->VtxBuffer.Size,
          .indices = draw->IdxBuffer.Size,
          .first = draw->_VtxCurrentIdx};
}

void KeepStamp(const ImDrawList* draw, ImVec2 at, uint64_t key,
               const StampStart& start) {
  std::unordered_map<uint64_t, Stamp>& stamps = Stamps();
  const int now = ImGui::GetFrameCount();
  if (stamps.size() >= kMost) {
    std::erase_if(stamps, [now](const auto& entry) {
      return now < entry.second.used || now - entry.second.used > kIdle;
    });
  }
  Stamp stamp{.used = now};
  for (int i = start.vertices; i < draw->VtxBuffer.Size; ++i) {
    ImDrawVert vertex = draw->VtxBuffer[i];
    vertex.pos = {vertex.pos.x - at.x, vertex.pos.y - at.y};
    stamp.vertices.push_back(vertex);
  }
  for (int i = start.indices; i < draw->IdxBuffer.Size; ++i) {
    stamp.indices.push_back(
        static_cast<ImDrawIdx>(draw->IdxBuffer[i] - start.first));
  }
  stamps.insert_or_assign(key, std::move(stamp));
}

uint32_t SeedAt(ImVec2 min) {
  const ImVec2 corner = ImGui::GetWindowPos();
  const float x = min.x - corner.x + ImGui::GetScrollX();
  const float y = min.y - corner.y + ImGui::GetScrollY();
  return 700u +
         static_cast<uint32_t>(std::abs(std::lround(x * 7.0f + y * 13.0f))) %
             41u;
}

void Block(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed, ImU32 color,
           float lean) {
  const ImVec2 size{max.x - min.x, max.y - min.y};
  Stamped(draw, min, StampKey("block", seed, color, size.x, size.y, lean),
          [&](ImVec2 at) {
            const ImVec2 far = Plus(at, size);
            Fill(draw,
                 Turned(Knifed(Rect(at, far), seed, Ui(15.0f), Ui(1.5f)),
                        {(at.x + far.x) / 2.0f, (at.y + far.y) / 2.0f}, lean),
                 color);
          });
}

void Chatter(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed) {
  const float width = max.x - min.x;
  const float tall = max.y - min.y;
  Stamped(
      draw, min, StampKey("chatter", seed, kInk, width, tall), [&](ImVec2 at) {
        for (uint32_t i = 0; i < 4; ++i) {
          const bool over = i % 2 == 0;
          const float from =
              at.x + width * (0.05f + 0.7f * Chance(seed + i * 11u));
          const float length = Ui(12.0f + 30.0f * Chance(seed + i * 17u));
          const float off = Ui(3.5f + 2.0f * Chance(seed + i));
          const float y = over ? at.y - off : at.y + tall + off;
          Stroke(draw,
                 Between({from, y},
                         {std::min(from + length, at.x + width), y + Ui(0.8f)}),
                 Swelling(Ui(1.9f)), kInk);
        }
      });
}

namespace {

// Its end runs out in wedges, with cuts of the ink going into it.
void Fullness(ImDrawList* draw, ImVec2 min, ImVec2 size, float full,
              uint32_t seed, ImU32 color) {
  const float inset = std::max(Ui(2.0f), size.y * 0.14f);
  full = Steps(std::clamp(full, 0.0f, 1.0f));
  if ((size.x - 2.0f * inset) * full < 1.0f) {
    return;
  }
  Stamped(
      draw, min, StampKey("meter", seed, color, size.x, size.y, full),
      [&](ImVec2 at) {
        const ImVec2 from{at.x + inset, at.y + inset};
        const ImVec2 to{at.x + size.x - inset, at.y + size.y - inset};
        const float end = from.x + (to.x - from.x) * full;
        Fill(draw,
             Knifed(Rect(from, {end, to.y}), seed + 5u, Ui(18.0f), Ui(0.7f)),
             color);
        const float tall = to.y - from.y;
        const int rows = std::max(2, static_cast<int>(tall / Ui(4.2f)));
        const float row = tall / static_cast<float>(rows);
        for (int i = 0; i < rows; ++i) {
          const uint32_t k = seed * 3u + static_cast<uint32_t>(i);
          const float y = from.y + (static_cast<float>(i) + 0.5f) * row;
          const float reach = std::max(tall, Ui(9.0f));
          const float out =
              std::min(reach * (0.5f + 1.1f * Chance(k)), to.x - end);
          const float in = std::min(reach * (0.4f + 0.9f * Chance(k + 40u)),
                                    (end - from.x) * 0.7f);
          if (out > 1.0f) {
            Stroke(
                draw, Between({end - 1.0f, y}, {end + out, y}, 4),
                [row](float s) { return 0.42f * row * (1.0f - s); }, color);
          }
          Stroke(
              draw,
              Between({end + 0.5f, y + row / 2}, {end - in, y + row / 2}, 4),
              [row](float s) { return 0.3f * row * (1.0f - s); }, kInk);
        }
      });
}

}  // namespace

void Meter(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, uint32_t seed,
           ImU32 color, float before) {
  const AsDrawn drawn(draw);
  Block(draw, min, max, seed);
  const ImVec2 size{max.x - min.x, max.y - min.y};
  if (before > share) {
    Fullness(draw, min, size, before, seed + 2u, kBone);
  }
  Fullness(draw, min, size, share, seed, color);
}

ImVec2 RibbonSize(ImFont* font, float size, const std::string& text) {
  const ImVec2 extent = Extent(font, size, text);
  return {extent.x + 2.0f * Ui(8.0f), extent.y + 2.0f * Ui(2.0f)};
}

ImVec2 Ribbon(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
              const std::string& text, uint32_t seed, ImU32 color,
              ImU32 block) {
  if (Dark()) {
    const ImVec2 to{at.x + Ui(8.0f), at.y + Ui(2.0f)};
    WriteOver(draw, font, size, to, Lit(color == kInk ? kBone : color), text);
    return Plus(at, RibbonSize(font, size, text));
  }
  const ImVec2 max = Plus(at, RibbonSize(font, size, text));
  Block(draw, at, max, seed, block);
  Write(draw, font, size, {at.x + Ui(8.0f), at.y + Ui(2.0f)}, color, text);
  return max;
}

void Paper(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed) {
  const ImVec2 size{max.x - min.x, max.y - min.y};
  Stamped(draw, min, StampKey("paper", seed, kSheet, size.x, size.y),
          [&](ImVec2 at) {
            const ImVec2 far = Plus(at, size);
            const ImVec2 middle{(at.x + far.x) / 2.0f, (at.y + far.y) / 2.0f};
            // A lean moves the corners of a wide sheet further.
            const float lean = Ui(3.4f) / std::max(size.x, size.y);
            const Path rect = Rect(at, far);
            Fill(draw,
                 Moved(Turned(Knifed(rect, seed, Ui(16.0f), Ui(2.4f)), middle,
                              1.7f * lean),
                       Ui(ImVec2{5.0f, 7.0f})),
                 Faded(kInk, 0.7f));
            Fill(draw,
                 Turned(Knifed(rect, seed + 1u, Ui(16.0f), Ui(2.4f)), middle,
                        -lean),
                 kUnder);
            Fill(draw, Knifed(rect, seed + 2u, Ui(14.0f), Ui(2.0f)), kSheet);
          });
}

void Rule(ImDrawList* draw, float left, float right, float y, uint32_t seed,
          ImU32 color) {
  if (Dark() && color == kInk) {
    color = Faded(kChalk, 0.4f);
  }
  const float wide = right - left;
  if (wide <= 0.0f) {
    return;
  }
  Stamped(draw, {left, y}, StampKey("rule", seed, color, wide), [&](ImVec2 at) {
    Path line;
    constexpr int kPoints = 14;
    for (int i = 0; i <= kPoints; ++i) {
      const float s = static_cast<float>(i) / kPoints;
      line.push_back(
          {at.x + wide * s, at.y + Ui(0.9f) * Drift(s * 6.0f, seed)});
    }
    Stroke(draw, line, Swelling(Ui(2.6f)), color);
  });
}

void Plumb(ImDrawList* draw, ImVec2 top, float height, ImU32 color) {
  if (Dark() && color == kInk) {
    color = Faded(kChalk, 0.4f);
  }
  if (height <= 0.0f) {
    return;
  }
  Stamped(draw, top, StampKey("plumb", 831, color, height), [&](ImVec2 at) {
    Path line;
    constexpr int kPoints = 14;
    for (int i = 0; i <= kPoints; ++i) {
      const float s = static_cast<float>(i) / kPoints;
      line.push_back(
          {at.x + Ui(0.9f) * Drift(s * 6.0f, 831), at.y + height * s});
    }
    Stroke(draw, line, Swelling(Ui(2.6f)), color);
  });
}

void Wedge(ImDrawList* draw, ImVec2 from, ImVec2 to, float width, ImU32 color) {
  Stroke(
      draw, Between(from, to, 4),
      [width](float s) { return width / 2.0f * (1.0f - s); }, color);
}

IconInks OnInk(float hatched) {
  return {.body = kBone, .other = kRed, .cut = kInk, .hatched = hatched};
}

void Carved(ImDrawList* draw, std::string_view icon, ImVec2 centre, float size,
            const IconInks& inks, float turn) {
  if (Modern() && GroundNow() == Ground::kInk) {
    CutOver(draw, icon, centre, size, Lit(inks.body), Lit(inks.other));
    return;
  }
  const uint64_t key =
      absl::HashOf(std::string_view("icon"), icon, size, turn, inks.body,
                   inks.other, inks.cut, inks.hatched);
  Stamped(draw, Whole(centre), key, [&](ImVec2 at) {
    DrawIcon(draw, IconNamed(icon), at, size, inks, turn);
  });
}

void CarvedOver(ImDrawList* draw, std::string_view icon, ImVec2 centre,
                float size, const IconInks& inks, float reach, float turn) {
  const uint64_t key = absl::HashOf(std::string_view("round"), icon, size, turn,
                                    inks.cut, reach);
  Stamped(draw, Whole(centre), key, [&](ImVec2 at) {
    DrawSilhouette(draw, IconNamed(icon), at, size, inks.cut, reach, turn);
  });
  Stamped(draw, Whole(centre),
          absl::HashOf(std::string_view("icon"), icon, size, turn, inks.body,
                       inks.other, inks.cut, inks.hatched),
          [&](ImVec2 at) {
            DrawIcon(draw, IconNamed(icon), at, size, inks, turn);
          });
}

void Glyph(ImDrawList* draw, const char* glyph, ImVec2 centre, float size,
           ImU32 color) {
  WriteMiddle(draw, GetFonts().text, size, centre, color, glyph);
}

void WriteMiddle(ImDrawList* draw, ImFont* font, float size, ImVec2 middle,
                 ImU32 color, const std::string& text) {
  const ImVec2 extent = Extent(font, size, text);
  Write(draw, font, size,
        {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f}, color, text);
}

}  // namespace nanommo::looks
