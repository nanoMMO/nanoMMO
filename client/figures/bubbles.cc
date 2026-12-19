#include "client/figures/bubbles.h"

#include <imgui.h>
#include <raymath.h>

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <deque>
#include <vector>

#include "client/figures/nameplates.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In seconds, and a quarter of a second more for each word after the first.
constexpr float kLife = 4.0f;
constexpr float kPerWord = 0.25f;
// In metres.
constexpr float kFarthest = 40.0f;
// In lines of text, how far over the foot of the nameplate the bubble points,
// clear of the name and the guild, and the room round its text.
constexpr float kOverName = 3.4f;
constexpr float kPad = 0.4f;

void DrawBubble(ImDrawList* draw, const SpeechBubble& bubble, ImVec2 tip) {
  ImFont* font = ImGui::GetFont();
  const float size = ImGui::GetFontSize();
  const float pad = size * kPad;
  const ImVec2 text =
      font->CalcTextSizeA(size, FLT_MAX, 0.0f, bubble.text.c_str());
  const ImVec2 min{tip.x - text.x / 2 - pad, tip.y - text.y - 3 * pad};
  const ImVec2 max{tip.x + text.x / 2 + pad, tip.y - pad};
  // It fades over its last second.
  const float alpha = std::clamp(bubble.life - bubble.age, 0.0f, 1.0f);
  const ImU32 paper = Faded(colors::kPaper, alpha);
  draw->AddRectFilled({min.x + 2, min.y + 2}, {max.x + 2, max.y + 2},
                      Faded(colors::kShadow, alpha), pad);
  draw->AddRectFilled(min, max, paper, pad);
  draw->AddTriangleFilled({tip.x - pad, max.y}, {tip.x + pad, max.y}, tip,
                          paper);
  draw->AddText(font, size, {min.x + pad, min.y + pad},
                Faded(colors::kNight, alpha), bubble.text.c_str());
}

}  // namespace

void Bubbles::Hear(const std::deque<protocol::Chat>& lines) {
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
    std::erase_if(bubbles_, [&line](const SpeechBubble& bubble) {
      return bubble.name == line.name();
    });
    bubbles_.push_back(
        {.name = line.name(),
         .text = line.text(),
         .life = kLife + kPerWord * static_cast<float>(
                                        std::ranges::count(line.text(), ' '))});
  }
  if (!lines.empty()) {
    seen_ = lines.back();
  }
}

void Bubbles::Update(float seconds) {
  for (SpeechBubble& bubble : bubbles_) {
    bubble.age += seconds;
  }
  std::erase_if(bubbles_,
                [](const SpeechBubble& bubble) { return bubble.age >= bubble.life; });
}

void DrawBubbles(const Bubbles& bubbles, const std::vector<Figure>& figures,
                 const Camera3D& camera) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  for (const Figure& figure : figures) {
    const auto bubble =
        std::ranges::find(bubbles.bubbles(), figure.name, &SpeechBubble::name);
    if (figure.monster || figure.npc || bubble == bubbles.bubbles().end()) {
      continue;
    }
    const Vector3 away = Vector3Subtract(figure.position, camera.position);
    // Behind the camera, GetWorldToScreen would put it on the screen.
    if (Vector3Length(away) > kFarthest ||
        Vector3DotProduct(away, forward) <= 0.0f) {
      continue;
    }
    const Vector2 at =
        GetWorldToScreen({figure.position.x, figure.position.y + Above(figure),
                          figure.position.z},
                         camera);
    DrawBubble(draw, *bubble, {at.x, at.y - ImGui::GetFontSize() * kOverName});
  }
}

}  // namespace nanommo
