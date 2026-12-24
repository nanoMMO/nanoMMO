#include "client/scenery/castle/ivy.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"
#include "client/scenery/shapes.h"
#include "common/content/buildings.h"
#include "common/content/castle.h"

namespace nanommo {

namespace {

// In meters, how far up most stems grow.
constexpr float kTall = 6.0f;

// In meters, the molding round a window or a door.
constexpr float kFrame = 0.2f;

// In meters of wall.
constexpr float kPatch = 8.0f;

world::Creeper CreeperOf(const castle::Look& look) {
  world::StoneWall wall;
  world::Creeper& creeper = *wall.mutable_creeper();
  creeper.set_share(look.ivied());
  creeper.set_height(kTall);
  const Color ivy = GetColor(look.ivy());
  for (const float shade : {0.75f, 1.0f, 1.4f}) {
    creeper.add_leaves(static_cast<uint32_t>(ColorToInt(Shade(ivy, shade))));
  }
  return Filled(wall).creeper();
}

// `up` counts from the court.
class CastleFace : public Trellis {
 public:
  CastleFace(const castle::Castle& castle, const Courts& courts,
             const WallFrame& frame, float length, float top,
             std::vector<Gap> gaps)
      : castle_(castle),
        courts_(courts),
        plinth_(frame.round() ? kTowerFoot : kWallFoot),
        frame_(frame),
        foot_(castle.crag().height()),
        top_(top - foot_),
        run_{0.0f, length},
        gaps_(std::move(gaps)) {}

  float length() const override { return run_.to; }
  std::span<const WallLine::Run> runs() const override { return {&run_, 1}; }
  Vector3 At(float along, float out, float up) const override {
    return frame_.At(along, foot_ + up, out);
  }
  Vector3 Outward(float along) const override { return frame_.Out(along); }
  Vector3 Along(float along) const override { return frame_.Along(along); }

  // Over the plinth and the courses between two storeys.
  float Face(float up) const override {
    constexpr float kCourse = 0.15f;
    float plinth = up < plinth_.front().x ? plinth_.front().y : 0.0f;
    for (std::size_t k = 0; k + 1 < plinth_.size(); ++k) {
      const Vector2& low = plinth_[k];
      const Vector2& high = plinth_[k + 1];
      if (up >= low.x && up < high.x) {
        plinth = std::lerp(low.y, high.y, (up - low.x) / (high.x - low.x));
      }
    }
    const float storey = castle_.storey();
    const float over = up + 0.1f - storey * std::round(up / storey);
    const float course =
        up < 0.5f * storey
            ? 0.0f
            : kCourse * std::clamp((0.36f - std::abs(over)) / 0.2f, 0.0f, 1.0f);
    return std::max(plinth, course);
  }
  float Surface(float /*along*/, float up) const override {
    return Face(up) + 0.03f;
  }
  float Top(float /*along*/) const override { return top_; }
  bool Crested() const override { return false; }

  // In the open, off the roofs of the cloisters.
  bool Stands(float along) const override {
    const Vector3 before = frame_.At(along, foot_, 0.8f);
    const float x = before.x - castle_.x();
    const float z = before.z - castle_.z();
    return !courts_.Built(before.x, before.z, 0.0f) &&
           std::ranges::none_of(castle_.cloisters(),
                                [&](const castle::Cloister& cloister) {
                                  const castle::Rect& in = cloister.in();
                                  return x > in.x0() && x < in.x1() &&
                                         z > in.z0() && z < in.z1();
                                });
  }

  // Whether a leaf that grows at `along` hangs over a door or a window.
  bool Covers(float along, const Leaf& leaf) const {
    const Vector3 root = frame_.At(along, foot_, 0.0f);
    const Vector3 way = frame_.Along(along);
    return std::ranges::any_of(gaps_, [&](const Gap& gap) {
      return std::ranges::any_of(
          std::array{leaf.face.a, leaf.face.b, leaf.face.c},
          [&](const Vector3& at) {
            const float u =
                along + Vector3DotProduct(Vector3Subtract(at, root), way);
            return std::abs(u - gap.middle) < gap.half + kFrame &&
                   at.y > gap.sill - kFrame && at.y < gap.top + kFrame;
          });
    });
  }

 private:
  const castle::Castle& castle_;
  const Courts& courts_;
  std::span<const Vector2> plinth_;
  WallFrame frame_;
  float foot_;
  float top_;
  WallLine::Run run_;
  std::vector<Gap> gaps_;
};

}  // namespace

std::vector<IvyPatch> CastleIvy(const castle::Castle& castle) {
  std::vector<IvyPatch> patches;
  if (castle.look().ivied() <= 0.0f) {
    return patches;
  }
  const CastlePlan plan = PlanOf(castle);
  const Courts courts(castle);
  const world::Creeper creeper = CreeperOf(castle.look());
  uint32_t seed = 5000;
  const auto grow = [&](const WallFrame& frame, float length, float top,
                        std::vector<Gap> gaps) {
    seed += 211;
    const CastleFace face(castle, courts, frame, length, top, std::move(gaps));
    std::map<int, IvyPatch> grown;
    GrowCreepers(face, creeper, seed, [&](float along, const Leaf& leaf) {
      if (!face.Covers(along, leaf)) {
        IvyPatch& patch = grown[static_cast<int>(std::floor(along / kPatch))];
        patch.leaves.push_back(leaf);
      }
    });
    for (auto& [k, patch] : grown) {
      patch.at = face.At((static_cast<float>(k) + 0.5f) * kPatch, 0.0f, 0.0f);
      patches.push_back(std::move(patch));
    }
  };
  for (const CastleWall& wall : plan.walls) {
    const bool rampart = wall.kind == CastleWall::Kind::kRampart;
    if (!rampart && wall.kind != CastleWall::Kind::kWing) {
      continue;
    }
    std::vector<Gap> gaps;
    std::ranges::transform(
        wall.openings, std::back_inserter(gaps),
        [](const CastleOpening& opening) { return GapOf(opening); });
    // Below the corbels of a rampart.
    const float top = rampart ? wall.high - 1.4f : wall.high - 0.5f;
    grow(FaceOf(wall, true), wall.length(), top, gaps);
    if (rampart) {
      grow(FaceOf(wall, false), wall.length(), top, gaps);
    }
  }
  for (const CastleRing& ring : plan.rings) {
    std::vector<Gap> gaps;
    std::ranges::transform(ring.openings, std::back_inserter(gaps),
                           [&](const CastleOpening& opening) {
                             return GapOf(opening, ring.outer);
                           });
    grow(WallFrame::Round({ring.x, 0.0f, ring.z}, ring.outer),
         2.0f * PI * ring.outer, ring.high - 1.0f, std::move(gaps));
  }
  return patches;
}

}  // namespace nanommo
