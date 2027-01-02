#include "common/content/furniture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "common/terrain/noise.h"
#include "common/terrain/storeys.h"

namespace nanommo {

namespace {

using Kind = Furniture::Kind;
using Wall = Furniture::Wall;

// From a wall to the back of a piece.
constexpr float kGap = 0.02f;

/// Walls by the side that the door is on.
enum class Side : uint8_t { kBack, kFar, kNear, kFront };

/// A piece before the size of the room is known.
struct Piece {
  Kind kind = Kind::kShelf;
  Side side = Side::kBack;
  /// From -1 to 1, along the back and the front wall from the far corner to the
  /// near one and along the others from the back to the front.
  float along = 0.0f;
  float wide = 1.0f;
  float deep = 0.3f;
  float high = 0.8f;
};

constexpr Piece Shelf(Side side, float along, float wide) {
  return {Kind::kShelf, side, along, wide, 0.32f, 1.95f};
}
constexpr Piece Table(Side side, float along, float wide) {
  return {Kind::kTable, side, along, wide, 0.9f, 0.76f};
}
constexpr Piece Counter(Side side, float along, float wide) {
  return {Kind::kCounter, side, along, wide, 0.55f, 0.95f};
}
constexpr Piece Rack(Side side, float along, float wide) {
  return {Kind::kRack, side, along, wide, 0.3f, 1.75f};
}
constexpr Piece Chest(Side side, float along) {
  return {Kind::kChest, side, along, 0.85f, 0.5f, 0.55f};
}
constexpr Piece Barrel(Side side, float along) {
  return {Kind::kBarrel, side, along, 0.56f, 0.56f, 0.8f};
}
constexpr Piece Sack(Side side, float along) {
  return {Kind::kSack, side, along, 0.5f, 0.5f, 0.5f};
}
constexpr Piece Bed() {
  return {Kind::kBed, Side::kFar, -1.0f, 1.85f, 0.95f, 0.5f};
}
constexpr Piece Rug(float wide, float deep) {
  return {Kind::kRug, Side::kBack, 0.0f, wide, deep, 0.0f};
}
// In a corner at the back of a side wall, whose window is in the middle.
constexpr Piece Hearth(Side side) {
  return {Kind::kHearth, side, -1.0f, 1.3f, 0.52f, 2.0f};
}
constexpr Piece Wardrobe(Side side, float along) {
  return {Kind::kWardrobe, side, along, 1.05f, 0.52f, 1.95f};
}
constexpr Piece Dresser(Side side, float along) {
  return {Kind::kDresser, side, along, 1.25f, 0.44f, 1.95f};
}
constexpr Piece Desk(Side side, float along) {
  return {Kind::kDesk, side, along, 1.2f, 0.92f, 0.76f};
}
constexpr Piece Bunk() {
  return {Kind::kBunk, Side::kFar, -1.0f, 1.8f, 0.85f, 1.75f};
}
constexpr Piece Cradle(Side side, float along) {
  return {Kind::kCradle, side, along, 0.8f, 0.5f, 0.6f};
}
constexpr Piece Loom(Side side) {
  return {Kind::kLoom, side, -1.0f, 1.3f, 0.9f, 1.6f};
}
constexpr Piece Wheel(Side side, float along) {
  return {Kind::kWheel, side, along, 0.85f, 0.42f, 0.95f};
}
constexpr Piece Bench(Side side, float along, float wide) {
  return {Kind::kBench, side, along, wide, 0.36f, 0.46f};
}
constexpr Piece Plant(Side side, float along) {
  return {Kind::kPlant, side, along, 0.42f, 0.42f, 1.0f};
}
constexpr Piece Logs(Side side, float along) {
  return {Kind::kLogs, side, along, 0.7f, 0.4f, 0.5f};
}

// In the order of their claim to the floor.
constexpr Piece kBookshop[] = {
    Rug(2.0f, 1.4f),
    Shelf(Side::kBack, -1.0f, 1.65f),
    Shelf(Side::kBack, 1.0f, 1.65f),
    Shelf(Side::kFar, -1.0f, 1.35f),
    Shelf(Side::kNear, -1.0f, 1.2f),
    Table(Side::kFar, 1.0f, 1.3f),
    Plant(Side::kFront, -0.4f),
    Bench(Side::kNear, 1.0f, 1.0f),
};
constexpr Piece kArmory[] = {
    Rug(2.0f, 1.3f),
    Rack(Side::kBack, -1.0f, 1.6f),
    Rack(Side::kBack, 1.0f, 1.6f),
    Rack(Side::kNear, -1.0f, 1.2f),
    Counter(Side::kFar, 1.0f, 1.7f),
    Chest(Side::kFar, -1.0f),
    Barrel(Side::kFar, -0.5f),
    Bench(Side::kFront, -0.6f, 1.1f),
};
constexpr Piece kApothecary[] = {
    Hearth(Side::kNear),
    Shelf(Side::kBack, -1.0f, 1.45f),
    Shelf(Side::kBack, 0.8f, 1.2f),
    Counter(Side::kFar, 1.0f, 1.5f),
    Shelf(Side::kFar, -1.0f, 1.0f),
    Plant(Side::kNear, 0.6f),
    Barrel(Side::kFront, -0.5f),
};
constexpr Piece kInn[] = {
    Hearth(Side::kNear),
    Counter(Side::kBack, 0.0f, 2.6f),
    Barrel(Side::kBack, -1.0f),
    Table(Side::kFar, 1.0f, 1.3f),
    Table(Side::kFar, -1.0f, 1.3f),
    Barrel(Side::kBack, -0.72f),
    Logs(Side::kNear, 0.1f),
    Bench(Side::kFront, -0.4f, 1.2f),
    Table(Side::kNear, 1.0f, 1.2f),
    Barrel(Side::kFront, 1.0f),
};
constexpr Piece kStore[] = {
    Shelf(Side::kBack, -1.0f, 1.65f), Shelf(Side::kBack, 1.0f, 1.65f),
    Counter(Side::kFar, 1.0f, 1.6f),  Shelf(Side::kNear, -1.0f, 1.2f),
    Barrel(Side::kFar, -1.0f),        Sack(Side::kFar, -0.3f),
    Sack(Side::kNear, 0.2f),          Chest(Side::kFront, -0.5f),
    Sack(Side::kFront, 1.0f),
};
constexpr Piece kBakery[] = {
    Hearth(Side::kNear),
    Shelf(Side::kBack, -1.0f, 1.55f),
    Shelf(Side::kBack, 0.7f, 1.4f),
    Counter(Side::kFar, 1.0f, 1.6f),
    Sack(Side::kFar, -1.0f),
    Barrel(Side::kFar, -0.4f),
    Logs(Side::kNear, 0.1f),
    Sack(Side::kFront, -0.6f),
    Sack(Side::kFront, -0.2f),
};
constexpr Piece kFishmonger[] = {
    Counter(Side::kFar, 1.0f, 1.8f),   Barrel(Side::kBack, -1.0f),
    Barrel(Side::kBack, -0.55f),       Shelf(Side::kBack, 1.0f, 1.4f),
    Counter(Side::kNear, -1.0f, 1.2f), Barrel(Side::kFar, -0.6f),
    Barrel(Side::kFront, -0.4f),       Bench(Side::kNear, 1.0f, 0.9f),
};
constexpr Piece kCobbler[] = {
    Shelf(Side::kBack, -1.0f, 1.35f), Shelf(Side::kBack, 1.0f, 1.35f),
    Table(Side::kFar, 1.0f, 1.2f),    Chest(Side::kFar, -1.0f),
    Shelf(Side::kNear, -1.0f, 1.1f),  Bench(Side::kFront, -0.4f, 1.0f),
};
constexpr Piece kSmithy[] = {
    Hearth(Side::kNear),
    {Kind::kAnvil, Side::kFar, 0.35f, 0.75f, 0.5f, 0.85f},
    Rack(Side::kBack, -1.0f, 1.5f),
    Chest(Side::kBack, 0.7f),
    Barrel(Side::kFar, -1.0f),
    Logs(Side::kNear, 0.1f),
    Barrel(Side::kFar, 1.0f),
};
constexpr Piece kCottage[] = {
    Rug(1.6f, 1.2f),
    Hearth(Side::kNear),
    Bed(),
    Wardrobe(Side::kBack, 0.4f),
    Table(Side::kFar, 1.0f, 1.0f),
    Chest(Side::kBack, -0.3f),
    Bench(Side::kFront, -0.4f, 1.0f),
    Plant(Side::kNear, 1.0f),
    Logs(Side::kNear, 0.1f),
};
constexpr Piece kKitchen[] = {
    Hearth(Side::kNear),         Table(Side::kFar, 0.6f, 1.4f),
    Dresser(Side::kBack, -0.2f), Barrel(Side::kFar, -1.0f),
    Sack(Side::kBack, -0.75f),   Logs(Side::kNear, 0.1f),
    Barrel(Side::kBack, 0.75f),  Counter(Side::kFront, -0.4f, 1.0f),
    Plant(Side::kNear, 1.0f),
};
constexpr Piece kStudy[] = {
    Rug(1.7f, 1.1f),
    Shelf(Side::kBack, -1.0f, 1.35f),
    Shelf(Side::kBack, 1.0f, 1.2f),
    Desk(Side::kFar, 1.0f),
    Shelf(Side::kFar, -1.0f, 1.1f),
    Shelf(Side::kNear, -1.0f, 1.1f),
    Chest(Side::kFront, -0.4f),
    Plant(Side::kNear, 1.0f),
};
constexpr Piece kWeaver[] = {
    Rug(1.5f, 1.2f),
    Loom(Side::kFar),
    Wheel(Side::kFar, 1.0f),
    Shelf(Side::kBack, 1.0f, 1.2f),
    Wardrobe(Side::kNear, -1.0f),
    Chest(Side::kBack, 0.0f),
    Bench(Side::kFront, -0.4f, 1.0f),
    Sack(Side::kNear, 0.3f),
    Plant(Side::kNear, 1.0f),
};
constexpr Piece kParlor[] = {
    Rug(1.8f, 1.3f),
    Hearth(Side::kNear),
    Dresser(Side::kFar, -1.0f),
    Table(Side::kFar, 1.0f, 1.3f),
    Bench(Side::kBack, 0.35f, 1.3f),
    Plant(Side::kBack, -0.7f),
    Logs(Side::kNear, 0.1f),
    Chest(Side::kFront, -0.4f),
    Plant(Side::kNear, 1.0f),
};
constexpr Piece kNursery[] = {
    Rug(1.7f, 1.3f),
    Bunk(),
    Wardrobe(Side::kBack, 1.0f),
    Cradle(Side::kBack, 0.0f),
    Table(Side::kFar, 1.0f, 1.0f),
    Chest(Side::kNear, -0.4f),
    Bench(Side::kFront, -0.4f, 0.9f),
    Plant(Side::kNear, 1.0f),
};
constexpr Piece kGarden[] = {
    Hearth(Side::kNear),
    Table(Side::kFar, 0.6f, 1.3f),
    Shelf(Side::kBack, -0.3f, 1.2f),
    Plant(Side::kFar, -1.0f),
    Plant(Side::kFar, -0.5f),
    Plant(Side::kBack, 0.35f),
    Sack(Side::kBack, 0.8f),
    Plant(Side::kFront, -0.4f),
    Barrel(Side::kFront, 0.0f),
    Plant(Side::kNear, 1.0f),
    Plant(Side::kNear, 0.3f),
};
constexpr Piece kBedroom[] = {
    Rug(1.6f, 1.2f),
    Bed(),
    Wardrobe(Side::kBack, 1.0f),
    Desk(Side::kFar, 1.0f),
    Dresser(Side::kNear, -1.0f),
    Chest(Side::kBack, 0.0f),
    Plant(Side::kNear, 1.0f),
    Bench(Side::kFront, 0.0f, 1.2f),
};
constexpr Piece kStoreroom[] = {
    Shelf(Side::kBack, -1.0f, 1.4f), Shelf(Side::kNear, -1.0f, 1.2f),
    Barrel(Side::kFar, -1.0f),       Barrel(Side::kFar, -0.6f),
    Chest(Side::kFar, 0.4f),         Sack(Side::kBack, 0.5f),
    Sack(Side::kBack, 0.9f),         Wardrobe(Side::kNear, 1.0f),
    Sack(Side::kFront, 0.0f),        Barrel(Side::kFront, 0.6f),
};

std::span<const Piece> PiecesOf(Home home) {
  switch (home) {
    case Home::kCottage:
      return kCottage;
    case Home::kKitchen:
      return kKitchen;
    case Home::kStudy:
      return kStudy;
    case Home::kWeaver:
      return kWeaver;
    case Home::kParlor:
      return kParlor;
    case Home::kNursery:
      return kNursery;
    case Home::kGarden:
      return kGarden;
    case Home::kBedroom:
      return kBedroom;
    case Home::kStore:
      break;
  }
  return kStoreroom;
}

std::span<const Piece> PiecesOf(world::Trade trade, uint32_t quirks) {
  switch (trade) {
    case world::TRADE_BOOK:
      return kBookshop;
    case world::TRADE_SWORD:
      return kArmory;
    case world::TRADE_POTION:
      return kApothecary;
    case world::TRADE_TANKARD:
      return kInn;
    case world::TRADE_SACK:
      return kStore;
    case world::TRADE_LOAF:
      return kBakery;
    case world::TRADE_FISH:
      return kFishmonger;
    case world::TRADE_BOOT:
      return kCobbler;
    case world::TRADE_HAMMER:
      return kSmithy;
    default:
      return PiecesOf(HomeOf(quirks, 0));
  }
}

/// Places pieces from the corners on, each past the ones before it.
class Furnisher {
 public:
  Furnisher(const HouseRoom& room, uint32_t quirks, bool door)
      : inner_x_(room.half_x - HouseRoom::kWall - kGap),
        inner_z_(room.half_z - HouseRoom::kWall - kGap),
        far_(room.door > 0.0f || (room.door == 0.0f && quirks % 2 == 0)
                 ? -1.0f
                 : 1.0f) {
    // A body wide on each side of where it stands or walks in.
    constexpr float kAside = Storeys::kBody + 0.25f;
    free_ = {{.half_wide = 0.9f, .half_deep = 0.9f}};
    if (door) {
      free_.push_back({.across = room.door,
                       .ahead = (room.half_z - 0.45f) / 2.0f,
                       .half_wide = kAside,
                       .half_deep = (room.half_z + 0.45f) / 2.0f});
    }
  }

  std::optional<Furniture> Place(const Piece& piece) const {
    Furniture item{.kind = piece.kind,
                   .wall = WallOf(piece.side),
                   .half_wide = piece.wide / 2.0f,
                   .half_deep = piece.deep / 2.0f,
                   .high = piece.high};
    if (piece.kind == Kind::kRug) {
      return item;
    }
    const float inward = piece.along > 0.0f ? -1.0f : 1.0f;
    if (piece.side == Side::kBack || piece.side == Side::kFront) {
      item.across = -far_ * piece.along * (inner_x_ - item.half_wide);
      item.ahead = (piece.side == Side::kBack ? -1.0f : 1.0f) *
                   (inner_z_ - item.half_deep);
      Slide(item, -far_ * inward);
    } else {
      item.across = (piece.side == Side::kFar ? far_ : -far_) *
                    (inner_x_ - item.half_deep);
      item.ahead = piece.along * (inner_z_ - item.half_wide);
      Slide(item, inward);
    }
    return Fits(item) ? std::optional(item) : std::nullopt;
  }

  void Add(const Furniture& item) { placed_.push_back(item); }

  std::vector<Furniture> Take() { return std::move(placed_); }

 private:
  Wall WallOf(Side side) const {
    if (side == Side::kBack || side == Side::kFront) {
      return side == Side::kBack ? Wall::kBack : Wall::kFront;
    }
    return (side == Side::kFar) == (far_ > 0.0f) ? Wall::kRight : Wall::kLeft;
  }

  // Along the wall, out of the pieces that it overlaps.
  void Slide(Furniture& item, float way) const {
    const bool across = item.wall == Wall::kBack || item.wall == Wall::kFront;
    for (const Furniture& other : placed_) {
      if (other.kind == Kind::kRug || !item.Overlaps(other)) {
        continue;
      }
      const auto [other_x, other_z] = other.Half();
      if (across) {
        item.across = other.across + way * (other_x + item.half_wide + kGap);
      } else {
        item.ahead = other.ahead + way * (other_z + item.half_wide + kGap);
      }
    }
  }

  bool Fits(const Furniture& item) const {
    const auto [half_x, half_z] = item.Half();
    constexpr float kSlack = 1e-3f;
    if (std::abs(item.across) + half_x > inner_x_ + kSlack ||
        std::abs(item.ahead) + half_z > inner_z_ + kSlack) {
      return false;
    }
    const auto blocks = [&](const Furniture& other) {
      return other.kind != Kind::kRug && item.Overlaps(other);
    };
    return std::ranges::none_of(placed_, blocks) &&
           std::ranges::none_of(free_, blocks);
  }

  float inner_x_;
  float inner_z_;
  // Sign of `across` on the side away from the door.
  float far_;
  // Kept clear for bodies, in the middle and behind the door.
  std::vector<Furniture> free_;
  std::vector<Furniture> placed_;
};

std::vector<Furniture> Placed(Furnisher furnisher,
                              std::span<const Piece> pieces) {
  for (const Piece& piece : pieces) {
    if (const std::optional<Furniture> item = furnisher.Place(piece)) {
      furnisher.Add(*item);
    }
  }
  return furnisher.Take();
}

}  // namespace

Home HomeOf(uint32_t quirks, int storey) {
  constexpr std::array kGround = {
      Home::kCottage, Home::kKitchen, Home::kStudy, Home::kWeaver,
      Home::kParlor,  Home::kNursery, Home::kGarden};
  constexpr std::array kUpper = {Home::kBedroom, Home::kStudy,   Home::kNursery,
                                 Home::kWeaver,  Home::kBedroom, Home::kStore};
  const uint32_t roll = Hash(quirks, 23, storey);
  return storey == 0 ? kGround.at(roll % kGround.size())
                     : kUpper.at(roll % kUpper.size());
}

std::vector<Furniture> FurnitureOf(const HouseRoom& room, world::Trade trade,
                                   uint32_t quirks) {
  return Placed(Furnisher(room, quirks, true), PiecesOf(trade, quirks));
}

std::vector<Furniture> UpstairsOf(const HouseRoom& room, uint32_t quirks,
                                  int storey) {
  return Placed(Furnisher(room, quirks + static_cast<uint32_t>(storey), false),
                PiecesOf(HomeOf(quirks, storey)));
}

}  // namespace nanommo
