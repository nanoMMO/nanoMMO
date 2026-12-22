#include "client/figures/bubbles.h"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raymath.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"

#include "client/figures/nameplates.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/plates.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In seconds, with kPerWord more for each word after the first.
constexpr float kLife = 4.0f;
constexpr float kPerWord = 0.25f;
// In lines a player says at once.
constexpr int kStacked = 2;
// In characters.
constexpr std::size_t kRow = 30;
constexpr std::size_t kRows = 3;
// In meters. Nearer than kNear a bubble has its full size.
constexpr float kFarthest = 40.0f;
constexpr float kNear = 12.0f;
constexpr float kSmallest = 0.6f;
// In lines of text, clear of the name and the guild.
constexpr float kOverName = 3.4f;
constexpr float kPad = 0.4f;

bool Meet(const Box& a, const Box& b) {
  return a.min.x < b.max.x && a.max.x > b.min.x && a.min.y < b.max.y &&
         a.max.y > b.min.y;
}

// Nothing where another box is, of which the first is the HUD's. Someone's
// newest line goes under that one.
std::optional<Box> DrawBubble(ImDrawList* draw, const SpeechBubble& bubble,
                              ImVec2 tip, float scale, bool newest,
                              const std::vector<Box>& taken) {
  ImFont* font = ImGui::GetFont();
  const float size = ImGui::GetFontSize() * 1.4f * scale;
  const float pad = size * kPad;
  const std::vector<std::string> rows = BubbleRows(bubble.text);
  float width = 0.0f;
  for (const std::string& row : rows) {
    width = std::max(width,
                     font->CalcTextSizeA(size, FLT_MAX, 0.0f, row.c_str()).x);
  }
  Box box{.min = {tip.x - width / 2 - pad,
                  tip.y - static_cast<float>(rows.size()) * size - 3 * pad},
          .max = {tip.x + width / 2 + pad, tip.y - pad}};
  if (newest && Meet(box, taken.front())) {
    const float down = taken.front().max.y - box.min.y;
    box.min.y += down;
    box.max.y += down;
    tip.y += down;
  }
  if (std::ranges::any_of(
          taken, [&box](const Box& other) { return Meet(box, other); })) {
    return std::nullopt;
  }
  const float alpha = std::clamp(bubble.life - bubble.age, 0.0f, 1.0f);
  looks::DrawBubble(draw, {box.min.x, box.min.y}, {box.max.x, box.max.y}, tip,
                    newest, font, size, rows, alpha);
  return box;
}

}  // namespace

std::vector<std::string> BubbleRows(std::string_view text) {
  std::vector<std::string> rows;
  for (std::string_view word : absl::StrSplit(text, ' ', absl::SkipEmpty())) {
    if (!rows.empty() && rows.back().size() + 1 + word.size() <= kRow) {
      absl::StrAppend(&rows.back(), " ", word);
      continue;
    }
    // A word longer than a row is cut where a UTF-8 character starts.
    while (word.size() > kRow) {
      std::size_t cut = kRow;
      while ((static_cast<unsigned char>(word[cut]) & 0xC0) == 0x80) {
        --cut;
      }
      rows.emplace_back(word.substr(0, cut));
      word.remove_prefix(cut);
    }
    rows.emplace_back(word);
  }
  if (rows.size() > kRows) {
    rows.resize(kRows);
    rows.back() += "…";
  }
  return rows;
}

void Bubbles::Hear(
    const std::deque<protocol::Chat>& lines,
    const std::function<std::string(const protocol::Chat&)>& text) {
  std::size_t fresh = lines.size();
  while (fresh > 0 && !(seen_ && lines[fresh - 1].SerializeAsString() ==
                                     seen_->SerializeAsString())) {
    --fresh;
  }
  for (; fresh < lines.size(); ++fresh) {
    const protocol::Chat& line = lines[fresh];
    if (line.channel() != protocol::CHANNEL_NEARBY || line.name().empty()) {
      continue;
    }
    if (std::ranges::count(bubbles_, line.name(), &SpeechBubble::name) >=
        kStacked) {
      bubbles_.erase(
          std::ranges::find(bubbles_, line.name(), &SpeechBubble::name));
    }
    std::string said = text(line);
    const float words = static_cast<float>(std::ranges::count(said, ' '));
    bubbles_.push_back({.name = line.name(),
                        .text = std::move(said),
                        .life = kLife + kPerWord * words});
  }
  if (!lines.empty()) {
    seen_ = lines.back();
  }
}

void Bubbles::Update(float seconds) {
  for (SpeechBubble& bubble : bubbles_) {
    bubble.age += seconds;
  }
  std::erase_if(bubbles_, [](const SpeechBubble& bubble) {
    return bubble.age >= bubble.life;
  });
}

void DrawBubbles(const Bubbles& bubbles, const std::vector<Figure>& figures,
                 const Camera3D& camera, const Box& off) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  std::vector<Box> taken = {off};
  // By who's speaking, the top of what's over them so far.
  std::map<std::string, float> tops;
  for (const SpeechBubble& bubble : std::views::reverse(bubbles.bubbles())) {
    const auto figure = std::ranges::find_if(figures, [&](const Figure& one) {
      return !one.monster && !one.npc && one.name == bubble.name;
    });
    if (figure == figures.end()) {
      continue;
    }
    const Vector3 away = Vector3Subtract(figure->position, camera.position);
    const float distance = Vector3Length(away);
    if (distance > kFarthest || Vector3DotProduct(away, forward) <= 0.0f) {
      continue;
    }
    const Vector2 at = GetWorldToScreen(
        {figure->position.x, figure->position.y + Above(*figure),
         figure->position.z},
        camera);
    const float scale = std::clamp(kNear / distance, kSmallest, 1.0f);
    const auto [top, newest] =
        tops.try_emplace(bubble.name, at.y - ImGui::GetFontSize() * kOverName);
    if (const std::optional<Box> box = DrawBubble(
            draw, bubble, {at.x, top->second}, scale, newest, taken)) {
      taken.push_back(*box);
      top->second = box->min.y;
    }
  }
}

}  // namespace nanommo
