#include "client/figures/bubbles.h"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <deque>
#include <functional>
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
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In seconds, and a quarter of a second more for each word after the first.
constexpr float kLife = 4.0f;
constexpr float kPerWord = 0.25f;
// A player says two lines at most at once, the newest under the other.
constexpr int kStacked = 2;
// Rows of about 30 characters, which a long line wraps into, three at most.
constexpr std::size_t kRow = 30;
constexpr std::size_t kRows = 3;
// In metres, and nearer than kNear a bubble has its full size, while further
// it shrinks, to kSmallest.
constexpr float kFarthest = 40.0f;
constexpr float kNear = 12.0f;
constexpr float kSmallest = 0.6f;
// In lines of text, how far over the foot of the nameplate the bubble points,
// clear of the name and the guild, and the room round its text.
constexpr float kOverName = 3.4f;
constexpr float kPad = 0.4f;

float DrawBubble(ImDrawList* draw, const SpeechBubble& bubble, ImVec2 tip,
                 float scale, bool pointed) {
  ImFont* font = ImGui::GetFont();
  // As large as the names on the nameplates.
  const float size = ImGui::GetFontSize() * 1.4f * scale;
  const float pad = size * kPad;
  const std::vector<std::string> rows = BubbleRows(bubble.text);
  float width = 0.0f;
  for (const std::string& row : rows) {
    width = std::max(width,
                     font->CalcTextSizeA(size, FLT_MAX, 0.0f, row.c_str()).x);
  }
  const ImVec2 min{tip.x - width / 2 - pad,
                   tip.y - static_cast<float>(rows.size()) * size - 3 * pad};
  const ImVec2 max{tip.x + width / 2 + pad, tip.y - pad};
  // It fades over its last second.
  const float alpha = std::clamp(bubble.life - bubble.age, 0.0f, 1.0f);
  // The look of the game's windows, night blue under a brass edge.
  const ImU32 fill = Faded(colors::kNight, 0.85f * alpha);
  draw->AddRectFilled(min, max, fill);
  std::vector<ImVec2> edge = {min, {max.x, min.y}, max};
  if (pointed) {
    draw->AddTriangleFilled({tip.x - pad, max.y}, {tip.x + pad, max.y}, tip,
                            fill);
    edge.insert(edge.end(), {{tip.x + pad, max.y}, tip, {tip.x - pad, max.y}});
  }
  edge.push_back({min.x, max.y});
  draw->AddPolyline(edge.data(), static_cast<int>(edge.size()),
                    Faded(colors::kBrass, 0.8f * alpha), ImDrawFlags_Closed,
                    1.0f);
  for (std::size_t i = 0; i < rows.size(); ++i) {
    draw->AddText(font, size,
                  {min.x + pad, min.y + pad + static_cast<float>(i) * size},
                  Faded(colors::kPaper, alpha), rows[i].c_str());
  }
  return min.y;
}

}  // namespace

std::vector<std::string> BubbleRows(std::string_view text) {
  std::vector<std::string> rows;
  for (std::string_view word : absl::StrSplit(text, ' ', absl::SkipEmpty())) {
    if (!rows.empty() && rows.back().size() + 1 + word.size() <= kRow) {
      absl::StrAppend(&rows.back(), " ", word);
      continue;
    }
    // A word longer than a row is cut, where a character starts.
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
  // The lines after the newest one heard before, or all of them, once it has
  // gone off the top.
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
                 const Camera3D& camera) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  for (const Figure& figure : figures) {
    if (figure.monster || figure.npc) {
      continue;
    }
    const Vector3 away = Vector3Subtract(figure.position, camera.position);
    const float distance = Vector3Length(away);
    // Behind the camera, GetWorldToScreen would put it on the screen.
    if (distance > kFarthest || Vector3DotProduct(away, forward) <= 0.0f) {
      continue;
    }
    const Vector2 at =
        GetWorldToScreen({figure.position.x, figure.position.y + Above(figure),
                          figure.position.z},
                         camera);
    const float scale = std::clamp(kNear / distance, kSmallest, 1.0f);
    // The newest points at the head, and the one before goes over it.
    ImVec2 tip{at.x, at.y - ImGui::GetFontSize() * kOverName};
    bool newest = true;
    for (const SpeechBubble& bubble : std::views::reverse(bubbles.bubbles())) {
      if (bubble.name == figure.name) {
        tip.y = DrawBubble(draw, bubble, tip, scale, newest);
        newest = false;
      }
    }
  }
}

}  // namespace nanommo
