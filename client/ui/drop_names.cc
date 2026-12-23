#include "client/ui/drop_names.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raymath.h>
#include "absl/strings/str_join.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Meters.
constexpr float kNamed = 6.0f;
constexpr float kFades = 1.5f;
constexpr float kOver = 0.18f;

constexpr std::size_t kMostNames = 8;
constexpr int kMostListed = 3;

constexpr float kNameSize = 17.0f;
constexpr float kPromptSize = 19.0f;
constexpr char kKey[] = "F";

constexpr ImGuiWindowFlags kPrompt =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
    ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

ImU32 Seen(ImU32 color, float share) {
  const auto alpha =
      static_cast<float>((color >> IM_COL32_A_SHIFT) & 0xFFu) * share;
  return (color & ~IM_COL32_A_MASK) |
         (static_cast<ImU32>(std::lround(alpha)) << IM_COL32_A_SHIFT);
}

bool Overlap(const Box& a, const Box& b, float gap) {
  return a.min.x < b.max.x + gap && b.min.x < a.max.x + gap &&
         a.min.y < b.max.y + gap && b.min.y < a.max.y + gap;
}

}  // namespace

std::string NameOfDrop(const LyingDrop& drop, const ItemTable& items) {
  if (drop.item == 0) {
    return absl::Substitute(TrN("$0 gold", "$0 gold", drop.count), drop.count);
  }
  const auto item = items.by_id.find(drop.item);
  if (item == items.by_id.end()) {
    return "";
  }
  return drop.count > 1 ? NameOf(item->second, drop.count)
                        : NameOf(item->second);
}

std::vector<std::string> SumDrops(const std::vector<LyingDrop>& drops,
                                  const ItemTable& items, int most) {
  std::vector<LyingDrop> sums;
  for (const LyingDrop& drop : drops) {
    const auto sum = std::ranges::find(sums, drop.item, &LyingDrop::item);
    if (sum == sums.end()) {
      sums.push_back(drop);
    } else {
      sum->count += drop.count;
    }
  }
  // Gold last.
  std::ranges::stable_partition(
      sums, [](const LyingDrop& sum) { return sum.item != 0; });
  std::vector<std::string> names;
  const auto listed = static_cast<std::size_t>(most);
  const std::size_t shown = sums.size() > listed ? listed - 1 : sums.size();
  for (std::size_t i = 0; i < shown; ++i) {
    names.push_back(NameOfDrop(sums[i], items));
  }
  if (const auto more = static_cast<int>(sums.size() - shown); more > 0) {
    names.push_back(absl::Substitute(TrN("$0 more", "$0 more", more), more));
  }
  return names;
}

void SpreadUp(std::vector<Box>& boxes, float gap) {
  std::vector<std::size_t> order(boxes.size());
  for (std::size_t i = 0; i < order.size(); ++i) {
    order[i] = i;
  }
  std::ranges::sort(order, [&](std::size_t a, std::size_t b) {
    return boxes[a].max.y > boxes[b].max.y;
  });
  for (std::size_t i = 1; i < order.size(); ++i) {
    Box& box = boxes[order[i]];
    for (std::size_t tries = 0; tries < order.size(); ++tries) {
      bool moved = false;
      for (std::size_t j = 0; j < i; ++j) {
        const Box& below = boxes[order[j]];
        if (Overlap(box, below, gap)) {
          const float tall = box.max.y - box.min.y;
          box.max.y = below.min.y - gap;
          box.min.y = box.max.y - tall;
          moved = true;
        }
      }
      if (!moved) {
        break;
      }
    }
  }
}

void DrawDropNames(const std::vector<LyingDrop>& drops,
                   const DropModels& models, const Camera3D& camera,
                   Vector3 here, std::optional<uint32_t> pointed,
                   const ItemTable& items) {
  struct Named {
    const LyingDrop* drop;
    float away;
  };
  std::vector<Named> named;
  for (const LyingDrop& drop : drops) {
    const bool points = pointed == drop.id;
    const float away = Vector3Distance(drop.rest, here);
    if (drop.lies && (points || (drop.yours && away < kNamed))) {
      named.push_back({&drop, points ? 0.0f : away});
    }
  }
  std::ranges::sort(named, {}, &Named::away);
  named.resize(std::min(named.size(), kMostNames));
  ImFont* font = GetFonts().bold;
  const float size = Ui(kNameSize);
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  std::vector<std::string> names;
  std::vector<ImVec2> tops;
  std::vector<Box> boxes;
  std::vector<float> shown;
  for (const Named& each : named) {
    Vector3 over = each.drop->rest;
    over.y += models.TopOf(*each.drop) + kOver;
    if (Vector3DotProduct(Vector3Subtract(over, camera.position), ahead) <=
        0.0f) {
      continue;
    }
    const Vector2 at = GetWorldToScreen(over, camera);
    std::string name = NameOfDrop(*each.drop, items);
    const ImVec2 extent = looks::Extent(font, size, name);
    boxes.push_back({{at.x - extent.x / 2.0f, at.y - extent.y},
                     {at.x + extent.x / 2.0f, at.y}});
    tops.push_back({at.x, at.y});
    names.push_back(std::move(name));
    shown.push_back(std::clamp((kNamed - each.away) / kFades, 0.0f, 1.0f) *
                    (each.drop->yours ? 1.0f : 0.75f));
  }
  SpreadUp(boxes, Ui(1.0f));
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  for (std::size_t i = 0; i < boxes.size(); ++i) {
    const Box& box = boxes[i];
    if (tops[i].y - box.max.y > Ui(6.0f)) {
      looks::Hairline(draw, {tops[i].x, box.max.y}, tops[i],
                      Seen(looks::kChalk, 0.6f * shown[i]));
    }
    looks::WriteOver(draw, font, size, {box.min.x, box.min.y},
                     Seen(looks::kChalk, shown[i]), names[i]);
  }
}

bool DrawPickUp(const std::vector<LyingDrop>& reached, const ItemTable& items,
                Vector2 under, bool touch) {
  if (reached.empty()) {
    return false;
  }
  ImFont* bold = GetFonts().bold;
  ImFont* plain = GetFonts().text;
  const float size = Ui(kPromptSize);
  const std::string verb = Tr("Pick up");
  const std::string what =
      absl::StrJoin(SumDrops(reached, items, kMostListed), ", ");
  const ImVec2 verb_extent = looks::Extent(bold, size, verb);
  const ImVec2 what_extent = looks::Extent(plain, size, what);
  const ImVec2 letter = looks::Extent(bold, Ui(15.0f), kKey);
  const float cap = touch ? 0.0f : letter.x + Ui(9.0f);
  const float gap = Ui(9.0f);
  const float wide =
      cap + (cap > 0.0f ? gap : 0.0f) + verb_extent.x + gap + what_extent.x;
  const ImVec2 pad =
      touch ? ImVec2{Ui(18.0f), Ui(13.0f)} : ImVec2{Ui(10.0f), Ui(6.0f)};
  const ImVec2 max{std::round(under.x + wide / 2.0f + pad.x),
                   std::round(under.y)};
  const ImVec2 min{std::round(under.x - wide / 2.0f - pad.x),
                   std::round(under.y - verb_extent.y - 2.0f * pad.y)};
  ImGui::SetNextWindowPos(min);
  ImGui::SetNextWindowSize({max.x - min.x, max.y - min.y});
  ImGui::Begin("Pick up", nullptr, kPrompt);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImGui::SetCursorScreenPos(min);
  const bool clicked =
      ImGui::InvisibleButton("##take", {max.x - min.x, max.y - min.y});
  const bool hovered = ImGui::IsItemHovered();
  if (hovered) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  }
  draw->PushClipRectFullScreen();
  if (touch) {
    DrawPanel(draw, min, max, 0.85f);
  } else {
    looks::Dusk({min.x - Ui(40.0f), min.y - Ui(14.0f)},
                {max.x + Ui(40.0f), max.y + Ui(14.0f)}, {0.5f, 0.5f}, 0.55f);
  }
  float x = min.x + pad.x;
  const float y = min.y + pad.y;
  if (cap > 0.0f) {
    looks::DrawKeyCap(draw, {x, y + (verb_extent.y - letter.y) / 2.0f}, kKey,
                      533);
    x += cap + gap;
  }
  looks::WriteOver(draw, bold, size, {x, y},
                   hovered ? looks::kVermilion : looks::kChalk, verb);
  x += verb_extent.x + gap;
  looks::WriteOver(draw, plain, size, {x, y}, looks::kAsh, what);
  draw->PopClipRect();
  ImGui::End();
  return clicked;
}

}  // namespace nanommo
