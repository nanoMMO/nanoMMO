#include "client/scenery/furniture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raymath.h>

#include "client/scenery/hearths.h"
#include "client/scenery/joinery.h"
#include "client/scenery/shapes.h"
#include "client/scenery/wares.h"
#include "client/scenery/weaving.h"

namespace nanommo {

namespace {

using Kind = Furniture::Kind;
using Wall = Furniture::Wall;

constexpr Color kIron = {58, 56, 60, 255};
constexpr Color kSteel = {150, 158, 168, 255};
constexpr Color kGilt = {188, 146, 72, 255};
constexpr Color kGrip = {92, 58, 38, 255};
constexpr Color kLinen = {214, 200, 172, 255};
constexpr Color kSacking = {186, 160, 116, 255};

// Under the sill of a window.
constexpr float kUnder = 0.08f;

class FurnitureBuilder {
 public:
  FurnitureBuilder(Carpenter& carpenter, const Furniture& piece,
                   const RoomStyle& style, float high, int index)
      : carpenter_(carpenter),
        parts_(carpenter.parts()),
        faces_(parts_.inside),
        style_(style),
        piece_(piece),
        half_(piece.half_wide),
        deep_(2.0f * piece.half_deep),
        high_(high),
        middle_{piece.across, style.floor, piece.ahead},
        spot_(carpenter, Back(), static_cast<int>(piece.wall),
              31 * carpenter.seed() + static_cast<uint32_t>(index)),
        wood_(Shade(style.wood, 0.85f + 0.3f * spot_.Dice(0, 1))) {}

  void Build() {
    switch (piece_.kind) {
      case Kind::kShelf:
        Shelf();
        break;
      case Kind::kRack:
        Rack();
        break;
      case Kind::kTable:
        Table();
        break;
      case Kind::kCounter:
        Counter();
        break;
      case Kind::kBed:
        Bed();
        break;
      case Kind::kChest:
        Chest();
        break;
      case Kind::kBarrel:
        AddBarrel(carpenter_, faces_, faces_, middle_, half_, high_, wood_);
        break;
      case Kind::kSack:
        AddSack(carpenter_, faces_, faces_, middle_, half_, high_ / 1.05f,
                Shade(kSacking, 0.85f + 0.25f * spot_.Dice(0, 2)));
        break;
      case Kind::kAnvil:
        Anvil();
        break;
      case Kind::kRug:
        Rug();
        break;
      case Kind::kHearth:
        AddFireplace(spot_, parts_, Size(),
                     {.use = UseOfFire(),
                      .ceiling = style_.ceiling,
                      .stone = style_.stone,
                      .wood = wood_});
        break;
      case Kind::kWardrobe:
        AddWardrobe(spot_, faces_, Size(), wood_, Painted());
        break;
      case Kind::kDresser:
        AddDresser(spot_, faces_, Size(), wood_, Painted());
        break;
      case Kind::kDesk:
        AddDesk(spot_, faces_, Size(), wood_, style_.cloth);
        break;
      case Kind::kBunk:
        AddBunk(spot_, faces_, Size(), wood_, style_.cloth);
        break;
      case Kind::kCradle:
        AddCradle(spot_, faces_, Size(), wood_, style_.cloth);
        break;
      case Kind::kLoom:
        AddLoom(spot_, faces_, Size(), wood_, style_.cloth);
        break;
      case Kind::kWheel:
        AddSpinningWheel(spot_, faces_, Size(), wood_, kLinen);
        break;
      case Kind::kBench:
        AddBench(spot_, faces_, Size(), wood_, style_.cloth);
        break;
      case Kind::kPlant:
        AddPotPlant(spot_.Beside(0.0f, 0.0f, half_, 1), faces_, 0.85f * half_,
                    high_ * (0.8f + 0.2f * spot_.Dice(0, 9)));
        break;
      case Kind::kLogs:
        AddLogs(spot_, faces_, half_, deep_ - 0.02f, high_);
        break;
    }
  }

 private:
  PieceSize Size() const {
    return {.half = half_, .deep = deep_, .high = high_};
  }

  // Of cupboards, whose panels some houses paint like their door.
  Color Painted() const {
    return spot_.Dice(0, 10) < 0.6f ? ColorLerp(style_.cloth, kLinen, 0.12f)
                                    : Shade(wood_, 1.25f);
  }

  HearthUse UseOfFire() const {
    switch (style_.trade) {
      case world::TRADE_HAMMER:
        return HearthUse::kForge;
      case world::TRADE_NONE:
        return style_.home == Home::kParlor ? HearthUse::kWarmth
                                            : HearthUse::kCooking;
      default:
        return HearthUse::kCooking;
    }
  }

  // The middle of the back, on the floor.
  Vector3 Back() const {
    const auto [half_x, half_z] = piece_.Half();
    switch (piece_.wall) {
      case Wall::kFront:
        return {middle_.x, middle_.y, middle_.z + half_z};
      case Wall::kRight:
        return {middle_.x + half_x, middle_.y, middle_.z};
      case Wall::kBack:
        return {middle_.x, middle_.y, middle_.z - half_z};
      case Wall::kLeft:
        break;
    }
    return {middle_.x - half_x, middle_.y, middle_.z};
  }

  void Box(Vector3 low, Vector3 high, Color color) {
    spot_.Box(faces_, low, high, color);
  }

  // Goods beside one another from -half to half.
  template <typename Add>
  void Row(float half, float y, float z, float each, int row, const Add& add) {
    const int count = std::max(1, static_cast<int>(2.0f * half / each));
    const float step = 2.0f * half / static_cast<float>(count);
    for (int k = 0; k < count; ++k) {
      const int index = 32 * row + k;
      if (spot_.Dice(index, 3) < 0.12f) {
        continue;
      }
      const float x = -half + step * (static_cast<float>(k) + 0.5f) +
                      0.15f * step * (spot_.Dice(index, 4) - 0.5f);
      add(spot_.Beside(x, y, z, index));
    }
  }

  // `room` is the height up to what's above.
  void Goods(float half, float y, float room, int row) {
    const float z = 0.55f * deep_;
    switch (style_.trade) {
      case world::TRADE_POTION:
        Row(half, y, z, 0.145f, row, [&](const WallSpot& at) {
          AddBottle(at, faces_, room * (0.5f + 0.35f * at.Dice(0, 5)));
        });
        break;
      case world::TRADE_LOAF:
        Row(half, y, z, 0.26f, row, [&](const WallSpot& at) {
          AddLoaf(at, faces_, 0.1f + 0.025f * at.Dice(0, 5));
        });
        break;
      case world::TRADE_BOOT:
        Row(half, y, 0.0f, 0.3f, row,
            [&](const WallSpot& at) { AddBoots(at, faces_); });
        break;
      case world::TRADE_BOOK:
        AddBooks(spot_.Beside(-half, y, 0.03f, row), faces_, 2.0f * half, room);
        break;
      default:
        if (style_.trade == world::TRADE_NONE &&
            GoodsOfHome(half, y, room, row)) {
          break;
        }
        Row(half, y, z, 0.21f, row,
            [&](const WallSpot& at) { AddCrockery(at, faces_); });
        break;
    }
  }

  // On the boards of a home. False where the crockery goes.
  bool GoodsOfHome(float half, float y, float room, int row) {
    const float z = 0.55f * deep_;
    // Books among the crockery, and nothing else in a study.
    if (style_.home == Home::kStudy ? row != 3 : row == 1) {
      AddBooks(spot_.Beside(-half, y, 0.03f, row), faces_, 2.0f * half, room);
      return true;
    }
    if (style_.home == Home::kWeaver) {
      const std::array<Color, 4> dyes = {style_.cloth, kLinen, kGilt,
                                         ColorLerp(style_.cloth, kLinen, 0.5f)};
      Row(half, y, z, 0.2f, row, [&](const WallSpot& at) {
        const auto dye = static_cast<std::size_t>(3.99f * at.Dice(0, 5));
        for (int fold = 0; fold < 4; ++fold) {
          const float low = 0.05f * static_cast<float>(fold);
          at.Box(
              faces_, {-0.085f, low, -0.11f},
              {0.085f, low + 0.044f, 0.11f - 0.01f * static_cast<float>(fold)},
              dyes.at((dye + static_cast<std::size_t>(fold / 2)) %
                      dyes.size()));
        }
      });
      return true;
    }
    if (style_.home == Home::kGarden && row % 2 == 0) {
      Row(half, y, z, 0.24f, row, [&](const WallSpot& at) {
        AddPotPlant(at, faces_, 0.085f, 0.9f * room);
      });
      return true;
    }
    return false;
  }

  void Shelf() {
    constexpr float kThick = 0.035f;
    constexpr float kFoot = 0.08f;
    const float inner = half_ - kThick;
    for (const float hand : {-1.0f, 1.0f}) {
      const float x = hand * (half_ - kThick / 2.0f);
      Box({x - kThick / 2.0f, 0.0f, 0.0f}, {x + kThick / 2.0f, high_, deep_},
          wood_);
    }
    Box({-inner, 0.0f, 0.0f}, {inner, high_ - kThick, 0.02f},
        Shade(wood_, 0.72f));
    Box({-inner, 0.0f, 0.02f}, {inner, kFoot, deep_ - 0.03f},
        Shade(wood_, 0.8f));
    const int boards = std::max(1, static_cast<int>((high_ - kFoot) / 0.36f));
    const float gap = (high_ - kFoot) / static_cast<float>(boards);
    for (int row = 0; row < boards; ++row) {
      const float y = kFoot + gap * static_cast<float>(row);
      Box({-inner, y, 0.02f}, {inner, y + kThick, deep_ - 0.01f},
          Shade(wood_, 1.05f));
      Goods(inner - 0.02f, y + kThick, gap - kThick, row);
    }
    Box({-half_ - 0.03f, high_ - kThick, 0.0f},
        {half_ + 0.03f, high_ + 0.015f, deep_ + 0.03f}, Shade(wood_, 1.1f));
    if (high_ < piece_.high) {
      Goods(inner - 0.05f, high_ + 0.015f, 0.3f, boards);
    }
  }

  void Counter() {
    constexpr float kTop = 0.05f;
    const float body = high_ - kTop;
    Box({-half_ + 0.04f, 0.0f, 0.0f}, {half_ - 0.04f, body, deep_ - 0.06f},
        Shade(wood_, 0.8f));
    const int panels = std::max(2, static_cast<int>(2.0f * half_ / 0.55f));
    const float each = (2.0f * half_ - 0.08f) / static_cast<float>(panels);
    for (int k = 0; k <= panels; ++k) {
      const float x = -half_ + 0.04f + each * static_cast<float>(k);
      Box({x - 0.04f, 0.0f, deep_ - 0.07f}, {x + 0.04f, body, deep_ - 0.035f},
          Shade(wood_, 1.05f));
    }
    for (const float y : {0.0f, body - 0.12f}) {
      Box({-half_ + 0.04f, y, deep_ - 0.07f},
          {half_ - 0.04f, y + 0.12f, deep_ - 0.04f}, wood_);
    }
    Box({-half_, body, 0.0f}, {half_, high_, deep_}, Shade(wood_, 1.2f));
    OnCounter(half_ - 0.12f);
  }

  void OnCounter(float half) {
    const float z = 0.55f * deep_;
    switch (style_.trade) {
      case world::TRADE_FISH:
        Row(half, high_, z, 0.44f, 0, [&](const WallSpot& at) {
          AddFish(at, faces_, 0.17f + 0.04f * at.Dice(0, 5));
        });
        break;
      case world::TRADE_LOAF:
        Row(half, high_, z, 0.3f, 0, [&](const WallSpot& at) {
          AddLoaf(at, faces_, 0.12f + 0.03f * at.Dice(0, 5));
        });
        break;
      case world::TRADE_TANKARD:
        Row(half, high_, z, 0.24f, 0,
            [&](const WallSpot& at) { AddMug(at, faces_); });
        break;
      case world::TRADE_POTION:
        Row(half, high_, z, 0.3f, 0, [&](const WallSpot& at) {
          AddBottle(at, faces_, 0.16f + 0.12f * at.Dice(0, 5));
        });
        break;
      case world::TRADE_SWORD:
        // A meter long, with the point toward -x.
        Sword(spot_.Beside(-0.56f, high_ + 0.03f, 0.7f * z, 1), true);
        Sword(spot_.Beside(-0.44f, high_ + 0.03f, 1.3f * z, 2), true);
        break;
      default:
        Row(half, high_, z, 0.34f, 0,
            [&](const WallSpot& at) { AddCrockery(at, faces_); });
        break;
    }
    AddCandle(spot_.Beside(half, high_, 0.3f * deep_, 90), faces_);
  }

  void Stool(float x, float z) {
    constexpr float kHigh = 0.45f;
    const WallSpot at = spot_.Beside(x, 0.0f, z, 80);
    for (const Vector2 leg :
         {Vector2{-1.0f, -0.6f}, Vector2{1.0f, -0.6f}, Vector2{0.0f, 1.0f}}) {
      AddBar(faces_, at.At(0.14f * leg.x, 0.0f, 0.14f * leg.y),
             at.At(0.08f * leg.x, kHigh - 0.03f, 0.08f * leg.y), 0.02f,
             Shade(wood_, 0.85f));
    }
    at.Turned(faces_, {{0.16f, kHigh - 0.05f}, {0.17f, kHigh}}, 9, wood_,
              Shade(wood_, 1.15f));
  }

  void Table() {
    constexpr float kTop = 0.05f;
    constexpr float kSeat = 0.3f;
    const float edge = deep_ - kSeat;
    for (const float hand : {-1.0f, 1.0f}) {
      const float x = hand * (half_ - 0.1f);
      for (const float z : {0.08f, edge - 0.08f}) {
        Box({x - 0.035f, 0.0f, z - 0.035f},
            {x + 0.035f, high_ - kTop, z + 0.035f}, Shade(wood_, 0.85f));
      }
      Box({x - 0.025f, 0.14f, 0.08f}, {x + 0.025f, 0.2f, edge - 0.08f},
          Shade(wood_, 0.8f));
    }
    Box({-half_ + 0.08f, high_ - kTop - 0.09f, 0.06f},
        {half_ - 0.08f, high_ - kTop, edge - 0.06f}, Shade(wood_, 0.8f));
    Box({-half_, high_ - kTop, 0.0f}, {half_, high_, edge},
        Shade(wood_, 1.12f));
    const int stools = half_ > 0.55f ? 2 : 1;
    for (int k = 0; k < stools; ++k) {
      const float side =
          stools == 1 ? 0.0f : static_cast<float>(2 * k - 1) * 0.5f * half_;
      Stool(side + 0.1f * (spot_.Dice(k, 6) - 0.5f),
            edge + 0.06f + 0.06f * spot_.Dice(k, 7));
    }
    OnTable(edge);
  }

  void OnTable(float edge) {
    const float left = -0.55f * half_;
    const float right = 0.5f * half_;
    AddCandle(spot_.Beside(0.05f * half_, high_, 0.3f * edge, 90), faces_);
    switch (style_.trade) {
      case world::TRADE_BOOK:
        AddPile(spot_.Beside(left, high_, 0.45f * edge, 1), faces_, 5);
        AddPile(spot_.Beside(right + 0.12f, high_, 0.35f * edge, 2), faces_, 3);
        AddOpenBook(spot_.Beside(0.15f * half_, high_, 0.72f * edge, 3), faces_,
                    style_.cloth);
        break;
      case world::TRADE_BOOT:
        AddBoots(spot_.Beside(left, high_, 0.25f * edge, 1), faces_);
        AddBoots(spot_.Beside(right, high_, 0.3f * edge, 2), faces_);
        break;
      default:
        AddMug(spot_.Beside(left, high_, 0.72f * edge, 1), faces_);
        AddMug(spot_.Beside(right + 0.1f, high_, 0.66f * edge, 2), faces_);
        AddLoaf(spot_.Beside(right - 0.12f, high_, 0.42f * edge, 3), faces_,
                0.1f);
        break;
    }
  }

  void Bed() {
    // The head is at the back of the house.
    const float head = piece_.wall == Wall::kLeft ? 1.0f : -1.0f;
    const auto along = [&](float from, float to) {
      // From the foot, 0, to the head, 1.
      const float a = head * (2.0f * from - 1.0f) * half_;
      const float b = head * (2.0f * to - 1.0f) * half_;
      return Vector2{std::min(a, b), std::max(a, b)};
    };
    const auto across = [&](Vector2 x, float y0, float y1, float z0, float z1,
                            Color color) {
      Box({x.x, y0, z0}, {x.y, y1, z1}, color);
    };
    const float end = 0.05f / (2.0f * half_);
    across(along(1.0f - end, 1.0f), 0.0f, 0.95f, 0.0f, deep_, wood_);
    across(along(0.0f, end), 0.0f, 0.55f, 0.0f, deep_, wood_);
    across(along(end, 1.0f - end), 0.16f, 0.32f, 0.03f, deep_ - 0.03f,
           Shade(wood_, 0.85f));
    across(along(end, 1.0f - end), 0.32f, 0.44f, 0.05f, deep_ - 0.05f, kLinen);
    // The blanket hangs over the side, turned back under the pillow.
    const Vector2 blanket = along(end + 0.01f, 0.66f);
    AddQuilt(spot_, faces_, {blanket.x, 0.27f, 0.045f},
             {blanket.y, 0.475f, deep_ - 0.015f}, style_.cloth);
    across(along(0.66f, 0.74f), 0.27f, 0.485f, 0.045f, deep_ - 0.01f,
           Shade(kLinen, 0.9f));
    const Vector2 pillow = along(0.79f, 0.95f);
    const auto ring = [&](float y, float in) {
      return std::vector<Vector3>{
          spot_.At(pillow.x + in, y, 0.16f + in),
          spot_.At(pillow.y - in, y, 0.16f + in),
          spot_.At(pillow.y - in, y, deep_ - 0.16f - in),
          spot_.At(pillow.x + in, y, deep_ - 0.16f - in)};
    };
    AddSolid(faces_, ring(0.44f, 0.0f), ring(0.54f, 0.05f),
             Shade(kLinen, 1.08f), Shade(kLinen, 1.12f));
  }

  void Chest() {
    const float body = 0.66f * high_;
    Box({-half_, 0.0f, 0.02f}, {half_, body, deep_ - 0.02f}, wood_);
    const auto ring = [&](float y, float in) {
      return std::vector<Vector3>{
          spot_.At(-half_ - 0.01f, y, 0.01f + in),
          spot_.At(half_ + 0.01f, y, 0.01f + in),
          spot_.At(half_ + 0.01f, y, deep_ - 0.01f - in),
          spot_.At(-half_ - 0.01f, y, deep_ - 0.01f - in)};
    };
    const float bulge = body + 0.6f * (high_ - body);
    AddSolid(faces_, ring(body, 0.0f), ring(bulge, 0.04f), Shade(wood_, 1.1f),
             Shade(wood_, 1.1f));
    AddSolid(faces_, ring(bulge, 0.04f), ring(high_, 0.14f),
             Shade(wood_, 1.15f), Shade(wood_, 1.2f));
    for (const float x : {-0.62f * half_, 0.62f * half_}) {
      Box({x - 0.03f, 0.0f, 0.01f}, {x + 0.03f, body + 0.02f, deep_ - 0.005f},
          kIron);
    }
    Box({-0.05f, body - 0.07f, deep_ - 0.03f},
        {0.05f, body + 0.05f, deep_ + 0.01f}, kGilt);
  }

  // Along the wall when it `lies`, else with the point down.
  void Sword(const WallSpot& at, bool lies) {
    const auto box = [&](float from, float to, float half, float thick,
                         Color color) {
      if (lies) {
        at.Box(faces_, {from, -thick, -half}, {to, thick, half}, color);
      } else {
        at.Box(faces_, {-half, from, -thick}, {half, to, thick}, color);
      }
    };
    box(0.0f, 0.78f, 0.028f, 0.008f, kSteel);
    box(0.78f, 0.82f, 0.11f, 0.018f, kGilt);
    box(0.82f, 0.95f, 0.016f, 0.016f, kGrip);
    box(0.95f, 0.99f, 0.028f, 0.022f, kGilt);
  }

  void Hammer(const WallSpot& at) {
    const float tall = 0.45f + 0.3f * at.Dice(0, 8);
    at.Box(faces_, {-0.018f, 0.0f, -0.018f}, {0.018f, tall, 0.018f}, kGrip);
    at.Box(faces_, {-0.1f, tall - 0.02f, -0.045f}, {0.1f, tall + 0.07f, 0.045f},
           Shade(kSteel, 0.75f));
  }

  void Rack() {
    for (const float hand : {-1.0f, 1.0f}) {
      const float x = hand * (half_ - 0.04f);
      Box({x - 0.04f, 0.0f, 0.0f}, {x + 0.04f, high_, 0.08f}, wood_);
      Box({x - 0.04f, 0.0f, 0.0f}, {x + 0.04f, 0.08f, deep_}, wood_);
    }
    const bool smith = style_.trade == world::TRADE_HAMMER;
    const float rail = 0.86f;
    Box({-half_, 0.12f, 0.05f}, {half_, 0.17f, 0.24f}, Shade(wood_, 0.9f));
    Box({-half_, rail, 0.0f}, {half_, rail + 0.07f, 0.09f}, Shade(wood_, 1.1f));
    Row(half_ - 0.12f, 0.17f, 0.14f, 0.24f, 0, [&](const WallSpot& at) {
      if (smith) {
        Hammer(at);
      } else {
        Sword(at, false);
      }
    });
    if (high_ < piece_.high) {
      return;
    }
    Box({-half_, high_ - 0.09f, 0.0f}, {half_, high_, 0.07f},
        Shade(wood_, 1.1f));
    const int shields = std::max(1, static_cast<int>(half_ / 0.38f));
    const float each = 2.0f * half_ / static_cast<float>(shields);
    for (int k = 0; k < shields; ++k) {
      const float x = -half_ + each * (static_cast<float>(k) + 0.5f);
      const WallSpot at = spot_.Beside(x, high_ - 0.42f, 0.07f, 40 + k);
      if (smith) {
        Hammer(at.Beside(0.0f, -0.2f, 0.03f, 1));
      } else {
        Shield(at, k % 2 == 0 ? style_.cloth : Shade(kSteel, 0.8f));
      }
    }
  }

  void Shield(const WallSpot& at, Color color) {
    const auto disc = [&](float from, float to, std::array<float, 2> radii,
                          Color paint) {
      AddTurned(faces_, at.At(0.0f, 0.0f, from), at.At(0.0f, 0.0f, to), radii,
                12, {0.0f, 1.0f, 0.0f}, 1.0f, paint);
    };
    disc(0.0f, 0.03f, {0.27f, 0.26f}, kIron);
    disc(0.03f, 0.06f, {0.23f, 0.18f}, color);
    disc(0.06f, 0.11f, {0.07f, 0.03f}, kGilt);
  }

  void Anvil() {
    const float z = 0.5f * deep_;
    const WallSpot at = spot_.Beside(0.0f, 0.0f, z, 1);
    const float stump = 0.52f * high_;
    at.Turned(faces_, {{0.25f, 0.0f}, {0.21f, stump}}, 9, Shade(wood_, 0.8f),
              Shade(wood_, 1.2f));
    at.Box(faces_, {-0.15f, stump, -0.11f}, {0.15f, stump + 0.06f, 0.11f},
           kIron);
    at.Box(faces_, {-0.09f, stump + 0.06f, -0.07f},
           {0.09f, high_ - 0.13f, 0.07f}, kIron);
    at.Box(faces_, {-0.2f, high_ - 0.13f, -0.09f}, {0.2f, high_, 0.09f}, kIron,
           Shade(kSteel, 0.8f));
    constexpr std::array<float, 3> kHorn = {0.07f, 0.055f, 0.012f};
    AddTurned(faces_, at.At(0.2f, high_ - 0.07f, 0.0f),
              at.At(0.42f, high_ - 0.03f, 0.0f), kHorn, 7, {0.0f, 1.0f, 0.0f},
              0.8f, kIron);
  }

  // Woven in squares, with a border and rows of diamonds.
  void Rug() {
    constexpr float kSquare = 0.1f;
    const int columns = std::max(6, static_cast<int>(2.0f * half_ / kSquare));
    const int rows = std::max(6, static_cast<int>(deep_ / kSquare));
    const auto corner = [&](int column, int row) {
      // The edges lie a bit out of line.
      const float x =
          std::lerp(-half_, half_,
                    static_cast<float>(column) / static_cast<float>(columns));
      const float z =
          deep_ * static_cast<float>(row) / static_cast<float>(rows);
      return spot_.At(x + 0.025f * std::sin(3.1f * z), 0.01f,
                      z + 0.03f * std::sin(2.3f * x + 1.0f));
    };
    for (int column = 0; column < columns; ++column) {
      for (int row = 0; row < rows; ++row) {
        const int edge = std::min(std::min(column, columns - 1 - column),
                                  std::min(row, rows - 1 - row));
        const int across = std::abs(2 * column + 1 - columns) / 2;
        const int down = std::abs(2 * row + 1 - rows) / 2;
        const bool diamond = (across + down) % 4 == 0;
        const Color color = edge == 0   ? Shade(style_.cloth, 0.7f)
                            : edge == 1 ? kGilt
                            : diamond   ? Shade(kLinen, 0.9f)
                                        : style_.cloth;
        AddPanel(faces_, corner(column, row), corner(column + 1, row),
                 corner(column + 1, row + 1), corner(column, row + 1),
                 {0.0f, 1.0f, 0.0f}, color);
      }
    }
  }

  const Carpenter& carpenter_;
  BuiltParts& parts_;
  std::vector<Face>& faces_;
  const RoomStyle& style_;
  const Furniture& piece_;
  float half_;
  float deep_;
  float high_;
  Vector3 middle_;
  // At the middle of the back.
  WallSpot spot_;
  Color wood_;
};

// Of the lowest window behind a piece, over the ground. Side has `u` from the
// other end than a WallSpot, as seen from outside.
float SillOver(const Furniture& piece,
               const std::vector<WallOpening>& openings) {
  const bool along_x = piece.wall == Wall::kFront || piece.wall == Wall::kBack;
  const float at = along_x ? piece.across : piece.ahead;
  const float hand =
      piece.wall == Wall::kFront || piece.wall == Wall::kLeft ? 1.0f : -1.0f;
  float sill = INFINITY;
  for (const WallOpening& opening : openings) {
    if (opening.hole.right > hand * at - piece.half_wide &&
        opening.hole.left < hand * at + piece.half_wide) {
      sill = std::min(sill, opening.hole.low);
    }
  }
  return sill;
}

}  // namespace

float HighOf(const Furniture& piece, const std::vector<WallOpening>& openings,
             const RoomStyle& style) {
  return std::min(piece.high, SillOver(piece, openings) - style.floor - kUnder);
}

void AddFurniture(Carpenter& carpenter, const HouseRoom& room,
                  const std::array<std::vector<WallOpening>, 4>& openings,
                  const RoomStyle& style) {
  int index = 0;
  for (const Furniture& piece : room.furniture) {
    const float high =
        HighOf(piece, openings.at(static_cast<std::size_t>(piece.wall)), style);
    FurnitureBuilder(carpenter, piece, style, high, index++).Build();
  }
}

}  // namespace nanommo
