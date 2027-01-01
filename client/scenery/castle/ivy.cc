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
constexpr float kTall = 7.5f;

// In meters, and per square meter. Bigger and fewer than on a town's wall, for
// the triangles of a castle to stay few.
constexpr float kLeaf = 0.25f;
constexpr float kDensity = 28.0f;

// In meters, the molding round a window or a door.
constexpr float kFrame = 0.2f;

// In meters, how far leaves hang into an open arch.
constexpr float kInto = 0.16f;

// In meters of wall.
constexpr float kPiece = 8.0f;

world::Creeper CreeperOf(const castle::Look& look) {
  world::StoneWall wall;
  world::Creeper& creeper = *wall.mutable_creeper();
  creeper.set_share(look.ivied());
  creeper.set_height(kTall);
  creeper.set_leaf(kLeaf);
  creeper.set_density(kDensity);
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
             std::vector<Gap> gaps, bool arcade)
      : castle_(castle),
        courts_(courts),
        plinth_(frame.round() ? kTowerFoot : kWallFoot),
        frame_(frame),
        foot_(castle.crag().height()),
        top_(top - foot_),
        run_{0.0f, length},
        gaps_(std::move(gaps)),
        arcade_(arcade) {}

  float length() const override { return run_.to; }
  std::span<const WallLine::Run> runs() const override { return {&run_, 1}; }
  Vector3 At(float along, float out, float up) const override {
    return frame_.At(along, foot_ + up, out);
  }
  Vector3 Outward(float along) const override { return frame_.Out(along); }
  Vector3 Along(float along) const override { return frame_.Along(along); }

  // Over the plinth and the courses between two storeys.
  float Face(float up) const override {
    if (arcade_) {
      return 0.05f;
    }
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
    // Off the round numbers that edges lie on, where the last bit of a float
    // would decide.
    constexpr float kIn = 0.013f;
    const Vector3 before = frame_.At(along, foot_, 0.8f);
    const float x = before.x - castle_.x();
    const float z = before.z - castle_.z();
    return !courts_.Built(before.x, before.z, kIn) &&
           std::ranges::none_of(
               castle_.cloisters(), [&](const castle::Cloister& cloister) {
                 const castle::Rect& in = cloister.in();
                 return x > in.x0() + kIn && x < in.x1() - kIn &&
                        z > in.z0() + kIn && z < in.z1() - kIn;
               });
  }

  // Whether a leaf that grows at `along` hangs over a door or a window, or far
  // into an open arch.
  bool Covers(float along, const Leaf& leaf) const {
    const Vector3 root = frame_.At(along, foot_, 0.0f);
    const Vector3 way = frame_.Along(along);
    return std::ranges::any_of(gaps_, [&](const Gap& gap) {
      return std::ranges::any_of(
          std::array{leaf.face.a, leaf.face.b, leaf.face.c},
          [&](const Vector3& at) {
            const float u =
                along + Vector3DotProduct(Vector3Subtract(at, root), way);
            if (arcade_) {
              return std::abs(u - gap.middle) < gap.half - kInto &&
                     at.y < gap.High(u) - kInto;
            }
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
  bool arcade_;
};

}  // namespace

std::vector<IvyPatch> CastleIvy(const castle::Castle& placed) {
  std::vector<IvyPatch> patches;
  if (placed.look().ivied() <= 0.0f) {
    return patches;
  }
  // Planned at the origin and moved, since the rounding of a position hundreds
  // of meters away adds and removes whole stems.
  castle::Castle castle = placed;
  castle.set_x(0.0f);
  castle.set_z(0.0f);
  const CastlePlan plan = PlanOf(castle);
  const Courts courts(castle);
  const world::Creeper creeper = CreeperOf(castle.look());
  uint32_t seed = 5000;
  const auto grow = [&](const WallFrame& frame, float length, float top,
                        std::vector<Gap> gaps, bool arcade = false) {
    seed += 211;
    const CastleFace face(castle, courts, frame, length, top, std::move(gaps),
                          arcade);
    std::map<int, IvyPatch> grown;
    GrowCreepers(face, creeper, seed, [&](float along, const Leaf& leaf) {
      if (!face.Covers(along, leaf)) {
        IvyPatch& patch = grown[static_cast<int>(std::floor(along / kPiece))];
        patch.leaves.push_back(leaf);
      }
    });
    for (auto& [k, patch] : grown) {
      patch.at = face.At((static_cast<float>(k) + 0.5f) * kPiece, 0.0f, 0.0f);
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
  for (const castle::Cloister& cloister : castle.cloisters()) {
    const Arcade arcade = ArcadeOf(castle, cloister);
    grow(arcade.front, arcade.length, arcade.top, arcade.gaps, true);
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
  const Vector3 by{placed.x(), 0.0f, placed.z()};
  for (IvyPatch& patch : patches) {
    patch.at += by;
    for (Leaf& leaf : patch.leaves) {
      leaf.face.a += by;
      leaf.face.b += by;
      leaf.face.c += by;
    }
  }
  return patches;
}

}  // namespace nanommo
