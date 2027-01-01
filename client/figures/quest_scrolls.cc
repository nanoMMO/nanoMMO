#include "client/figures/quest_scrolls.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <vector>

#include <raymath.h>

#include "client/figures/scroll_models.h"

namespace nanommo {

namespace {

// Meters. The name of the NPC is under the scroll.
constexpr float kOverHead = 0.78f;
constexpr float kFloats = 0.018f;
// Radians a second.
constexpr float kFloatPace = 1.3f;

// Seconds.
constexpr float kGlintLasts = 0.7f;
constexpr float kGlintEvery = 4.2f;
constexpr float kGlintSize = 0.15f;

// Of its light by day, which keeps it readable at night.
constexpr float kOwnLight = 0.27f;

}  // namespace

std::vector<QuestScroll> ScrollsOver(const std::vector<Figure>& figures,
                                     float seconds) {
  std::vector<QuestScroll> scrolls;
  for (const Figure& figure : figures) {
    if (!figure.npc || (figure.mark != '!' && figure.mark != '?')) {
      continue;
    }
    // Each at a different moment.
    const float now = seconds + 2.1f * static_cast<float>(figure.id % 16);
    const float glint = std::fmod(now, kGlintEvery) / kGlintLasts;
    Vector3 at = figure.position;
    at.y += HeightOf(figure) + kOverHead + kFloats * std::sin(kFloatPace * now);
    scrolls.push_back({.at = at,
                       .yaw = figure.bearing,
                       .open = figure.mark == '?',
                       .glint = glint < 1.0f ? glint : -1.0f});
  }
  return scrolls;
}

Halo GlowOf(const QuestScroll& scroll) {
  Halo halo{.at = scroll.at, .reach = 0.5f, .color = {255, 188, 72, 255}};
  if (scroll.open) {
    halo.at.y += 0.5f * kScrollTall;
    halo.along = {0.0f, 0.4f * kScrollTall, 0.0f};
  } else {
    halo.at.y += kRolledMiddle;
    halo.along = {kRolledHalf * std::cos(scroll.yaw), 0.0f,
                  -kRolledHalf * std::sin(scroll.yaw)};
  }
  return halo;
}

QuestScrolls::QuestScrolls(const Uniforms& surface)
    : surface_(surface),
      closed_(UploadFaces(ClosedScroll())),
      open_(UploadFaces(OpenScroll())) {}

QuestScrolls::~QuestScrolls() {
  UnloadMesh(closed_);
  UnloadMesh(open_);
}

HeldPass::Work QuestScrolls::Draw(const std::vector<QuestScroll>& scrolls,
                                  const Filter& shown) const {
  std::optional<HeldPass> pass;
  for (const QuestScroll& scroll : scrolls) {
    if (!shown(scroll.at)) {
      continue;
    }
    if (!pass) {
      pass.emplace(surface_);
      pass->Light(kOwnLight);
    }
    pass->Place(
        MatrixMultiply(MatrixRotateY(scroll.yaw),
                       MatrixTranslate(scroll.at.x, scroll.at.y, scroll.at.z)));
    pass->Draw(scroll.open ? open_ : closed_);
  }
  if (!pass) {
    return {};
  }
  pass->Light(0.0f);
  return pass->work();
}

HeldPass::Work QuestScrolls::DrawGlints(const std::vector<QuestScroll>& scrolls,
                                        const Camera3D& camera,
                                        const Filter& shown) const {
  std::optional<HeldPass> pass;
  for (const QuestScroll& scroll : scrolls) {
    if (scroll.glint < 0.0f || !shown(scroll.at)) {
      continue;
    }
    if (!pass) {
      pass.emplace(surface_);
    }
    // Along the upper rod, or along the roll.
    const float across = std::lerp(-0.24f, 0.24f, scroll.glint);
    const float up = scroll.open ? kScrollTall - 0.02f : kRolledMiddle + 0.09f;
    const Vector3 over{scroll.at.x + across * std::cos(scroll.yaw),
                       scroll.at.y + up,
                       scroll.at.z - across * std::sin(scroll.yaw)};
    glint_.Draw(*pass, over, camera, scroll.glint, kGlintSize);
  }
  return pass ? pass->work() : HeldPass::Work{};
}

}  // namespace nanommo
