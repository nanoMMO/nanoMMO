#include "client/scenery/houses.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include <raymath.h>

#include "client/scenery/palisade.h"
#include "common/content/buildings.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegree = kPi / 180.0f;

// Of the floor over the ground, and what the house stands on.
constexpr float kPlinth = 0.28f;
constexpr Color kFootings = {122, 115, 106, 255};
constexpr Color kIron = {46, 43, 44, 255};
constexpr Color kPaving = {150, 143, 132, 255};

struct Floor {
  float low = 0.0f;
  float high = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float x = 0.0f;
  float z = 0.0f;
  float yaw = 0.0f;
};

// The mean of what leans between its low and its high end.
Bulk BulkAt(const Carpenter& carpenter, float half_x, float half_z, float low,
            float high) {
  const float middle = (low + high) / 2.0f;
  const Vector3 at = carpenter.At(0.0f, middle, 0.0f);
  const Vector3 beside = carpenter.At(1.0f, middle, 0.0f);
  return {.at = at,
          .right = Vector3Normalize({beside.x - at.x, 0.0f, beside.z - at.z}),
          .half_x = half_x,
          .half_z = half_z,
          .low = carpenter.At(0.0f, low, 0.0f).y,
          .high = carpenter.At(0.0f, high, 0.0f).y};
}

constexpr float kTurret = 0.98f;

// Of a clock tower, whose shaft ends at this share of the height to its eaves.
constexpr float kShaft = 0.62f;
constexpr float kJut = 0.38f;
constexpr float kSpireOut = 0.42f;

class HouseBuilder {
 public:
  HouseBuilder(const Placed& placed, float snow, BuiltParts& parts)
      : placed_(placed),
        house_(placed.building.house()),
        front_(FrontOf(placed.building)),
        carpenter_(placed.frame, QuirksOf(placed.building), house_.crooked(),
                   snow, parts),
        parts_(parts),
        walls_(ColorOf(house_.walls())),
        beams_(ColorOf(house_.beams(), kWood)),
        glass_(ColorOf(house_.glass(), kLamplit)),
        tiles_(ColorOf(house_.roof())),
        paint_(ColorOf(house_.door(), kWood)) {
    pattern_ = static_cast<int>(carpenter_.Dice(1, 1) *
                                static_cast<float>(Carpenter::kPatterns));
  }

  void Build() {
    MeasureFloors();
    Foundations();
    for (int level = 0; level < static_cast<int>(floors_.size()); ++level) {
      const Floor& floor = floors_[level];
      carpenter_.Shift(floor.x, floor.z, floor.yaw);
      if (level == 0) {
        GroundFloor(floor);
      } else {
        UpperFloor(floor, level);
      }
    }
    Roof(floors_.back());
    if (house_.turret()) {
      Turret();
    }
  }

  std::vector<Bulk> Bulks() {
    MeasureFloors();
    std::vector<Bulk> bulks;
    for (const Floor& floor : floors_) {
      carpenter_.Shift(floor.x, floor.z, floor.yaw);
      const Bulk walls =
          BulkAt(carpenter_, floor.half_x, floor.half_z, floor.low, floor.high);
      const float passage = house_.passage();
      if (!bulks.empty() || passage <= 0.0f) {
        bulks.push_back(walls);
        continue;
      }
      for (const float hand : {-1.0f, 1.0f}) {
        Bulk pier = walls;
        pier.half_x = (floor.half_x - passage / 2.0f) / 2.0f;
        pier.at = Vector3Add(
            walls.at,
            Vector3Scale(walls.right, hand * (floor.half_x - pier.half_x)));
        bulks.push_back(pier);
      }
    }
    const RoofShape roof = RoofOver(floors_.back());
    Bulk over = BulkAt(carpenter_, roof.turned ? roof.span() : roof.run(),
                       roof.turned ? roof.run() : roof.span(),
                       roof.Height(0.0f, roof.span()), roof.ridge());
    over.lean_x = roof.turned || roof.hipped ? roof.span() : 0.0f;
    over.lean_z = !roof.turned || roof.hipped ? roof.span() : 0.0f;
    bulks.push_back(over);
    if (house_.turret() && floors_.size() > 1) {
      const Vector2 corner = TurretAt(floors_.back());
      const float low = floors_[1].low;
      const float high = floors_.back().high + 0.75f;
      Bulk room = BulkAt(carpenter_, kTurret, kTurret, low, high);
      room.at = carpenter_.At(corner.x, (low + high) / 2.0f, corner.y);
      bulks.push_back(room);
      Bulk hat = room;
      hat.low = room.high;
      hat.high = room.high + 2.4f;
      hat.lean_x = hat.lean_z = kTurret;
      bulks.push_back(hat);
    }
    return bulks;
  }

 private:
  void MeasureFloors() {
    const int storeys = static_cast<int>(house_.storeys());
    Floor floor{.low = placed_.foot - 0.3f,
                .high = kPlinth + house_.height(),
                .half_x = house_.width() / 2.0f,
                .half_z = house_.depth() / 2.0f};
    floors_.push_back(floor);
    for (int level = 1; level < storeys; ++level) {
      const float crooked = carpenter_.crooked();
      const float jut =
          house_.jetty() * (0.8f + 0.4f * carpenter_.Dice(level, 2));
      floor.low = floor.high;
      floor.high = floor.low +
                   house_.height() * (0.9f + 0.12f * carpenter_.Dice(level, 3));
      floor.half_x += 0.35f * jut;
      floor.half_z += 0.6f * jut;
      // Further over the street than over the yard behind.
      floor.z += 0.4f * jut;
      floor.x += 0.2f * crooked * (carpenter_.Dice(level, 4) - 0.5f);
      floor.yaw += 0.09f * crooked * (carpenter_.Dice(level, 5) - 0.5f);
      floors_.push_back(floor);
    }
  }

  void Foundations() {
    if (house_.passage() > 0.0f) {
      return;
    }
    const float w = house_.width() / 2.0f;
    const float d = house_.depth() / 2.0f;
    carpenter_.Box(parts_.solid, {-w - 0.07f, placed_.foot - 0.4f, -d - 0.07f},
                   {w + 0.07f, kPlinth, d + 0.07f}, kFootings);
    constexpr int kSteps = 2;
    constexpr float kTread = HouseFront::kStoopOut / kSteps;
    for (int step = 0; step < kSteps; ++step) {
      const float half =
          (HouseFront::kStoop - 0.24f * static_cast<float>(step)) / 2.0f;
      const float top =
          (kPlinth - 0.03f) * static_cast<float>(step + 1) / (kSteps + 0.4f) +
          placed_.foot * 0.3f;
      carpenter_.Box(
          parts_.solid, {front_.door - half, placed_.foot - 0.3f, d - 0.05f},
          {front_.door + half, top,
           d + kTread * static_cast<float>(kSteps - step)},
          Stone(kPaving, carpenter_.seed(), 700 + step), Shade(kPaving, 1.08f));
    }
  }

  Side SideOf(const Floor& floor, int quarter) const {
    return {.quarter = quarter,
            .half = quarter % 2 == 0 ? floor.half_x : floor.half_z,
            .out = quarter % 2 == 0 ? floor.half_z : floor.half_x};
  }

  Carpenter::Paint Plaster() const {
    return [this](int quarter, float u, float y) {
      const float roll =
          carpenter_.Dice(static_cast<int>(8.0f * (y + 40.0f)) * 64 +
                              static_cast<int>(3.0f * (u + 9.0f)),
                          30 + quarter);
      return Shade(walls_, 0.93f + 0.1f * roll);
    };
  }

  // Which of the panels between a floor's posts have a window.
  static bool HasWindow(int bay, int bays, int count) {
    for (int k = 0; k < count; ++k) {
      if (static_cast<int>((static_cast<float>(k) + 0.5f) *
                           static_cast<float>(bays) /
                           static_cast<float>(count)) == bay) {
        return true;
      }
    }
    return false;
  }

  void Framing(const Floor& floor, const Side& side, int windows, bool ground,
               const std::vector<Hole>& leave) {
    const float low = ground ? kPlinth : floor.low;
    const float high = floor.high;
    const float rail = low + 0.38f * (high - low);
    const int bays = std::clamp(
        static_cast<int>(std::lround(2.0f * side.half / 1.12f)), 2, 7);
    const float each = 2.0f * side.half / static_cast<float>(bays);
    const auto blocked = [&](float from, float to, float y0, float y1) {
      return std::ranges::any_of(leave, [&](const Hole& hole) {
        return hole.right > from && hole.left < to && hole.high > y0 &&
               hole.low < y1;
      });
    };
    const bool timbered = house_.timbered();
    if (timbered) {
      carpenter_.Timber(side, -side.half - 0.03f, high - 0.11f,
                        side.half + 0.03f, high - 0.11f, 0.22f, beams_);
      if (!ground) {
        carpenter_.Timber(side, -side.half - 0.03f, low + 0.1f,
                          side.half + 0.03f, low + 0.1f, 0.22f, beams_);
      }
      for (int post = 0; post <= bays; ++post) {
        const float edge = post == 0 ? 0.1f : post == bays ? -0.1f : 0.0f;
        const float u = -side.half + each * static_cast<float>(post) + edge;
        if (!blocked(u - 0.05f, u + 0.05f, low, high)) {
          carpenter_.Timber(side, u, low, u, high,
                            post == 0 || post == bays ? 0.22f : 0.14f, beams_);
        }
      }
    } else {
      carpenter_.Quoins(side, low, high, Shade(ColorOf(house_.beams()), 1.0f));
    }
    for (int bay = 0; bay < bays; ++bay) {
      const float from = -side.half + each * static_cast<float>(bay);
      const float to = from + each;
      if (blocked(from + 0.1f, to - 0.1f, low + 0.2f, high - 0.2f)) {
        continue;
      }
      const bool mirrored = bay >= (bays + 1) / 2;
      const int die = 64 * side.quarter + 8 * bay + (ground ? 512 : 0) +
                      static_cast<int>(16.0f * low);
      const bool window = HasWindow(bay, bays, std::min(windows, bays));
      if (timbered) {
        carpenter_.Timber(side, from, rail, to, rail, 0.13f, beams_);
        carpenter_.Pattern(side,
                           {.left = from + 0.05f,
                            .right = to - 0.05f,
                            .low = low + (ground ? 0.02f : 0.18f),
                            .high = rail - 0.05f},
                           pattern_, mirrored, beams_);
        if (!window) {
          const int over =
              carpenter_.Dice(die, 31) < 0.5f ? 1 : (pattern_ + 3) % 4;
          carpenter_.Pattern(side,
                             {.left = from + 0.05f,
                              .right = to - 0.05f,
                              .low = rail + 0.05f,
                              .high = high - 0.2f},
                             over, mirrored, beams_);
        }
      }
      if (window) {
        const bool roomy = each > 1.35f || bays <= 2;
        const bool boxed =
            house_.flowers() != 0 && carpenter_.Dice(die, 32) < 0.65f;
        carpenter_.Window(
            side, {.u = (from + to) / 2.0f,
                   .low = rail + 0.13f,
                   .wide = std::min(0.95f, each - (roomy ? 0.62f : 0.34f)),
                   .tall = high - 0.34f - rail - 0.13f,
                   .glass = glass_,
                   .frame = timbered ? beams_ : ColorOf(house_.door(), kWood),
                   .shutters = roomy ? paint_ : BLANK,
                   .flowers = boxed ? ColorOf(house_.flowers()) : BLANK});
      }
    }
  }

  void GroundFloor(const Floor& floor) {
    const Color stone = ColorOf(house_.stone());
    const bool of_stone = house_.stone() != 0;
    const Color mortar = Shade(stone, 0.62f);
    const Carpenter::Paint paint =
        of_stone ? Carpenter::Paint([this, mortar](int quarter, float u,
                                                   float y) {
          return Shade(
              mortar,
              1.0f + 0.3f * carpenter_.Dice(
                                static_cast<int>(5.0f * (u + 9.0f)) +
                                    64 * static_cast<int>(5.0f * (y + 20.0f)),
                                34 + quarter));
        })
                 : Plaster();
    if (house_.passage() > 0.0f) {
      Passage(floor, paint, of_stone ? stone : kFootings);
      return;
    }
    carpenter_.Walls(-floor.half_x, floor.half_x, -floor.half_z, floor.half_z,
                     kPlinth - 0.1f, floor.high, paint);
    const float door_high = kPlinth + std::min(1.95f, 0.8f * house_.height());
    std::vector<Hole> leave = {{.left = front_.door - 0.66f,
                                .right = front_.door + 0.66f,
                                .low = 0.0f,
                                .high = door_high + 0.42f}};
    if (front_.bay_width > 0.0f) {
      leave.push_back({.left = front_.bay - front_.bay_width / 2.0f - 0.05f,
                       .right = front_.bay + front_.bay_width / 2.0f + 0.05f,
                       .low = 0.0f,
                       .high = floor.high});
      AddBay(carpenter_, SideOf(floor, 0),
             {.u = front_.bay,
              .wide = front_.bay_width,
              .out = HouseFront::kBayOut - 0.06f,
              .low = -0.12f,
              .sill = kPlinth + 0.55f,
              .head = floor.high - 0.42f,
              .high = floor.high - 0.22f,
              .paint = paint_,
              .glass = glass_,
              .tiles = Shade(tiles_, 0.95f)});
    }
    for (int quarter = 0; quarter < 4; ++quarter) {
      const Side side = SideOf(floor, quarter);
      const std::vector<Hole> own = quarter == 0 ? leave : std::vector<Hole>{};
      const int windows = quarter == 0   ? static_cast<int>(house_.windows())
                          : quarter == 2 ? static_cast<int>(house_.windows())
                                         : 1;
      if (!of_stone) {
        Framing(floor, side, windows, true, own);
        continue;
      }
      std::vector<Hole> holes = own;
      Openings(floor, side, windows, own, holes);
      carpenter_.Stones(side,
                        {.left = -side.half + 0.2f,
                         .right = side.half - 0.2f,
                         .low = kPlinth - 0.04f,
                         .high = floor.high - 0.02f},
                        holes, stone, 0.27f);
      carpenter_.Quoins(side, kPlinth - 0.05f, floor.high, Shade(stone, 1.05f));
      for (const float course : {placed_.foot, 0.0f}) {
        if (kPlinth - 0.05f - course > 0.15f) {
          carpenter_.Stones({.quarter = side.quarter,
                             .half = side.half,
                             .out = side.out + 0.07f},
                            {.left = -side.half - 0.07f,
                             .right = side.half + 0.07f,
                             .low = course,
                             .high = course == 0.0f ? kPlinth : 0.0f},
                            own, kFootings, 0.3f);
        }
        if (placed_.foot > -0.05f) {
          break;
        }
      }
    }
    Door(floor, door_high);
  }

  // The windows of a stone floor, which stand deep in it.
  void Openings(const Floor& floor, const Side& side, int windows,
                const std::vector<Hole>& taken, std::vector<Hole>& holes) {
    if (windows <= 0) {
      return;
    }
    const float each = 2.0f * side.half / static_cast<float>(windows);
    const float low = kPlinth + 0.8f;
    const float high = std::min(floor.high - 0.6f, low + 1.05f);
    for (int k = 0; k < windows; ++k) {
      float u = -side.half + each * (static_cast<float>(k) + 0.5f);
      const float wide = std::min(0.85f, each - 0.5f);
      const auto free = [&](float at) {
        return std::ranges::none_of(taken, [&](const Hole& hole) {
          return hole.right > at - wide / 2.0f - 0.18f &&
                 hole.left < at + wide / 2.0f + 0.18f;
        });
      };
      for (const float shift : {0.0f, 0.3f, -0.3f, 0.6f, -0.6f}) {
        if (free(u + shift) && std::abs(u + shift) < side.half - 0.7f) {
          u += shift;
          break;
        }
      }
      if (wide < 0.35f || !free(u)) {
        continue;
      }
      carpenter_.Window(side,
                        {.u = u,
                         .low = low,
                         .wide = wide,
                         .tall = high - low - 0.22f * wide,
                         .glass = glass_,
                         .frame = Shade(beams_, 1.1f),
                         .flowers = house_.flowers() != 0 && side.quarter == 0
                                        ? ColorOf(house_.flowers())
                                        : BLANK,
                         .arched = true});
      holes.push_back({.left = u - wide / 2.0f - 0.1f,
                       .right = u + wide / 2.0f + 0.1f,
                       .low = low - 0.1f,
                       .high = high + 0.24f * wide});
    }
  }

  void Door(const Floor& floor, float high) {
    const Side side = SideOf(floor, 0);
    constexpr float kHalf = HouseFront::kDoor / 2.0f - 0.07f;
    constexpr int kPlanks = 5;
    const float spring = high - 0.05f;
    const auto arch = [&](float u, float grow) {
      const float share = std::clamp(u / (kHalf + grow), -1.0f, 1.0f);
      return spring + (0.3f + grow) * std::sqrt(1.0f - share * share);
    };
    for (int k = 0; k < kPlanks; ++k) {
      const float from =
          kHalf * (2.0f * static_cast<float>(k) / kPlanks - 1.0f);
      const float to =
          kHalf * (2.0f * static_cast<float>(k + 1) / kPlanks - 1.0f);
      const auto ring = [&](float off) {
        return std::vector<Vector3>{
            carpenter_.On(side, front_.door + from, kPlinth - 0.02f, off),
            carpenter_.On(side, front_.door + to, kPlinth - 0.02f, off),
            carpenter_.On(side, front_.door + to, arch(to, 0.0f), off),
            carpenter_.On(side, front_.door + from, arch(from, 0.0f), off)};
      };
      const Color own = Shade(paint_, 0.86f + 0.26f * carpenter_.Dice(k, 35));
      AddSolid(parts_.trim, ring(-0.02f), ring(0.045f), own, own);
    }
    for (const float y : {kPlinth + 0.35f, spring - 0.35f}) {
      carpenter_.Plate(parts_.fine, side, front_.door - kHalf + 0.03f, y,
                       front_.door + 0.55f * kHalf, y + 0.055f, 0.065f, kIron);
    }
    const float hand = carpenter_.Dice(3, 36) < 0.5f ? 1.0f : -1.0f;
    AddKnob(
        parts_.fine,
        carpenter_.On(side, front_.door + hand * 0.33f, kPlinth + 0.95f, 0.09f),
        0.05f, {214, 176, 74, 255});
    // A pane in the door, which shows the hall is lit.
    carpenter_.Plate(parts_.trim, side, front_.door - 0.16f, spring - 0.28f,
                     front_.door + 0.16f, spring + 0.08f, 0.055f, glass_);
    for (const float bar : {-0.17f, 0.0f, 0.17f}) {
      carpenter_.Plate(parts_.fine, side, front_.door + bar - 0.015f,
                       spring - 0.29f, front_.door + bar + 0.015f,
                       spring + 0.09f, 0.07f, kIron);
    }
    const Color jamb = house_.stone() != 0
                           ? Shade(ColorOf(house_.stone()), 1.2f)
                           : Shade(beams_, 1.05f);
    constexpr float kJamb = 0.17f;
    constexpr int kBlocks = 5;
    for (const float side_of : {-1.0f, 1.0f}) {
      for (int k = 0; k < kBlocks; ++k) {
        const float y0 =
            std::lerp(kPlinth - 0.05f, spring, static_cast<float>(k) / kBlocks);
        const float y1 = std::lerp(kPlinth - 0.05f, spring,
                                   static_cast<float>(k + 1) / kBlocks);
        const float in = front_.door + side_of * kHalf;
        const float out = in + side_of * (kJamb + (k % 2 == 0 ? 0.04f : 0.0f));
        carpenter_.Plate(
            parts_.trim, side, std::min(in, out), y0 + 0.008f,
            std::max(in, out), y1 - 0.008f, 0.1f,
            Shade(jamb,
                  0.88f + 0.22f * carpenter_.Dice(8 * k + (side_of > 0 ? 1 : 0),
                                                  37)));
      }
    }
    constexpr int kArch = 7;
    for (int k = 0; k < kArch; ++k) {
      const auto at = [&](float share, float grow, float off) {
        const float turn = kPi * share;
        return carpenter_.On(side,
                             front_.door + (kHalf + grow) * std::cos(turn),
                             spring + (0.3f + grow) * std::sin(turn), off);
      };
      const float from = (static_cast<float>(k) + 0.03f) / kArch;
      const float to = (static_cast<float>(k) + 0.97f) / kArch;
      const float grow = k == kArch / 2 ? kJamb + 0.08f : kJamb;
      const auto ring = [&](float off) {
        return std::vector<Vector3>{at(from, 0.0f, off), at(to, 0.0f, off),
                                    at(to, grow, off), at(from, grow, off)};
      };
      const Color own = Shade(jamb, 0.9f + 0.22f * carpenter_.Dice(k, 38));
      AddSolid(parts_.trim, ring(-0.02f), ring(0.1f), own, own);
    }
    const float aside = front_.bay_width > 0.0f
                            ? (front_.door > 0.0f ? 1.0f : -1.0f)
                        : front_.door > 0.1f ? -1.0f
                                             : 1.0f;
    float lamp = front_.door + aside * 0.86f;
    lamp = std::clamp(lamp, -side.half + 0.12f, side.half - 0.12f);
    const float y = floor.high - 0.42f;
    AddBar(parts_.trim, carpenter_.On(side, lamp, y + 0.28f, 0.0f),
           carpenter_.On(side, lamp, y + 0.28f, 0.34f), 0.02f, kIron);
    const float w = lamp;
    carpenter_.Lantern({w, y, side.out + 0.32f}, 0.2f, kIron,
                       {232, 194, 122, 255}, 6.0f, 0.8f);
  }

  void Passage(const Floor& floor, const Carpenter::Paint& paint, Color stone) {
    const float half = house_.passage() / 2.0f;
    const float w = floor.half_x;
    const float d = floor.half_z;
    const float low = placed_.foot - 0.4f;
    const float rise = std::min(half, 0.95f);
    const float spring = floor.high - 0.12f - rise;
    for (const float hand : {-1.0f, 1.0f}) {
      carpenter_.Walls(std::min(hand * half, hand * w),
                       std::max(hand * half, hand * w), -d, d, low, floor.high,
                       paint);
      const float mid = hand * (half + w) / 2.0f;
      const float wide = (w - half) / 2.0f;
      for (const int quarter : {0, 2}) {
        // Its u runs the other way behind.
        const float u = quarter == 0 ? mid : -mid;
        const Side side = {.quarter = quarter, .half = wide, .out = d};
        carpenter_.Stones(side,
                          {.left = u - wide,
                           .right = u + wide,
                           .low = placed_.foot,
                           .high = floor.high - 0.02f},
                          {}, stone, 0.3f);
      }
      for (const float out : {half, w}) {
        const bool inner = out == half;
        const int quarter = (hand > 0.0f) == inner ? 3 : 1;
        const float at = inner ? -half : w;
        carpenter_.Stones({.quarter = quarter, .half = d, .out = at},
                          {.left = -d,
                           .right = d,
                           .low = placed_.foot,
                           .high = floor.high - 0.02f},
                          {}, stone, 0.3f);
      }
    }
    // The vault between them, and its ring of stones on each face.
    constexpr int kSegments = 8;
    const auto arch = [&](int k, float grow) {
      const float turn = kPi * static_cast<float>(k) / kSegments;
      return Vector2{(half + grow) * std::cos(turn),
                     spring + (rise + grow) * std::sin(turn)};
    };
    for (int k = 0; k < kSegments; ++k) {
      const Vector2 from = arch(k, 0.0f);
      const Vector2 to = arch(k + 1, 0.0f);
      const auto slab = [&](float z) {
        return std::vector<Vector3>{carpenter_.At(from.x, from.y, z),
                                    carpenter_.At(to.x, to.y, z),
                                    carpenter_.At(to.x, floor.high, z),
                                    carpenter_.At(from.x, floor.high, z)};
      };
      AddSolid(parts_.solid, slab(-d), slab(d), Shade(stone, 0.8f),
               Shade(stone, 0.8f));
      for (const float face : {-1.0f, 1.0f}) {
        const Vector2 a = arch(k, -0.01f);
        const Vector2 b = arch(k + 1, -0.01f);
        const Vector2 c = arch(k + 1, 0.3f);
        const Vector2 e = arch(k, 0.3f);
        const auto ring = [&](float out) {
          const float z = face * (d + out);
          return std::vector<Vector3>{
              carpenter_.At(a.x, a.y, z), carpenter_.At(b.x, b.y, z),
              carpenter_.At(c.x, c.y, z), carpenter_.At(e.x, e.y, z)};
        };
        const Color own = Shade(stone, 0.95f + 0.3f * carpenter_.Dice(k, 39));
        AddSolid(parts_.trim, ring(-0.02f), ring(0.08f), own, own);
      }
    }
    // Over a rider's head.
    const float y = floor.high - 0.46f;
    AddBar(parts_.trim, carpenter_.At(0.0f, floor.high - 0.1f, 0.0f),
           carpenter_.At(0.0f, y + 0.25f, 0.0f), 0.015f, kIron);
    carpenter_.Lantern({0.0f, y, 0.0f}, 0.22f, kIron, {232, 194, 122, 255},
                       8.0f, 1.0f);
  }

  void UpperFloor(const Floor& floor, int level) {
    const Floor& below = floors_[level - 1];
    const float half_x = floor.half_x;
    const float half_z = floor.half_z;
    carpenter_.Walls(-half_x, half_x, -half_z, half_z, floor.low, floor.high,
                     Plaster());
    carpenter_.Box(parts_.trim,
                   {-half_x - 0.02f, floor.low - 0.1f, -half_z - 0.02f},
                   {half_x + 0.02f, floor.low + 0.05f, half_z + 0.02f},
                   Shade(beams_, 0.9f));
    for (int quarter = 0; quarter < 4; ++quarter) {
      const Side side = SideOf(floor, quarter);
      std::vector<Hole> leave;
      const bool oriel = quarter == 0 && level == 1 && house_.oriel();
      if (oriel) {
        const float wide = std::min(1.9f, 1.1f * side.half);
        const float u = house_.gabled() ? 0.0f : -0.3f * front_.door;
        leave.push_back({.left = u - wide / 2.0f - 0.05f,
                         .right = u + wide / 2.0f + 0.05f,
                         .low = floor.low - 1.0f,
                         .high = floor.high});
        AddBay(carpenter_, side,
               {.u = u,
                .wide = wide,
                .out = 0.5f,
                .low = floor.low + 0.35f,
                .sill = floor.low + 0.75f,
                .head = floor.high - 0.5f,
                .high = floor.high - 0.34f,
                .hung = true,
                .paint = Shade(beams_, 1.15f),
                .glass = glass_,
                .tiles = tiles_});
      }
      const int windows =
          quarter == 1 || quarter == 3
              ? 1
              : static_cast<int>(house_.windows()) + (quarter == 0 ? 1 : 0);
      Framing(floor, side, windows, false, leave);
    }
    // The ends of the joists, and the brackets under them.
    carpenter_.Shift(below.x, below.z, below.yaw);
    const Side wall = SideOf(below, 0);
    const float reach = floor.half_z + floor.z - below.half_z - below.z;
    if (reach > 0.08f) {
      const int joists =
          std::max(3, static_cast<int>(2.0f * wall.half / 0.42f));
      for (int k = 0; k < joists; ++k) {
        const float u = -wall.half + 0.12f +
                        (2.0f * wall.half - 0.24f) * static_cast<float>(k) /
                            static_cast<float>(joists - 1);
        carpenter_.Slab(parts_.fine, wall, u - 0.06f, floor.low - 0.24f,
                        u + 0.06f, floor.low - 0.08f, -0.02f, reach + 0.05f,
                        Shade(beams_, 0.85f + 0.3f * carpenter_.Dice(k, 40)));
      }
      const int brackets = std::max(2, static_cast<int>(wall.half / 0.75f) + 1);
      for (int k = 0; k < brackets; ++k) {
        const float u = -wall.half + 0.12f +
                        (2.0f * wall.half - 0.24f) * static_cast<float>(k) /
                            static_cast<float>(brackets - 1);
        const float bay = front_.bay_width / 2.0f;
        if (level == 1 && bay > 0.0f && std::abs(u - front_.bay) < bay) {
          continue;
        }
        if (level == 1 && std::abs(u - front_.door) < 0.75f &&
            house_.passage() <= 0.0f) {
          continue;
        }
        AddBracket(carpenter_, wall, u, floor.low - 0.22f, reach + 0.02f, 0.62f,
                   beams_);
      }
    }
    carpenter_.Shift(floor.x, floor.z, floor.yaw);
    if (level == 1 && house_.sign() != world::TRADE_NONE) {
      const Side side = SideOf(floor, 0);
      const float hand = front_.door > 0.0f ? -1.0f : 1.0f;
      AddSign(carpenter_, side, hand * (side.half - 0.25f), floor.low + 0.55f,
              house_.sign(), kIron);
    }
  }

  RoofShape RoofOver(const Floor& top) const {
    RoofShape roof;
    roof.hipped = house_.hipped();
    roof.turned = roof.hipped ? top.half_z > top.half_x : house_.gabled();
    roof.along = roof.turned ? top.half_z : top.half_x;
    roof.across = roof.turned ? top.half_x : top.half_z;
    roof.top = top.high;
    roof.slope = std::tan(house_.pitch() * kDegree);
    roof.overhang = house_.overhang();
    roof.sweep = house_.sweep();
    roof.sag = house_.sag();
    return roof;
  }

  void Roof(const Floor& top) {
    carpenter_.Shift(top.x, top.z, top.yaw);
    const RoofShape roof = RoofOver(top);
    AddRoof(carpenter_, roof, tiles_, Shade(beams_, 0.95f));
    if (!roof.hipped) {
      AddGables(carpenter_, roof, walls_);
      for (const int quarter :
           roof.turned ? std::array{0, 2} : std::array{1, 3}) {
        Gable(roof,
              {.quarter = quarter, .half = roof.across, .out = roof.along});
      }
    }
    const int dormers = static_cast<int>(house_.dormers());
    for (int k = 0; k < dormers; ++k) {
      const float each = 2.0f * roof.along / static_cast<float>(dormers);
      const float r = -roof.along + each * (static_cast<float>(k) + 0.5f) +
                      0.12f * (carpenter_.Dice(k, 41) - 0.5f);
      const float wide = 1.1f + 0.25f * carpenter_.Dice(k, 42);
      if (std::abs(r) + 0.7f * wide < roof.along + 0.05f) {
        for (const float hand : {1.0f, -1.0f}) {
          if (hand > 0.0f || roof.turned || k % 2 == 0) {
            AddDormer(carpenter_, roof, r, hand, wide, walls_, beams_, tiles_,
                      glass_);
          }
        }
      }
    }
    if (house_.chimney() > 0.0f) {
      const Color brick = house_.stone() != 0
                              ? Shade(ColorOf(house_.stone()), 0.95f)
                              : Color{150, 92, 70, 255};
      const int stacks = static_cast<int>(house_.chimneys());
      for (int k = 0; k < stacks; ++k) {
        const float end = k % 2 == 0 ? 1.0f : -1.0f;
        const float flip = carpenter_.Dice(7, 43) < 0.5f ? 1.0f : -1.0f;
        const int pair = k / 2 + 1;
        const float r = roof.hipped ? 0.45f * end * flip * roof.along
                                    : end * flip *
                                          (roof.along - 0.5f -
                                           0.7f * carpenter_.Dice(k, 44) *
                                               static_cast<float>(pair));
        const float t =
            roof.across *
            (k == 0 ? -0.35f : 0.5f * (carpenter_.Dice(k, 45) - 0.7f));
        const std::size_t smokes = parts_.smoke.size();
        AddChimney(carpenter_, roof, r, t,
                   house_.chimney() * (0.75f + 0.5f * carpenter_.Dice(k, 46)),
                   brick, k);
        if (house_.smoke() == 0 || k % 3 == 1) {
          parts_.smoke.resize(smokes);
        }
      }
    }
  }

  void Gable(const RoofShape& roof, const Side& side) {
    const float low = roof.top - 0.1f;
    const auto under = [&](float u) {
      return roof.Height(roof.along, u) - 0.12f;
    };
    const float peak = under(0.0f);
    const float tall = peak - low;
    if (!house_.timbered()) {
      if (tall > 1.4f) {
        carpenter_.Window(side, {.u = 0.0f,
                                 .low = low + 0.3f * tall,
                                 .wide = 0.6f,
                                 .tall = 0.7f,
                                 .glass = glass_,
                                 .frame = beams_,
                                 .arched = true});
      }
      return;
    }
    const float collar = low + 0.58f * tall;
    const auto reach = [&](float y) {
      float u = 0.0f;
      while (u < side.half && under(u + 0.05f) > y) {
        u += 0.05f;
      }
      return u;
    };
    carpenter_.Timber(side, -side.half, low + 0.02f, side.half, low + 0.02f,
                      0.2f, beams_);
    const float half_collar = reach(collar);
    carpenter_.Timber(side, -half_collar, collar, half_collar, collar, 0.13f,
                      beams_);
    carpenter_.Timber(side, 0.0f, collar, 0.0f, peak, 0.13f, beams_);
    const int studs = std::max(1, static_cast<int>(side.half / 0.8f));
    const float each = side.half / (static_cast<float>(studs) + 0.4f);
    for (int k = 0; k < studs; ++k) {
      for (const float hand : {-1.0f, 1.0f}) {
        const float u = each * (static_cast<float>(k) + 0.5f);
        carpenter_.Timber(
            side, hand * u, low, hand * u,
            std::min(u < half_collar ? collar : under(u), under(u)), 0.12f,
            beams_);
        if (k > 0 || pattern_ % 2 == 0) {
          const float inner = u - (k > 0 ? each : 0.0f);
          if (k > 0) {
            carpenter_.Timber(side, hand * inner, low + 0.1f, hand * u,
                              std::min(collar, under(u)) - 0.15f, 0.1f, beams_);
          }
        }
      }
    }
    for (const float hand : {-1.0f, 1.0f}) {
      carpenter_.Timber(side, hand * half_collar * 0.85f, collar + 0.03f, 0.0f,
                        std::lerp(collar, peak, 0.62f), 0.1f, beams_);
    }
    const float wide = std::min(0.8f, 2.0f * 0.5f * each + 0.1f);
    if (collar - low > 1.0f && wide > 0.4f) {
      carpenter_.Window(side,
                        {.u = 0.0f,
                         .low = low + 0.32f,
                         .wide = wide - 0.16f,
                         .tall = collar - low - 0.52f,
                         .glass = glass_,
                         .frame = beams_,
                         .flowers = house_.flowers() != 0 && side.quarter == 0
                                        ? ColorOf(house_.flowers())
                                        : BLANK});
    }
  }

  Vector2 TurretAt(const Floor& last) const {
    return {front_.door > 0.0f ? last.half_x : -last.half_x, last.half_z};
  }

  void Turret() {
    if (floors_.size() < 2) {
      return;
    }
    const Floor& first = floors_[1];
    const Floor& last = floors_.back();
    carpenter_.Shift(last.x, last.z, last.yaw);
    const float hand = front_.door > 0.0f ? 1.0f : -1.0f;
    const auto [x, z] = TurretAt(last);
    constexpr float kRadius = kTurret;
    constexpr int kSides = 8;
    const float low = first.low + 0.15f;
    const float high = last.high + 0.75f;
    carpenter_.Turned(parts_.solid, x, z,
                      {{0.12f, low - 1.05f},
                       {0.55f, low - 0.6f},
                       {kRadius + 0.04f, low - 0.08f},
                       {kRadius + 0.04f, low + 0.06f}},
                      kSides, Shade(beams_, 1.05f), Shade(beams_, 1.05f));
    carpenter_.Turned(parts_.solid, x, z, {{kRadius, low}, {kRadius, high}},
                      kSides, walls_, walls_);
    carpenter_.Turned(parts_.solid, x, z,
                      {{kRadius + 0.38f, high - 0.12f},
                       {kRadius + 0.36f, high + 0.02f},
                       {0.66f * kRadius, high + 0.75f},
                       {0.32f * kRadius, high + 1.8f},
                       {0.0f, high + 3.3f}},
                      kSides, tiles_, Shade(tiles_, 1.05f));
    if (carpenter_.snow() > 0.2f) {
      carpenter_.Turned(parts_.trim, x, z,
                        {{0.62f * kRadius, high + 0.95f},
                         {0.55f * kRadius, high + 1.15f},
                         {0.36f * kRadius, high + 1.9f},
                         {0.0f, high + 3.4f}},
                        kSides, kSnowWhite, kSnowWhite);
    }
    const Vector3 tip = carpenter_.At(x, high + 3.15f, z);
    const Vector3 over = carpenter_.At(x, high + 4.0f, z);
    AddBar(parts_.trim, tip, over, 0.03f, kIron);
    AddKnob(parts_.trim, Vector3Lerp(tip, over, 0.55f), 0.09f,
            {214, 176, 74, 255});
    const auto corner = [&](int k, float grow, float y) {
      const float turn = 2.0f * kPi * (static_cast<float>(k) + 0.5f) / kSides;
      return carpenter_.At(x + (kRadius + grow) * std::cos(turn), y,
                           z + (kRadius + grow) * std::sin(turn));
    };
    const auto on_face = [&](int k, float across, float y, float grow) {
      return Vector3Lerp(corner(k, grow, y), corner(k + 1, grow, y), across);
    };
    for (int k = 0; k < kSides; ++k) {
      AddBar(parts_.trim, corner(k, 0.0f, low), corner(k, 0.0f, high), 0.055f,
             beams_);
      const float middle = 2.0f * kPi * (static_cast<float>(k) + 1.0f) / kSides;
      // Inside the house it has neither rails nor windows.
      if (std::cos(middle) * hand < -0.1f && std::sin(middle) < 0.1f) {
        continue;
      }
      for (std::size_t level = 1; level < floors_.size(); ++level) {
        const Floor& floor = floors_[level];
        const float sill = floor.low + 0.4f * (floor.high - floor.low);
        const float head = floor.high - 0.35f;
        AddBar(parts_.trim, on_face(k, 0.0f, sill - 0.08f, 0.02f),
               on_face(k, 1.0f, sill - 0.08f, 0.02f), 0.05f, beams_);
        AddBar(parts_.trim, on_face(k, 0.0f, head + 0.08f, 0.02f),
               on_face(k, 1.0f, head + 0.08f, 0.02f), 0.05f, beams_);
        const Vector3 out = {std::cos(middle), 0.0f, std::sin(middle)};
        const Vector3 away = Vector3Subtract(
            carpenter_.At(x + 2.0f * out.x, sill, z + 2.0f * out.z),
            carpenter_.At(x, sill, z));
        constexpr int kRows = 4;
        constexpr int kColumns = 2;
        for (int row = 0; row < kRows; ++row) {
          for (int column = 0; column < kColumns; ++column) {
            const float x0 = 0.2f + 0.3f * static_cast<float>(column) + 0.012f;
            const float x1 =
                0.2f + 0.3f * static_cast<float>(column + 1) - 0.012f;
            const float y0 =
                std::lerp(sill, head, static_cast<float>(row) / kRows);
            const float y1 =
                std::lerp(sill, head, static_cast<float>(row + 1) / kRows) -
                0.03f;
            AddPanel(parts_.trim, on_face(k, x0, y0, 0.03f),
                     on_face(k, x1, y0, 0.03f), on_face(k, x1, y1, 0.03f),
                     on_face(k, x0, y1, 0.03f), away,
                     carpenter_.Pane(glass_, 512 + 64 * k + 8 * row + column));
          }
        }
      }
    }
  }

  const Placed& placed_;
  const world::House& house_;
  HouseFront front_;
  Carpenter carpenter_;
  BuiltParts& parts_;
  Color walls_;
  Color beams_;
  Color glass_;
  Color tiles_;
  Color paint_;
  int pattern_ = 0;
  std::vector<Floor> floors_;
};

}  // namespace

BuiltParts BuildHouse(const Placed& placed, float snow) {
  BuiltParts parts;
  HouseBuilder(placed, snow, parts).Build();
  return parts;
}

std::vector<Bulk> BulksOfHouse(const Placed& placed) {
  BuiltParts none;
  return HouseBuilder(placed, 0.0f, none).Bulks();
}

namespace {

// A shaft of stone with a room for the clock on top, and a spire over both.
class ClockTowerBuilder {
 public:
  ClockTowerBuilder(const Placed& placed, float snow, BuiltParts& parts,
                    std::vector<ClockFace>& clocks)
      : placed_(placed),
        tower_(placed.building.clock_tower()),
        parts_(parts),
        clocks_(clocks),
        carpenter_(placed.frame, QuirksOf(placed.building), tower_.crooked(),
                   snow, parts),
        stone_(ColorOf(tower_.stone())),
        walls_(ColorOf(tower_.walls())),
        beams_(ColorOf(tower_.beams(), kWood)),
        tiles_(ColorOf(tower_.roof())),
        w_(tower_.width() / 2.0f),
        d_(tower_.depth() / 2.0f),
        half_(tower_.passage() / 2.0f),
        shaft_(kShaft * tower_.height()),
        eaves_(tower_.height()),
        middle_((shaft_ + eaves_) / 2.0f + 0.05f) {}

  void Build() {
    Shaft();
    for (int quarter = 0; quarter < 4; ++quarter) {
      ShaftSide(quarter);
    }
    ClockRoom();
    for (int quarter = 0; quarter < 4; ++quarter) {
      Brackets(quarter);
      const Side side = SideOf(quarter, kJut);
      const float radius =
          std::min(0.62f * side.half, 0.4f * (eaves_ - shaft_));
      RoomTimbers(side, radius);
      Dial(side, radius);
      Gable(side);
    }
    Spire();
  }

 private:
  // A square of the spire, by its half sizes and its height.
  struct Ring {
    float x = 0.0f;
    float z = 0.0f;
    float y = 0.0f;
  };

  // One of the four faces between two rings, from its lower left corner around.
  struct SpireFace {
    Vector3 a;
    Vector3 b;
    Vector3 c;
    Vector3 e;
    Vector3 out;
    int ring = 0;
    int face = 0;

    Vector3 At(float across, float up, float lift) const {
      return Vector3Add(
          Vector3Lerp(Vector3Lerp(a, b, across), Vector3Lerp(e, c, across), up),
          Vector3Scale(out, lift));
    }
  };

  Side SideOf(int quarter, float grow) const {
    return {.quarter = quarter,
            .half = (quarter % 2 == 0 ? w_ : d_) + grow,
            .out = (quarter % 2 == 0 ? d_ : w_) + grow};
  }

  Color Masonry(int quarter, float u, float y) const {
    return Shade(
        stone_,
        0.6f + 0.22f * carpenter_.Dice(
                           static_cast<int>(4.0f * (u + 9.0f)) +
                               64 * static_cast<int>(4.0f * (y + 20.0f)),
                           quarter));
  }

  // The stone goes up to where the room of the clock juts out over it.
  void Shaft() {
    const float low = placed_.foot - 0.4f;
    const auto masonry = [this](int quarter, float u, float y) {
      return Masonry(quarter, u, y);
    };
    if (half_ <= 0.0f) {
      carpenter_.Walls(-w_, w_, -d_, d_, low, shaft_, masonry);
      return;
    }
    const float rise = std::min(half_, 1.4f);
    arch_top_ = 2.4f + rise;
    const float over = arch_top_ + 0.45f;
    for (const float hand : {-1.0f, 1.0f}) {
      carpenter_.Walls(std::min(hand * half_, hand * w_),
                       std::max(hand * half_, hand * w_), -d_, d_, low, over,
                       masonry);
      const Side inner = {
          .quarter = hand > 0.0f ? 3 : 1, .half = d_, .out = -half_};
      carpenter_.Stones(
          inner, {.left = -d_, .right = d_, .low = placed_.foot, .high = over},
          {}, stone_, 0.34f);
    }
    Arch(rise, over);
    carpenter_.Walls(-w_, w_, -d_, d_, over - 0.02f, shaft_, masonry);
    AddBar(parts_.trim, carpenter_.At(0.0f, arch_top_, 0.0f),
           carpenter_.At(0.0f, arch_top_ - 0.6f, 0.0f), 0.018f, kIron);
    carpenter_.Lantern({0.0f, arch_top_ - 0.95f, 0.0f}, 0.34f, kIron,
                       {232, 194, 122, 255}, 9.0f, 1.1f);
  }

  // The vault of the passage up to `over`, with a ring of stones at both ends.
  void Arch(float rise, float over) {
    constexpr int kSegments = 10;
    const float spring = arch_top_ - rise;
    const auto arch = [&](int k, float grow) {
      const float turn = kPi * static_cast<float>(k) / kSegments;
      return Vector2{(half_ + grow) * std::cos(turn),
                     spring + (rise + grow) * std::sin(turn)};
    };
    for (int k = 0; k < kSegments; ++k) {
      const Vector2 from = arch(k, 0.0f);
      const Vector2 to = arch(k + 1, 0.0f);
      const auto slab = [&](float z) {
        return std::vector<Vector3>{
            carpenter_.At(from.x, from.y, z), carpenter_.At(to.x, to.y, z),
            carpenter_.At(to.x, over, z), carpenter_.At(from.x, over, z)};
      };
      AddSolid(parts_.solid, slab(-d_), slab(d_), Shade(stone_, 0.78f),
               Shade(stone_, 0.78f));
      for (const float face : {-1.0f, 1.0f}) {
        const Vector2 a = arch(k, -0.01f);
        const Vector2 b = arch(k + 1, -0.01f);
        const Vector2 c = arch(k + 1, 0.42f);
        const Vector2 e = arch(k, 0.42f);
        const auto ring = [&](float out) {
          const float z = face * (d_ + out);
          return std::vector<Vector3>{
              carpenter_.At(a.x, a.y, z), carpenter_.At(b.x, b.y, z),
              carpenter_.At(c.x, c.y, z), carpenter_.At(e.x, e.y, z)};
        };
        const Color own = Shade(stone_, 1.0f + 0.25f * carpenter_.Dice(k, 81));
        AddSolid(parts_.trim, ring(-0.02f), ring(0.12f), own, own);
      }
    }
  }

  // Stones and quoins, with a window where there's room over the arch.
  void ShaftSide(int quarter) {
    const Side side = SideOf(quarter, 0.0f);
    std::vector<Hole> leave;
    if (quarter % 2 == 0 && half_ > 0.0f) {
      leave.push_back({.left = -half_ - 0.2f,
                       .right = half_ + 0.2f,
                       .low = placed_.foot - 0.4f,
                       .high = arch_top_ + 0.3f});
    }
    const float sill = std::max(arch_top_ + 0.75f, 0.42f * tower_.height());
    if (shaft_ - sill > 1.3f) {
      leave.push_back({.left = -0.5f,
                       .right = 0.5f,
                       .low = sill - 0.12f,
                       .high = sill + 1.35f});
      carpenter_.Window(side, {.u = 0.0f,
                               .low = sill,
                               .wide = 0.7f,
                               .tall = 0.85f,
                               .glass = {58, 62, 74, kLamplit},
                               .frame = Shade(beams_, 1.1f),
                               .arched = true});
    }
    carpenter_.Stones(side,
                      {.left = -side.half + 0.24f,
                       .right = side.half - 0.24f,
                       .low = placed_.foot,
                       .high = shaft_ - 0.02f},
                      leave, stone_, 0.34f);
    carpenter_.Quoins(side, placed_.foot, shaft_, Shade(stone_, 1.08f));
  }

  // Of timber, over a row of brackets.
  void ClockRoom() {
    const float x = w_ + kJut;
    const float z = d_ + kJut;
    carpenter_.Walls(
        -x, x, -z, z, shaft_, eaves_, [this](int quarter, float u, float y) {
          return Shade(walls_,
                       0.94f + 0.09f * carpenter_.Dice(
                                           static_cast<int>(3.0f * (u + 9.0f)) +
                                               64 * static_cast<int>(3.0f * y),
                                           84 + quarter));
        });
    carpenter_.Box(parts_.trim, {-x - 0.04f, shaft_ - 0.16f, -z - 0.04f},
                   {x + 0.04f, shaft_ + 0.06f, z + 0.04f}, Shade(beams_, 0.9f));
  }

  void Brackets(int quarter) {
    constexpr int kBrackets = 4;
    const Side below = SideOf(quarter, 0.0f);
    for (int k = 0; k < kBrackets; ++k) {
      const float u = (below.half - 0.15f) *
                      (2.0f * static_cast<float>(k) / (kBrackets - 1) - 1.0f);
      AddBracket(carpenter_, below, u, shaft_ - 0.14f, kJut + 0.03f, 0.8f,
                 beams_);
    }
  }

  // Around a dial of that radius.
  void RoomTimbers(const Side& side, float radius) {
    for (const float y : {shaft_ + 0.12f, eaves_ - 0.12f}) {
      carpenter_.Timber(side, -side.half - 0.03f, y, side.half + 0.03f, y,
                        0.24f, beams_);
    }
    for (const float hand : {-1.0f, 1.0f}) {
      carpenter_.Timber(side, hand * (side.half - 0.11f), shaft_,
                        hand * (side.half - 0.11f), eaves_, 0.24f, beams_);
      const float in = radius + 0.28f;
      if (side.half - in > 0.3f) {
        carpenter_.Timber(side, hand * in, shaft_, hand * in, eaves_, 0.14f,
                          beams_);
      }
      for (const float up : {-1.0f, 1.0f}) {
        carpenter_.Timber(side, hand * (side.half - 0.15f),
                          middle_ + up * 0.44f * (eaves_ - shaft_),
                          hand * 0.5f * radius, middle_ + up * 0.98f * radius,
                          0.13f, beams_);
      }
    }
  }

  void Dial(const Side& side, float radius) {
    constexpr int kRound = 16;
    constexpr Color kGilt = {198, 154, 70, 255};
    const auto on = [&](float turn, float reach, float off) {
      return carpenter_.On(side, reach * std::cos(turn),
                           middle_ + reach * std::sin(turn), off);
    };
    const auto rim = [&](int k, float reach, float off) {
      return on(2.0f * kPi * static_cast<float>(k) / kRound, reach, off);
    };
    const Vector3 behind = carpenter_.On(side, 0.0f, middle_, -3.0f);
    Color face = ColorOf(tower_.face());
    face.a = kLamplit;
    for (int k = 0; k < kRound; ++k) {
      AddFacing(parts_.trim, carpenter_.On(side, 0.0f, middle_, 0.1f),
                rim(k, radius, 0.1f), rim(k + 1, radius, 0.1f), behind, face);
      const auto ring = [&](float off) {
        return std::vector<Vector3>{
            rim(k, radius - 0.03f, off), rim(k + 1, radius - 0.03f, off),
            rim(k + 1, radius + 0.17f, off), rim(k, radius + 0.17f, off)};
      };
      AddSolid(parts_.trim, ring(-0.02f), ring(0.18f), kGilt, kGilt);
    }
    for (int hour = 0; hour < 12; ++hour) {
      const float turn = 2.0f * kPi * static_cast<float>(hour) / 12.0f;
      const float inner = (hour % 3 == 0 ? 0.68f : 0.8f) * radius;
      AddBar(parts_.trim, on(turn, inner, 0.12f),
             on(turn, 0.93f * radius, 0.12f), hour % 3 == 0 ? 0.035f : 0.022f,
             ColorOf(tower_.hands()));
    }
    const Vector3 at = carpenter_.On(side, 0.0f, middle_, 0.13f);
    clocks_.push_back({.at = at,
                       .out = Vector3Normalize(Vector3Subtract(
                           carpenter_.On(side, 0.0f, middle_, 1.13f), at)),
                       .radius = radius});
  }

  // Over a dial, on the foot of the spire.
  void Gable(const Side& side) {
    const float peak = eaves_ + 1.15f * side.half;
    const auto gablet = [&](float off) {
      return std::vector<Vector3>{
          carpenter_.On(side, -0.8f * side.half, eaves_ - 0.05f, off),
          carpenter_.On(side, 0.8f * side.half, eaves_ - 0.05f, off),
          carpenter_.On(side, 0.0f, peak, off)};
    };
    AddSolid(parts_.solid, gablet(-side.out * 0.75f), gablet(0.02f),
             Shade(tiles_, 0.9f), walls_);
    for (const float hand : {-1.0f, 1.0f}) {
      const auto board = [&](float off) {
        return std::vector<Vector3>{
            carpenter_.On(side, hand * 0.95f * side.half, eaves_ - 0.32f, off),
            carpenter_.On(side, 0.0f, peak + 0.02f, off),
            carpenter_.On(side, 0.0f, peak + 0.24f, off),
            carpenter_.On(side, hand * 0.95f * side.half, eaves_ - 0.1f, off)};
      };
      AddSolid(parts_.solid, board(-side.out * 0.75f), board(0.22f),
               Shade(tiles_, 0.95f), Shade(beams_, 1.1f));
      if (carpenter_.snow() > 0.2f) {
        const auto drift = [&](float off) {
          return std::vector<Vector3>{
              carpenter_.On(side, hand * 0.7f * side.half, eaves_ + 0.17f, off),
              carpenter_.On(side, 0.0f, peak + 0.22f, off),
              carpenter_.On(side, 0.0f, peak + 0.42f, off),
              carpenter_.On(side, hand * 0.66f * side.half, eaves_ + 0.36f,
                            off)};
        };
        AddSolid(parts_.trim, drift(-side.out * 0.5f), drift(0.18f), kSnowWhite,
                 kSnowWhite);
      }
    }
    carpenter_.Timber(side, -0.42f * side.half, eaves_ + 0.55f * side.half,
                      0.42f * side.half, eaves_ + 0.55f * side.half, 0.12f,
                      beams_);
    carpenter_.Timber(side, 0.0f, eaves_ + 0.55f * side.half, 0.0f, peak, 0.12f,
                      beams_);
  }

  // Sweeps in from square eaves, with a kink near its tip.
  void Spire() {
    const float reach_x = w_ + kJut + kSpireOut;
    const float reach_z = d_ + kJut + kSpireOut;
    bent_ = 0.28f * tower_.crooked() * (carpenter_.Dice(5, 86) - 0.5f);
    std::vector<Ring> rings = {{reach_x, reach_z, eaves_ - 0.16f},
                               {reach_x, reach_z, eaves_}};
    constexpr int kRings = 9;
    for (int k = 1; k <= kRings; ++k) {
      const float up = static_cast<float>(k) / kRings;
      const float in = std::pow(1.0f - up, 1.7f) * 0.92f + 0.045f * (1.0f - up);
      rings.push_back(
          {reach_x * in, reach_z * in, eaves_ + tower_.spire() * up});
    }
    for (std::size_t k = 0; k + 1 < rings.size(); ++k) {
      SpireStorey(rings[k], rings[k + 1], static_cast<int>(k));
    }
    const Vector3 under = carpenter_.At(0.0f, eaves_ - 0.16f, 0.0f);
    for (int face = 0; face < 4; ++face) {
      AddFacing(parts_.solid, under, SpireCorner(rings[0], face),
                SpireCorner(rings[0], (face + 1) % 4),
                carpenter_.At(0.0f, eaves_ + 2.0f, 0.0f), Shade(beams_, 0.7f));
    }
    Finial(rings.back().y);
  }

  Vector3 SpireCorner(const Ring& ring, int k) const {
    const float spire = tower_.spire();
    const float up = std::max(0.0f, (ring.y - eaves_) / spire);
    const float off = bent_ * up * up * spire * 0.5f;
    const float sx = k == 0 || k == 3 ? -1.0f : 1.0f;
    const float sz = k < 2 ? -1.0f : 1.0f;
    return carpenter_.At(sx * ring.x + off, ring.y, sz * ring.z);
  }

  // The four faces between two rings, tiled over the lowest.
  void SpireStorey(const Ring& from, const Ring& to, int k) {
    Vector3 inside{};
    for (int face = 0; face < 4; ++face) {
      inside = Vector3Add(
          inside, Vector3Add(SpireCorner(from, face), SpireCorner(to, face)));
    }
    inside = Vector3Scale(inside, 1.0f / 8.0f);
    for (int face = 0; face < 4; ++face) {
      const int next = (face + 1) % 4;
      const Vector3 a = SpireCorner(from, face);
      const Vector3 b = SpireCorner(from, next);
      const Vector3 c = SpireCorner(to, next);
      const Vector3 e = SpireCorner(to, face);
      const Color own =
          Shade(tiles_, 0.84f + 0.2f * carpenter_.Dice(8 * k + face, 87));
      AddFacing(parts_.solid, a, b, c, inside, own);
      if (Vector3Distance(c, e) > 1e-3f) {
        AddFacing(parts_.solid, a, c, e, inside, own);
      }
      if (k == 0) {
        continue;
      }
      const Vector3 out = Vector3Normalize(Vector3Subtract(
          Vector3Scale(Vector3Add(Vector3Add(a, b), Vector3Add(c, e)), 0.25f),
          inside));
      const SpireFace covered{
          .a = a, .b = b, .c = c, .e = e, .out = out, .ring = k, .face = face};
      SpireTiles(covered);
      const float snow = carpenter_.snow();
      if (snow > 0.2f && carpenter_.Dice(8 * k + face, 91) <
                             snow + 0.15f * static_cast<float>(k) - 0.1f) {
        SpireSnow(covered);
      }
    }
  }

  void SpireTiles(const SpireFace& on) {
    constexpr int kRows = 3;
    for (int row = 0; row < kRows; ++row) {
      const float v0 = static_cast<float>(row) / kRows - 0.03f;
      const float v1 = static_cast<float>(row + 1) / kRows;
      const float wide = Vector3Distance(Vector3Lerp(on.a, on.e, v0),
                                         Vector3Lerp(on.b, on.c, v0));
      const int count = std::max(1, static_cast<int>(wide / 0.45f));
      for (int tile = 0; tile < count; ++tile) {
        const float u0 = static_cast<float>(tile) / static_cast<float>(count);
        const float u1 =
            static_cast<float>(tile + 1) / static_cast<float>(count);
        const int i = on.ring * 1024 + on.face * 256 + row * 32 + tile;
        AddPanel(
            parts_.fine, on.At(u0, v0, 0.07f + 0.03f * carpenter_.Dice(i, 88)),
            on.At(u1, v0, 0.07f), on.At(u1, v1, 0.02f), on.At(u0, v1, 0.02f),
            on.out, Shade(tiles_, 0.76f + 0.42f * carpenter_.Dice(i, 89)));
      }
    }
  }

  void SpireSnow(const SpireFace& on) {
    const float from = 0.04f + 0.25f * carpenter_.Dice(on.ring, 92 + on.face);
    const std::vector<Vector3> foot = {
        on.At(from, 0.2f, 0.02f), on.At(0.95f, 0.05f, 0.02f),
        on.At(0.97f, 1.05f, 0.02f), on.At(0.03f, 1.05f, 0.02f)};
    const std::vector<Vector3> crest = {
        on.At(from + 0.08f, 0.32f, 0.15f), on.At(0.88f, 0.2f, 0.15f),
        on.At(0.92f, 1.0f, 0.15f), on.At(0.08f, 1.0f, 0.15f)};
    AddSolid(parts_.trim, foot, crest, Shade(kSnowWhite, 0.95f), kSnowWhite,
             false);
  }

  // Two knobs and a weathercock over the last ring of the spire.
  void Finial(float top) {
    constexpr Color kGold = {214, 176, 74, 255};
    const float off = bent_ * tower_.spire() * 0.5f;
    const Vector3 tip = carpenter_.At(off, top - 0.4f, 0.0f);
    const Vector3 over = carpenter_.At(off, top + 1.3f, 0.0f);
    parts_.tip = over;
    AddBar(parts_.trim, tip, over, 0.05f, kIron);
    AddKnob(parts_.trim, Vector3Lerp(tip, over, 0.4f), 0.17f, kGold);
    AddKnob(parts_.trim, Vector3Lerp(tip, over, 0.62f), 0.1f, kGold);
    const Vector3 vane = Vector3Lerp(tip, over, 0.86f);
    AddBar(parts_.fine, Vector3Add(vane, {-0.45f, 0.0f, -0.2f}),
           Vector3Add(vane, {0.45f, 0.0f, 0.2f}), 0.025f, kGold);
  }

  const Placed& placed_;
  const world::ClockTower& tower_;
  BuiltParts& parts_;
  std::vector<ClockFace>& clocks_;
  Carpenter carpenter_;
  Color stone_;
  Color walls_;
  Color beams_;
  Color tiles_;
  // Half sizes of the shaft and of its passage.
  float w_;
  float d_;
  float half_;
  // Heights where the shaft and the room of the clock end.
  float shaft_;
  float eaves_;
  // Height of the dials.
  float middle_;
  // Of the passage, or 0 without one.
  float arch_top_ = 0.0f;
  float bent_ = 0.0f;
};

}  // namespace

BuiltParts BuildClockTower(const Placed& placed, float snow,
                           std::vector<ClockFace>& clocks) {
  BuiltParts parts;
  ClockTowerBuilder(placed, snow, parts, clocks).Build();
  return parts;
}

std::vector<Bulk> BulksOfClockTower(const Placed& placed) {
  const world::ClockTower& tower = placed.building.clock_tower();
  BuiltParts none;
  const Carpenter carpenter(placed.frame, QuirksOf(placed.building),
                            tower.crooked(), 0.0f, none);
  const float w = tower.width() / 2.0f;
  const float d = tower.depth() / 2.0f;
  const float height = tower.height();
  const float shaft = kShaft * height;
  std::vector<Bulk> bulks;
  float over = placed.foot;
  if (tower.passage() > 0.0f) {
    // To where its arch starts to round in.
    over = 3.4f;
    for (const float hand : {-1.0f, 1.0f}) {
      Bulk pier = BulkAt(carpenter, (w - tower.passage() / 2.0f) / 2.0f, d,
                         placed.foot, over);
      pier.at = Vector3Add(pier.at,
                           Vector3Scale(pier.right, hand * (w - pier.half_x)));
      bulks.push_back(pier);
    }
  }
  bulks.push_back(BulkAt(carpenter, w, d, over, shaft));
  bulks.push_back(BulkAt(carpenter, w + kJut, d + kJut, shaft, height));
  Bulk spire = BulkAt(carpenter, w + kJut + kSpireOut, d + kJut + kSpireOut,
                      height, height + tower.spire());
  spire.lean_x = spire.half_x;
  spire.lean_z = spire.half_z;
  bulks.push_back(spire);
  return bulks;
}

}  // namespace nanommo
