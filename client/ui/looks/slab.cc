#include "client/ui/looks/slab.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

#include <imgui.h>
#include <raylib.h>
#include "absl/base/no_destructor.h"

#include "client/render/program.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/shaded.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr ImU32 kPit = IM_COL32(11, 8, 7, 255);
constexpr ImU32 kPool = IM_COL32(62, 47, 36, 255);
constexpr ImU32 kLip = IM_COL32(96, 74, 56, 255);

struct Plank {
  ImVec2 min;
  ImVec2 max;
  ImVec2 offset;
  float lit;
};

// Runs as the frame is drawn, when there is a graphics context.
void BeginPlank(const ImDrawList* /*list*/, const ImDrawCmd* command) {
  // Kept until the process ends.
  static const absl::NoDestructor<Program> program(nullptr, "slab.frag");
  const Plank& plank = *static_cast<const Plank*>(command->UserCallbackData);
  BeginShaded(*program, plank.min, plank.max);
  program->Set("plank", Vector2{plank.offset.x, plank.offset.y});
  program->Set("lit", plank.lit);
}

// A round pool of light, which fades out at its edge.
void FillPool(ImDrawList* draw, ImVec2 middle, ImVec2 reach, ImU32 color) {
  constexpr int kSides = 28;
  constexpr int kRings = 5;
  const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
  const unsigned int first = draw->_VtxCurrentIdx;
  draw->PrimReserve(6 * kSides * kRings, (kSides + 1) * (kRings + 1));
  for (int ring = 0; ring <= kRings; ++ring) {
    const float out = static_cast<float>(ring) / kRings;
    const float left = 1.0f - out * out;
    const ImU32 shade = Faded(color, left * left);
    for (int side = 0; side <= kSides; ++side) {
      const float turn =
          2.0f * std::numbers::pi_v<float> * static_cast<float>(side) / kSides;
      draw->PrimWriteVtx({middle.x + out * reach.x * std::cos(turn),
                          middle.y + out * reach.y * std::sin(turn)},
                         white, shade);
    }
  }
  for (unsigned int ring = 0; ring < kRings; ++ring) {
    for (unsigned int side = 0; side < kSides; ++side) {
      const unsigned int at = first + ring * (kSides + 1) + side;
      for (const unsigned int corner : {at, at + 1, at + kSides + 2, at,
                                        at + kSides + 2, at + kSides + 1}) {
        draw->PrimWriteIdx(static_cast<ImDrawIdx>(corner));
      }
    }
  }
}

}  // namespace

void Slab(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed, float alpha,
          float lit) {
  Plank plank{.min = min,
              .max = max,
              .offset = {7.0f * Chance(seed + 11u), 7.0f * Chance(seed + 12u)},
              .lit = lit};
  draw->AddCallback(BeginPlank, &plank, sizeof(plank));
  Block(draw, min, max, seed, Faded(kSoot, alpha));
  draw->AddCallback(EndShaded);
}

void FootLight(ImDrawList* draw, ImVec2 min, ImVec2 max, Outline outline) {
  constexpr int kRows = 12;
  constexpr float kRises = 0.62f;
  constexpr float kStrong = 0.78f;
  const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
  const float middle = (min.x + max.x) / 2.0f;
  const float reach = (max.x - min.x) / 2.0f;
  const unsigned int first = draw->_VtxCurrentIdx;
  draw->PrimReserve(6 * kRows, 2 * (kRows + 1));
  for (int row = 0; row <= kRows; ++row) {
    // Closer together at the foot, where a circle turns the most.
    const float step = static_cast<float>(row) / kRows;
    const float up = step * step;
    const float y = max.y - up * kRises * (max.y - min.y);
    const float from_middle = (y - (min.y + max.y) / 2.0f) / reach;
    const float wide =
        outline == Outline::kRound
            ? reach *
                  std::sqrt(std::max(1.0f - from_middle * from_middle, 0.0f))
            : reach;
    const float left = 1.0f - up;
    const ImU32 color = Faded(Mixed(kFlame, kCoal, std::min(2.0f * up, 1.0f)),
                              kStrong * left * left);
    draw->PrimWriteVtx({middle - wide, y}, white, color);
    draw->PrimWriteVtx({middle + wide, y}, white, color);
  }
  for (unsigned int row = 0; row < kRows; ++row) {
    const unsigned int at = first + 2 * row;
    for (const unsigned int corner : {at, at + 1, at + 3, at, at + 3, at + 2}) {
      draw->PrimWriteIdx(static_cast<ImDrawIdx>(corner));
    }
  }
}

void DrawMainBlock(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed,
                   bool hovered) {
  const ImVec2 size{max.x - min.x, max.y - min.y};
  const ImU32 color = hovered ? kFreshBlood : kBlood;
  Stamped(draw, min, StampKey("main block", seed, color, size.x, size.y),
          [&](ImVec2 at) {
            const Path cut =
                Knifed(Rect(at, {at.x + size.x, at.y + size.y - Ui(2.5f)}),
                       seed, Ui(15.0f), Ui(1.5f));
            Fill(draw, Moved(cut, {0.0f, Ui(2.5f)}), kPit);
            Fill(draw, cut, color);
            Hatch(draw, cut, -0.7f, Ui(6.5f), Ui(15.0f), Ui(2.2f), seed + 1u,
                  Mixed(color, kPit, 0.45f));
          });
}

void Hollow(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed,
            float lights) {
  const ImVec2 size{max.x - min.x, max.y - min.y};
  Stamped(draw, min, StampKey("hollow", seed, kPit, size.x, size.y, lights),
          [&](ImVec2 at) {
            const ImVec2 far{at.x + size.x, at.y + size.y};
            const Path cut = Knifed(Rect(at, far), seed, Ui(15.0f), Ui(1.3f));
            // The lower edge catches the light, as of a cut into wood.
            Fill(draw, Moved(cut, {0.0f, Ui(1.6f)}), kLip);
            Fill(draw, cut, kPit);
            FillPool(draw, {(at.x + far.x) / 2.0f, (at.y + far.y) / 2.0f},
                     {0.5f * size.x - Ui(1.5f), 0.5f * size.y - Ui(1.5f)},
                     Faded(kPool, lights));
          });
}

}  // namespace nanommo::looks
