#include "client/scenery/stone_wall.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/ground.h"
#include "client/scenery/rolls.h"
#include "client/scenery/shapes.h"
#include "client/scenery/wall_line.h"
#include "common/content/buildings.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Meters of wall in one WallPiece.
constexpr float kPiece = 2.0f;

// Meters from the face back to the mortar between the blocks.
constexpr float kMortar = 0.03f;

// The highest that Overgrown() in world.frag has the ground climb.
constexpr float kReach = 0.87f;

float Smooth(float from, float to, float value) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

Color Warmed(Color color, float warm) {
  const auto by = [](unsigned char part, float times) {
    return static_cast<unsigned char>(
        std::clamp(static_cast<float>(part) * times, 0.0f, 255.0f));
  };
  return {by(color.r, 1.0f + warm), by(color.g, 1.0f + 0.3f * warm),
          by(color.b, 1.0f - warm), color.a};
}

// How thick moss grows round a place, from 0 to 1.
float MossAt(const world::StoneWall& wall, LocalPlace at) {
  return Smooth(-0.32f, 0.32f,
                Fractal(wall.seed() + 81, at.x / 4.2f, at.z / 4.2f, 2) +
                    0.8f * (wall.moss_share() - 0.5f));
}

// Area of the wall rebuilt later in brick or in small pale stones.
struct Repair {
  float along = 0.0f;
  float up = 0.0f;
  float half_along = 0.0f;
  float half_up = 0.0f;
  bool brick = false;
};

class Mason {
 public:
  Mason(const Terrain& terrain, const world::Town& town)
      : wall_(Filled(town.stone_wall())),
        terrain_(terrain),
        line_(terrain, town),
        shape_(wall_),
        seed_(wall_.seed()),
        stone_(ColorOf(wall_.stone())),
        mortar_(ColorOf(wall_.mortar())),
        moss_(ColorOf(wall_.moss())),
        half_(wall_.thickness() / 2.0f),
        way_in_(town.way_in()) {
    pieces_.resize(static_cast<std::size_t>(line_.length() / kPiece) + 1);
    for (std::size_t k = 0; k < pieces_.size(); ++k) {
      const float along = (static_cast<float>(k) + 0.5f) * kPiece;
      pieces_[k].at = line_.At(along, 0.0f, 0.0f);
      pieces_[k].out = line_.Outward(along);
    }
  }

  std::vector<WallPiece> Build() {
    PlaceRepairs();
    PlaceSpouts();
    PlaceButtresses();
    for (const WallLine::Run& run : line_.runs()) {
      LayCore(run);
      for (const float side : {1.0f, -1.0f}) {
        LayFace(run, side);
        LayFooting(run, side);
      }
      LayTop(run);
      LayMerlons(run);
      LayPiers(run);
    }
    for (const WallShape::Buttress& buttress : shape_.buttresses()) {
      LayButtress(buttress);
    }
    for (const auto& [along, up] : spouts_) {
      LaySpout(along, up);
    }
    const LeafSink sink = [this](float along, const Leaf& leaf) {
      PieceAt(along).leaves.push_back(leaf);
    };
    if (wall_.has_creeper()) {
      GrowCreepers(line_, shape_, wall_, sink);
    }
    PlantTufts(sink);
    std::erase_if(pieces_,
                  [](const WallPiece& piece) { return piece.stones.empty(); });
    return std::move(pieces_);
  }

 private:
  struct Spot {
    float along = 0.0f;
    float up = 0.0f;
  };

  WallPiece& PieceAt(float along) {
    const float round =
        along - line_.length() * std::floor(along / line_.length());
    return pieces_[std::min(static_cast<std::size_t>(round / kPiece),
                            pieces_.size() - 1)];
  }

  // `deep` is from the face outward.
  Vector3 OnFace(float side, Spot at, float deep) const {
    return line_.At(at.along, side * (shape_.Face(at.up) + deep), at.up);
  }

  // Of one block, by where it is.
  Color StoneColor(Rolls& rolls, Spot at, float side) const {
    const float value = rolls.Between(0.84f, 1.13f);
    const float warm = rolls.Chance(0.16f) ? rolls.Between(0.03f, 0.1f)
                                           : rolls.Between(-0.04f, 0.03f);
    // Damp at the foot, and stained below a spout.
    float wet = 0.1f * std::exp(-std::max(at.up, 0.0f) / 0.7f);
    if (side > 0.0f) {
      for (const Spot& spout : spouts_) {
        const float off = std::abs(spout.along - at.along);
        if (at.up < spout.up) {
          wet = std::max(wet, 0.34f * (1.0f - Smooth(0.15f, 0.75f, off)));
        }
      }
    }
    Color color = Shade(Warmed(stone_, warm), value * (1.0f - wet));
    const float mossy =
        0.5f * wall_.moss_share() * std::exp(-std::max(at.up, 0.0f) / 1.6f) +
        wet;
    if (rolls.Chance(mossy)) {
      color = ColorLerp(color, moss_, rolls.Between(0.1f, 0.3f));
    }
    return color;
  }

  // A block's front as an outline on the face, counterclockwise from the lower
  // left. It stands `proud` of the face, beveled round the edge.
  void AddStone(float side, const std::vector<Spot>& outline, float proud,
                float bevel, Color color) {
    Spot middle;
    for (const Spot& at : outline) {
      middle.along += at.along / static_cast<float>(outline.size());
      middle.up += at.up / static_cast<float>(outline.size());
    }
    std::vector<Vector3> back;
    std::vector<Vector3> front;
    for (const Spot& at : outline) {
      const float away = std::max(
          std::hypot(at.along - middle.along, at.up - middle.up), 1e-3f);
      const float in = std::min(bevel / away, 0.6f);
      back.push_back(OnFace(side, at, -kMortar - 0.02f));
      front.push_back(OnFace(side,
                             {std::lerp(at.along, middle.along, in),
                              std::lerp(at.up, middle.up, in)},
                             proud));
    }
    std::vector<Face>& faces = PieceAt(middle.along).stones;
    const Vector3 inside = OnFace(side, middle, -0.6f);
    // On the upper edges, where water stays.
    const bool mossy = Roll(seed_ + 13, static_cast<int>(50.0f * middle.along),
                            static_cast<uint32_t>(50.0f * (middle.up + 1.0f))) <
                       1.2f *
                           MossAt(wall_, terrain_.Local(inside.x, inside.z)) *
                           std::exp(-std::max(middle.up - 0.4f, 0.0f) / 1.5f);
    for (std::size_t k = 0; k < outline.size(); ++k) {
      const std::size_t next = (k + 1) % outline.size();
      const float rises =
          (outline[next].along - outline[k].along) /
          std::max(std::hypot(outline[next].along - outline[k].along,
                              outline[next].up - outline[k].up),
                   1e-3f);
      const Color edge =
          mossy && rises < -0.6f ? moss_ : Shade(color, 0.93f - 0.11f * rises);
      AddFacing(faces, back[k], back[next], front[next], inside, edge);
      AddFacing(faces, back[k], front[next], front[k], inside, edge);
    }
    for (std::size_t k = 1; k + 1 < front.size(); ++k) {
      AddFacing(faces, front[0], front[k], front[k + 1], inside, color);
    }
  }

  // Worked with a hammer, so out of true, with corners knocked off.
  std::vector<Spot> Outline(Rolls& rolls, std::array<Spot, 4> corners,
                            float chips) const {
    Spot middle;
    for (const Spot& at : corners) {
      middle.along += at.along / 4.0f;
      middle.up += at.up / 4.0f;
    }
    const float off = 0.028f * wall_.uneven();
    const float tilt = wall_.uneven() * rolls.Between(-0.035f, 0.035f);
    std::vector<Spot> outline;
    for (std::size_t k = 0; k < corners.size(); ++k) {
      Spot& at = corners[k];
      const float right = at.along - middle.along;
      const float over = at.up - middle.up;
      at.along += rolls.Between(-off, off) - tilt * over;
      at.up += rolls.Between(-off, off) + tilt * right;
    }
    for (std::size_t k = 0; k < corners.size(); ++k) {
      const Spot& at = corners[k];
      const Spot& before = corners[(k + 3) % 4];
      const Spot& after = corners[(k + 1) % 4];
      const bool upper = k >= 2;
      if (!rolls.Chance(upper ? chips : 0.55f * chips)) {
        outline.push_back(at);
        continue;
      }
      const auto toward = [&](const Spot& other) {
        const float length =
            std::hypot(other.along - at.along, other.up - at.up);
        const float share = std::min(
            rolls.Between(0.06f, 0.17f) / std::max(length, 1e-3f), 0.42f);
        return Spot{std::lerp(at.along, other.along, share),
                    std::lerp(at.up, other.up, share)};
      };
      outline.push_back(toward(before));
      outline.push_back(toward(after));
    }
    return outline;
  }

  const Repair* RepairAt(Spot at) const {
    for (const Repair& repair : repairs_) {
      const float along = (at.along - repair.along) / repair.half_along;
      const float up = (at.up - repair.up) / repair.half_up;
      if (along * along + up * up < 1.0f) {
        return &repair;
      }
    }
    return nullptr;
  }

  // Rows of small stones or bricks in the place of one block.
  void Relay(float side, const std::array<Spot, 4>& corners,
             const Repair& repair, int thing) {
    Rolls rolls(seed_ + 7, thing);
    const Color brick = ColorOf(wall_.brick());
    const float tall = repair.brick ? 0.125f : 0.24f;
    const float wide = repair.brick ? 0.29f : 0.4f;
    const float length = corners[1].along - corners[0].along;
    const float height = corners[3].up - corners[0].up;
    const int rows = std::max(1, static_cast<int>(std::lround(height / tall)));
    const auto at = [&](float u, float v) {
      return Spot{
          std::lerp(std::lerp(corners[0].along, corners[1].along, u),
                    std::lerp(corners[3].along, corners[2].along, u), v),
          std::lerp(std::lerp(corners[0].up, corners[1].up, u),
                    std::lerp(corners[3].up, corners[2].up, u), v)};
    };
    for (int row = 0; row < rows; ++row) {
      const float low = (static_cast<float>(row) + 0.05f) / rows;
      const float high = (static_cast<float>(row) + 0.95f) / rows;
      float from = 0.0f;
      const float half = row % 2 == 0 ? 1.0f : 0.5f;
      for (bool first = true; from < 1.0f; first = false) {
        float to =
            from + (first ? half : 1.0f) * wide *
                       (repair.brick ? 1.0f : rolls.Between(0.7f, 1.4f)) /
                       length;
        if (to > 1.0f - 0.4f * wide / length) {
          to = 1.0f;
        }
        const float gap = 0.008f / length;
        const float shade = rolls.Between(0.8f, 1.14f);
        const Color color =
            repair.brick
                ? Shade(Warmed(brick, rolls.Between(-0.06f, 0.06f)), shade)
                : Shade(Warmed(stone_, 0.1f), 1.12f * shade);
        AddStone(side,
                 {at(from + gap, low), at(to - gap, low), at(to - gap, high),
                  at(from + gap, high)},
                 rolls.Between(-0.012f, 0.012f), 0.014f, color);
        from = to;
      }
    }
  }

  void LayBlock(float side, std::array<Spot, 4> corners, int thing,
                bool quoin) {
    Rolls rolls(seed_, thing);
    const Spot middle{0.25f * (corners[0].along + corners[1].along +
                               corners[2].along + corners[3].along),
                      0.25f * (corners[0].up + corners[1].up + corners[2].up +
                               corners[3].up)};
    if (const Repair* repair = side > 0.0f ? RepairAt(middle) : nullptr;
        repair != nullptr && !quoin) {
      Relay(side, corners, *repair, thing);
      return;
    }
    const float joint =
        std::lerp(0.012f, rolls.Between(0.012f, 0.034f), wall_.uneven());
    for (std::size_t k = 0; k < 4; ++k) {
      corners[k].along += k == 0 || k == 3 ? joint : -joint;
      corners[k].up += k < 2 ? joint : -joint;
    }
    const float worn = wall_.worn();
    if (!quoin && middle.up > 0.9f && rolls.Chance(0.045f * worn)) {
      LeaveHole(side, corners, thing);
      return;
    }
    const float proud =
        quoin ? rolls.Between(0.045f, 0.07f)
              : std::lerp(0.02f, rolls.Between(-0.012f, 0.06f), wall_.uneven());
    const Color color = StoneColor(rolls, middle, side);
    AddStone(side, Outline(rolls, corners, 0.6f * worn), proud,
             quoin ? 0.05f : rolls.Between(0.03f, 0.055f),
             quoin ? Shade(color, 1.07f) : color);
  }

  void LeaveHole(float side, const std::array<Spot, 4>& corners, int thing) {
    std::array<Vector3, 4> back;
    for (std::size_t k = 0; k < 4; ++k) {
      back[k] = OnFace(side, corners[k], -kMortar + 0.006f);
    }
    const Spot middle{0.5f * (corners[0].along + corners[2].along),
                      0.5f * (corners[0].up + corners[2].up)};
    AddPanel(PieceAt(middle.along).stones, back[0], back[1], back[2], back[3],
             Vector3Scale(line_.Outward(middle.along), side),
             Shade(mortar_, 0.62f));
    if (side > 0.0f) {
      holes_.push_back({middle.along, corners[0].up});
    }
    // The stone lies below, on the ground.
    Rolls rolls(seed_ + 9, thing);
    if (rolls.Chance(0.6f)) {
      AddBoulder(side, middle.along + rolls.Between(-0.5f, 0.5f),
                 rolls.Between(0.14f, 0.24f), rolls.Between(0.14f, 0.26f),
                 rolls.Between(0.24f, 0.4f), thing + 5);
    }
  }

  void LayFace(const WallLine::Run& run, float side) {
    const float usual = wall_.block();
    const float uneven = wall_.uneven();
    std::vector<float> below;
    for (int c = 0; c < shape_.courses(); ++c) {
      Rolls rolls(seed_ + (side > 0.0f ? 101 : 202),
                  c + 64 * static_cast<int>(run.from));
      std::vector<float> joints;
      // Quoins are long and short in turn.
      const float quoin = (c % 2 == 0 ? 1.0f : 0.6f) * 0.95f;
      float along = run.from;
      if (uneven <= 0.0f && c % 2 == 1) {
        along += 0.5f * usual;
      }
      for (int nth = 0; along < run.to - 0.05f; ++nth) {
        float length = 0.0f;
        const bool first = nth == 0;
        for (int again = 0; again < 4; ++again) {
          const float roll = rolls.Between(0.0f, 1.0f);
          length = usual * std::lerp(1.0f,
                                     0.42f + 1.15f * roll * roll + 0.28f * roll,
                                     uneven);
          const float joint = along + length;
          if (std::ranges::none_of(below, [&](float other) {
                return std::abs(other - joint) < 0.11f;
              })) {
            break;
          }
        }
        if (first) {
          length = quoin;
        }
        const float left = run.to - along;
        bool last = false;
        if (left < quoin + 0.35f) {
          length = left;
          last = true;
        } else {
          length = std::min(length, left - quoin);
        }
        const float to = along + length;
        joints.push_back(to);
        LayBetween(side, along, to, c, first || last);
        along = to;
      }
      below = std::move(joints);
    }
  }

  // The block or the two of a course between two joints.
  void LayBetween(float side, float from, float to, int course, bool quoin) {
    const float middle = 0.5f * (from + to);
    if (course >= shape_.courses() - shape_.Lost(middle) ||
        !line_.Stands(middle)) {
      return;
    }
    const int thing = (side > 0.0f ? 0 : 1 << 20) + 4096 * course +
                      static_cast<int>(8.0f * from);
    std::array<Spot, 4> corners = {Spot{from, shape_.Edge(course, from)},
                                   Spot{to, shape_.Edge(course, to)},
                                   Spot{to, shape_.Edge(course + 1, to)},
                                   Spot{from, shape_.Edge(course + 1, from)}};
    const float left = corners[3].up - corners[0].up;
    const float right = corners[2].up - corners[1].up;
    const float height = 0.5f * (left + right);
    if (std::min(left, right) < 0.09f) {
      return;
    }
    Rolls rolls(seed_ + 3, thing);
    const float uneven = wall_.uneven();
    const float length = to - from;
    if (!quoin && uneven > 0.0f &&
        height > 1.18f * wall_.course() * (rolls.Chance(0.3f) ? 0.8f : 1.0f)) {
      // Two thin ones in a thick course.
      const float share = rolls.Between(0.36f, 0.64f);
      const Spot a{from, std::lerp(corners[0].up, corners[3].up, share)};
      const Spot b{to, std::lerp(corners[1].up, corners[2].up,
                                 share + rolls.Between(-0.05f, 0.05f))};
      LayBlock(side, {corners[0], corners[1], b, a}, thing + (1 << 21), false);
      LayBlock(side, {a, b, corners[2], corners[3]}, thing + (1 << 22), false);
      return;
    }
    if (!quoin && length > 0.6f && rolls.Chance(0.2f * uneven)) {
      // Small stones fill the gap beside a short one.
      const float gap = rolls.Between(0.13f, 0.21f);
      const float edge = to - gap;
      const Spot low{edge, std::lerp(corners[0].up, corners[1].up,
                                     (edge - from) / length)};
      const Spot high{edge, std::lerp(corners[3].up, corners[2].up,
                                      (edge - from) / length)};
      LayBlock(side, {corners[0], low, high, corners[3]}, thing, false);
      const int stones = height > 0.4f ? 3 : 2;
      for (int k = 0; k < stones; ++k) {
        const float down = static_cast<float>(k) / stones;
        const float up = static_cast<float>(k + 1) / stones;
        LayBlock(side,
                 {Spot{edge, std::lerp(low.up, high.up, down)},
                  Spot{to, std::lerp(corners[1].up, corners[2].up, down)},
                  Spot{to, std::lerp(corners[1].up, corners[2].up, up)},
                  Spot{edge, std::lerp(low.up, high.up, up)}},
                 thing + (1 << 23) + k, false);
      }
      return;
    }
    LayBlock(side, corners, thing, quoin);
  }

  // Everything behind the blocks, in mortar.
  void LayCore(const WallLine::Run& run) {
    constexpr float kLong = 0.85f;
    const int from = static_cast<int>(std::floor(run.from / kLong));
    const int to = static_cast<int>(std::ceil(run.to / kLong));
    float before = -10.0f;
    for (int k = from; k < to; ++k) {
      const float a = std::max(run.from, kLong * static_cast<float>(k));
      const float b = std::min(run.to, kLong * static_cast<float>(k + 1));
      const float middle = 0.5f * (a + b);
      if (b - a < 0.01f || !line_.Stands(middle)) {
        before = -10.0f;
        continue;
      }
      std::vector<Face>& faces = PieceAt(middle).stones;
      const int top = shape_.courses() - shape_.Lost(middle);
      const auto high = [&](float along) {
        return shape_.Edge(top, along) - 0.03f;
      };
      const float low = std::min(
          {-0.35f, line_.Floor(a, half_) - 0.3f, line_.Floor(b, half_) - 0.3f,
           line_.Floor(a, -half_) - 0.3f, line_.Floor(b, -half_) - 0.3f});
      const auto corner = [&](float along, float side, float up) {
        return line_.At(along, side * (shape_.Face(up) - kMortar), up);
      };
      const Vector3 out = line_.Outward(middle);
      for (const float side : {1.0f, -1.0f}) {
        AddPanel(faces, corner(a, side, low), corner(b, side, low),
                 corner(b, side, high(b)), corner(a, side, high(a)),
                 Vector3Scale(out, side), mortar_);
      }
      AddPanel(faces, corner(a, -1.0f, high(a)), corner(b, -1.0f, high(b)),
               corner(b, 1.0f, high(b)), corner(a, 1.0f, high(a)),
               {0.0f, 1.0f, 0.0f}, Shade(mortar_, 1.15f));
      // The broken end of a taller part.
      const Vector3 along = Vector3Normalize(
          Vector3Subtract(line_.At(b, 0.0f, 0.0f), line_.At(a, 0.0f, 0.0f)));
      const float next =
          k + 1 < to
              ? shape_.Top(kLong * (static_cast<float>(k) + 1.5f)) - 0.03f
              : -10.0f;
      if (before < high(a) - 0.05f) {
        const float foot = std::max(before - 0.05f, low);
        AddPanel(faces, corner(a, -1.0f, foot), corner(a, 1.0f, foot),
                 corner(a, 1.0f, high(a)), corner(a, -1.0f, high(a)),
                 Vector3Negate(along), Shade(mortar_, 1.05f));
      }
      if (next < high(b) - 0.05f) {
        const float foot = std::max(next - 0.05f, low);
        AddPanel(faces, corner(b, -1.0f, foot), corner(b, 1.0f, foot),
                 corner(b, 1.0f, high(b)), corner(b, -1.0f, high(b)), along,
                 Shade(mortar_, 1.05f));
      }
      before = high(b);
    }
  }

  // A rounded stone against the wall, `deep` past the face of the wall.
  void AddBoulder(float side, float along, float half, float tall, float deep,
                  int thing) {
    constexpr int kSides = 7;
    Rolls rolls(seed_ + 11, thing);
    const float face = shape_.Face(0.0f);
    const float floor = line_.Floor(along, side * (face + 0.5f * deep));
    const auto at = [&](float right, float up, float out) {
      return line_.At(along + right, side * (face + out), floor + up);
    };
    std::array<Vector3, kSides> back;
    std::array<Vector3, kSides> front;
    const float turn = rolls.Between(-0.2f, 0.2f);
    for (int k = 0; k < kSides; ++k) {
      const float angle = turn + kTurn * static_cast<float>(k) / kSides;
      const float round = rolls.Between(0.88f, 1.1f);
      const auto squared = [](float v) {
        return std::copysign(std::pow(std::abs(v), 0.72f), v);
      };
      const float right = half * round * squared(std::cos(angle));
      const float up = 0.5f * tall +
                       (0.5f * tall + 0.12f) * round * squared(std::sin(angle));
      const float in = rolls.Between(0.6f, 0.74f);
      back.at(k) = at(right, up, -kMortar - 0.03f);
      front.at(k) = at(in * right, 0.5f * tall + in * (up - 0.5f * tall),
                       deep * rolls.Between(0.72f, 1.0f));
    }
    const Vector3 middle =
        at(0.1f * half, 0.55f * tall, deep * rolls.Between(1.0f, 1.12f));
    const Vector3 inside = at(0.0f, 0.5f * tall, -0.5f);
    const Color color = StoneColor(rolls, {along, 0.2f}, side);
    std::vector<Face>& faces = PieceAt(along).stones;
    for (int k = 0; k < kSides; ++k) {
      const int next = (k + 1) % kSides;
      const Color edge = Shade(
          color,
          front.at(k).y + front.at(next).y > 2.0f * middle.y ? 1.05f : 0.88f);
      AddFacing(faces, back.at(k), back.at(next), front.at(next), inside, edge);
      AddFacing(faces, back.at(k), front.at(next), front.at(k), inside, edge);
      AddFacing(faces, middle, front.at(k), front.at(next), inside, color);
    }
  }

  void LayFooting(const WallLine::Run& run, float side) {
    if (wall_.footing() <= 0.0f) {
      return;
    }
    const float size = wall_.footing();
    Rolls rolls(seed_ + (side > 0.0f ? 303 : 404), static_cast<int>(run.from));
    float along = run.from + 0.1f;
    for (int nth = 0; along < run.to - 0.3f; ++nth) {
      const float half = size * rolls.Between(0.42f, 0.95f);
      const float middle = along + half;
      along += 2.0f * half * rolls.Between(0.84f, 0.98f);
      if (middle + half > run.to || !line_.Stands(middle) ||
          rolls.Chance(0.14f)) {
        continue;
      }
      AddBoulder(side, middle, half, size * rolls.Between(0.55f, 1.3f),
                 rolls.Between(0.07f, 0.17f) * (side > 0.0f ? 1.0f : 0.7f),
                 static_cast<int>(side) * 4000 + 16 * nth +
                     31 * static_cast<int>(run.from));
    }
  }

  // Between two places along the wall, `in` and `out` from the center line.
  struct Rough {
    float from, to, in, out, low, high;
    float slope = 0.0f;
  };

  // A block that's free on all sides.
  void AddRough(const Rough& block, Color color, Rolls& rolls) {
    const float bevel = std::min({0.05f, 0.25f * (block.to - block.from),
                                  0.25f * (block.out - block.in),
                                  0.35f * (block.high - block.low)});
    const float off = 0.025f * wall_.uneven();
    const std::array<Vector2, 4> plan = {Vector2{block.from, block.in},
                                         {block.to, block.in},
                                         {block.to, block.out},
                                         {block.from, block.out}};
    std::array<std::array<Vector3, 4>, 3> rings;
    const float middle = 0.5f * (block.from + block.to);
    const float centre = 0.5f * (block.in + block.out);
    for (std::size_t k = 0; k < 4; ++k) {
      const float along = plan[k].x + rolls.Between(-off, off);
      const float out = plan[k].y + rolls.Between(-off, off);
      const float drop = k >= 2 ? block.slope : 0.0f;
      const float high = block.high - drop + rolls.Between(-off, off);
      const auto pull = [](float v, float to, float by) {
        return v + std::copysign(std::min(by, std::abs(to - v)), to - v);
      };
      rings[0][k] = line_.At(along, out, block.low);
      rings[1][k] = line_.At(along, out, high - bevel);
      rings[2][k] =
          line_.At(pull(along, middle, bevel), pull(out, centre, bevel), high);
    }
    std::vector<Face>& faces = PieceAt(middle).stones;
    const Vector3 inside = line_.At(
        middle, centre, 0.5f * (block.low + block.high) - 0.5f * block.slope);
    for (std::size_t ring = 0; ring < 2; ++ring) {
      for (std::size_t k = 0; k < 4; ++k) {
        const std::size_t next = (k + 1) % 4;
        const Color part = ring == 0 ? color : Shade(color, 1.05f);
        AddFacing(faces, rings[ring][k], rings[ring][next],
                  rings[ring + 1][next], inside, part);
        AddFacing(faces, rings[ring][k], rings[ring + 1][next],
                  rings[ring + 1][k], inside, part);
      }
    }
    AddFacing(faces, rings[2][0], rings[2][1], rings[2][2], inside,
              Shade(color, 1.1f));
    AddFacing(faces, rings[2][0], rings[2][2], rings[2][3], inside,
              Shade(color, 1.1f));
  }

  // Slabs over the walkway, worn hollow and mossy.
  void LayTop(const WallLine::Run& run) {
    for (const bool outer : {true, false}) {
      Rolls rolls(seed_ + (outer ? 505 : 606), static_cast<int>(run.from));
      float along = run.from;
      while (along < run.to - 0.05f) {
        float length = rolls.Between(0.55f, 1.35f);
        if (run.to - along - length < 0.5f) {
          length = run.to - along;
        }
        const float middle = along + 0.5f * length;
        const float from = along;
        along += length;
        const int lost = shape_.Lost(middle);
        if (!line_.Stands(middle) || lost != shape_.Lost(from + 0.02f) ||
            lost != shape_.Lost(along - 0.02f) ||
            rolls.Chance((lost > 0 ? 0.5f : 0.1f) * wall_.worn())) {
          continue;
        }
        const float up = shape_.Edge(shape_.courses() - lost, middle);
        const float face = shape_.Face(up);
        const float split = 0.12f * half_ + rolls.Between(-0.1f, 0.1f);
        const float over = rolls.Between(0.0f, 0.075f);
        Color color =
            Shade(StoneColor(rolls, {middle, up}, outer ? 1.0f : -1.0f), 1.03f);
        if (rolls.Chance(1.4f * wall_.moss_share())) {
          color = ColorLerp(color, moss_, rolls.Between(0.3f, 0.7f));
        }
        const float thick = rolls.Between(0.1f, 0.19f);
        AddRough({.from = from + 0.012f,
                  .to = along - 0.012f,
                  .in = outer ? split + 0.012f : -face - over,
                  .out = outer ? face + over : split - 0.012f,
                  .low = up - 0.06f,
                  .high = up + thick},
                 color, rolls);
      }
    }
  }

  void LayMerlons(const WallLine::Run& run) {
    if (wall_.merlon() <= 0.0f) {
      return;
    }
    const float room = run.to - run.from;
    const float every = wall_.merlon_length() + wall_.crenel();
    const int count = static_cast<int>(room / every);
    const float gap = room / static_cast<float>(std::max(count, 1));
    for (int m = 0; m < count; ++m) {
      Rolls rolls(seed_ + 707, m + 512 * static_cast<int>(run.from));
      const float middle = run.from + gap * (static_cast<float>(m) + 0.5f) +
                           wall_.uneven() * rolls.Between(-0.1f, 0.1f);
      const float half =
          0.5f * wall_.merlon_length() *
          std::lerp(1.0f, rolls.Between(0.84f, 1.1f), wall_.uneven());
      const float broken = rolls.Between(0.0f, 1.0f);
      const float worn = wall_.worn();
      if (shape_.Lost(middle) > 0 || !line_.Stands(middle) ||
          broken < 0.28f * worn) {
        continue;
      }
      const bool stump = broken < 0.75f * worn;
      const float tall = wall_.merlon() * (stump ? rolls.Between(0.35f, 0.7f)
                                                 : rolls.Between(0.92f, 1.08f));
      const float up = shape_.Top(middle) + 0.08f;
      const float face = shape_.Face(up);
      const float in = face - 0.42f * wall_.thickness();
      const int rows = std::max(1, static_cast<int>(std::lround(tall / 0.36f)));
      for (int row = 0; row < rows; ++row) {
        const float low = up + tall * static_cast<float>(row) / rows;
        const float high = up + tall * static_cast<float>(row + 1) / rows;
        const bool top = row + 1 == rows;
        const float split = middle + half * rolls.Between(-0.35f, 0.35f);
        const auto lay = [&](float from, float to) {
          AddRough({.from = from + 0.01f,
                    .to = to - 0.01f,
                    .in = in + rolls.Between(-0.02f, 0.03f),
                    .out = face + rolls.Between(-0.03f, 0.03f),
                    .low = low - 0.02f,
                    .high = high - 0.012f,
                    .slope = top && !stump ? 0.07f : 0.0f},
                   StoneColor(rolls, {middle, low}, 1.0f), rolls);
        };
        if (row % 2 == 0 && 2.0f * half > 0.7f) {
          lay(middle - half, split);
          if (!(top && stump && rolls.Chance(0.6f))) {
            lay(split, middle + half);
          }
        } else {
          lay(middle - half, middle + half);
        }
      }
    }
  }

  // Places about `every` meters apart in a run, away from both ends.
  std::vector<float> Spread(const WallLine::Run& run, float every, int kind) {
    std::vector<float> places;
    if (every <= 0.0f) {
      return places;
    }
    Rolls rolls(seed_ + kind, static_cast<int>(run.from));
    float along = run.from + every * rolls.Between(0.2f, 0.8f);
    while (along < run.to - 2.5f) {
      if (along > run.from + 2.5f && line_.Stands(along)) {
        places.push_back(along);
      }
      along += every * rolls.Between(0.6f, 1.4f);
    }
    return places;
  }

  void PlaceRepairs() {
    int nth = 0;
    for (const WallLine::Run& run : line_.runs()) {
      for (const float along : Spread(run, wall_.repairs(), 808)) {
        Rolls rolls(seed_ + 809, nth);
        repairs_.push_back({.along = along,
                            .up = wall_.height() * rolls.Between(0.2f, 0.85f),
                            .half_along = rolls.Between(0.9f, 1.9f),
                            .half_up = rolls.Between(0.6f, 1.25f),
                            .brick = nth++ % 2 == 0});
      }
    }
  }

  void PlaceSpouts() {
    int nth = 0;
    for (const WallLine::Run& run : line_.runs()) {
      for (const float along : Spread(run, wall_.drains(), 910)) {
        Rolls rolls(seed_ + 911, nth++);
        spouts_.push_back({along, shape_.Edge(shape_.courses() - 2, along) +
                                      rolls.Between(-0.1f, 0.15f)});
      }
    }
  }

  // A trough through the wall that drains the walkway.
  void LaySpout(float along, float up) {
    Rolls rolls(seed_ + 912, static_cast<int>(along));
    const float face = shape_.Face(up);
    const Color color = Shade(stone_, 1.1f);
    const float out = face + rolls.Between(0.34f, 0.46f);
    AddRough({along - 0.14f, along + 0.14f, face - 0.1f, out, up, up + 0.1f},
             color, rolls);
    for (const float side : {-1.0f, 1.0f}) {
      const float edge = along + side * 0.1f;
      AddRough({edge - 0.045f, edge + 0.045f, face - 0.1f, out - 0.02f,
                up + 0.05f, up + 0.21f},
               color, rolls);
    }
    AddPanel(PieceAt(along).stones, line_.At(along - 0.07f, face + 0.075f, up),
             line_.At(along + 0.07f, face + 0.075f, up),
             line_.At(along + 0.07f, face + 0.075f, up + 0.24f),
             line_.At(along - 0.07f, face + 0.075f, up + 0.24f),
             line_.Outward(along), Shade(mortar_, 0.3f));
  }

  void PlaceButtresses() {
    for (const WallLine::Run& run : line_.runs()) {
      for (const float along : Spread(run, wall_.buttresses(), 1010)) {
        Rolls rolls(seed_ + 1011, static_cast<int>(along));
        if (shape_.Lost(along) == 0) {
          shape_.Add({.along = along,
                      .half = rolls.Between(0.5f, 0.68f),
                      .tall = wall_.height() * rolls.Between(0.55f, 0.82f),
                      .deep = rolls.Between(0.2f, 0.28f)});
        }
      }
    }
  }

  void LayButtress(const WallShape::Buttress& buttress) {
    const auto [along, half, tall, deep] = buttress;
    Rolls rolls(seed_ + 1012, static_cast<int>(along));
    float low = line_.Floor(along, half_ + wall_.batter() + deep) - 0.3f;
    for (int row = 0; low < tall; ++row) {
      const float high = std::min(low + rolls.Between(0.34f, 0.62f), tall);
      const bool top = high >= tall - 0.2f;
      const float up = 0.5f * (low + high);
      const float share = std::clamp(up / tall, 0.0f, 1.0f);
      const float wide = half * (1.06f - 0.14f * share);
      const float out = shape_.Face(up) + deep * (1.15f - 0.4f * share);
      const Rough whole{.from = along - wide,
                        .to = along + wide,
                        .in = shape_.Face(up) - 0.2f,
                        .out = out,
                        .low = low,
                        .high = (top ? tall : high) - 0.015f,
                        .slope = top ? 0.8f * deep : 0.0f};
      if (row % 2 == 0 && !top) {
        const float split = along + wide * rolls.Between(-0.3f, 0.3f);
        Rough left = whole;
        left.to = split - 0.01f;
        Rough right = whole;
        right.from = split + 0.01f;
        AddRough(left, StoneColor(rolls, {along, up}, 1.0f), rolls);
        AddRough(right, StoneColor(rolls, {along, up}, 1.0f), rolls);
      } else {
        AddRough(whole, Shade(StoneColor(rolls, {along, up}, 1.0f), 1.04f),
                 rolls);
      }
      low = top ? tall : high;
    }
  }

  // The pier at each side of a gate.
  void LayPiers(const WallLine::Run& run) {
    if (wall_.piers() <= 0.0f || way_in_ <= 0.0f) {
      return;
    }
    constexpr float kHalf = 0.7f;
    for (const float middle : {run.from + kHalf, run.to - kHalf}) {
      const Vector3 at = line_.At(middle, 0.0f, 0.0f);
      if (!line_.Stands(middle) || line_.InABuilding(middle)) {
        continue;
      }
      Rolls rolls(seed_ + 1112, static_cast<int>(middle));
      const float tall = wall_.height() + wall_.piers();
      const float wide = half_ + 0.25f;
      float low = std::min({-0.35f, line_.Floor(middle, wide) - 0.4f,
                            line_.Floor(middle, -wide) - 0.4f});
      for (int row = 0; low < tall - 0.05f; ++row) {
        float high = low + rolls.Between(0.42f, 0.68f);
        if (high > tall - 0.3f) {
          high = tall;
        }
        const float up = 0.5f * (low + high);
        const float grown = 0.06f * (1.0f - std::clamp(up / tall, 0.0f, 1.0f));
        const float half = kHalf + grown + (row % 2 == 0 ? 0.0f : -0.025f);
        const float deep = wide + grown + (row % 2 == 0 ? 0.0f : -0.025f);
        const float split = rolls.Between(-0.2f, 0.2f);
        const Rough whole{middle - half, middle + half, -deep,
                          deep,          low,           high - 0.015f};
        Rough one = whole;
        Rough other = whole;
        if (row % 2 == 0) {
          one.to = middle + split - 0.01f;
          other.from = middle + split + 0.01f;
        } else {
          one.out = split - 0.01f;
          other.in = split + 0.01f;
        }
        for (const Rough& block : {one, other}) {
          AddRough(block, Shade(StoneColor(rolls, {middle, up}, 1.0f), 1.05f),
                   rolls);
        }
        low = high;
      }
      const float cap = std::max(0.82f, wide + 0.12f);
      AddRough({middle - 0.82f, middle + 0.82f, -cap, cap, tall - 0.02f,
                tall + 0.17f},
               Shade(stone_, 1.1f), rolls);
      const Vector3 out = line_.Outward(middle);
      const Frame frame =
          FrameAt({at.x, at.y, at.z}, std::atan2(out.x, -out.z));
      AddCone(PieceAt(middle).stones, frame, {0.0f, tall + 0.15f, 0.0f},
              cap * std::numbers::sqrt2_v<float> - 0.12f, 0.7f, 4, kTurn / 8.0f,
              Shade(stone_, 0.95f), Shade(stone_, 0.8f));
    }
  }

  void PlantTufts(const LeafSink& sink) {
    if (wall_.tufts() <= 0.0f) {
      return;
    }
    int nth = 0;
    for (const Spot& hole : holes_) {
      GrowTuft(line_, shape_, seed_ + 1213 + nth++, hole.along, hole.up, sink);
    }
    for (const WallLine::Run& run : line_.runs()) {
      const int count = static_cast<int>(wall_.tufts() * (run.to - run.from));
      for (int k = 0; k < count; ++k) {
        Rolls rolls(seed_ + 1214, nth++);
        const float along = rolls.Between(run.from + 0.6f, run.to - 0.6f);
        const float roll = rolls.Between(0.0f, 1.0f);
        const int course =
            1 + static_cast<int>(roll * roll * (shape_.courses() + 0.99f));
        const int top = shape_.courses() - shape_.Lost(along);
        if (!line_.Stands(along)) {
          continue;
        }
        GrowTuft(line_, shape_, seed_ + 1215 + nth, along,
                 course >= top ? shape_.Top(along) + 0.1f
                               : shape_.Edge(course, along),
                 sink);
      }
    }
  }

  world::StoneWall wall_;
  const Terrain& terrain_;
  WallLine line_;
  WallShape shape_;
  uint32_t seed_;
  Color stone_;
  Color mortar_;
  Color moss_;
  float half_;
  float way_in_;
  std::vector<WallPiece> pieces_;
  std::vector<Repair> repairs_;
  std::vector<Spot> spouts_;
  std::vector<Spot> holes_;
};

}  // namespace

std::vector<WallPiece> StoneWall(const Terrain& terrain,
                                 const world::Town& town) {
  if (terrain.town() <= 0.0f || !town.has_stone_wall()) {
    return {};
  }
  return Mason(terrain, town).Build();
}

std::vector<WallPiece> TakeFaces(std::vector<WallPiece>& pieces,
                                 const world::StoneWall& wall) {
  // Meters below the walkway, for the leaves and blocks that show over the edge
  // of the top where courses have fallen.
  constexpr float kOver = 1.6f;
  const float high = Filled(wall).height() - kOver;
  std::vector<WallPiece> taken;
  taken.reserve(2 * pieces.size());
  // At a gate the bevels and leaves of a face show from behind it.
  const auto ends = [&](std::size_t k) {
    const std::size_t count = pieces.size();
    return std::ranges::any_of(
        std::array{(k + count - 1) % count, (k + 1) % count},
        [&](std::size_t next) {
          return Vector3Distance(pieces[k].at, pieces[next].at) > 1.5f * kPiece;
        });
  };
  for (const float side : {1.0f, -1.0f}) {
    for (std::size_t k = 0; k < pieces.size(); ++k) {
      const bool at_end = ends(k);
      WallPiece& piece = pieces[k];
      WallPiece& face = taken.emplace_back(
          WallPiece{.at = piece.at, .out = Vector3Scale(piece.out, side)});
      const auto beside = [&](const Face& one) {
        return std::ranges::all_of(
            std::array{one.a, one.b, one.c}, [&](const Vector3& corner) {
              const Vector3 from = Vector3Subtract(corner, face.at);
              return from.y < high && Vector3DotProduct(from, face.out) > 0.0f;
            });
      };
      const auto stones =
          std::ranges::stable_partition(piece.stones, [&](const Face& stone) {
            return !beside(stone) ||
                   (at_end &&
                    Vector3DotProduct(FaceNormal(stone.a, stone.b, stone.c),
                                      face.out) < 0.9f);
          });
      face.stones.assign(stones.begin(), stones.end());
      piece.stones.erase(stones.begin(), stones.end());
      const auto leaves = std::ranges::stable_partition(
          piece.leaves,
          [&](const Leaf& leaf) { return at_end || !beside(leaf.face); });
      face.leaves.assign(leaves.begin(), leaves.end());
      piece.leaves.erase(leaves.begin(), leaves.end());
    }
  }
  return taken;
}

bool BehindWall(Vector3 at, Vector3 out, Vector4 eye) {
  // The least of `behind` over `above`. A steeper look over the top reaches
  // what stands out from the foot.
  constexpr float kSlope = 0.6f;
  constexpr float kHalf = 1.0f;
  const float behind =
      (at.x * eye.w - eye.x) * out.x + (at.z * eye.w - eye.z) * out.z;
  const float above = std::max(eye.y - at.y * eye.w, 0.0f);
  return behind > kSlope * above + kHalf * eye.w;
}

void BlendWall(Triangles& triangles, int first, const world::StoneWall& wall,
               const Soil& soil) {
  const world::StoneWall filled = Filled(wall);
  const Color moss = ColorOf(filled.moss());
  for (int triangle = first; triangle < triangles.size(); ++triangle) {
    const std::array<Vector3, 3> corners = triangles.Corners(triangle);
    std::array<Triangles::Ground, 3> grounds;
    float nearest = 1e9f;
    const Vector3 normal = FaceNormal(corners[0], corners[1], corners[2]);
    for (std::size_t k = 0; k < 3; ++k) {
      const Vector3& at = corners[k];
      const float free = at.y - soil.HeightAt(at.x, at.z);
      // Meters that the moss climbs at most.
      const float size = std::lerp(
          0.22f, 1.9f, MossAt(filled, soil.terrain().Local(at.x, at.z)));
      const Soil::Ground ground = soil.At(at.x, at.z);
      const float higher = Smooth(0.0f, 0.45f, free);
      grounds[k] = {
          .color = ColorLerp(ground.color, moss, higher),
          .up = Vector3Normalize(Vector3Lerp(
              ground.up, Vector3Add(normal, {0.0f, 0.5f, 0.0f}), higher)),
          .over = free / size};
      nearest = std::min(nearest, grounds[k].over);
    }
    if (nearest < kReach) {
      triangles.Bury(triangle, grounds);
    }
  }
}

}  // namespace nanommo
