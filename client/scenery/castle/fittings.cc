#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/steps.h"
#include "client/scenery/castle/court_trees.h"
#include "client/scenery/castle/parts.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// Where a fitting stands, with its front ahead.
struct FittingFrame {
  Vector3 foot;
  Vector3 right;
  Vector3 ahead;
  float yaw;

  Vector3 At(float x, float y, float z) const {
    return {foot.x + x * right.x + z * ahead.x, foot.y + y,
            foot.z + x * right.z + z * ahead.z};
  }
};

void Candle(Works& works, const Quarry& quarry, Vector3 at, float tall) {
  Skin wax = quarry.plaster;
  wax.tint = {222, 206, 172, 255};
  AddLathe(works.main, at,
           std::vector<Vector2>{{0.035f, 0.0f}, {0.03f, tall}, {0.0f, tall}}, 5,
           true, wax);
  AddFlame(works, quarry, {at.x, at.y + tall, at.z}, 0.14f, 0.055f);
}

}  // namespace

void AddFlame(Works& works, const Quarry& quarry, Vector3 at, float tall,
              float wide) {
  // Its uv goes up from 0 at the wick to 1 at the tip.
  const std::vector<Vector2> outline = {
      {0.26f, 0.0f}, {0.5f, 0.2f}, {0.44f, 0.42f}, {0.2f, 0.72f}, {0.0f, 1.0f}};
  for (int k = 0; k < 2; ++k) {
    const float angle = PI / 2.0f * static_cast<float>(k) + 0.4f;
    const Vector3 along{std::cos(angle), 0.0f, std::sin(angle)};
    const Vector3 out{-along.z, 0.0f, along.x};
    for (const float side : {-1.0f, 1.0f}) {
      const auto corner = [&](float u, float v) {
        return Masonry::Corner{{at.x + along.x * u * wide, at.y + v * tall,
                                at.z + along.z * u * wide},
                               Vector3Scale(out, side),
                               {u, v},
                               quarry.flame.tint};
      };
      for (std::size_t row = 0; row + 1 < outline.size(); ++row) {
        const Vector2 low = outline[row];
        const Vector2 high = outline[row + 1];
        works.main.Add(corner(-low.x, low.y), corner(low.x, low.y),
                       corner(high.x, high.y), corner(-high.x, high.y),
                       quarry.flame.stuff);
      }
    }
  }
}

void AddTorch(Works& works, const Quarry& quarry, Vector3 at, Vector3 out,
              std::vector<Lamp>& lamps) {
  const auto off = [&](float o, float up) {
    return Vector3{at.x + out.x * o, at.y + up, at.z + out.z * o};
  };
  const float yaw = std::atan2(out.x, out.z);
  AddBox(works.main, off(0.03f, 0.0f), {0.09f, 0.2f, 0.03f}, yaw, quarry.iron);
  AddBeam(works.main, off(0.03f, -0.1f), off(0.26f, 0.02f), 0.025f, 0.03f,
          quarry.iron);
  AddLathe(works.main, off(0.27f, -0.1f),
           std::vector<Vector2>{{0.02f, 0.0f},
                                {0.05f, 0.08f},
                                {0.05f, 0.24f},
                                {0.12f, 0.34f},
                                {0.12f, 0.4f},
                                {0.0f, 0.36f}},
           7, false, quarry.iron);
  AddFlame(works, quarry, off(0.27f, 0.26f), 0.42f, 0.2f);
  lamps.push_back({.at = off(0.6f, 0.5f), .reach = 9.5f, .power = 0.85f});
}

namespace {

// Builds one fitting in its frame, with x to its right, y up from its foot and
// z ahead of it.
class FittingBuilder {
 public:
  FittingBuilder(Works& works, const Quarry& quarry,
                 const CastleFitting& fitting, std::vector<Lamp>& lamps,
                 uint32_t seed)
      : works_(works),
        main_(works.main),
        quarry_(quarry),
        fitting_(fitting),
        lamps_(lamps),
        seed_(seed),
        frame_(FrameOf(fitting)),
        w_(fitting.width / 2.0f),
        d_(fitting.depth / 2.0f),
        h_(fitting.height),
        wood_(quarry.wood) {
    wood_.tint = Tinted(wood_.tint, 0.9f + 0.35f * Dice(seed, 1, 1));
  }

  void Build() {
    switch (fitting_.kind) {
      case castle::Fitting::TABLE:
        Table();
        break;
      case castle::Fitting::BENCH:
        Bench();
        break;
      case castle::Fitting::SHELF:
        Shelf();
        break;
      case castle::Fitting::TORCH:
        AddTorch(works_, quarry_, frame_.foot, frame_.ahead, lamps_);
        break;
      case castle::Fitting::CANDLES:
        Candles();
        break;
      case castle::Fitting::LANTERN:
        Lantern();
        break;
      case castle::Fitting::FOUNTAIN:
        Fountain();
        break;
      case castle::Fitting::STATUE:
        Statue();
        break;
      case castle::Fitting::THRONE:
        Throne();
        break;
      case castle::Fitting::BED:
        Bed();
        break;
      case castle::Fitting::FIREPLACE:
        Fireplace();
        break;
      case castle::Fitting::CARPET:
        Carpet();
        break;
      case castle::Fitting::BANNER:
        Banner();
        break;
      case castle::Fitting::PILLAR:
        Pillar();
        break;
      case castle::Fitting::DESK:
        Desk();
        break;
      case castle::Fitting::BARREL:
        Barrel();
        break;
      case castle::Fitting::ARMOR:
        Armor();
        break;
      case castle::Fitting::GLOBE:
        Globe();
        break;
      case castle::Fitting::CELL:
        Cell();
        break;
      case castle::Fitting::TREE:
        Tree();
        break;
      default:
        break;
    }
  }

 private:
  static FittingFrame FrameOf(const CastleFitting& fitting) {
    const Place way = WayOf(fitting.facing);
    return {.foot = {fitting.x, fitting.y, fitting.z},
            .right = {-way.z, 0.0f, way.x},
            .ahead = {way.x, 0.0f, way.z},
            .yaw = std::atan2(way.x, way.z)};
  }

  void Box(float x, float y, float z, float hx, float hy, float hz,
           const Skin& skin) {
    AddBox(main_, frame_.At(x, y, z), {hx, hy, hz}, frame_.yaw, skin);
  }

  void Lathe(float x, float y, float z, const std::vector<Vector2>& profile,
             int sides, const Skin& skin, bool smooth = true) {
    AddLathe(main_, frame_.At(x, y, z), profile, sides, smooth, skin);
  }

  void Table() {
    Box(0, h_ - 0.05f, 0, w_, 0.05f, d_, wood_);
    Box(0, h_ - 0.16f, 0, w_ - 0.12f, 0.06f, d_ - 0.12f, quarry_.wood);
    const int legs = std::max(2, static_cast<int>(fitting_.depth / 2.2f) + 1);
    for (int k = 0; k < legs; ++k) {
      const float z =
          std::lerp(-d_ + 0.35f, d_ - 0.35f,
                    static_cast<float>(k) / static_cast<float>(legs - 1));
      Box(0, 0.36f, z, w_ * 0.7f, 0.05f, 0.07f, quarry_.wood);
      for (const float side : {-1.0f, 1.0f}) {
        Lathe(side * w_ * 0.66f, 0.0f, z,
              {{0.1f, 0.0f},
               {0.07f, 0.12f},
               {0.1f, 0.3f},
               {0.055f, 0.42f},
               {0.09f, h_ - 0.1f}},
              7, quarry_.wood);
      }
    }
    // Laid for a feast here and there.
    const int places = static_cast<int>(fitting_.depth / 0.9f);
    for (int k = 0; k < places; ++k) {
      const float z = -d_ + 0.45f + 0.9f * static_cast<float>(k);
      for (const float side : {-1.0f, 1.0f}) {
        if (Dice(seed_, k, side > 0.0f ? 5 : 6) < 0.45f) {
          Lathe(side * w_ * 0.62f, h_, z,
                {{0.13f, 0.0f}, {0.16f, 0.02f}, {0.0f, 0.012f}}, 9,
                quarry_.gold);
          Lathe(side * w_ * 0.4f, h_, z + 0.22f,
                {{0.05f, 0.0f},
                 {0.015f, 0.03f},
                 {0.05f, 0.09f},
                 {0.045f, 0.17f},
                 {0.0f, 0.1f}},
                7, quarry_.gold);
        }
      }
      if (k % 4 == 2) {
        Lathe(0, h_, z,
              {{0.1f, 0.0f},
               {0.03f, 0.04f},
               {0.03f, 0.3f},
               {0.09f, 0.34f},
               {0.0f, 0.34f}},
              7, quarry_.gold);
        Candle(works_, quarry_, frame_.At(0, h_ + 0.34f, z), 0.16f);
        lamps_.push_back(
            {.at = frame_.At(0, h_ + 0.75f, z), .reach = 5.0f, .power = 0.45f});
      }
    }
  }

  void Bench() {
    Box(0, h_ - 0.04f, 0, w_, 0.04f, d_, wood_);
    const int legs = std::max(2, static_cast<int>(fitting_.depth / 2.2f) + 1);
    for (int k = 0; k < legs; ++k) {
      const float z =
          std::lerp(-d_ + 0.25f, d_ - 0.25f,
                    static_cast<float>(k) / static_cast<float>(legs - 1));
      Box(0, (h_ - 0.08f) / 2.0f, z, w_ * 0.75f, (h_ - 0.08f) / 2.0f, 0.04f,
          quarry_.wood);
    }
  }

  void Shelf() {
    Skin books = quarry_.books;
    books.shift = {37.0f * Dice(seed_, 2, 1), -fitting_.y + 0.4f * 9.0f};
    for (const float side : {-1.0f, 1.0f}) {
      const Vector3 out = Vector3Scale(frame_.ahead, side);
      const auto corner = [&](float x, float y) {
        return Masonry::Corner{frame_.At(x, y, side * (d_ - 0.05f)),
                               out,
                               {x + books.shift.x, y},
                               wood_.tint};
      };
      main_.Add(corner(-w_ + 0.06f, 0.14f), corner(w_ - 0.06f, 0.14f),
                corner(w_ - 0.06f, h_ - 0.1f), corner(-w_ + 0.06f, h_ - 0.1f),
                books.stuff);
      Box(side * (w_ - 0.04f), h_ / 2.0f, 0, 0.05f, h_ / 2.0f, d_, wood_);
    }
    Box(0, 0.07f, 0, w_, 0.07f, d_ + 0.02f, wood_);
    Box(0, h_ - 0.05f, 0, w_ + 0.05f, 0.06f, d_ + 0.06f, wood_);
    Box(0, h_ + 0.05f, 0, w_ + 0.1f, 0.05f, d_ + 0.1f, quarry_.wood);
  }

  void Candles() {
    // A ring of iron on chains, with candles all round it.
    const float radius = w_;
    std::vector<Vector2> hoop = {{radius - 0.05f, 0.0f},
                                 {radius + 0.05f, 0.0f},
                                 {radius + 0.05f, 0.14f},
                                 {radius - 0.05f, 0.14f},
                                 {radius - 0.05f, 0.0f}};
    Lathe(0, 0, 0, hoop, 16, quarry_.iron, false);
    const int candles = radius > 1.2f ? 12 : 8;
    for (int k = 0; k < candles; ++k) {
      const float angle =
          2.0f * PI * static_cast<float>(k) / static_cast<float>(candles);
      const float x = radius * std::cos(angle);
      const float z = radius * std::sin(angle);
      Lathe(x, 0.12f, z, {{0.03f, 0.0f}, {0.09f, 0.05f}, {0.0f, 0.05f}}, 6,
            quarry_.iron);
      Candle(works_, quarry_, frame_.At(x, 0.17f, z), 0.2f);
      if (k % (candles / 4) == 0) {
        AddBeam(main_, frame_.At(x, 0.14f, z), frame_.At(0, h_ + 0.6f, 0),
                0.015f, 0.015f, quarry_.iron);
      }
    }
    // Its depth is how far down it hangs.
    AddBeam(main_, frame_.At(0, h_ + 0.55f, 0),
            frame_.At(0, std::max(h_ + 0.6f, fitting_.depth), 0), 0.02f, 0.02f,
            quarry_.iron);
    for (const float side : {-0.5f, 0.5f}) {
      lamps_.push_back({.at = frame_.At(side * radius, 0.1f, 0.0f),
                        .reach = 16.0f,
                        .power = 0.95f});
    }
  }

  void Lantern() {
    // On a post, for a court.
    Lathe(0, 0, 0,
          {{0.24f, 0.0f},
           {0.2f, 0.25f},
           {0.08f, 0.4f},
           {0.06f, 2.7f},
           {0.14f, 2.8f},
           {0.0f, 2.84f}},
          8, quarry_.iron);
    const int from = main_.corners();
    Lathe(0, 2.86f, 0,
          {{0.12f, 0.0f}, {0.2f, 0.1f}, {0.24f, 0.5f}, {0.05f, 0.52f}}, 6,
          {.stuff = Stuff::kGlass, .tint = {255, 190, 110, 255}}, false);
    main_.Shine(from, 1.6f);
    Lathe(0, 3.36f, 0, {{0.32f, 0.0f}, {0.1f, 0.22f}, {0.0f, 0.42f}}, 6,
          quarry_.iron, false);
    lamps_.push_back(
        {.at = frame_.At(0, 3.15f, 0), .reach = 10.0f, .power = 1.0f});
  }

  void Fountain() {
    const float r = w_;
    Lathe(0, 0, 0,
          {{r, 0.0f},
           {r, 0.18f},
           {r - 0.18f, 0.24f},
           {r - 0.2f, 0.62f},
           {r - 0.06f, 0.7f},
           {r - 0.06f, 0.84f},
           {r - 0.5f, 0.84f},
           {r - 0.5f, 0.1f}},
          16, quarry_.trim, false);
    Pool(r - 0.45f, 0.66f);
    const float s = h_ / 3.6f;
    Lathe(0, 0.1f, 0,
          {{0.62f * s, 0.0f},
           {0.5f * s, 0.5f * s},
           {0.3f * s, 0.8f * s},
           {0.34f * s, 1.1f * s},
           {1.1f * s, 1.42f * s},
           {1.5f * s, 1.62f * s},
           {1.52f * s, 1.74f * s},
           {1.36f * s, 1.7f * s},
           {0.3f * s, 1.5f * s}},
          16, quarry_.trim);
    Pool(1.36f * s, 0.1f + 1.66f * s);
    Lathe(0, 0.1f + 1.5f * s, 0,
          {{0.26f * s, 0.0f},
           {0.18f * s, 0.6f * s},
           {0.26f * s, 0.72f * s},
           {0.7f * s, 0.94f * s},
           {0.72f * s, 1.02f * s},
           {0.12f * s, 0.96f * s},
           {0.1f * s, 1.3f * s},
           {0.2f * s, 1.46f * s},
           {0.0f, 1.8f * s}},
          14, quarry_.trim);
    Pool(0.62f * s, 0.1f + 2.48f * s);
    Jets(s);
  }

  void Pool(float radius, float y) {
    constexpr int kSides = 24;
    for (int k = 0; k < kSides; ++k) {
      const auto corner = [&](int step, float out) {
        const float angle = 2.0f * PI * static_cast<float>(step) / kSides;
        const Vector3 at = frame_.At(out * radius * std::cos(angle), y,
                                     out * radius * std::sin(angle));
        return Masonry::Corner{at, {0, 1, 0}, {at.x, at.z}, quarry_.water.tint};
      };
      main_.Add(corner(k, 0.0f), corner(k, 1.0f), corner(k + 1, 1.0f),
                quarry_.water.stuff);
    }
  }

  // Water off the rims of both bowls, in four places. `s` is the size of the
  // bowls.
  void Jets(float s) {
    for (int k = 0; k < 8; ++k) {
      const float angle = 2.0f * PI * static_cast<float>(k) / 8.0f;
      const bool upper = k % 2 == 0;
      const float from = (upper ? 0.68f : 1.48f) * s;
      const float top = 0.1f + (upper ? 2.5f : 1.72f) * s;
      const float low = upper ? 0.1f + 1.66f * s : 0.66f;
      constexpr int kDrops = 5;
      for (int step = 0; step < kDrops; ++step) {
        const auto fall = [&](int i) {
          const float t = static_cast<float>(i) / kDrops;
          const float out = from + 0.3f * s * std::sqrt(t);
          return frame_.At(out * std::cos(angle), std::lerp(top, low, t * t),
                           out * std::sin(angle));
        };
        Skin jet = quarry_.water;
        jet.tint = {150, 178, 188, 255};
        AddBeam(main_, fall(step), fall(step + 1), 0.035f, 0.035f, jet);
      }
    }
  }

  void Statue() {
    // A scholar in a hood and a long gown, with a staff and a book.
    Skin stone = quarry_.trim;
    stone.tint = Tinted(stone.tint, 0.88f);
    Box(0, 0.3f, 0, w_, 0.3f, d_, quarry_.trim);
    Box(0, 0.66f, 0, w_ * 0.84f, 0.06f, d_ * 0.84f, quarry_.trim);
    const float s = (h_ - 0.7f) / 2.5f;
    const auto ring = [&](float x, float y, float z, float across, float up) {
      return Ring{frame_.At(x * s, 0.7f + y * s, z * s), across * s, up * s};
    };
    AddLoft(main_,
            std::vector<Ring>{
                ring(0, 0.0f, 0, 0.42f, 0.36f), ring(0, 0.5f, 0, 0.32f, 0.27f),
                ring(0, 1.1f, 0, 0.27f, 0.22f), ring(0, 1.6f, 0, 0.36f, 0.22f),
                ring(0, 1.82f, 0.02f, 0.2f, 0.17f),
                ring(0, 1.96f, 0.04f, 0.2f, 0.21f),
                ring(0, 2.2f, 0.06f, 0.19f, 0.2f),
                ring(0, 2.42f, 0.0f, 0.04f, 0.05f)},
            9, stone);
    AddLoft(main_,
            std::vector<Ring>{ring(0, 2.02f, 0.2f, 0.11f, 0.11f),
                              ring(0, 2.0f, 0.28f, 0.08f, 0.1f)},
            6, quarry_.dark);
    for (const float side : {-1.0f, 1.0f}) {
      AddLoft(main_,
              std::vector<Ring>{ring(side * 0.32f, 1.62f, 0.0f, 0.12f, 0.12f),
                                ring(side * 0.42f, 1.26f, 0.1f, 0.13f, 0.12f),
                                ring(side * 0.34f, 1.12f, 0.34f, 0.12f, 0.1f),
                                ring(side * 0.3f, 1.14f, 0.42f, 0.05f, 0.05f)},
              6, stone);
    }
    AddBeam(main_, frame_.At(0.34f * s, 0.7f, 0.42f * s),
            frame_.At(0.34f * s, 0.7f + 2.6f * s, 0.42f * s), 0.03f, 0.03f,
            stone);
    Lathe(0.34f * s, 0.7f + 2.55f * s, 0.42f * s,
          {{0.03f, 0.0f}, {0.1f, 0.12f}, {0.0f, 0.3f}}, 5, quarry_.gold, false);
    Box(-0.3f * s, 0.7f + 1.2f * s, 0.46f * s, 0.12f, 0.16f, 0.04f, stone);
  }

  void Throne() {
    Box(0, 0.26f, 0, w_, 0.26f, d_, wood_);
    Box(0, 0.56f, 0.02f, w_ - 0.1f, 0.05f, d_ - 0.06f, quarry_.cloth);
    Box(0, h_ / 2.0f, -d_ + 0.07f, w_, h_ / 2.0f, 0.07f, wood_);
    Box(0, 0.56f + (h_ - 0.8f) / 2.0f, -d_ + 0.15f, w_ - 0.14f,
        (h_ - 0.9f) / 2.0f, 0.02f, quarry_.cloth);
    for (const float side : {-1.0f, 1.0f}) {
      Box(side * (w_ - 0.05f), 0.78f, 0.02f, 0.06f, 0.05f, d_ - 0.04f, wood_);
      Box(side * (w_ - 0.05f), 0.62f, d_ - 0.1f, 0.05f, 0.16f, 0.05f, wood_);
      Lathe(side * (w_ - 0.04f), h_, -d_ + 0.07f,
            {{0.07f, 0.0f}, {0.1f, 0.12f}, {0.0f, 0.42f}}, 5, quarry_.gold,
            false);
    }
  }

  void Bed() {
    Box(0, 0.24f, 0, w_, 0.12f, d_, wood_);
    Skin linen = quarry_.cloth;
    linen.tint = {196, 188, 170, 255};
    Box(0, 0.44f, 0, w_ - 0.06f, 0.1f, d_ - 0.05f, linen);
    Box(0, 0.5f, 0.24f, w_ - 0.02f, 0.09f, d_ - 0.3f, quarry_.cloth);
    Box(0, 0.6f, -d_ + 0.32f, w_ - 0.25f, 0.07f, 0.2f, linen);
    for (const float x : {-1.0f, 1.0f}) {
      for (const float z : {-1.0f, 1.0f}) {
        Lathe(x * (w_ - 0.04f), 0, z * (d_ - 0.04f),
              {{0.07f, 0.0f},
               {0.05f, 0.5f},
               {0.075f, 0.8f},
               {0.045f, 1.0f},
               {0.05f, h_}},
              6, wood_);
      }
      // Curtains tied back at the head.
      AddLoft(
          main_,
          std::vector<Ring>{
              {frame_.At(x * (w_ - 0.03f), h_ - 0.1f, -d_ + 0.3f), 0.06f, 0.3f},
              {frame_.At(x * (w_ - 0.03f), 1.1f, -d_ + 0.16f), 0.06f, 0.11f},
              {frame_.At(x * (w_ - 0.03f), 0.3f, -d_ + 0.22f), 0.07f, 0.19f}},
          6, quarry_.cloth);
    }
    Box(0, h_, 0, w_ + 0.03f, 0.06f, d_ + 0.03f, quarry_.wood);
    Box(0, h_ - 0.14f, 0, w_ + 0.01f, 0.09f, d_ + 0.01f, quarry_.cloth);
    Box(0, 0.9f, -d_ + 0.05f, w_, 0.6f, 0.04f, wood_);
  }

  void Fireplace() {
    // Its back is to the wall, and its hood leans over the hearth.
    const float open = w_ - 0.55f;
    for (const float side : {-1.0f, 1.0f}) {
      Box(side * (w_ - 0.27f), 0.85f, 0, 0.27f, 0.85f, d_, quarry_.trim);
    }
    Box(0, 1.8f, 0.04f, w_ + 0.08f, 0.14f, d_ + 0.06f, quarry_.trim);
    // The hood goes in to the wall as it goes up.
    const auto hood = [&](float x, float z, float up) {
      const float in = 1.0f - 0.42f * up;
      return frame_.At(x * (w_ + 0.02f) * in, std::lerp(1.92f, h_, up),
                       z > 0.0f ? std::lerp(d_, -0.4f * d_, up) : -d_);
    };
    main_.AddFlat(hood(-1, 1, 0), hood(1, 1, 0), hood(1, 1, 1), hood(-1, 1, 1),
                  frame_.ahead, quarry_.trim);
    for (const float side : {-1.0f, 1.0f}) {
      main_.AddFlat(hood(side, 1, 0), hood(side, 0, 0), hood(side, 0, 1),
                    hood(side, 1, 1), Vector3Scale(frame_.right, side),
                    quarry_.trim);
    }
    main_.AddFlat(
        frame_.At(-open, 0.0f, -d_ + 0.05f), frame_.At(open, 0.0f, -d_ + 0.05f),
        frame_.At(open, 1.7f, -d_ + 0.05f), frame_.At(-open, 1.7f, -d_ + 0.05f),
        frame_.ahead, quarry_.dark);
    for (int k = 0; k < 4; ++k) {
      const float x = open * (0.6f * Dice(seed_, k, 11) - 0.3f);
      const int layer = k / 2;
      AddBeam(main_,
              frame_.At(x - 0.5f, 0.1f + 0.09f * static_cast<float>(layer),
                        -0.1f + 0.14f * static_cast<float>(k % 2)),
              frame_.At(x + 0.5f, 0.12f + 0.09f * static_cast<float>(layer),
                        -0.05f),
              0.07f, 0.07f, quarry_.wood);
    }
    for (int k = 0; k < 5; ++k) {
      AddFlame(works_, quarry_,
               frame_.At(open * (0.3f * static_cast<float>(k) - 0.6f), 0.16f,
                         -0.08f + 0.1f * Dice(seed_, k, 12)),
               0.5f + 0.5f * Dice(seed_, k, 13), 0.34f);
    }
    lamps_.push_back(
        {.at = frame_.At(0, 1.0f, d_ + 1.3f), .reach = 12.0f, .power = 1.1f});
  }

  void Carpet() {
    const auto lay = [&](float x, float z, float y, const Skin& skin) {
      main_.AddFlat(frame_.At(-x, y, -z), frame_.At(x, y, -z),
                    frame_.At(x, y, z), frame_.At(-x, y, z), {0, 1, 0}, skin);
    };
    Skin border = quarry_.cloth;
    border.tint = quarry_.gold.tint;
    lay(w_, d_, 0.03f, quarry_.cloth);
    lay(w_ - 0.14f, d_ - 0.14f, 0.034f, border);
    lay(w_ - 0.2f, d_ - 0.2f, 0.038f, quarry_.cloth);
  }

  void Banner() {
    // A crescent over a flame, which is Candlemere's own.
    AddBeam(main_, frame_.At(-w_ - 0.12f, h_, 0.12f),
            frame_.At(w_ + 0.12f, h_, 0.12f), 0.03f, 0.03f, quarry_.wood);
    constexpr int kFolds = 6;
    for (int k = 0; k < kFolds; ++k) {
      const auto fold = [&](int step, float y) {
        const float x = std::lerp(-w_, w_, static_cast<float>(step) / kFolds);
        return frame_.At(x, y, 0.12f + (step % 2 == 0 ? 0.0f : 0.05f));
      };
      const auto tail = [&](int step) {
        const float share = std::abs(static_cast<float>(step) / kFolds - 0.5f);
        return 0.55f - 1.1f * share;
      };
      Skin cloth = quarry_.cloth;
      cloth.tint = Tinted(cloth.tint, k % 2 == 0 ? 1.0f : 0.86f);
      for (const float side : {-1.0f, 1.0f}) {
        main_.AddFlat(fold(k, tail(k)), fold(k + 1, tail(k + 1)),
                      fold(k + 1, h_), fold(k, h_),
                      Vector3Scale(frame_.ahead, side), cloth);
      }
    }
    Skin thread = quarry_.cloth;
    thread.tint = quarry_.gold.tint;
    const float y = h_ * 0.62f;
    constexpr int kArc = 9;
    for (int k = 0; k < kArc; ++k) {
      const auto moon = [&](int step, bool outer) {
        const float angle =
            PI * (0.95f + 1.1f * static_cast<float>(step) / kArc);
        const float r = outer ? 0.6f * w_ : 0.46f * w_;
        return frame_.At(r * std::cos(angle),
                         y + r * std::sin(angle) + (outer ? 0.0f : 0.09f),
                         0.19f);
      };
      main_.AddFlat(moon(k, true), moon(k + 1, true), moon(k + 1, false),
                    moon(k, false), frame_.ahead, thread);
    }
    main_.AddFlat(frame_.At(-0.16f * w_, y, 0.19f),
                  frame_.At(0.16f * w_, y, 0.19f),
                  frame_.At(0.0f, y + 0.62f * w_, 0.19f), frame_.ahead, thread);
    main_.AddFlat(frame_.At(-0.16f * w_, y, 0.19f),
                  frame_.At(0.16f * w_, y, 0.19f),
                  frame_.At(0.0f, y - 0.2f * w_, 0.19f), frame_.ahead, thread);
  }

  void Pillar() {
    Lathe(0, 0, 0,
          {{w_ * 1.45f, 0.0f},
           {w_ * 1.45f, 0.25f},
           {w_ * 1.15f, 0.4f},
           {w_ * 0.95f, 0.5f},
           {w_ * 0.9f, h_ - 0.8f},
           {w_ * 1.0f, h_ - 0.7f},
           {w_ * 1.6f, h_ - 0.15f},
           {w_ * 1.6f, h_}},
          8, quarry_.trim, false);
  }

  void Desk() {
    Box(0, h_ - 0.04f, 0, w_, 0.04f, d_, wood_);
    for (const float side : {-1.0f, 1.0f}) {
      Box(side * (w_ - 0.06f), (h_ - 0.08f) / 2.0f, 0, 0.04f,
          (h_ - 0.08f) / 2.0f, d_ - 0.05f, quarry_.wood);
    }
    if (Dice(seed_, 3, 3) < 0.7f) {
      Skin page = quarry_.plaster;
      page.tint = {214, 202, 170, 255};
      Box(-0.1f, h_ + 0.02f, 0, 0.2f, 0.02f, 0.14f, page);
      Box(0.36f, h_ + 0.05f, -0.08f, 0.1f, 0.05f, 0.14f, quarry_.cloth);
    }
    if (Dice(seed_, 3, 4) < 0.6f) {
      Candle(works_, quarry_, frame_.At(0.5f * w_, h_, -0.5f * d_), 0.18f);
      lamps_.push_back({.at = frame_.At(0.5f * w_, h_ + 0.5f, 0.0f),
                        .reach = 4.0f,
                        .power = 0.4f});
    }
  }

  void Barrel() {
    Lathe(0, 0, 0,
          {{0.8f * w_, 0.0f},
           {w_, 0.32f * h_},
           {w_, 0.68f * h_},
           {0.8f * w_, h_},
           {0.76f * w_, h_ - 0.05f},
           {0.0f, h_ - 0.05f}},
          10, wood_);
    for (const float up : {0.14f, 0.42f, 0.86f}) {
      const float r = w_ * (up > 0.3f && up < 0.7f ? 1.02f : 0.92f);
      Lathe(0, up * h_, 0, {{r, 0.0f}, {r + 0.012f, 0.02f}, {r, 0.06f}}, 10,
            quarry_.iron);
    }
  }

  void Armor() {
    // On a stand, with its hands on a sword.
    Skin steel = quarry_.iron;
    steel.tint = {132, 136, 144, 255};
    Box(0, 0.08f, 0, w_, 0.08f, d_, quarry_.wood);
    const auto ring = [&](float x, float y, float z, float across, float up) {
      return Ring{frame_.At(x, y, z), across, up};
    };
    AddLoft(main_,
            std::vector<Ring>{ring(0, 0.92f, 0, 0.2f, 0.14f),
                              ring(0, 1.1f, 0, 0.17f, 0.13f),
                              ring(0, 1.4f, 0.02f, 0.25f, 0.18f),
                              ring(0, 1.58f, 0, 0.17f, 0.12f),
                              ring(0, 1.66f, 0, 0.08f, 0.08f)},
            8, steel);
    AddLoft(main_,
            std::vector<Ring>{ring(0, 1.64f, 0, 0.11f, 0.12f),
                              ring(0, 1.8f, 0.02f, 0.13f, 0.15f),
                              ring(0, 1.96f, 0, 0.06f, 0.07f)},
            7, steel);
    Box(0, 1.8f, 0.15f, 0.09f, 0.012f, 0.02f, quarry_.dark);
    for (const float side : {-1.0f, 1.0f}) {
      AddLoft(main_,
              std::vector<Ring>{ring(side * 0.11f, 0.94f, 0, 0.1f, 0.11f),
                                ring(side * 0.12f, 0.56f, 0.02f, 0.07f, 0.08f),
                                ring(side * 0.12f, 0.2f, 0, 0.06f, 0.07f),
                                ring(side * 0.13f, 0.17f, 0.12f, 0.06f, 0.03f)},
              6, steel);
      AddLoft(main_,
              std::vector<Ring>{ring(side * 0.29f, 1.52f, 0, 0.11f, 0.11f),
                                ring(side * 0.33f, 1.3f, 0.04f, 0.07f, 0.07f),
                                ring(side * 0.27f, 1.12f, 0.16f, 0.06f, 0.06f),
                                ring(side * 0.05f, 1.08f, 0.27f, 0.05f, 0.05f)},
              6, steel);
    }
    AddBeam(main_, frame_.At(0, 0.17f, 0.3f), frame_.At(0, 1.0f, 0.3f), 0.035f,
            0.01f, steel);
    Box(0, 1.02f, 0.3f, 0.13f, 0.02f, 0.025f, quarry_.gold);
  }

  void Globe() {
    // The world in three rings of brass.
    Lathe(0, 0, 0,
          {{0.34f * w_, 0.0f},
           {0.24f * w_, 0.1f},
           {0.1f * w_, 0.4f},
           {0.14f * w_, h_ - w_}},
          8, quarry_.wood);
    const Vector3 heart = frame_.At(0, h_, 0);
    std::vector<Vector2> ball;
    for (int k = 0; k <= 8; ++k) {
      const float angle = PI * static_cast<float>(k) / 8.0f - PI / 2.0f;
      ball.push_back(
          {0.55f * w_ * std::cos(angle), 0.55f * w_ * std::sin(angle)});
    }
    Skin sea = quarry_.trim;
    sea.tint = {70, 98, 112, 255};
    AddLathe(main_, heart, ball, 12, true, sea);
    for (int hoop = 0; hoop < 3; ++hoop) {
      const float tilt = 0.4f + 1.0f * static_cast<float>(hoop);
      constexpr int kSides = 20;
      for (int k = 0; k < kSides; ++k) {
        const auto at = [&](int step) {
          const float angle = 2.0f * PI * static_cast<float>(step) / kSides;
          const float x = w_ * std::cos(angle);
          const float z = w_ * std::sin(angle);
          return Vector3{heart.x + x, heart.y + z * std::sin(tilt),
                         heart.z + z * std::cos(tilt)};
        };
        AddBeam(main_, at(k), at(k + 1), 0.02f, 0.02f, quarry_.gold);
      }
    }
  }

  void Cell() {
    for (const float x : Steps(-w_ + 0.08f, w_, 0.16f)) {
      AddBeam(main_, frame_.At(x, 0, 0), frame_.At(x, h_, 0), 0.022f, 0.022f,
              quarry_.iron);
    }
    for (const float up : {0.12f, 1.2f, h_ - 0.1f}) {
      AddBeam(main_, frame_.At(-w_, up, 0), frame_.At(w_, up, 0), 0.03f, 0.04f,
              quarry_.iron);
    }
  }

  void Tree() {
    // CourtTrees grows the tree.
    const float inner = w_ - TreeRing::kThickness;
    Lathe(0, 0, 0,
          {{w_, 0.0f},
           {w_, TreeRing::kSoil + 0.08f},
           {inner, TreeRing::kSoil + 0.12f},
           {inner, TreeRing::kSoil - 0.02f}},
          20, quarry_.trim, false);
    Lathe(0, 0, 0, {{inner, TreeRing::kSoil - 0.02f}, {0.0f, TreeRing::kSoil}},
          20, {.stuff = Stuff::kLawn, .tint = {92, 74, 54, 255}}, false);
  }

  Works& works_;
  Masonry& main_;
  const Quarry& quarry_;
  const CastleFitting& fitting_;
  std::vector<Lamp>& lamps_;
  uint32_t seed_;
  FittingFrame frame_;
  // Half the width, half the depth and the height, in meters.
  float w_;
  float d_;
  float h_;
  Skin wood_;
};

}  // namespace

void AddFitting(Works& works, const Quarry& quarry,
                const CastleFitting& fitting, std::vector<Lamp>& lamps,
                uint32_t seed) {
  FittingBuilder(works, quarry, fitting, lamps, seed).Build();
}

}  // namespace nanommo
