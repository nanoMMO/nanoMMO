#include "client/scenery/daises.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"
#include "common/content/world.h"
#include "common/terrain/dais.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Meters that the walls reach under the ground.
constexpr float kDeep = 0.6f;

// Lays the parts of one platform in the colors of the canyons.
class Mason {
 public:
  Mason(const Dais& dais, const world::Canyons& canyons, uint32_t seed)
      : dais_(dais),
        floor_(canyons.floor()),
        sides_(ColorOf(canyons.sides())),
        tops_(ColorOf(canyons.tops())),
        seed_(seed) {}

  // The square, as slabs with a gap between them over a darker body.
  CanyonPiece Body() const {
    constexpr float kSlab = 3.0f;
    constexpr float kGap = 0.06f;
    constexpr float kThick = 0.3f;
    constexpr float kLip = 0.12f;
    CanyonPiece piece = At({.x = 0.0f, .z = 0.0f});
    const Frame frame = FrameAt(piece.at, 0.0f);
    const float half = dais_.half;
    AddBox(piece.faces, frame, {-half, -kDeep, -half},
           {half, dais_.rise - kGap, half}, Glass(sides_, 0.9f));
    const int slabs = static_cast<int>(std::lround(2.0f * half / kSlab));
    const float wide = 2.0f * half / static_cast<float>(slabs);
    for (int row = 0; row < slabs; ++row) {
      for (int column = 0; column < slabs; ++column) {
        const float x = -half + wide * static_cast<float>(column);
        const float z = -half + wide * static_cast<float>(row);
        const float left = column == 0 ? -kLip : kGap / 2.0f;
        const float right = column == slabs - 1 ? -kLip : kGap / 2.0f;
        const float back = row == 0 ? -kLip : kGap / 2.0f;
        const float front = row == slabs - 1 ? -kLip : kGap / 2.0f;
        const float shade = 0.85f + 0.3f * Roll(seed_, row * slabs + column, 0);
        AddBox(piece.faces, frame, {x + left, dais_.rise - kThick, z + back},
               {x + wide - right, dais_.rise, z + wide - front},
               Glass(sides_, shade), Glass(tops_, shade));
      }
    }
    return piece;
  }

  // One flight, whose steps cross the slope that players walk on halfway.
  CanyonPiece Stairs(float yaw) const {
    constexpr float kStep = 0.2f;
    const int steps = static_cast<int>(std::lround(dais_.rise / kStep));
    const Vector3 out = FrameAt({}, yaw).ahead;
    const float middle = dais_.half + dais_.run / 2.0f;
    CanyonPiece piece = At({.x = middle * out.x, .z = middle * out.z});
    const Frame frame = FrameAt({dais_.middle.x, floor_, dais_.middle.z}, yaw);
    const float half = dais_.stairs / 2.0f;
    for (int k = 0; k < steps; ++k) {
      const float along = static_cast<float>(k) / static_cast<float>(steps);
      const float deep = dais_.run / static_cast<float>(steps);
      const float far = dais_.reach() - dais_.run * along;
      const float high =
          dais_.rise * (along + 0.5f / static_cast<float>(steps));
      AddBox(piece.faces, frame, {-half, -kDeep, dais_.half}, {half, high, far},
             Glass(sides_, 0.8f + 0.1f * (k % 2)),
             Glass(tops_, 0.9f + 0.2f * Roll(seed_ + 7, k, 0)));
      // The cheeks fall with the steps.
      for (const float side : {-1.0f, 1.0f}) {
        const float inner = side * half;
        const float outer = side * (half + Dais::kCheek);
        AddBox(piece.faces, frame, {std::min(inner, outer), -kDeep, far - deep},
               {std::max(inner, outer), high + kStep, far},
               Glass(sides_, 1.05f));
      }
    }
    return piece;
  }

  // Two blocks, of which the upper one is wider and carries a bowl of fire.
  CanyonPiece Post(const Place& at) const {
    constexpr float kCap = 0.22f;
    constexpr float kOver = 0.08f;
    CanyonPiece piece =
        At({.x = at.x - dais_.middle.x, .z = at.z - dais_.middle.z});
    const Frame frame = FrameAt(piece.at, 0.0f);
    const float half = dais_.post / 2.0f;
    const float top = dais_.rise + dais_.post_height;
    AddBox(piece.faces, frame, {-half, -kDeep, -half}, {half, top - kCap, half},
           Glass(sides_, 1.0f));
    AddBox(piece.faces, frame, {-half - kOver, top - kCap, -half - kOver},
           {half + kOver, top, half + kOver}, Glass(sides_, 1.15f),
           Glass(tops_, 1.1f));
    return piece;
  }

  CanyonPiece Pillar(const Place& at, int index) const {
    constexpr float kPlinth = 0.9f;
    constexpr int kSides = 8;
    CanyonPiece piece =
        At({.x = at.x - dais_.middle.x, .z = at.z - dais_.middle.z});
    const Frame frame = FrameAt(piece.at, 0.0f);
    const float half = dais_.pillar / 2.0f;
    const float top = dais_.rise + dais_.pillar_height;
    AddBox(piece.faces, frame, {-half, -kDeep, -half},
           {half, dais_.rise + kPlinth, half}, Glass(sides_, 1.0f),
           Glass(tops_, 1.0f));
    // Rings from the plinth to the shoulder, of which the last is uneven.
    const std::array<float, 3> heights = {
        dais_.rise + kPlinth, dais_.rise + kPlinth + 0.5f, 0.8f * top};
    const std::array<float, 3> radii = {0.98f * half, 0.84f * half,
                                        0.7f * half};
    const auto corner = [&](std::size_t ring, int k) {
      const float turn =
          kTurn * (static_cast<float>(k % kSides) + 0.5f) / kSides;
      const float uneven =
          ring + 1 == heights.size()
              ? 1.6f * (Roll(seed_ + 11, 10 * index + k % kSides, 1) - 0.5f)
              : 0.0f;
      return frame.At(radii[ring] * std::sin(turn), heights[ring] + uneven,
                      radii[ring] * std::cos(turn));
    };
    const Vector3 tip = frame.At(0.25f * half, top, -0.2f * half);
    for (int k = 0; k < kSides; ++k) {
      const float shade = 0.75f + 0.5f * Roll(seed_ + 13, 10 * index + k, 0);
      for (std::size_t ring = 0; ring + 1 < heights.size(); ++ring) {
        const Vector3 inside = frame.At(0.0f, heights[ring], 0.0f);
        const Color color = Glass(sides_, shade);
        AddFacing(piece.faces, corner(ring, k), corner(ring, k + 1),
                  corner(ring + 1, k + 1), inside, color);
        AddFacing(piece.faces, corner(ring, k), corner(ring + 1, k + 1),
                  corner(ring + 1, k), inside, color);
      }
      AddFacing(piece.faces, corner(2, k), corner(2, k + 1), tip,
                frame.At(0.0f, 0.7f * top, 0.0f), Glass(tops_, shade));
    }
    return piece;
  }

 private:
  // From the middle of the platform.
  CanyonPiece At(const Place& off) const {
    return {.at = {dais_.middle.x + off.x, floor_, dais_.middle.z + off.z}};
  }

  static Color Glass(Color color, float shade) {
    Color glass = Shade(color, shade);
    glass.a = kGlass;
    return glass;
  }

  const Dais& dais_;
  float floor_;
  Color sides_;
  Color tops_;
  uint32_t seed_;
};

}  // namespace

std::vector<CanyonPiece> Daises(const world::Canyons& canyons) {
  std::vector<CanyonPiece> pieces;
  uint32_t seed = 5380;
  for (const world::Canyons::Court& court : canyons.courts()) {
    if (!court.has_dais()) {
      continue;
    }
    const Dais dais = DaisOf(court);
    const Mason mason(dais, canyons, seed++);
    pieces.push_back(mason.Body());
    for (int side = 0; side < 4; ++side) {
      pieces.push_back(mason.Stairs(kTurn * static_cast<float>(side) / 4.0f));
    }
    const std::array<Place, 4> pillars = dais.Pillars();
    for (int k = 0; k < static_cast<int>(pillars.size()); ++k) {
      pieces.push_back(mason.Pillar(pillars[k], k));
    }
    if (dais.post > 0.0f) {
      for (const Place& post : dais.Posts()) {
        pieces.push_back(mason.Post(post));
      }
    }
  }
  return pieces;
}

}  // namespace nanommo
