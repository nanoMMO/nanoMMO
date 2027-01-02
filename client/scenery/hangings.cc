#include "client/scenery/hangings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"
#include "client/scenery/wares.h"
#include "client/scenery/weaving.h"

namespace nanommo {

namespace {

constexpr Color kIron = {58, 56, 60, 255};
constexpr Color kCopper = {184, 104, 62, 255};
constexpr Color kGilt = {188, 146, 72, 255};
constexpr Color kLinen = {214, 200, 172, 255};
constexpr Color kBone = {216, 200, 168, 255};
constexpr Color kString = {112, 82, 52, 255};

// Meters over the floor at which the hangings begin.
constexpr float kLow = 1.12f;

enum class Hanging : uint8_t {
  kPicture,
  kPortrait,
  kMap,
  kMirror,
  kTapestry,
  kPegs,
  kShelf,
  kPans,
  kHerbs,
  kClock,
  kAntlers,
  kShield,
  kTools
};

std::span<const Hanging> HangingsOf(const RoomStyle& style) {
  using enum Hanging;
  static constexpr std::array kBooks = {kMap, kPortrait, kClock, kPicture};
  static constexpr std::array kArms = {kShield, kAntlers, kShield, kTapestry};
  static constexpr std::array kPotions = {kHerbs, kShelf, kHerbs, kMap};
  static constexpr std::array kInns = {kAntlers, kPicture, kShelf, kClock};
  static constexpr std::array kStores = {kPegs, kShelf, kMap, kPans};
  static constexpr std::array kBakeries = {kPans, kHerbs, kShelf, kPicture};
  static constexpr std::array kFish = {kPicture, kPegs, kTools, kClock};
  static constexpr std::array kShoes = {kTools, kPegs, kPortrait, kTools};
  static constexpr std::array kForges = {kTools, kShield, kTools, kPegs};
  static constexpr std::array kCottages = {kPicture, kPegs, kPans, kPortrait};
  static constexpr std::array kKitchens = {kPans, kHerbs, kShelf, kPicture};
  static constexpr std::array kStudies = {kMap, kPortrait, kClock, kPicture};
  static constexpr std::array kWeavers = {kTapestry, kPegs, kShelf, kTapestry};
  static constexpr std::array kParlors = {kClock, kPortrait, kAntlers,
                                          kPicture};
  static constexpr std::array kNurseries = {kPicture, kPegs, kShelf, kMirror};
  static constexpr std::array kGardens = {kHerbs, kShelf, kPicture, kHerbs};
  static constexpr std::array kBedrooms = {kMirror, kPicture, kTapestry, kPegs};
  static constexpr std::array kStorerooms = {kPegs, kTools, kHerbs, kShelf};
  switch (style.trade) {
    case world::TRADE_BOOK:
      return kBooks;
    case world::TRADE_SWORD:
      return kArms;
    case world::TRADE_POTION:
      return kPotions;
    case world::TRADE_TANKARD:
      return kInns;
    case world::TRADE_SACK:
      return kStores;
    case world::TRADE_LOAF:
      return kBakeries;
    case world::TRADE_FISH:
      return kFish;
    case world::TRADE_BOOT:
      return kShoes;
    case world::TRADE_HAMMER:
      return kForges;
    default:
      break;
  }
  switch (style.home) {
    case Home::kCottage:
      return kCottages;
    case Home::kKitchen:
      return kKitchens;
    case Home::kStudy:
      return kStudies;
    case Home::kWeaver:
      return kWeavers;
    case Home::kParlor:
      return kParlors;
    case Home::kNursery:
      return kNurseries;
    case Home::kGarden:
      return kGardens;
    case Home::kBedroom:
      return kBedrooms;
    case Home::kStore:
      break;
  }
  return kStorerooms;
}

// Along the wall, in the x of a WallSpot.
struct Span {
  float from = 0.0f;
  float to = 0.0f;
};

void Take(std::vector<Span>& free, Span taken) {
  std::vector<Span> left;
  for (const Span& span : free) {
    if (taken.to <= span.from || taken.from >= span.to) {
      left.push_back(span);
      continue;
    }
    if (taken.from > span.from) {
      left.push_back({span.from, taken.from});
    }
    if (taken.to < span.to) {
      left.push_back({taken.to, span.to});
    }
  }
  free = std::move(left);
}

// The middle of a wall's inner face at the floor.
WallSpot MiddleOf(const Carpenter& carpenter, const HouseRoom& room,
                  int quarter, float floor) {
  const float x = room.half_x - HouseRoom::kWall;
  const float z = room.half_z - HouseRoom::kWall;
  const std::array<Vector3, 4> middles = {{{0.0f, floor, z},
                                           {x, floor, 0.0f},
                                           {0.0f, floor, -z},
                                           {-x, floor, 0.0f}}};
  return {carpenter, middles.at(quarter), quarter,
          131 * carpenter.seed() + static_cast<uint32_t>(quarter) +
              static_cast<uint32_t>(16.0f * floor)};
}

// What a piece takes of a wall, and none for one that isn't at it.
Span ShadeOf(const Furniture& piece, const HouseRoom& room, int quarter) {
  constexpr float kNear = 0.12f;
  const auto [half_x, half_z] = piece.Half();
  const float x = room.half_x - HouseRoom::kWall;
  const float z = room.half_z - HouseRoom::kWall;
  const bool along_x = quarter % 2 == 0;
  const float reach = quarter == 0   ? z - piece.ahead - half_z
                      : quarter == 1 ? x - piece.across - half_x
                      : quarter == 2 ? z + piece.ahead - half_z
                                     : x + piece.across - half_x;
  if (reach > kNear) {
    return {};
  }
  const float at = along_x ? piece.across : piece.ahead;
  const float half = along_x ? half_x : half_z;
  const float middle = quarter == 0 || quarter == 3 ? -at : at;
  return {middle - half, middle + half};
}

class Hanger {
 public:
  Hanger(const WallSpot& spot, std::vector<Face>& faces, const RoomStyle& style)
      : spot_(spot),
        faces_(faces),
        style_(style),
        wood_(Shade(style.wood, 0.9f + 0.3f * spot.Dice(0, 121))) {}

  /// `room` is the width of the wall that is free.
  void Add(Hanging hanging, float room) {
    switch (hanging) {
      case Hanging::kPicture:
        Picture(std::min(0.3f, 0.42f * room), 0.21f, false);
        break;
      case Hanging::kPortrait:
        Picture(0.19f, 0.25f, true);
        break;
      case Hanging::kMap:
        Map(std::min(0.42f, 0.45f * room));
        break;
      case Hanging::kMirror:
        Mirror();
        break;
      case Hanging::kTapestry:
        Tapestry(std::min(0.42f, 0.42f * room));
        break;
      case Hanging::kPegs:
        Pegs(std::min(0.42f, 0.44f * room));
        break;
      case Hanging::kShelf:
        WallShelf(std::min(0.45f, 0.45f * room));
        break;
      case Hanging::kPans:
        Pans(std::min(0.42f, 0.45f * room));
        break;
      case Hanging::kHerbs:
        Herbs(std::min(0.36f, 0.42f * room));
        break;
      case Hanging::kClock:
        Clock();
        break;
      case Hanging::kAntlers:
        Antlers();
        break;
      case Hanging::kShield:
        RoundShield();
        break;
      case Hanging::kTools:
        Tools(std::min(0.36f, 0.42f * room));
        break;
    }
  }

 private:
  void Box(Vector3 low, Vector3 high, Color color) {
    spot_.Box(faces_, low, high, color);
  }

  Vector3 Out() const {
    return Vector3Subtract(spot_.At(0.0f, 0.0f, 1.0f),
                           spot_.At(0.0f, 0.0f, 0.0f));
  }

  // A flat piece of a painting, `z` off the wall.
  void Patch(Vector2 a, Vector2 b, Vector2 c, Vector2 d, float z, Color color) {
    AddPanel(faces_, spot_.At(a.x, a.y, z), spot_.At(b.x, b.y, z),
             spot_.At(c.x, c.y, z), spot_.At(d.x, d.y, z), Out(), color);
  }

  void Disc(Vector2 at, float radius, float from, float to, float shrink,
            Color color) {
    const std::array<float, 2> radii = {radius, shrink * radius};
    AddTurned(faces_, spot_.At(at.x, at.y, from), spot_.At(at.x, at.y, to),
              radii, 10, {0.0f, 1.0f, 0.0f}, 1.0f, color);
  }

  void FrameOf(float half_x, float low, float high, Color color) {
    constexpr float kWide = 0.035f;
    Box({-half_x - kWide, low - kWide, 0.0f}, {half_x + kWide, low, 0.035f},
        color);
    Box({-half_x - kWide, high, 0.0f}, {half_x + kWide, high + kWide, 0.035f},
        Shade(color, 1.15f));
    for (const float hand : {-1.0f, 1.0f}) {
      const float in = hand * half_x;
      const float out = hand * (half_x + kWide);
      Box({std::min(in, out), low, 0.0f}, {std::max(in, out), high, 0.035f},
          color);
    }
  }

  // Hills under a sky, or someone before a dark wall.
  void Picture(float half_x, float half_y, bool portrait) {
    const float middle = 1.56f + 0.05f * spot_.Dice(0, 122);
    const float low = middle - half_y;
    const float high = middle + half_y;
    const bool gilt = spot_.Dice(0, 123) < 0.45f;
    FrameOf(half_x, low, high, gilt ? kGilt : wood_);
    const auto patch = [&](float x0, float y0, float x1, float y1, float x2,
                           float y2, float x3, float y3, float z, Color color) {
      const auto at = [&](float x, float y) {
        return Vector2{x * half_x, middle + y * half_y};
      };
      Patch(at(x0, y0), at(x1, y1), at(x2, y2), at(x3, y3), z, color);
    };
    if (portrait) {
      const Color cloth = ColorLerp(style_.cloth, kLinen, 0.15f);
      patch(-1, -1, 1, -1, 1, 1, -1, 1, 0.01f, {66, 58, 52, 255});
      patch(-0.85f, -1, 0.85f, -1, 0.42f, -0.2f, -0.42f, -0.2f, 0.014f, cloth);
      Disc({0.0f, middle + 0.2f * half_y}, 0.36f * half_x, 0.012f, 0.02f, 0.9f,
           {206, 160, 124, 255});
      patch(-0.42f, 0.25f, 0.42f, 0.25f, 0.3f, 0.72f, -0.3f, 0.72f, 0.023f,
            spot_.Dice(0, 124) < 0.5f ? Color{92, 62, 42, 255}
                                      : Color{160, 150, 140, 255});
      return;
    }
    const float dice = spot_.Dice(0, 125);
    const Color sky = dice < 0.4f   ? Color{146, 176, 188, 255}
                      : dice < 0.7f ? Color{212, 156, 108, 255}
                                    : Color{84, 92, 128, 255};
    patch(-1, -1, 1, -1, 1, 1, -1, 1, 0.01f, sky);
    Disc({(dice - 0.5f) * half_x, middle + 0.45f * half_y}, 0.16f * half_y,
         0.011f, 0.014f, 0.95f, {240, 222, 170, 255});
    patch(-1, -0.4f, -0.3f, 0.35f, 0.15f, -0.1f, -0.1f, -0.6f, 0.015f,
          {98, 112, 124, 255});
    patch(-0.1f, -0.5f, 0.55f, 0.2f, 1, -0.2f, 1, -0.7f, 0.015f,
          {116, 126, 130, 255});
    patch(-1, -1, 1, -1, 1, -0.45f, -1, -0.2f, 0.018f, {92, 118, 72, 255});
    patch(-0.1f, -1, 0.35f, -1, 0.1f, -0.35f, 0.02f, -0.33f, 0.021f,
          {190, 162, 112, 255});
  }

  void Map(float half_x) {
    const float low = 1.3f;
    const float high = 1.3f + 1.3f * half_x;
    const Color sheet = {212, 188, 140, 255};
    Patch({-half_x, low}, {half_x, low}, {half_x, high}, {-half_x, high},
          0.012f, sheet);
    for (const float y : {low, high}) {
      Box({-half_x - 0.03f, y - 0.014f, 0.0f},
          {half_x + 0.03f, y + 0.014f, 0.03f}, wood_);
    }
    // Two islands, a way between them and a cross at the end.
    const auto at = [&](float x, float y) {
      return Vector2{x * half_x, std::lerp(low, high, 0.5f + 0.5f * y)};
    };
    const Color land = {150, 140, 88, 255};
    Patch(at(-0.8f, -0.1f), at(-0.3f, -0.65f), at(0.0f, 0.0f), at(-0.5f, 0.6f),
          0.015f, land);
    Patch(at(0.2f, 0.1f), at(0.55f, -0.5f), at(0.85f, 0.1f), at(0.5f, 0.7f),
          0.015f, Shade(land, 0.85f));
    constexpr int kDashes = 4;
    for (int k = 0; k < kDashes; ++k) {
      const float x = -0.4f + 0.22f * static_cast<float>(k);
      const float y = 0.1f + 0.05f * static_cast<float>(k % 2);
      Patch(at(x, y), at(x + 0.12f, y + 0.03f), at(x + 0.12f, y + 0.09f),
            at(x, y + 0.06f), 0.018f, {142, 52, 42, 255});
    }
    Patch(at(0.45f, 0.0f), at(0.52f, 0.0f), at(0.68f, 0.3f), at(0.61f, 0.3f),
          0.018f, {142, 52, 42, 255});
    Patch(at(0.61f, 0.0f), at(0.68f, 0.0f), at(0.52f, 0.3f), at(0.45f, 0.3f),
          0.018f, {142, 52, 42, 255});
  }

  void Mirror() {
    const Vector2 middle = {0.0f, 1.56f};
    const auto oval = [&](float radius, float from, float to, Color color) {
      const std::array<float, 2> radii = {radius, 0.96f * radius};
      // Flat along the wall, which makes the round one tall.
      AddTurned(faces_, spot_.At(middle.x, middle.y, from),
                spot_.At(middle.x, middle.y, to), radii, 14, {0.0f, 1.0f, 0.0f},
                1.4f, color);
    };
    oval(0.2f, 0.0f, 0.03f, kGilt);
    oval(0.165f, 0.03f, 0.036f, {168, 192, 200, 255});
    Patch({-0.09f, 1.5f}, {-0.05f, 1.46f}, {0.09f, 1.66f}, {0.05f, 1.7f},
          0.038f, {212, 226, 228, 255});
  }

  void Tapestry(float half_x) {
    const float low = 0.98f;
    const float high = 1.98f;
    Box({-half_x - 0.06f, high, 0.01f}, {half_x + 0.06f, high + 0.03f, 0.05f},
        wood_);
    for (const float hand : {-1.0f, 1.0f}) {
      AddKnob(faces_, spot_.At(hand * (half_x + 0.07f), high + 0.015f, 0.03f),
              0.028f, kGilt);
    }
    constexpr int kColumns = 7;
    constexpr int kRows = 12;
    const auto at = [&](int column, int row) {
      const float x =
          half_x * (2.0f * static_cast<float>(column) / kColumns - 1.0f);
      const float y = std::lerp(high, low, static_cast<float>(row) / kRows);
      // Folds that grow toward the hem.
      const float fold =
          0.018f + 0.014f * static_cast<float>(row) / kRows *
                       std::sin(2.4f * static_cast<float>(column));
      return spot_.At(x, y, fold);
    };
    const Color ground = style_.cloth;
    const Color figure = ColorLerp(ground, kLinen, 0.7f);
    for (int column = 0; column < kColumns; ++column) {
      for (int row = 0; row < kRows; ++row) {
        const int across = std::abs(column - kColumns / 2);
        const int down = std::abs((row % 6) - 3);
        const bool edge = column == 0 || column == kColumns - 1 || row == 0 ||
                          row == kRows - 1;
        const Color color = edge                 ? kGilt
                            : across + down == 2 ? figure
                            : across + down < 1  ? Shade(kGilt, 1.1f)
                                                 : ground;
        AddPanel(faces_, at(column, row), at(column + 1, row),
                 at(column + 1, row + 1), at(column, row + 1), Out(),
                 Shade(color, 0.92f + 0.12f * static_cast<float>(column % 2)));
      }
    }
  }

  // A rail with a cloak, a hat and a bag.
  void Pegs(float half_x) {
    constexpr float kRail = 1.78f;
    Box({-half_x, kRail - 0.04f, 0.0f}, {half_x, kRail + 0.04f, 0.025f}, wood_);
    constexpr int kPegs = 3;
    for (int k = 0; k < kPegs; ++k) {
      const float x = half_x * (static_cast<float>(k) - 1.0f) * 0.68f;
      Box({x - 0.012f, kRail - 0.015f, 0.0f},
          {x + 0.012f, kRail + 0.015f, 0.09f}, Shade(wood_, 1.2f));
      const float dice = spot_.Dice(k, 126);
      if (k == 0 || dice > 0.8f) {
        Cloak(x, k);
      } else if (dice < 0.45f) {
        const Color felt = Shade(style_.cloth, 0.8f);
        Disc({x, kRail}, 0.15f, 0.03f, 0.045f, 0.98f, felt);
        Disc({x, kRail}, 0.085f, 0.045f, 0.14f, 0.8f, felt);
        Disc({x, kRail}, 0.09f, 0.05f, 0.075f, 1.0f, kGilt);
      } else {
        AddBar(faces_, spot_.At(x - 0.05f, kRail - 0.3f, 0.05f),
               spot_.At(x, kRail, 0.07f), 0.008f, kString);
        AddBar(faces_, spot_.At(x + 0.05f, kRail - 0.3f, 0.05f),
               spot_.At(x, kRail, 0.07f), 0.008f, kString);
        Box({x - 0.09f, kRail - 0.48f, 0.01f},
            {x + 0.09f, kRail - 0.28f, 0.09f}, kString);
        Box({x - 0.095f, kRail - 0.38f, 0.01f},
            {x + 0.095f, kRail - 0.27f, 0.1f}, Shade(kString, 1.25f));
      }
    }
  }

  void Cloak(float x, int k) {
    const Color cloth =
        k == 0 ? ColorLerp(style_.cloth, kString, 0.35f) : kLinen;
    constexpr int kFolds = 5;
    const float top = 1.76f;
    const float hem = 0.72f + 0.1f * spot_.Dice(k, 127);
    const auto at = [&](int fold, bool low) {
      const float share = 2.0f * static_cast<float>(fold) / kFolds - 1.0f;
      const float half = low ? 0.17f : 0.045f;
      return spot_.At(x + half * share,
                      low ? hem + 0.03f * static_cast<float>(fold % 2) : top,
                      (fold % 2 == 0 ? 0.03f : 0.09f) + (low ? 0.02f : 0.0f));
    };
    for (int fold = 0; fold < kFolds; ++fold) {
      AddPanel(faces_, at(fold, true), at(fold + 1, true), at(fold + 1, false),
               at(fold, false), Out(),
               Shade(cloth, fold % 2 == 0 ? 0.85f : 1.05f));
    }
  }

  void WallShelf(float half_x) {
    constexpr float kBoard = 1.36f;
    Box({-half_x, kBoard, 0.0f}, {half_x, kBoard + 0.03f, 0.2f},
        Shade(wood_, 1.1f));
    for (const float hand : {-1.0f, 1.0f}) {
      const float x = hand * (half_x - 0.08f);
      AddBar(faces_, spot_.At(x, kBoard - 0.16f, 0.01f),
             spot_.At(x, kBoard, 0.16f), 0.014f, Shade(wood_, 0.85f));
    }
    if (style_.home == Home::kStudy || style_.trade == world::TRADE_BOOK) {
      AddBooks(spot_.Beside(-half_x + 0.04f, kBoard + 0.03f, 0.0f, 1), faces_,
               2.0f * half_x - 0.08f, 0.3f);
      return;
    }
    if (style_.home == Home::kWeaver && style_.trade == world::TRADE_NONE) {
      AddClothRoll(spot_.Beside(0.0f, kBoard + 0.03f, 0.06f, 1), faces_,
                   0.85f * half_x, 0.05f, style_.cloth);
      AddClothRoll(spot_.Beside(0.0f, kBoard + 0.03f, 0.155f, 2), faces_,
                   0.8f * half_x, 0.045f, kLinen);
      AddClothRoll(spot_.Beside(0.02f, kBoard + 0.115f, 0.105f, 3), faces_,
                   0.75f * half_x, 0.045f, kGilt);
      return;
    }
    const int goods = std::max(2, static_cast<int>(half_x / 0.11f));
    const float each = 2.0f * (half_x - 0.04f) / static_cast<float>(goods);
    for (int k = 0; k < goods; ++k) {
      const float x = -half_x + 0.04f + each * (static_cast<float>(k) + 0.5f);
      const WallSpot at = spot_.Beside(x, kBoard + 0.03f, 0.1f, 10 + k);
      if (style_.home == Home::kGarden || style_.trade == world::TRADE_POTION) {
        if (k % 2 == 0) {
          AddPotPlant(at, faces_, 0.075f, 0.3f);
        } else {
          AddBottle(at, faces_, 0.2f + 0.08f * at.Dice(0, 128));
        }
      } else if (spot_.Dice(k, 129) < 0.85f) {
        AddCrockery(at, faces_);
      }
    }
  }

  // Copper pans on hooks, from the largest to the smallest, and a ladle.
  void Pans(float half_x) {
    constexpr float kRail = 1.86f;
    AddBar(faces_, spot_.At(-half_x, kRail, 0.04f),
           spot_.At(half_x, kRail, 0.04f), 0.012f, kIron);
    constexpr int kPans = 4;
    for (int k = 0; k < kPans; ++k) {
      const float x =
          half_x * (2.0f * (static_cast<float>(k) + 0.5f) / kPans - 1.0f);
      const float radius = 0.095f - 0.014f * static_cast<float>(k);
      AddBar(faces_, spot_.At(x, kRail, 0.045f),
             spot_.At(x, kRail - 0.24f, 0.045f), 0.011f,
             k == kPans - 1 ? kIron : Shade(kCopper, 0.6f));
      if (k == kPans - 1) {
        AddKnob(faces_, spot_.At(x, kRail - 0.27f, 0.055f), 0.04f, kIron);
        continue;
      }
      const Vector2 at = {x, kRail - 0.24f - radius};
      const Color own = k == 1 ? Shade(kIron, 1.2f) : kCopper;
      Disc(at, radius, 0.01f, 0.055f, 1.08f, own);
      Disc(at, 0.92f * radius, 0.056f, 0.058f, 1.0f, Shade(own, 0.7f));
    }
  }

  void Herbs(float half_x) {
    constexpr float kLine = 1.88f;
    AddBar(faces_, spot_.At(-half_x, kLine, 0.03f),
           spot_.At(half_x, kLine, 0.03f), 0.007f, kString);
    constexpr int kBunches = 3;
    for (int k = 0; k < kBunches; ++k) {
      const float x = half_x * (static_cast<float>(k) - 1.0f) * 0.75f;
      AddBunch(spot_.Beside(x, kLine, 0.07f, 20 + k), faces_,
               0.36f + 0.08f * spot_.Dice(k, 130));
    }
  }

 public:
  /// Stalks tied at the top, with their heads down.
  static void AddBunch(const WallSpot& at, std::vector<Face>& faces,
                       float tall) {
    constexpr std::array<Color, 4> kHeads = {{{128, 92, 142, 255},
                                              {112, 134, 78, 255},
                                              {190, 150, 70, 255},
                                              {164, 86, 74, 255}}};
    const Color head =
        kHeads.at(static_cast<std::size_t>(3.99f * at.Dice(0, 131)));
    const Color stalk = {106, 118, 72, 255};
    constexpr int kStalks = 6;
    for (int k = 0; k < kStalks; ++k) {
      const float turn =
          2.0f * PI * (static_cast<float>(k) + at.Dice(k, 132)) / kStalks;
      const float out = 0.06f + 0.02f * at.Dice(k, 133);
      const float x = out * std::cos(turn);
      const float z = 0.8f * out * std::sin(turn);
      const float low = -tall * (0.75f + 0.25f * at.Dice(k, 134));
      AddBar(faces, at.At(0.2f * x, 0.0f, 0.2f * z),
             at.At(0.8f * x, 0.6f * low, 0.8f * z), 0.007f, stalk);
      const std::array<float, 3> tuft = {0.014f, 0.036f, 0.01f};
      AddTurned(faces, at.At(0.75f * x, 0.5f * low, 0.75f * z),
                at.At(x, low, z), tuft, 5, {1.0f, 0.0f, 0.0f}, 1.0f,
                Shade(head, 0.85f + 0.3f * at.Dice(k, 135)));
    }
    at.Turned(faces, {{0.028f, -0.09f}, {0.03f, -0.06f}}, 6, kString, kString);
  }

 private:
  // The hands stand at ten past ten.
  void Clock() {
    constexpr float kMiddle = 1.68f;
    Box({-0.13f, 1.18f, 0.0f}, {0.13f, 1.84f, 0.1f}, wood_);
    Box({-0.16f, 1.84f, 0.0f}, {0.16f, 1.88f, 0.13f}, Shade(wood_, 1.2f));
    Box({-0.15f, 1.14f, 0.0f}, {0.15f, 1.18f, 0.12f}, Shade(wood_, 1.15f));
    Box({-0.08f, 1.22f, 0.1f}, {0.08f, 1.5f, 0.106f}, Shade(wood_, 0.45f));
    Disc({0.0f, kMiddle}, 0.105f, 0.1f, 0.118f, 1.0f, kGilt);
    Disc({0.0f, kMiddle}, 0.088f, 0.118f, 0.122f, 1.0f, kLinen);
    for (const Vector2 hand :
         {Vector2{-0.045f, 0.03f}, Vector2{0.06f, 0.035f}}) {
      AddBar(faces_, spot_.At(0.0f, kMiddle, 0.126f),
             spot_.At(hand.x, kMiddle + hand.y, 0.126f), 0.005f, kIron);
    }
    AddBar(faces_, spot_.At(0.0f, 1.49f, 0.112f),
           spot_.At(0.02f, 1.31f, 0.112f), 0.005f, kGilt);
    Disc({0.02f, 1.29f}, 0.03f, 0.108f, 0.118f, 0.9f, kGilt);
  }

  void Antlers() {
    constexpr float kSkull = 1.5f;
    Patch({-0.1f, kSkull - 0.12f}, {0.1f, kSkull - 0.12f},
          {0.13f, kSkull + 0.1f}, {-0.13f, kSkull + 0.1f}, 0.031f,
          Shade(wood_, 1.1f));
    Box({-0.12f, kSkull - 0.13f, 0.0f}, {0.12f, kSkull + 0.1f, 0.03f}, wood_);
    AddKnob(faces_, spot_.At(0.0f, kSkull, 0.05f), 0.05f, kBone);
    for (const float hand : {-1.0f, 1.0f}) {
      const auto at = [&](float x, float y, float z) {
        return spot_.At(hand * x, kSkull + y, z);
      };
      const std::array<Vector3, 4> beam = {
          at(0.03f, 0.03f, 0.06f), at(0.16f, 0.1f, 0.13f),
          at(0.27f, 0.25f, 0.13f), at(0.25f, 0.42f, 0.1f)};
      constexpr std::array<float, 4> kThick = {0.02f, 0.018f, 0.014f, 0.007f};
      for (std::size_t k = 0; k + 1 < beam.size(); ++k) {
        AddBar(faces_, beam.at(k), beam.at(k + 1), kThick.at(k), kBone);
      }
      AddBar(faces_, beam[1], at(0.13f, 0.27f, 0.17f), 0.01f,
             Shade(kBone, 1.05f));
      AddBar(faces_, beam[2], at(0.38f, 0.36f, 0.16f), 0.01f,
             Shade(kBone, 1.05f));
    }
  }

  void RoundShield() {
    constexpr Vector2 kMiddle = {0.0f, 1.52f};
    // Crossed swords behind it.
    for (const float hand : {-1.0f, 1.0f}) {
      const auto at = [&](float along) {
        return spot_.At(hand * 0.42f * along, kMiddle.y + 0.36f * along, 0.02f);
      };
      AddBar(faces_, at(-0.75f), at(1.0f), 0.018f, {150, 158, 168, 255});
      AddBar(faces_, at(-1.0f), at(-0.8f), 0.016f, kString);
      AddKnob(faces_, at(-0.78f), 0.035f, kGilt);
    }
    Disc(kMiddle, 0.27f, 0.03f, 0.06f, 0.96f, kIron);
    Disc(kMiddle, 0.23f, 0.06f, 0.09f, 0.8f, style_.cloth);
    Disc(kMiddle, 0.07f, 0.09f, 0.14f, 0.4f, kGilt);
  }

  // A hammer, tongs and a saw on nails.
  void Tools(float half_x) {
    constexpr float kRail = 1.8f;
    Box({-half_x, kRail - 0.03f, 0.0f}, {half_x, kRail + 0.03f, 0.02f}, wood_);
    const float each = 0.66f * half_x;
    Box({-each - 0.013f, kRail - 0.36f, 0.03f}, {-each + 0.013f, kRail, 0.055f},
        kString);
    Box({-each - 0.07f, kRail - 0.06f, 0.025f},
        {-each + 0.07f, kRail + 0.015f, 0.075f}, kIron);
    for (const float hand : {-1.0f, 1.0f}) {
      AddBar(faces_, spot_.At(0.045f * hand, kRail - 0.42f, 0.035f),
             spot_.At(-0.02f * hand, kRail - 0.1f, 0.035f), 0.009f, kIron);
      AddBar(faces_, spot_.At(-0.02f * hand, kRail - 0.1f, 0.035f),
             spot_.At(0.03f * hand, kRail - 0.01f, 0.035f), 0.011f, kIron);
    }
    Patch({each - 0.06f, kRail - 0.4f}, {each - 0.03f, kRail - 0.4f},
          {each + 0.07f, kRail - 0.09f}, {each - 0.06f, kRail - 0.09f}, 0.03f,
          {150, 158, 168, 255});
    Box({each - 0.06f, kRail - 0.1f, 0.02f},
        {each + 0.07f, kRail + 0.02f, 0.045f}, kString);
  }

  const WallSpot& spot_;
  std::vector<Face>& faces_;
  const RoomStyle& style_;
  Color wood_;
};

}  // namespace

void HangOnWall(Carpenter& carpenter, const HouseRoom& room, int quarter,
                const std::vector<WallOpening>& openings,
                const RoomStyle& style) {
  constexpr float kCorner = 0.16f;
  // Of a window or a door, with the curtain beside it.
  constexpr float kBeside = 0.24f;
  constexpr float kLeast = 0.5f;
  constexpr float kEach = 1.15f;
  const float half = (quarter % 2 == 0 ? room.half_x : room.half_z) -
                     HouseRoom::kWall - kCorner;
  std::vector<Span> free = {{-half, half}};
  for (const WallOpening& opening : openings) {
    // The `u` of an opening runs the other way.
    if (opening.hole.high > style.floor + kLow) {
      Take(free, {-opening.hole.right - kBeside, -opening.hole.left + kBeside});
    }
  }
  for (const Furniture& piece : room.furniture) {
    if (HighOf(piece, openings, style) > kLow - 0.1f) {
      const Span shade = ShadeOf(piece, room, quarter);
      Take(free, {shade.from - 0.05f, shade.to + 0.05f});
    }
  }
  const WallSpot wall = MiddleOf(carpenter, room, quarter, style.floor);
  const std::span<const Hanging> hangings = HangingsOf(style);
  auto next = static_cast<std::size_t>(wall.Dice(0, 136) *
                                       static_cast<float>(hangings.size())) +
              static_cast<std::size_t>(quarter);
  int index = 0;
  for (const Span& span : free) {
    const float wide = span.to - span.from;
    if (wide < kLeast) {
      continue;
    }
    const int count = std::max(1, static_cast<int>(wide / kEach + 0.3f));
    const float each = wide / static_cast<float>(count);
    for (int k = 0; k < count; ++k) {
      const float x = span.from + each * (static_cast<float>(k) + 0.5f);
      const WallSpot at = wall.Beside(x, 0.0f, 0.0f, 1 + index++);
      Hanger(at, carpenter.parts().inside, style)
          .Add(hangings[next++ % hangings.size()], each);
    }
  }
}

void HangCurtains(Carpenter& carpenter, const HouseRoom& room, int quarter,
                  const std::vector<WallOpening>& openings,
                  const RoomStyle& style) {
  const WallSpot wall = MiddleOf(carpenter, room, quarter, style.floor);
  std::vector<Face>& faces = carpenter.parts().inside;
  const bool light = wall.Dice(0, 137) < 0.4f;
  const Color cloth = light ? kLinen : ColorLerp(style.cloth, kLinen, 0.18f);
  int index = 0;
  for (const WallOpening& opening : openings) {
    const Hole& hole = opening.hole;
    const float low = hole.low - style.floor;
    // Doors and the bays of shops have none.
    if (low < 0.5f || hole.right - hole.left > 1.3f) {
      continue;
    }
    const float left = -hole.right;
    const float right = -hole.left;
    const float rod = std::min(hole.high + opening.rise - style.floor + 0.09f,
                               style.ceiling - 0.1f);
    const float hem = low - 0.14f;
    AddBar(faces, wall.At(left - 0.2f, rod, 0.07f),
           wall.At(right + 0.2f, rod, 0.07f), 0.012f, kIron);
    for (const float hand : {-1.0f, 1.0f}) {
      const float edge = hand < 0.0f ? left : right;
      constexpr int kFolds = 5;
      constexpr float kWide = 0.2f;
      const float slack = 0.05f * wall.Dice(index, 138);
      const auto at = [&](int fold, float y, float in) {
        const float share = static_cast<float>(fold) / kFolds;
        // From inside the opening to beside it.
        const float x = edge + hand * (kWide * (1.0f - in) * (share - 0.35f) +
                                       0.35f * in * kWide);
        return wall.At(x, y, fold % 2 == 0 ? 0.045f : 0.095f);
      };
      // Tied at half the height.
      const float tie = std::lerp(hem, rod, 0.42f) + slack;
      const std::array<std::array<float, 2>, 3> rings = {
          {{hem, 0.0f}, {tie, 0.45f}, {rod, 0.0f}}};
      for (std::size_t ring = 0; ring + 1 < rings.size(); ++ring) {
        const auto [low_y, low_in] = rings.at(ring);
        const auto [high_y, high_in] = rings.at(ring + 1);
        for (int fold = 0; fold < kFolds; ++fold) {
          const Color own = Shade(cloth, fold % 2 == 0 ? 0.86f : 1.06f);
          const Vector3 a = at(fold, low_y, low_in);
          const Vector3 b = at(fold + 1, low_y, low_in);
          const Vector3 c = at(fold + 1, high_y, high_in);
          const Vector3 d = at(fold, high_y, high_in);
          const Vector3 out = Vector3Subtract(wall.At(0.0f, 0.0f, 1.0f),
                                              wall.At(0.0f, 0.0f, 0.0f));
          AddPanel(faces, a, b, c, d, out, own);
          // Seen through the window as well.
          AddPanel(faces, a, b, c, d, Vector3Negate(out), Shade(own, 0.85f));
        }
      }
      const float middle = edge + hand * 0.35f * kWide * 0.45f - hand * 0.01f;
      wall.Box(faces, {middle - 0.075f, tie - 0.018f, 0.035f},
               {middle + 0.075f, tie + 0.018f, 0.105f},
               light ? style.cloth : kGilt);
      ++index;
    }
  }
}

void HangFromBeam(Carpenter& carpenter, const HouseRoom& room, float across,
                  float under, const RoomStyle& style) {
  const bool cooks =
      style.trade == world::TRADE_TANKARD || style.trade == world::TRADE_SACK ||
      (style.trade == world::TRADE_NONE && style.home == Home::kKitchen);
  const bool grows =
      style.trade == world::TRADE_POTION ||
      (style.trade == world::TRADE_NONE && style.home == Home::kGarden);
  if (!cooks && !grows) {
    return;
  }
  std::vector<Face>& faces = carpenter.parts().inside;
  const WallSpot beam(carpenter, {across, under, 0.0f}, 1,
                      977 * carpenter.seed());
  const float half = room.half_z - HouseRoom::kWall - 0.3f;
  constexpr int kPlaces = 8;
  for (int k = 0; k < kPlaces; ++k) {
    const float along =
        half * (2.0f * (static_cast<float>(k) + 0.5f) / kPlaces - 1.0f);
    // The lamp hangs in the middle.
    if (std::abs(along) < 0.3f || beam.Dice(k, 141) < 0.2f) {
      continue;
    }
    const WallSpot at = beam.Beside(along, 0.0f, 0.0f, 1 + k);
    const float dice = beam.Dice(k, 142);
    if (grows || dice < 0.4f) {
      Hanger::AddBunch(at, faces, 0.3f + 0.1f * dice);
    } else if (dice < 0.75f) {
      // A string of onions.
      constexpr int kOnions = 7;
      for (int onion = 0; onion < kOnions; ++onion) {
        const float turn = 2.4f * static_cast<float>(onion);
        AddOval(faces,
                at.At(0.035f * std::cos(turn),
                      -0.08f - 0.04f * static_cast<float>(onion),
                      0.035f * std::sin(turn)),
                {0.035f, 0.032f, 0.035f}, 6, {190, 128, 74, 255});
      }
      AddBar(faces, at.At(0.0f, 0.0f, 0.0f), at.At(0.0f, -0.34f, 0.0f), 0.006f,
             kString);
    } else {
      const std::array<float, 5> ham = {0.014f, 0.03f, 0.075f, 0.085f, 0.04f};
      AddBar(faces, at.At(0.0f, 0.0f, 0.0f), at.At(0.0f, -0.09f, 0.0f), 0.006f,
             kString);
      AddTurned(faces, at.At(0.0f, -0.08f, 0.0f), at.At(0.0f, -0.4f, 0.0f), ham,
                8, {1.0f, 0.0f, 0.0f}, 0.75f, {150, 84, 62, 255});
    }
  }
}

}  // namespace nanommo
