#include "client/ui/looks/crystal.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>
#include <vector>

#include <imgui.h>
#include <raymath.h>

#include "client/figures/nameplates.h"
#include "client/render/picking.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

// In pixels at a scale of 1. The girdle is nearer the top.
constexpr float kTall = 58.0f;
constexpr float kGirdle = 38.0f;
constexpr float kHalf = 14.0f;
constexpr int kSides = 4;
constexpr int kFacets = 2 * kSides;
// How far the front of the girdle hangs under its middle, by the half width.
constexpr float kTilt = 0.3f;
constexpr float kRim = 2.6f;

// Radians a second, and pixels up and down.
constexpr float kTurn = 1.7f;
constexpr float kFloat = 2.5f;
constexpr float kComes = 0.16f;

constexpr ImU32 kDark = IM_COL32(112, 20, 24, 255);
constexpr ImU32 kLight = IM_COL32(246, 138, 88, 255);

struct Facet {
  std::array<ImVec2, 3> corners;
  ImU32 color = 0;
  bool front = false;
};

// Its tip is at `foot`. The upper facets come first.
std::array<Facet, kFacets> FacetsOf(ImVec2 foot, float size, float turned) {
  const auto rim = [&](int k) {
    const float at = turned + 2.0f * PI * static_cast<float>(k) / kSides;
    return ImVec2{foot.x + size * kHalf * std::cos(at),
                  foot.y - size * (kGirdle - kTilt * kHalf * std::sin(at))};
  };
  const ImVec2 top{foot.x, foot.y - size * kTall};
  std::array<Facet, kFacets> facets;
  for (int k = 0; k < kSides; ++k) {
    const float faces =
        turned + 2.0f * PI * (static_cast<float>(k) + 0.5f) / kSides;
    // The light comes from the upper left.
    const float lit = 0.5f - 0.5f * std::cos(faces);
    for (const bool upper : {true, false}) {
      Facet& facet = facets[upper ? k : kSides + k];
      // Clockwise in front.
      facet.corners = {rim(upper ? k : k + 1), rim(upper ? k + 1 : k),
                       upper ? top : foot};
      facet.color =
          Mixed(kDark, kLight,
                std::clamp((upper ? 0.32f : 0.0f) + 0.68f * lit, 0.0f, 1.0f));
      const auto& [a, b, c] = facet.corners;
      facet.front =
          (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0.0f;
    }
  }
  return facets;
}

void DrawFacet(ImDrawList* draw, const Facet& facet, float shown) {
  const auto& [a, b, c] = facet.corners;
  draw->AddTriangleFilled(a, b, c, Faded(facet.color, shown));
  draw->AddTriangle(a, b, c, Faded(kInk, 0.55f * shown), Ui(1.0f));
}

void DrawWhole(ImDrawList* draw, ImVec2 foot, float size, float turned,
               float shown) {
  const std::array<Facet, kFacets> facets = FacetsOf(foot, size, turned);
  for (const Facet& facet : facets) {
    const auto& [a, b, c] = facet.corners;
    draw->AddTriangle(a, b, c, Faded(kInk, shown), Ui(2.0f * kRim));
  }
  for (const Facet& facet : facets) {
    if (facet.front) {
      DrawFacet(draw, facet, shown);
    }
  }
}

// Each facet flies off on its own, turns and falls.
void DrawBroken(ImDrawList* draw, ImVec2 foot, float size, float turned,
                uint64_t who, float age) {
  constexpr float kFall = 620.0f;
  constexpr float kFlash = 0.06f;
  const float shown =
      1.0f - std::clamp((age - 0.3f) / (Crystal::kFalls - 0.3f), 0.0f, 1.0f);
  const ImVec2 middle{foot.x, foot.y - size * 0.6f * kTall};
  const std::array<Facet, kFacets> facets = FacetsOf(foot, size, turned);
  for (int k = 0; k < kFacets; ++k) {
    const auto roll = [&](uint32_t die) {
      return Chance(static_cast<uint32_t>(who) * 31u +
                    static_cast<uint32_t>(k) * 7u + die);
    };
    Facet shard = facets[k];
    const auto& [a, b, c] = facets[k].corners;
    const ImVec2 centre{(a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f};
    const float speed = Ui(110.0f + 130.0f * roll(1));
    const float away = std::atan2(centre.y - middle.y, centre.x - middle.x) +
                       0.9f * (roll(2) - 0.5f);
    const ImVec2 to{centre.x + speed * std::cos(away) * age,
                    centre.y + (speed * std::sin(away) - Ui(70.0f)) * age +
                        0.5f * Ui(kFall) * age * age};
    const float spin = 14.0f * (roll(3) - 0.5f) * age;
    for (ImVec2& corner : shard.corners) {
      const float x = corner.x - centre.x;
      const float y = corner.y - centre.y;
      corner = {to.x + x * std::cos(spin) - y * std::sin(spin),
                to.y + x * std::sin(spin) + y * std::cos(spin)};
    }
    if (age < kFlash) {
      shard.color = kBone;
    }
    const auto& [p, q, r] = shard.corners;
    draw->AddTriangle(p, q, r, Faded(kInk, shown), Ui(kRim));
    DrawFacet(draw, shard, shown);
  }
}

}  // namespace

void Crystal::Follow(const std::vector<Figure>& figures, uint32_t target,
                     uint32_t target_player, float seconds) {
  for (Mark& mark : broken_) {
    mark.age += seconds;
  }
  std::erase_if(broken_, [](const Mark& mark) { return mark.age > kFalls; });
  const auto alive = [](const Figure& figure) {
    return figure.to != protocol::MOTION_DEAD;
  };
  const auto picked = std::ranges::find_if(figures, [&](const Figure& figure) {
    return Picked(figure, target, target_player) && alive(figure);
  });
  if (mark_ && (picked == figures.end() || Who(*picked) != mark_->who)) {
    const auto last = std::ranges::find(figures, mark_->who, Who);
    if (last != figures.end() && !alive(*last)) {
      mark_->age = 0.0f;
      broken_.push_back(*mark_);
    }
    mark_.reset();
  }
  if (picked == figures.end()) {
    return;
  }
  if (!mark_) {
    mark_ = Mark{.who = Who(*picked)};
  }
  mark_->at = {picked->position.x, picked->position.y + Above(*picked),
               picked->position.z};
  mark_->age += seconds;
  mark_->turned = std::fmod(mark_->turned + kTurn * seconds, 2.0f * PI);
}

std::optional<Vector3> Crystal::over() const {
  return mark_ ? std::optional(mark_->at) : std::nullopt;
}

void Crystal::Draw(ImDrawList* draw, const Camera3D& camera,
                   float raised) const {
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  // The place on the screen, and a scale that shrinks with the distance.
  const auto place = [&](Vector3 at) -> std::optional<Vector3> {
    const Vector3 off = Vector3Subtract(at, camera.position);
    const float ahead = Vector3DotProduct(off, forward);
    if (ahead <= 0.1f) {
      return std::nullopt;
    }
    const Vector2 on = GetWorldToScreen(at, camera);
    return Vector3{on.x, on.y - raised,
                   Ui(1.0f) * std::clamp(16.0f / ahead, 0.6f, 1.15f)};
  };
  for (const Mark& mark : broken_) {
    if (const std::optional<Vector3> at = place(mark.at)) {
      DrawBroken(draw, {at->x, at->y}, at->z, mark.turned, mark.who, mark.age);
    }
  }
  if (!mark_) {
    return;
  }
  if (const std::optional<Vector3> at = place(mark_->at)) {
    const float come = std::min(mark_->age / kComes, 1.0f);
    const float lift = kFloat * (1.0f + std::sin(2.4f * mark_->age)) +
                       14.0f * (1.0f - come) * (1.0f - come);
    DrawWhole(draw, {at->x, at->y - at->z * lift}, at->z, mark_->turned, come);
  }
}

}  // namespace nanommo::looks
