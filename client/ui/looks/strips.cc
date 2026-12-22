#include "client/ui/looks/strips.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>

#include <imgui.h>

#include "client/ui/looks/carve.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr ImU32 kNamedInk = IM_COL32(112, 34, 22, 245);
constexpr ImU32 kNamedModern = IM_COL32(164, 52, 26, 235);

}  // namespace

Strips::Strips(ImDrawList* draw, Behind behind) : draw_(draw), behind_(behind) {
  if (behind_ != Behind::kNone) {
    splitter_.Split(draw_, 2);
    splitter_.SetCurrentChannel(draw_, 1);
  }
  first_ = draw_->VtxBuffer.Size;
}

void Strips::Next(bool named) {
  Lay();
  top_ = ImGui::GetCursorScreenPos().y;
  named_ = named;
}

void Strips::End() {
  Lay();
  if (behind_ != Behind::kNone) {
    splitter_.Merge(draw_);
  }
}

void Strips::Shade(int first, int last) {
  constexpr int kAround = 8;
  const int quads = (last - first) / 4;
  for (const auto& [reach, dark] :
       {std::pair{1.2f, 0.5f}, std::pair{3.0f, 0.17f}}) {
    draw_->PrimReserve(6 * kAround * quads, 4 * kAround * quads);
    const ImU32 shade = Faded(kSoot, dark);
    for (int turn = 0; turn < kAround; ++turn) {
      const float angle = 6.2831853f * (static_cast<float>(turn) + 0.5f) /
                          static_cast<float>(kAround);
      const ImVec2 off{Ui(reach) * std::cos(angle),
                       Ui(reach) * std::sin(angle) + Ui(0.8f)};
      for (int i = first; i + 3 < last; i += 4) {
        const ImDrawVert low = draw_->VtxBuffer[i];
        const ImDrawVert high = draw_->VtxBuffer[i + 2];
        draw_->PrimRectUV({low.pos.x + off.x, low.pos.y + off.y},
                          {high.pos.x + off.x, high.pos.y + off.y}, low.uv,
                          high.uv, shade);
      }
    }
  }
}

void Strips::Lay() {
  const int last = draw_->VtxBuffer.Size;
  const int first = std::exchange(first_, last);
  if (behind_ == Behind::kNone || (behind_ == Behind::kNamed && !named_)) {
    return;
  }
  // From the left of each row to its right.
  std::map<int, ImVec2> rows;
  const float tall = ImGui::GetTextLineHeight();
  for (int i = first; i + 3 < last; i += 4) {
    const ImVec2 min = draw_->VtxBuffer[i].pos;
    const ImVec2 max = draw_->VtxBuffer[i + 2].pos;
    const float middle = (min.y + max.y) / 2.0f;
    const int row = static_cast<int>(std::floor((middle - top_) / tall));
    const auto [found, fresh] = rows.try_emplace(row, min.x, max.x);
    found->second = {std::min(found->second.x, min.x),
                     std::max(found->second.y, max.x)};
  }
  splitter_.SetCurrentChannel(draw_, 0);
  if (Modern() && !named_) {
    Shade(first, last);
    splitter_.SetCurrentChannel(draw_, 1);
    first_ = draw_->VtxBuffer.Size;
    return;
  }
  // The ends stand out past the words, and past the window that clips them.
  const ImVec2 low = draw_->GetClipRectMin();
  const ImVec2 high = draw_->GetClipRectMax();
  draw_->PushClipRect({low.x - Ui(12.0f), low.y}, {high.x + Ui(12.0f), high.y});
  for (const auto& [row, ends] : rows) {
    const float top = top_ + static_cast<float>(row) * tall;
    const ImVec2 min{std::floor(ends.x - Ui(7.0f)), std::round(top - Ui(1.5f))};
    const ImVec2 max{std::ceil(ends.y + Ui(8.0f)),
                     std::round(top + tall + Ui(1.5f))};
    Block(draw_, min, max, 500u + static_cast<uint32_t>(max.x - min.x) % 31u,
          named_ ? (Modern() ? kNamedModern : kNamedInk) : Faded(kInk, 0.88f));
  }
  draw_->PopClipRect();
  splitter_.SetCurrentChannel(draw_, 1);
  first_ = draw_->VtxBuffer.Size;
}

}  // namespace nanommo::looks
