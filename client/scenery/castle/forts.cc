#include "client/scenery/castle/forts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/figures/emblems.h"
#include "client/render/shade.h"
#include "client/scenery/castle/cobbles.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"
#include "client/scenery/castle/rooms.h"
#include "client/scenery/paving.h"
#include "common/content/world.h"
#include "common/terrain/fort.h"

namespace nanommo {

namespace {

// In meters. Of the walls into the ground, and of the front into the rock.
constexpr float kDeep = 0.8f;
constexpr float kIntoRock = 2.0f;
// From the top of a wall to the top of the merlons.
constexpr float kParapet = 1.1f;
constexpr float kCoping = 0.22f;
constexpr float kLip = 0.15f;
// Of the walls at the sides, whose backs the rock hides.
constexpr float kSide = 1.1f;
constexpr float kPierHalf = 0.7f;
constexpr float kPierOut = 0.34f;
constexpr float kPierDown = 0.9f;
constexpr float kTorchUp = 3.1f;
constexpr float kMedallion = 5.0f;
// Of the coping along the platform, which lies over the edges of the cobbles.
constexpr float kCopingWide = 0.6f;
constexpr float kCopingOver = 0.03f;
// Beside the stairs.
constexpr float kCheek = 0.4f;
constexpr float kStep = 0.2f;
// Half the gap between two stones of a coping or of the stairs.
constexpr float kJoint = 0.012f;

// A place or a way in a fort, as TurnedBox measures it.
struct Spot {
  float aside = 0.0f;
  float along = 0.0f;
};

struct Pole {
  Spot at;
  float top = 0.0f;
};

// The middle of a flag's rod on a wall.
struct Rod {
  Spot at;
  Spot out;
  float up = 0.0f;
  float drop = 0.0f;
};

// What of a gate tower is where, from the ground of the yard up.
struct GateTower {
  explicit GateTower(const Fort& fort)
      : half(fort.tower / 2.0f), shoulder(fort.tower_tall - 2.7f) {}

  static constexpr float kOver = 0.4f;
  static constexpr float kBanner = 4.4f;

  float half;
  // Where the parapet begins, on corbels.
  float shoulder;
};

// A round tower in a far corner of the yard, half in the rock.
struct CornerTower {
  static constexpr float kRadius = 1.9f;

  static Spot At(const Fort& fort, float side) {
    constexpr float kOff = 1.2f;
    return {side * (fort.yard.half_wide + kOff), -fort.yard.half_deep - kOff};
  }
};

float TopOf(const Fort& fort) { return fort.tall - kParapet; }

// The piers along a wall, from the middle.
std::vector<float> Piers(float half) {
  constexpr float kApart = 8.0f;
  const int most = static_cast<int>((half - 2.0f * kPierHalf) / kApart);
  std::vector<float> piers;
  for (int k = -most; k <= most; ++k) {
    piers.push_back(kApart * static_cast<float>(k));
  }
  return piers;
}

// The middles between them.
std::vector<float> Bays(float half) {
  std::vector<float> bays = Piers(half);
  for (std::size_t k = 0; k + 1 < bays.size(); ++k) {
    bays[k] = (bays[k] + bays[k + 1]) / 2.0f;
  }
  bays.pop_back();
  return bays;
}

float LevelAt(const Fort& fort, float along) {
  return along < fort.edge() ? fort.rise : 0.0f;
}

std::vector<Pole> PolesOf(const Fort& fort) {
  constexpr float kPole = 3.6f;
  std::vector<Pole> poles;
  for (const float side : {-1.0f, 1.0f}) {
    poles.push_back({.at = {side * fort.beside(), fort.front()},
                     .top = fort.tower_tall + kPole});
  }
  return poles;
}

std::vector<Rod> RodsOf(const Fort& fort) {
  constexpr float kOff = 0.3f;
  constexpr float kUnderTop = 0.7f;
  constexpr float kOverFeet = 1.0f;
  constexpr float kLongest = 4.2f;
  const float up = TopOf(fort) - kUnderTop;
  std::vector<Rod> rods;
  const GateTower tower(fort);
  for (const float side : {-1.0f, 1.0f}) {
    for (const float out : {-1.0f, 1.0f}) {
      rods.push_back({.at = {side * fort.beside(),
                             fort.front() + out * (tower.half + kOff)},
                      .out = {0.0f, out},
                      .up = tower.shoulder - 1.7f,
                      .drop = GateTower::kBanner});
    }
  }
  // Between two piers each.
  const auto hang = [&](Spot at, Spot out) {
    rods.push_back(
        {.at = at,
         .out = out,
         .up = up,
         .drop = std::min(up - LevelAt(fort, at.along) - kOverFeet, kLongest)});
  };
  for (const float along : Bays(fort.yard.half_deep)) {
    for (const float side : {-1.0f, 1.0f}) {
      hang({side * (fort.yard.half_wide - kOff), along}, {-side, 0.0f});
    }
  }
  for (const float aside : Bays(fort.yard.half_wide)) {
    hang({aside, kOff - fort.yard.half_deep}, {0.0f, 1.0f});
  }
  return rods;
}

// The middle of the emblem in the ground, along the yard.
float Medallion(const Fort& fort) {
  return (fort.foot() + fort.yard.half_deep) / 2.0f;
}

// The cobbles of the yard with the way through the gate, or those of the
// platform.
class FortBed : public CobbleBed {
 public:
  FortBed(const Fort& fort, int storey, float floor, Color band)
      : fort_(fort),
        raised_(storey == Fort::kStorey),
        height_(floor + (raised_ ? fort.rise : 0.0f)),
        band_(band) {}

  float Height(float /*x*/, float /*z*/) const override { return height_; }
  // By the middle of a stone, whose far half goes under what covers it.
  bool Covered(Vector2 at) const override {
    constexpr float kUnder = 0.4f;
    const auto [aside, along] = On(at);
    const float wide = std::abs(aside);
    const TurnedBox& yard = fort_.yard;
    if (raised_) {
      return wide > yard.half_wide + kUnder ||
             along < -yard.half_deep - kUnder ||
             along > fort_.edge() - kCopingWide - 0.5f * kUnder;
    }
    const bool in_gate =
        along > yard.half_deep && along < yard.half_deep + fort_.thick;
    const bool in_yard = along > fort_.edge() - kUnder &&
                         along <= yard.half_deep &&
                         wide < yard.half_wide + kUnder;
    const bool on_stairs =
        wide < fort_.stairs / 2.0f + kCheek && along < fort_.foot() - kUnder;
    return on_stairs ||
           (in_gate ? wide > fort_.gate / 2.0f + kUnder : !in_yard) ||
           std::hypot(aside, along - Medallion(fort_)) < kMedallion + 0.2f;
  }
  // A lane from the gate to the back wall with edges in the faction's color,
  // and darker stones at the walls and round the medallion.
  Color StoneAt(Vector2 at, Color usual) const override {
    constexpr float kEdge = 0.65f;
    constexpr float kDark = 1.4f;
    const auto [aside, along] = On(at);
    const float wide = std::abs(aside);
    const float round = std::hypot(aside, along - Medallion(fort_));
    if (std::abs(wide - fort_.stairs / 2.0f - kEdge) < kEdge &&
        round > kMedallion + kDark) {
      return band_;
    }
    const float from_wall = std::min(fort_.yard.half_wide - wide,
                                     fort_.yard.half_deep - std::abs(along));
    return std::min(from_wall, round - kMedallion) < kDark ? Shade(usual, 0.74f)
                                                           : usual;
  }

 private:
  Spot On(Vector2 at) const {
    const auto [aside, along] = fort_.yard.From({.x = at.x, .z = at.y});
    return {aside, along};
  }

  const Fort& fort_;
  bool raised_;
  float height_;
  Color band_;
};

// Lays one fort, in meters aside and along from the middle of the yard and up
// from the ground.
class FortMason {
 public:
  FortMason(const world::Canyons& canyons, const world::Canyons::Court& court,
            uint32_t seed)
      : court_(court),
        fort_(FortOf(court)),
        floor_(canyons.floor()),
        seed_(seed),
        quarry_(LookOf(canyons, court)),
        tower_(fort_) {
    quarry_.stones.wide = 1.7f;
    quarry_.stones.tall = 0.78f;
  }

  CastleModel Build() {
    Works gate;
    AddFront(gate);
    AddGate(gate);
    for (const float side : {-1.0f, 1.0f}) {
      AddTower(gate, side);
    }
    Keep(std::move(gate));
    for (const float side : {-1.0f, 1.0f}) {
      Works wall;
      AddWall(wall, {.aside = side * fort_.yard.half_wide}, {.aside = -side},
              fort_.yard.half_deep);
      Keep(std::move(wall));
    }
    Works back;
    AddWall(back, {.along = -fort_.yard.half_deep}, {.along = 1.0f},
            fort_.yard.half_wide);
    for (const float side : {-1.0f, 1.0f}) {
      AddCornerTower(back, side);
    }
    AddPlatform(back);
    AddStairs(back);
    Keep(std::move(back));
    AddRods();
    AddPaving();
    for (CastleModel::Part& part : model_.parts) {
      BakeNight(part.works.main, model_.lanterns);
      BakeNight(part.works.fine, model_.lanterns);
    }
    return std::move(model_);
  }

 private:
  Vector3 Way(Spot way) const {
    const std::array<float, 2>& ahead = fort_.yard.ahead;
    return {way.along * ahead[0] - way.aside * ahead[1], 0.0f,
            way.along * ahead[1] + way.aside * ahead[0]};
  }
  Vector3 At(Spot at, float up) const {
    const Place place = fort_.yard.At(at.aside, at.along);
    return {place.x, floor_ + up, place.z};
  }
  // A face whose u is 0 in the middle.
  WallFrame Facing(Spot middle, Spot out) const {
    const Vector3 way = Way(out);
    return WallFrame::Flat(At(middle, 0.0f), {way.z, 0.0f, -way.x}, way);
  }
  uint32_t Seed() { return seed_ += 17; }

  void Keep(Works works) { AddPart(model_, {.works = std::move(works)}); }

  void Face(Works& works, Spot middle, Spot out, float half, float low,
            float high, std::vector<Gap> gaps = {}) {
    constexpr float kFoot = 0.72f;
    if (half <= 0.0f) {
      return;
    }
    AddStones(works.main, Facing(middle, out),
              {.u0 = -half,
               .u1 = half,
               .v0 = floor_ + low,
               .v1 = floor_ + high,
               .gaps = std::move(gaps),
               .step_u = 2.0f,
               .step_v = 1.6f},
              quarry_.stones, {.foot = low <= 0.0f ? kFoot : 1.0f}, Seed());
  }

  void Block(Works& works, Spot middle, float half_aside, float half_along,
             float low, float high, const Skin& skin) const {
    const std::array<float, 2>& ahead = fort_.yard.ahead;
    AddBox(works.main, At(middle, (low + high) / 2.0f),
           {half_aside, (high - low) / 2.0f, half_along},
           std::atan2(ahead[0], ahead[1]), skin);
  }
  Skin Hewn() {
    Skin skin = quarry_.plain;
    skin.tint = quarry_.stones.Tone(Seed(), 0);
    return skin;
  }

  // Where the stones of a row meet, from -half to half.
  static std::vector<float> Joints(float half, float stone, uint32_t seed) {
    const int count =
        std::max(1, static_cast<int>(std::lround(2.0f * half / stone)));
    std::vector<float> joints = {-half};
    joints.reserve(count + 1);
    for (int k = 1; k < count; ++k) {
      const float uneven = 0.5f * (Dice(seed, k, 1) - 0.5f);
      joints.push_back(-half + 2.0f * half * (static_cast<float>(k) + uneven) /
                                   static_cast<float>(count));
    }
    joints.push_back(half);
    return joints;
  }

  // Flat stones in a row on a darker bed, which shows between them.
  void AddCoping(Works& works, Spot middle, float half_aside, float half_along,
                 float low, float high) {
    constexpr float kStone = 1.2f;
    constexpr float kBed = 0.03f;
    Skin bed = quarry_.plain;
    bed.tint = Shade(bed.tint, 0.45f);
    Block(works, middle, half_aside - kBed, half_along - kBed, low, high - kBed,
          bed);
    const bool aside = half_aside > half_along;
    const uint32_t seed = Seed();
    const std::vector<float> joints =
        Joints(aside ? half_aside : half_along, kStone, seed);
    for (std::size_t k = 0; k + 1 < joints.size(); ++k) {
      const float off = (joints[k] + joints[k + 1]) / 2.0f;
      const float half = (joints[k + 1] - joints[k]) / 2.0f - kJoint;
      const int nth = static_cast<int>(k);
      Skin skin = quarry_.plain;
      skin.tint = quarry_.stones.Tone(seed, nth);
      Block(works,
            {middle.aside + (aside ? off : 0.0f),
             middle.along + (aside ? 0.0f : off)},
            aside ? half : half_aside, aside ? half_along : half, low,
            high + 0.014f * Dice(seed, nth, 2), skin);
    }
  }

  // Merlons with a cap each on a line, which `way` runs along.
  void AddMerlons(Works& works, Spot middle, Spot way, float half, float deep,
                  float low, float tall) {
    constexpr float kApart = 2.5f;
    constexpr float kHalf = 0.78f;
    constexpr float kCap = 0.14f;
    const int count =
        std::max(2, static_cast<int>(std::lround(2.0f * half / kApart)));
    const float step = 2.0f * (half - kHalf) / static_cast<float>(count - 1);
    for (int k = 0; k < count; ++k) {
      const float off = kHalf - half + step * static_cast<float>(k);
      const Spot at{middle.aside + off * way.aside,
                    middle.along + off * way.along};
      const auto lay = [&](float by, float from, float to, const Skin& skin) {
        const bool aside = std::abs(way.aside) > 0.5f;
        Block(works, at, (aside ? kHalf : deep) + by,
              (aside ? deep : kHalf) + by, from, to, skin);
      };
      lay(0.0f, low, low + tall - kCap, Hewn());
      lay(0.07f, low + tall - kCap, low + tall, quarry_.plain);
    }
  }

  // Both sides of the wall that the gate is in, with a walk on top.
  void AddFront(Works& works) {
    const float top = TopOf(fort_);
    const float inner = fort_.yard.half_deep;
    const float outer = inner + fort_.thick;
    const float beside = fort_.gate / 2.0f + fort_.tower;
    for (const float side : {-1.0f, 1.0f}) {
      const float far = fort_.yard.half_wide + kIntoRock;
      const float half = (far - beside) / 2.0f;
      const float middle = side * (far + beside) / 2.0f;
      Face(works, {middle, outer}, {.along = 1.0f}, half, -kDeep, top);
      const float half_in = (fort_.yard.half_wide - beside) / 2.0f;
      Face(works, {side * (fort_.yard.half_wide + beside) / 2.0f, inner},
           {.along = -1.0f}, half_in, -kDeep, top);
      AddWalk(works, middle, half);
    }
    AddWalk(works, 0.0f, fort_.gate / 2.0f);
  }
  void AddWalk(Works& works, float middle, float half) {
    constexpr float kMerlonDeep = 0.3f;
    const float top = TopOf(fort_);
    AddCoping(works, {middle, fort_.front()}, half, fort_.thick / 2.0f + kLip,
              top - kCoping, top);
    for (const float side : {-1.0f, 1.0f}) {
      AddMerlons(
          works,
          {middle, fort_.front() + side * (fort_.thick / 2.0f - kMerlonDeep)},
          {.aside = 1.0f}, half, kMerlonDeep, top, kParapet);
    }
  }

  // The arch between the towers, with the portcullis drawn up.
  void AddGate(Works& works) {
    constexpr float kIn = 0.25f;
    constexpr float kArch = 2.4f;
    const Gap gap{.half = fort_.gate / 2.0f - kIn,
                  .sill = floor_ - kDeep,
                  .spring = floor_ + fort_.lintel - kArch,
                  .top = floor_ + fort_.lintel};
    for (const float side : {-1.0f, 1.0f}) {
      const Spot middle{0.0f, fort_.front() + side * fort_.thick / 2.0f};
      Face(works, middle, {.along = side}, fort_.gate / 2.0f, -kDeep,
           TopOf(fort_), {gap});
      DressArch(works, quarry_, Facing(middle, {.along = side}), gap);
    }
    AddReveal(
        works.main,
        Facing({0.0f, fort_.front() + fort_.thick / 2.0f}, {.along = 1.0f}),
        gap, gap, 0.0f, -fort_.thick, quarry_.trim);
    AddPortcullis(works, gap);
    AddCrest(works, Facing({0.0f, fort_.front() + fort_.thick / 2.0f},
                           {.along = 1.0f}));
    // The doorstep.
    Block(works, {0.0f, fort_.yard.half_deep + fort_.thick + 0.45f},
          fort_.gate / 2.0f, 0.6f, -kDeep, 0.0f, quarry_.plain);
  }
  // The emblem on a round shield over the arch.
  void AddCrest(Works& works, const WallFrame& frame) {
    constexpr int kSides = 24;
    constexpr float kRadius = 1.15f;
    constexpr float kOut = 0.42f;
    constexpr float kSize = 0.78f * kRadius;
    const float middle = floor_ + fort_.lintel + 0.75f;
    std::vector<Vector2> rim;
    for (int k = 0; k < kSides; ++k) {
      const float angle = 2.0f * PI * static_cast<float>(k) / kSides;
      rim.push_back(
          {kRadius * std::cos(angle), middle + kRadius * std::sin(angle)});
    }
    Skin cloth = quarry_.plain;
    cloth.tint = Shade(quarry_.cloth.tint, 0.8f);
    const Vector3 out = frame.Out(0.0f);
    for (std::size_t k = 0; k < rim.size(); ++k) {
      const Vector2& a = rim[k];
      const Vector2& b = rim[(k + 1) % rim.size()];
      works.main.AddFlat(frame.At(0.0f, middle, kOut), frame.At(a.x, a.y, kOut),
                         frame.At(b.x, b.y, kOut), out, cloth);
    }
    AddMould(works.main, frame, rim, true,
             std::vector<Vector2>{{0.05f, 0.0f},
                                  {0.0f, kOut + 0.06f},
                                  {-0.14f, kOut + 0.06f},
                                  {-0.18f, 0.0f}},
             quarry_.gold);
    Skin inlay = quarry_.plain;
    inlay.tint = EmblemInk(cloth.tint);
    const auto on = [&](Vector2 point) {
      return frame.At(kSize * point.x, middle + kSize * point.y, kOut + 0.02f);
    };
    TraceEmblem(court_.emblem(),
                [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
                  works.main.AddFlat(on(a), on(b), on(c), on(d), out, inlay);
                });
  }
  // Drawn up, with the foot above the camera of a player in the gate.
  void AddPortcullis(Works& works, const Gap& gap) {
    constexpr float kApart = 0.62f;
    constexpr float kBar = 0.05f;
    constexpr float kHangs = 0.85f;
    constexpr float kTooth = 0.26f;
    const float foot = gap.top - floor_ - kHangs;
    const int most = static_cast<int>(gap.half / kApart);
    for (int k = -most; k <= most; ++k) {
      const float aside = kApart * static_cast<float>(k);
      const float head = gap.High(aside) - floor_;
      if (head <= foot) {
        continue;
      }
      AddBeam(works.main, At({aside, fort_.front()}, foot),
              At({aside, fort_.front()}, head), kBar, kBar, quarry_.iron);
      AddLathe(works.main, At({aside, fort_.front()}, foot - kTooth),
               std::vector<Vector2>{{0.0f, 0.0f}, {0.08f, kTooth}}, 4, false,
               quarry_.iron);
    }
    const float up = foot + 0.25f;
    const float reach = gap.Reach(floor_ + up);
    AddBeam(works.main, At({-reach, fort_.front()}, up),
            At({reach, fort_.front()}, up), 0.04f, 0.045f, quarry_.iron);
  }

  // A square tower beside the gate. The parapet stands out on corbels.
  void AddTower(Works& works, float side) {
    constexpr float kPlinth = 1.0f;
    constexpr float kFoot = 0.2f;
    const Spot middle{side * fort_.beside(), fort_.front()};
    const float half = tower_.half;
    const float shoulder = tower_.shoulder;
    const float wide = half + GateTower::kOver;
    constexpr std::array<Spot, 4> kWays = {
        {{1.0f, 0.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {0.0f, -1.0f}}};
    for (const Spot& out : kWays) {
      const auto off = [&](float by) {
        return Spot{middle.aside + by * out.aside,
                    middle.along + by * out.along};
      };
      const bool shows = std::abs(out.along) > 0.5f;
      std::vector<Gap> slits;
      if (shows) {
        slits.push_back({.half = 0.16f,
                         .sill = floor_ + shoulder - 1.35f,
                         .spring = floor_ + shoulder - 0.75f,
                         .top = floor_ + shoulder - 0.6f});
      }
      Face(works, off(half), out, half, 0.0f, shoulder, slits);
      for (const Gap& slit : slits) {
        const WallFrame frame = Facing(off(half), out);
        AddReveal(works.main, frame, slit, slit, 0.0f, -0.4f, quarry_.trim);
        AddPane(works.main, frame, slit, -0.4f, quarry_.dark);
      }
      Face(works, off(half + kFoot), out, half + kFoot, -kDeep, kPlinth);
      Face(works, off(wide), out, wide, shoulder + kCoping, shoulder + 1.5f);
      AddCorbels(works, off(half), out, half, shoulder);
      if (shows) {
        for (const float hand : {-1.0f, 1.0f}) {
          const Spot torch{middle.aside + hand * (half - 0.3f),
                           middle.along + half * out.along};
          AddTorch(works, quarry_, At(torch, kTorchUp), Way(out),
                   model_.lanterns);
        }
      }
      AddMerlons(works, off(wide - 0.3f), {out.along, out.aside}, wide, 0.32f,
                 shoulder + 1.5f, kParapet);
    }
    const float ledge = half + kFoot + 0.06f;
    Block(works, middle, ledge, ledge, kPlinth, kPlinth + 0.14f, quarry_.plain);
    Block(works, middle, wide + 0.08f, wide + 0.08f, shoulder,
          shoulder + kCoping, quarry_.plain);
    Block(works, middle, wide - 0.02f, wide - 0.02f, shoulder + 0.3f,
          shoulder + 1.48f, quarry_.plain);
  }
  void AddCorbels(Works& works, Spot face, Spot out, float half, float top) {
    constexpr int kCount = 6;
    constexpr float kHalf = 0.2f;
    constexpr float kTall = 0.5f;
    for (int k = 0; k < kCount; ++k) {
      const float off = (half - kHalf) * (2.0f * static_cast<float>(k) /
                                              static_cast<float>(kCount - 1) -
                                          1.0f);
      // The upper half stands out further.
      for (const float share : {0.5f, 1.0f}) {
        const float deep = GateTower::kOver * share / 2.0f;
        const Spot at{face.aside + deep * out.aside + off * out.along,
                      face.along + deep * out.along + off * out.aside};
        const bool aside = std::abs(out.aside) > 0.5f;
        Block(works, at, aside ? deep : kHalf, aside ? kHalf : deep,
              top - kTall * (1.5f - share), top - kTall * (1.0f - share),
              quarry_.plain);
      }
    }
  }

  // The inner face of a wall, with piers, torches and merlons. The camera looks
  // through it from behind.
  void AddWall(Works& works, Spot middle, Spot out, float half) {
    const float top = TopOf(fort_);
    const Spot way{std::abs(out.along), std::abs(out.aside)};
    const auto on = [&](float off, float by) {
      return Spot{middle.aside + off * way.aside + by * out.aside,
                  middle.along + off * way.along + by * out.along};
    };
    Face(works, middle, out, half, -kDeep, top);
    const bool aside = way.aside > 0.5f;
    const auto slab = [&](float off, float by, float half_long, float half_deep,
                          float low, float high) {
      Block(works, on(off, by), aside ? half_long : half_deep,
            aside ? half_deep : half_long, low, high, quarry_.plain);
    };
    const float half_deep = (kSide + kLip) / 2.0f;
    AddCoping(works, on(0.0f, (kLip - kSide) / 2.0f), aside ? half : half_deep,
              aside ? half_deep : half, top - kCoping, top);
    AddMerlons(works, on(0.0f, -0.35f), way, half, 0.35f, top, kParapet);
    int nth = 0;
    for (const float off : Piers(half)) {
      const float high = top - kPierDown;
      Face(works, on(off, kPierOut), out, kPierHalf, -kDeep, high);
      for (const float side : {-1.0f, 1.0f}) {
        const Spot face{side * way.aside, side * way.along};
        Face(works, on(off + side * kPierHalf, kPierOut / 2.0f), face,
             kPierOut / 2.0f, -kDeep, high);
      }
      slab(off, kPierOut / 2.0f, kPierHalf + 0.08f, kPierOut / 2.0f + 0.08f,
           high, high + 0.18f);
      if (++nth % 2 == 0) {
        const Spot at = on(off, kPierOut);
        AddTorch(works, quarry_, At(at, LevelAt(fort_, at.along) + kTorchUp),
                 Way(out), model_.lanterns);
      }
    }
  }

  void AddCornerTower(Works& works, float side) {
    constexpr float kRadius = CornerTower::kRadius;
    constexpr float kRoof = 3.4f;
    constexpr int kSides = 20;
    const Vector3 foot = At(CornerTower::At(fort_, side), 0.0f);
    const float eaves = fort_.tower_tall - 1.4f;
    AddShaft(works.main, foot,
             std::vector<Vector2>{{kRadius, -kDeep},
                                  {kRadius, eaves - 0.9f},
                                  {kRadius + 0.32f, eaves - 0.3f},
                                  {kRadius + 0.32f, eaves}},
             quarry_.stones, Seed());
    AddLathe(works.main, foot,
             std::vector<Vector2>{{kRadius + 0.2f, eaves - 0.05f},
                                  {kRadius + 0.62f, eaves - 0.12f},
                                  {kRadius + 0.62f, eaves},
                                  {0.0f, eaves + kRoof}},
             kSides, false, quarry_.slate);
    AddLathe(works.main, {foot.x, foot.y + eaves + kRoof - 0.1f, foot.z},
             std::vector<Vector2>{
                 {0.05f, 0.0f}, {0.16f, 0.14f}, {0.05f, 0.3f}, {0.0f, 0.9f}},
             8, true, quarry_.gold);
  }

  void AddPlatform(Works& works) {
    constexpr float kPost = Fort::kPost;
    const float inside = fort_.stairs / 2.0f;
    const float half = (fort_.yard.half_wide - inside) / 2.0f;
    for (const float side : {-1.0f, 1.0f}) {
      const float middle = side * (inside + half);
      Face(works, {middle, fort_.edge()}, {.along = 1.0f}, half, -kDeep,
           fort_.rise - kCoping);
      AddCoping(works, {middle, fort_.edge() + (kLip - kCopingWide) / 2.0f},
                half, (kLip + kCopingWide) / 2.0f, fort_.rise - kCoping,
                fort_.rise + kCopingOver);
      // A fire on a post, on each side of the stairs.
      const auto [aside, along] = fort_.Post(side);
      const float top = fort_.rise + Fort::kPostTall;
      Block(works, {aside, along}, kPost, kPost, fort_.rise - 0.1f, top,
            Hewn());
      Block(works, {aside, along}, kPost + 0.08f, kPost + 0.08f, top,
            top + 0.16f, quarry_.plain);
      AddBrazier(works, At({aside, along}, top + 0.16f));
    }
    AddCoping(works, {0.0f, fort_.edge() - kCopingWide / 2.0f}, inside,
              kCopingWide / 2.0f, fort_.rise - kCoping,
              fort_.rise + kCopingOver);
  }
  void AddBrazier(Works& works, Vector3 foot) {
    constexpr float kBowl = 0.46f;
    AddLathe(works.main, foot,
             std::vector<Vector2>{{0.24f, 0.0f},
                                  {0.1f, 0.1f},
                                  {0.12f, 0.2f},
                                  {0.4f, 0.36f},
                                  {kBowl, 0.56f},
                                  {0.38f, 0.56f},
                                  {0.0f, 0.44f}},
             12, true, quarry_.iron);
    works.fires.push_back(
        {.at = {foot.x, foot.y + 0.44f, foot.z}, .tall = 1.3f, .wide = 0.34f});
    model_.lanterns.push_back(
        {.at = {foot.x, foot.y + 1.0f, foot.z}, .reach = 14.0f, .power = 1.1f});
  }

  // Steps of single stones, which cross the slope that players walk on halfway.
  void AddStairs(Works& works) {
    constexpr float kStone = 1.7f;
    const float half = fort_.stairs / 2.0f;
    for (int k = 0; k < Steps(); ++k) {
      const float along = AlongStep(k);
      const float high = HighAtStep(k);
      const uint32_t seed = Seed();
      const std::vector<float> joints = Joints(half, kStone, seed);
      for (std::size_t stone = 0; stone + 1 < joints.size(); ++stone) {
        const int nth = static_cast<int>(stone);
        const float from = joints[stone];
        const float to = joints[stone + 1];
        Skin skin = quarry_.plain;
        skin.tint = Shade(quarry_.stones.Tone(seed, nth), 1.06f);
        // Over the step below, whose edge it hides.
        Block(works, {(from + to) / 2.0f, along - 0.04f},
              (to - from) / 2.0f - kJoint, Tread() / 2.0f + 0.04f, -kDeep,
              high + 0.016f * (Dice(seed, nth, 2) - 0.5f), skin);
      }
    }
    for (const float side : {-1.0f, 1.0f}) {
      AddCheek(works, side * (half + kCheek / 2.0f));
    }
  }

  int Steps() const {
    return static_cast<int>(std::lround(fort_.rise / kStep));
  }
  float Tread() const { return fort_.run / static_cast<float>(Steps()); }
  float AlongStep(int k) const {
    return fort_.foot() - Tread() * (static_cast<float>(k) + 0.5f);
  }
  float HighAtStep(int k) const {
    return fort_.rise * (static_cast<float>(k) + 0.5f) /
           static_cast<float>(Steps());
  }

  // The wall beside the stairs, with a stone for each step on courses that are
  // two steps high.
  //
  //             _[ ]
  //           _[ | |
  //         _[ |_|_|
  //       _[ |___|__
  void AddCheek(Works& works, float aside) {
    constexpr float kStone = 0.9f;
    for (int k = 0; k < Steps(); ++k) {
      const float high = HighAtStep(k) + kStep;
      const float tall = k % 2 == 0 ? kStep : 2.0f * kStep;
      Block(works, {aside, AlongStep(k)}, kCheek / 2.0f,
            Tread() / 2.0f - kJoint / 2.0f, high - tall, high, Hewn());
      if (k % 2 != 0) {
        continue;
      }
      const float foot = AlongStep(k) + Tread() / 2.0f;
      const float half = (foot - fort_.edge()) / 2.0f;
      const uint32_t seed = Seed();
      const std::vector<float> joints = Joints(half, kStone, seed);
      for (std::size_t stone = 0; stone + 1 < joints.size(); ++stone) {
        const float from = joints[stone];
        const float to = joints[stone + 1];
        Skin skin = quarry_.plain;
        skin.tint = quarry_.stones.Tone(seed, static_cast<int>(stone));
        Block(works, {aside, fort_.edge() + half + (from + to) / 2.0f},
              kCheek / 2.0f, (to - from) / 2.0f - kJoint / 2.0f,
              k == 0 ? -kDeep : high - 3.0f * kStep, high - kStep, skin);
      }
    }
  }

  void AddRods() {
    Works works;
    for (const Rod& rod : RodsOf(fort_)) {
      const Spot way{-rod.out.along, rod.out.aside};
      const float half = kFlagHalf * rod.drop + 0.15f;
      const auto on = [&](float off, float by, float up) {
        return At({rod.at.aside + off * way.aside + by * rod.out.aside,
                   rod.at.along + off * way.along + by * rod.out.along},
                  rod.up + up);
      };
      AddBeam(works.main, on(-half, 0.0f, 0.0f), on(half, 0.0f, 0.0f), 0.05f,
              0.05f, quarry_.iron);
      for (const float side : {-1.0f, 1.0f}) {
        AddLathe(
            works.main, on(side * (half + 0.05f), 0.0f, -0.12f),
            std::vector<Vector2>{{0.0f, 0.0f}, {0.13f, 0.12f}, {0.0f, 0.24f}},
            8, true, quarry_.gold);
        AddBeam(works.main, on(side * 0.8f * half, 0.0f, 0.0f),
                on(side * 0.8f * half, -0.4f, 0.12f), 0.035f, 0.035f,
                quarry_.iron);
      }
    }
    for (const Pole& pole : PolesOf(fort_)) {
      AddBeam(works.main, At(pole.at, tower_.shoulder), At(pole.at, pole.top),
              0.06f, 0.06f, quarry_.wood);
      AddLathe(
          works.main, At(pole.at, pole.top),
          std::vector<Vector2>{{0.0f, 0.0f}, {0.14f, 0.12f}, {0.0f, 0.28f}}, 8,
          true, quarry_.gold);
    }
    Keep(std::move(works));
  }

  void AddPaving() {
    constexpr float kCobble = 0.78f;
    const TurnedBox& yard = fort_.yard;
    Skin band = quarry_.plain;
    band.tint = Shade(quarry_.cloth.tint, 0.76f);
    world::Paving paving = PavingOf(quarry_, kCobble);
    // Far enough past the corners for the edge to stay whole in them.
    world::Square* square = paving.add_squares();
    square->set_x(yard.middle.x);
    square->set_z(yard.middle.z);
    square->set_across(2.0f * (std::hypot(yard.half_wide, yard.half_deep) +
                               fort_.thick + Paved::kFrays));

    const float wide = yard.half_wide;
    const float gate = fort_.gate / 2.0f;
    std::vector<Slab> ground;
    AddSlabs({-wide, fort_.edge()}, {wide, yard.half_deep}, 0.0f, ground);
    AddSlabs({-gate, yard.half_deep}, {gate, yard.half_deep + fort_.thick},
             0.0f, ground);
    AddCobbles(model_, FortBed(fort_, 0, floor_, band.tint), paving, ground,
               false);
    std::vector<Slab> raised;
    AddSlabs({-wide, -yard.half_deep}, {wide, fort_.edge()}, fort_.rise,
             raised);
    AddCobbles(model_, FortBed(fort_, Fort::kStorey, floor_, band.tint), paving,
               raised, false);
    AddMedallion(band);
  }
  // What shows of the cobbles from afar, in pieces of up to kSlab.
  void AddSlabs(Spot from, Spot to, float up, std::vector<Slab>& slabs) const {
    constexpr float kSlab = 6.0f;
    const auto pieces = [](float a, float b) {
      return std::max(1, static_cast<int>(std::ceil((b - a) / kSlab)));
    };
    const int across = pieces(from.aside, to.aside);
    const int down = pieces(from.along, to.along);
    for (int i = 0; i < across * down; ++i) {
      const auto corner = [&](int right, int on) {
        const auto share = [](int nth, int count) {
          return static_cast<float>(nth) / static_cast<float>(count);
        };
        return At(
            {std::lerp(from.aside, to.aside, share(i % across + right, across)),
             std::lerp(from.along, to.along, share(i / across + on, down))},
            up);
      };
      Slab& slab = slabs.emplace_back();
      slab.corners = {corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 1)};
      slab.tints.fill(quarry_.flags.tint);
    }
  }
  void AddMedallion(const Skin& band) {
    constexpr float kOver = 0.03f;
    constexpr float kSize = 0.76f * kMedallion;
    constexpr int kRound = 40;
    const float along = Medallion(fort_);
    Works works;
    const Vector3 middle = At({.along = along}, 0.0f);
    const auto ring = [&](float out, float in, float up, const Skin& skin) {
      AddLathe(works.main, middle,
               std::vector<Vector2>{{out, -kBedUnder}, {out, up}, {in, up}},
               kRound, false, skin);
    };
    ring(kMedallion, kMedallion - 0.35f, kOver + 0.02f, quarry_.plain);
    ring(kMedallion - 0.35f, 0.0f, kOver, band);
    Skin inlay = quarry_.plain;
    inlay.tint = EmblemInk(band.tint);
    // Upright for those who come in.
    const auto laid = [&](Vector2 point) {
      return At({-kSize * point.x, along - kSize * point.y}, kOver + 0.015f);
    };
    TraceEmblem(court_.emblem(),
                [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
                  works.main.AddFlat(laid(a), laid(b), laid(c), laid(d),
                                     {0.0f, 1.0f, 0.0f}, inlay);
                });
    AddPart(model_, {.works = std::move(works), .flat = true});
  }

  const world::Canyons::Court& court_;
  Fort fort_;
  float floor_;
  uint32_t seed_;
  Quarry quarry_;
  GateTower tower_;
  CastleModel model_;
};

}  // namespace

castle::Look LookOf(const world::Canyons& canyons,
                    const world::Canyons::Court& court) {
  // Half the rock that it's cut into, for the torches and the cloth to stand
  // out.
  const Color stone =
      ColorLerp(GetColor(court.stone()), GetColor(canyons.sides()), 0.5f);
  const auto packed = [](Color color) {
    return static_cast<uint32_t>(ColorToInt(color));
  };
  castle::Look look;
  look.set_stone(packed(stone));
  look.set_warm(packed(ColorLerp(stone, GetColor(0xC98F56FF), 0.2f)));
  look.set_cool(packed(ColorLerp(stone, GetColor(0x74808FFF), 0.5f)));
  look.set_mortar(packed(Shade(stone, 0.5f)));
  look.set_trim(packed(ColorLerp(stone, GetColor(0xF0E2C4FF), 0.08f)));
  look.set_flags(packed(Shade(stone, 0.86f)));
  look.set_slate(
      packed(ColorLerp(GetColor(court.cloth()), GetColor(0x2E3038FF), 0.55f)));
  look.set_wood(0x4A3526FF);
  look.set_moss(0x5E6E3AFF);
  look.set_cloth(court.cloth());
  look.set_gold(0xC9A24BFF);
  return look;
}

CastleModel FortsOf(const world::Canyons& canyons) {
  CastleModel all;
  uint32_t seed = 5400;
  for (const world::Canyons::Court& court : canyons.courts()) {
    if (!court.has_fort()) {
      continue;
    }
    CastleModel fort = FortMason(canyons, court, seed += 1000).Build();
    std::ranges::move(fort.parts, std::back_inserter(all.parts));
    std::ranges::move(fort.lanterns, std::back_inserter(all.lanterns));
  }
  return all;
}

float FromMasonry(const Fort& fort, Place at) {
  const auto box = [&](float aside, float along, float half_wide,
                       float half_deep) {
    return TurnedBox{.middle = fort.yard.At(aside, along),
                     .half_wide = half_wide,
                     .half_deep = half_deep,
                     .ahead = fort.yard.ahead}
        .Away(at);
  };
  const float overhang = fort.tower / 2.0f + GateTower::kOver;
  float from = std::min(fort.yard.Away(at) - kSide,
                        box(0.0f, fort.front(), fort.yard.half_wide + kIntoRock,
                            fort.thick / 2.0f));
  for (const float side : {-1.0f, 1.0f}) {
    const auto [aside, along] = CornerTower::At(fort, side);
    const Place corner = fort.yard.At(aside, along);
    from = std::min(
        {from, box(side * fort.beside(), fort.front(), overhang, overhang),
         std::hypot(at.x - corner.x, at.z - corner.z) - CornerTower::kRadius});
  }
  return from;
}

std::vector<Mover> FortFlags(const world::Canyons& canyons) {
  std::vector<Mover> flags;
  for (const world::Canyons::Court& court : canyons.courts()) {
    if (!court.has_fort()) {
      continue;
    }
    const Fort fort = FortOf(court);
    const auto at = [&](Spot spot, float up) {
      const Place place = fort.yard.At(spot.aside, spot.along);
      return Vector3{place.x, canyons.floor() + up, place.z};
    };
    const auto phase = [&flags] {
      return 1.9f * static_cast<float>(flags.size());
    };
    for (const Rod& rod : RodsOf(fort)) {
      const Vector3 ahead = Vector3Subtract(at(rod.out, 0.0f), at({}, 0.0f));
      flags.push_back({.kind = Mover::Kind::kHung,
                       .at = at(rod.at, rod.up),
                       .ahead = ahead,
                       .right = {-ahead.z, 0.0f, ahead.x},
                       .drop = rod.drop,
                       .cloth = GetColor(court.cloth()),
                       .phase = phase(),
                       .emblem = court.emblem()});
    }
    for (const Pole& pole : PolesOf(fort)) {
      flags.push_back({.kind = Mover::Kind::kCloth,
                       .at = at(pole.at, pole.top - 0.1f),
                       .fly = 2.8f,
                       .drop = 1.3f,
                       .narrows = 0.8f,
                       .tails = 2,
                       .cloth = GetColor(court.cloth()),
                       .phase = phase()});
    }
  }
  return flags;
}

}  // namespace nanommo
