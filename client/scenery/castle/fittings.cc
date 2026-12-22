#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/scenery/castle/parts.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// A fitting's own way, with its front ahead.
struct Bench {
  Vector3 foot;
  Vector3 right;
  Vector3 ahead;
  float yaw;

  Vector3 At(float x, float y, float z) const {
    return {foot.x + x * right.x + z * ahead.x, foot.y + y,
            foot.z + x * right.z + z * ahead.z};
  }
};

void Flame(Works& works, const Quarry& quarry, Vector3 at, float tall,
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

void Candle(Works& works, const Quarry& quarry, Vector3 at, float tall) {
  Skin wax = quarry.plaster;
  wax.tint = {222, 206, 172, 255};
  AddLathe(works.main, at,
           std::vector<Vector2>{{0.035f, 0.0f}, {0.03f, tall}, {0.0f, tall}}, 5,
           true, wax);
  Flame(works, quarry, {at.x, at.y + tall, at.z}, 0.14f, 0.055f);
}

}  // namespace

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
  Flame(works, quarry, off(0.27f, 0.26f), 0.42f, 0.2f);
  lamps.push_back({.at = off(0.6f, 0.5f), .reach = 9.5f, .power = 0.85f});
}

void AddFitting(Works& works, const Quarry& quarry,
                const CastleFitting& fitting, std::vector<Lamp>& lamps,
                uint32_t seed) {
  const Place way = WayOf(fitting.facing);
  const Bench own{.foot = {fitting.x, fitting.y, fitting.z},
                  .right = {-way.z, 0.0f, way.x},
                  .ahead = {way.x, 0.0f, way.z},
                  .yaw = std::atan2(way.x, way.z)};
  const float w = fitting.width / 2.0f;
  const float d = fitting.depth / 2.0f;
  const float h = fitting.height;
  Masonry& main = works.main;
  const auto box = [&](float x, float y, float z, float hx, float hy, float hz,
                       const Skin& skin) {
    AddBox(main, own.At(x, y, z), {hx, hy, hz}, own.yaw, skin);
  };
  const auto lathe = [&](float x, float y, float z,
                         const std::vector<Vector2>& profile, int sides,
                         const Skin& skin, bool smooth = true) {
    AddLathe(main, own.At(x, y, z), profile, sides, smooth, skin);
  };
  Skin wood = quarry.wood;
  wood.tint = Tinted(wood.tint, 0.9f + 0.35f * Dice(seed, 1, 1));
  switch (fitting.kind) {
    case castle::Fitting::TABLE: {
      box(0, h - 0.05f, 0, w, 0.05f, d, wood);
      box(0, h - 0.16f, 0, w - 0.12f, 0.06f, d - 0.12f, quarry.wood);
      const int legs = std::max(2, static_cast<int>(fitting.depth / 2.2f) + 1);
      for (int k = 0; k < legs; ++k) {
        const float z =
            std::lerp(-d + 0.35f, d - 0.35f,
                      static_cast<float>(k) / static_cast<float>(legs - 1));
        box(0, 0.36f, z, w * 0.7f, 0.05f, 0.07f, quarry.wood);
        for (const float side : {-1.0f, 1.0f}) {
          lathe(side * w * 0.66f, 0.0f, z,
                {{0.1f, 0.0f},
                 {0.07f, 0.12f},
                 {0.1f, 0.3f},
                 {0.055f, 0.42f},
                 {0.09f, h - 0.1f}},
                7, quarry.wood);
        }
      }
      // Laid for a feast here and there.
      const int places = static_cast<int>(fitting.depth / 0.9f);
      for (int k = 0; k < places; ++k) {
        const float z = -d + 0.45f + 0.9f * static_cast<float>(k);
        for (const float side : {-1.0f, 1.0f}) {
          if (Dice(seed, k, side > 0.0f ? 5 : 6) < 0.45f) {
            lathe(side * w * 0.62f, h, z,
                  {{0.13f, 0.0f}, {0.16f, 0.02f}, {0.0f, 0.012f}}, 9,
                  quarry.gold);
            lathe(side * w * 0.4f, h, z + 0.22f,
                  {{0.05f, 0.0f},
                   {0.015f, 0.03f},
                   {0.05f, 0.09f},
                   {0.045f, 0.17f},
                   {0.0f, 0.1f}},
                  7, quarry.gold);
          }
        }
        if (k % 4 == 2) {
          lathe(0, h, z,
                {{0.1f, 0.0f},
                 {0.03f, 0.04f},
                 {0.03f, 0.3f},
                 {0.09f, 0.34f},
                 {0.0f, 0.34f}},
                7, quarry.gold);
          Candle(works, quarry, own.At(0, h + 0.34f, z), 0.16f);
          lamps.push_back(
              {.at = own.At(0, h + 0.75f, z), .reach = 5.0f, .power = 0.45f});
        }
      }
      break;
    }
    case castle::Fitting::BENCH: {
      box(0, h - 0.04f, 0, w, 0.04f, d, wood);
      const int legs = std::max(2, static_cast<int>(fitting.depth / 2.2f) + 1);
      for (int k = 0; k < legs; ++k) {
        const float z =
            std::lerp(-d + 0.25f, d - 0.25f,
                      static_cast<float>(k) / static_cast<float>(legs - 1));
        box(0, (h - 0.08f) / 2.0f, z, w * 0.75f, (h - 0.08f) / 2.0f, 0.04f,
            quarry.wood);
      }
      break;
    }
    case castle::Fitting::SHELF: {
      Skin books = quarry.books;
      books.shift = {37.0f * Dice(seed, 2, 1), -fitting.y + 0.4f * 9.0f};
      for (const float side : {-1.0f, 1.0f}) {
        const Vector3 out = Vector3Scale(own.ahead, side);
        const auto corner = [&](float x, float y) {
          return Masonry::Corner{own.At(x, y, side * (d - 0.05f)),
                                 out,
                                 {x + books.shift.x, y},
                                 wood.tint};
        };
        main.Add(corner(-w + 0.06f, 0.14f), corner(w - 0.06f, 0.14f),
                 corner(w - 0.06f, h - 0.1f), corner(-w + 0.06f, h - 0.1f),
                 books.stuff);
        box(side * (w - 0.04f), h / 2.0f, 0, 0.05f, h / 2.0f, d, wood);
      }
      box(0, 0.07f, 0, w, 0.07f, d + 0.02f, wood);
      box(0, h - 0.05f, 0, w + 0.05f, 0.06f, d + 0.06f, wood);
      box(0, h + 0.05f, 0, w + 0.1f, 0.05f, d + 0.1f, quarry.wood);
      break;
    }
    case castle::Fitting::TORCH:
      AddTorch(works, quarry, own.foot, own.ahead, lamps);
      break;
    case castle::Fitting::CANDLES: {
      // A ring of iron on chains, with candles all round it.
      const float radius = w;
      std::vector<Vector2> hoop = {{radius - 0.05f, 0.0f},
                                   {radius + 0.05f, 0.0f},
                                   {radius + 0.05f, 0.14f},
                                   {radius - 0.05f, 0.14f},
                                   {radius - 0.05f, 0.0f}};
      lathe(0, 0, 0, hoop, 16, quarry.iron, false);
      const int candles = radius > 1.2f ? 12 : 8;
      for (int k = 0; k < candles; ++k) {
        const float angle =
            2.0f * PI * static_cast<float>(k) / static_cast<float>(candles);
        const float x = radius * std::cos(angle);
        const float z = radius * std::sin(angle);
        lathe(x, 0.12f, z, {{0.03f, 0.0f}, {0.09f, 0.05f}, {0.0f, 0.05f}}, 6,
              quarry.iron);
        Candle(works, quarry, own.At(x, 0.17f, z), 0.2f);
        if (k % (candles / 4) == 0) {
          AddBeam(main, own.At(x, 0.14f, z), own.At(0, h + 0.6f, 0), 0.015f,
                  0.015f, quarry.iron);
        }
      }
      // Its depth is how far down it hangs.
      AddBeam(main, own.At(0, h + 0.55f, 0),
              own.At(0, std::max(h + 0.6f, fitting.depth), 0), 0.02f, 0.02f,
              quarry.iron);
      for (const float side : {-0.5f, 0.5f}) {
        lamps.push_back({.at = own.At(side * radius, 0.1f, 0.0f),
                         .reach = 16.0f,
                         .power = 0.95f});
      }
      break;
    }
    case castle::Fitting::LANTERN: {
      // On a post of its own, for a court.
      lathe(0, 0, 0,
            {{0.24f, 0.0f},
             {0.2f, 0.25f},
             {0.08f, 0.4f},
             {0.06f, 2.7f},
             {0.14f, 2.8f},
             {0.0f, 2.84f}},
            8, quarry.iron);
      const int from = main.corners();
      lathe(0, 2.86f, 0,
            {{0.12f, 0.0f}, {0.2f, 0.1f}, {0.24f, 0.5f}, {0.05f, 0.52f}}, 6,
            {.stuff = Stuff::kGlass, .tint = {255, 190, 110, 255}}, false);
      main.Shine(from, 1.6f);
      lathe(0, 3.36f, 0, {{0.32f, 0.0f}, {0.1f, 0.22f}, {0.0f, 0.42f}}, 6,
            quarry.iron, false);
      lamps.push_back(
          {.at = own.At(0, 3.15f, 0), .reach = 10.0f, .power = 1.0f});
      break;
    }
    case castle::Fitting::FOUNTAIN: {
      const float r = w;
      lathe(0, 0, 0,
            {{r, 0.0f},
             {r, 0.18f},
             {r - 0.18f, 0.24f},
             {r - 0.2f, 0.62f},
             {r - 0.06f, 0.7f},
             {r - 0.06f, 0.84f},
             {r - 0.5f, 0.84f},
             {r - 0.5f, 0.1f}},
            16, quarry.trim, false);
      const auto pool = [&](float radius, float y) {
        constexpr int kSides = 24;
        for (int k = 0; k < kSides; ++k) {
          const auto corner = [&](int step, float out) {
            const float angle = 2.0f * PI * static_cast<float>(step) / kSides;
            const Vector3 at = own.At(out * radius * std::cos(angle), y,
                                      out * radius * std::sin(angle));
            return Masonry::Corner{
                at, {0, 1, 0}, {at.x, at.z}, quarry.water.tint};
          };
          main.Add(corner(k, 0.0f), corner(k, 1.0f), corner(k + 1, 1.0f),
                   quarry.water.stuff);
        }
      };
      pool(r - 0.45f, 0.66f);
      const float s = h / 3.6f;
      lathe(0, 0.1f, 0,
            {{0.62f * s, 0.0f},
             {0.5f * s, 0.5f * s},
             {0.3f * s, 0.8f * s},
             {0.34f * s, 1.1f * s},
             {1.1f * s, 1.42f * s},
             {1.5f * s, 1.62f * s},
             {1.52f * s, 1.74f * s},
             {1.36f * s, 1.7f * s},
             {0.3f * s, 1.5f * s}},
            16, quarry.trim);
      pool(1.36f * s, 0.1f + 1.66f * s);
      lathe(0, 0.1f + 1.5f * s, 0,
            {{0.26f * s, 0.0f},
             {0.18f * s, 0.6f * s},
             {0.26f * s, 0.72f * s},
             {0.7f * s, 0.94f * s},
             {0.72f * s, 1.02f * s},
             {0.12f * s, 0.96f * s},
             {0.1f * s, 1.3f * s},
             {0.2f * s, 1.46f * s},
             {0.0f, 1.8f * s}},
            14, quarry.trim);
      pool(0.62f * s, 0.1f + 2.48f * s);
      // Water off both bowls' rims, in four places.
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
            return own.At(out * std::cos(angle), std::lerp(top, low, t * t),
                          out * std::sin(angle));
          };
          Skin jet = quarry.water;
          jet.tint = {150, 178, 188, 255};
          AddBeam(main, fall(step), fall(step + 1), 0.035f, 0.035f, jet);
        }
      }
      break;
    }
    case castle::Fitting::STATUE: {
      // A scholar in a hood and a long gown, with a staff and a book.
      Skin stone = quarry.trim;
      stone.tint = Tinted(stone.tint, 0.88f);
      box(0, 0.3f, 0, w, 0.3f, d, quarry.trim);
      box(0, 0.66f, 0, w * 0.84f, 0.06f, d * 0.84f, quarry.trim);
      const float s = (h - 0.7f) / 2.5f;
      const auto ring = [&](float x, float y, float z, float across, float up) {
        return Ring{own.At(x * s, 0.7f + y * s, z * s), across * s, up * s};
      };
      AddLoft(main,
              std::vector<Ring>{ring(0, 0.0f, 0, 0.42f, 0.36f),
                                ring(0, 0.5f, 0, 0.32f, 0.27f),
                                ring(0, 1.1f, 0, 0.27f, 0.22f),
                                ring(0, 1.6f, 0, 0.36f, 0.22f),
                                ring(0, 1.82f, 0.02f, 0.2f, 0.17f),
                                ring(0, 1.96f, 0.04f, 0.2f, 0.21f),
                                ring(0, 2.2f, 0.06f, 0.19f, 0.2f),
                                ring(0, 2.42f, 0.0f, 0.04f, 0.05f)},
              9, stone);
      AddLoft(main,
              std::vector<Ring>{ring(0, 2.02f, 0.2f, 0.11f, 0.11f),
                                ring(0, 2.0f, 0.28f, 0.08f, 0.1f)},
              6, quarry.dark);
      for (const float side : {-1.0f, 1.0f}) {
        AddLoft(
            main,
            std::vector<Ring>{ring(side * 0.32f, 1.62f, 0.0f, 0.12f, 0.12f),
                              ring(side * 0.42f, 1.26f, 0.1f, 0.13f, 0.12f),
                              ring(side * 0.34f, 1.12f, 0.34f, 0.12f, 0.1f),
                              ring(side * 0.3f, 1.14f, 0.42f, 0.05f, 0.05f)},
            6, stone);
      }
      AddBeam(main, own.At(0.34f * s, 0.7f, 0.42f * s),
              own.At(0.34f * s, 0.7f + 2.6f * s, 0.42f * s), 0.03f, 0.03f,
              stone);
      lathe(0.34f * s, 0.7f + 2.55f * s, 0.42f * s,
            {{0.03f, 0.0f}, {0.1f, 0.12f}, {0.0f, 0.3f}}, 5, quarry.gold,
            false);
      box(-0.3f * s, 0.7f + 1.2f * s, 0.46f * s, 0.12f, 0.16f, 0.04f, stone);
      break;
    }
    case castle::Fitting::THRONE:
      box(0, 0.26f, 0, w, 0.26f, d, wood);
      box(0, 0.56f, 0.02f, w - 0.1f, 0.05f, d - 0.06f, quarry.cloth);
      box(0, h / 2.0f, -d + 0.07f, w, h / 2.0f, 0.07f, wood);
      box(0, 0.56f + (h - 0.8f) / 2.0f, -d + 0.15f, w - 0.14f,
          (h - 0.9f) / 2.0f, 0.02f, quarry.cloth);
      for (const float side : {-1.0f, 1.0f}) {
        box(side * (w - 0.05f), 0.78f, 0.02f, 0.06f, 0.05f, d - 0.04f, wood);
        box(side * (w - 0.05f), 0.62f, d - 0.1f, 0.05f, 0.16f, 0.05f, wood);
        lathe(side * (w - 0.04f), h, -d + 0.07f,
              {{0.07f, 0.0f}, {0.1f, 0.12f}, {0.0f, 0.42f}}, 5, quarry.gold,
              false);
      }
      break;
    case castle::Fitting::BED: {
      box(0, 0.24f, 0, w, 0.12f, d, wood);
      Skin linen = quarry.cloth;
      linen.tint = {196, 188, 170, 255};
      box(0, 0.44f, 0, w - 0.06f, 0.1f, d - 0.05f, linen);
      box(0, 0.5f, 0.24f, w - 0.02f, 0.09f, d - 0.3f, quarry.cloth);
      box(0, 0.6f, -d + 0.32f, w - 0.25f, 0.07f, 0.2f, linen);
      for (const float x : {-1.0f, 1.0f}) {
        for (const float z : {-1.0f, 1.0f}) {
          lathe(x * (w - 0.04f), 0, z * (d - 0.04f),
                {{0.07f, 0.0f},
                 {0.05f, 0.5f},
                 {0.075f, 0.8f},
                 {0.045f, 1.0f},
                 {0.05f, h}},
                6, wood);
        }
        // Curtains tied back at the head.
        AddLoft(main,
                std::vector<Ring>{
                    {own.At(x * (w - 0.03f), h - 0.1f, -d + 0.3f), 0.06f, 0.3f},
                    {own.At(x * (w - 0.03f), 1.1f, -d + 0.16f), 0.06f, 0.11f},
                    {own.At(x * (w - 0.03f), 0.3f, -d + 0.22f), 0.07f, 0.19f}},
                6, quarry.cloth);
      }
      box(0, h, 0, w + 0.03f, 0.06f, d + 0.03f, quarry.wood);
      box(0, h - 0.14f, 0, w + 0.01f, 0.09f, d + 0.01f, quarry.cloth);
      box(0, 0.9f, -d + 0.05f, w, 0.6f, 0.04f, wood);
      break;
    }
    case castle::Fitting::FIREPLACE: {
      // Its back is to the wall, and its hood leans over the hearth.
      const float open = w - 0.55f;
      for (const float side : {-1.0f, 1.0f}) {
        box(side * (w - 0.27f), 0.85f, 0, 0.27f, 0.85f, d, quarry.trim);
      }
      box(0, 1.8f, 0.04f, w + 0.08f, 0.14f, d + 0.06f, quarry.trim);
      // The hood goes in to the wall as it goes up.
      const auto hood = [&](float x, float z, float up) {
        const float in = 1.0f - 0.42f * up;
        return own.At(x * (w + 0.02f) * in, std::lerp(1.92f, h, up),
                      z > 0.0f ? std::lerp(d, -0.4f * d, up) : -d);
      };
      main.AddFlat(hood(-1, 1, 0), hood(1, 1, 0), hood(1, 1, 1), hood(-1, 1, 1),
                   own.ahead, quarry.trim);
      for (const float side : {-1.0f, 1.0f}) {
        main.AddFlat(hood(side, 1, 0), hood(side, 0, 0), hood(side, 0, 1),
                     hood(side, 1, 1), Vector3Scale(own.right, side),
                     quarry.trim);
      }
      main.AddFlat(own.At(-open, 0.0f, -d + 0.05f),
                   own.At(open, 0.0f, -d + 0.05f),
                   own.At(open, 1.7f, -d + 0.05f),
                   own.At(-open, 1.7f, -d + 0.05f), own.ahead, quarry.dark);
      for (int k = 0; k < 4; ++k) {
        const float x = open * (0.6f * Dice(seed, k, 11) - 0.3f);
        AddBeam(
            main,
            own.At(x - 0.5f, 0.1f + 0.09f * static_cast<float>(k / 2),
                   -0.1f + 0.14f * static_cast<float>(k % 2)),
            own.At(x + 0.5f, 0.12f + 0.09f * static_cast<float>(k / 2), -0.05f),
            0.07f, 0.07f, quarry.wood);
      }
      for (int k = 0; k < 5; ++k) {
        Flame(works, quarry,
              own.At(open * (0.3f * static_cast<float>(k) - 0.6f), 0.16f,
                     -0.08f + 0.1f * Dice(seed, k, 12)),
              0.5f + 0.5f * Dice(seed, k, 13), 0.34f);
      }
      lamps.push_back(
          {.at = own.At(0, 1.0f, d + 1.3f), .reach = 12.0f, .power = 1.1f});
      break;
    }
    case castle::Fitting::CARPET: {
      const auto lay = [&](float x, float z, float y, const Skin& skin) {
        main.AddFlat(own.At(-x, y, -z), own.At(x, y, -z), own.At(x, y, z),
                     own.At(-x, y, z), {0, 1, 0}, skin);
      };
      Skin border = quarry.cloth;
      border.tint = quarry.gold.tint;
      lay(w, d, 0.03f, quarry.cloth);
      lay(w - 0.14f, d - 0.14f, 0.034f, border);
      lay(w - 0.2f, d - 0.2f, 0.038f, quarry.cloth);
      break;
    }
    case castle::Fitting::BANNER: {
      // A crescent over a flame, which is Candlemere's own.
      AddBeam(main, own.At(-w - 0.12f, h, 0.12f), own.At(w + 0.12f, h, 0.12f),
              0.03f, 0.03f, quarry.wood);
      constexpr int kFolds = 6;
      for (int k = 0; k < kFolds; ++k) {
        const auto fold = [&](int step, float y) {
          const float x = std::lerp(-w, w, static_cast<float>(step) / kFolds);
          return own.At(x, y, 0.12f + (step % 2 == 0 ? 0.0f : 0.05f));
        };
        const auto tail = [&](int step) {
          const float share =
              std::abs(static_cast<float>(step) / kFolds - 0.5f);
          return 0.55f - 1.1f * share;
        };
        Skin cloth = quarry.cloth;
        cloth.tint = Tinted(cloth.tint, k % 2 == 0 ? 1.0f : 0.86f);
        for (const float side : {-1.0f, 1.0f}) {
          main.AddFlat(fold(k, tail(k)), fold(k + 1, tail(k + 1)),
                       fold(k + 1, h), fold(k, h),
                       Vector3Scale(own.ahead, side), cloth);
        }
      }
      Skin thread = quarry.cloth;
      thread.tint = quarry.gold.tint;
      const float y = h * 0.62f;
      constexpr int kArc = 9;
      for (int k = 0; k < kArc; ++k) {
        const auto moon = [&](int step, bool outer) {
          const float angle =
              PI * (0.95f + 1.1f * static_cast<float>(step) / kArc);
          const float r = outer ? 0.6f * w : 0.46f * w;
          return own.At(r * std::cos(angle),
                        y + r * std::sin(angle) + (outer ? 0.0f : 0.09f),
                        0.19f);
        };
        main.AddFlat(moon(k, true), moon(k + 1, true), moon(k + 1, false),
                     moon(k, false), own.ahead, thread);
      }
      main.AddFlat(own.At(-0.16f * w, y, 0.19f), own.At(0.16f * w, y, 0.19f),
                   own.At(0.0f, y + 0.62f * w, 0.19f), own.ahead, thread);
      main.AddFlat(own.At(-0.16f * w, y, 0.19f), own.At(0.16f * w, y, 0.19f),
                   own.At(0.0f, y - 0.2f * w, 0.19f), own.ahead, thread);
      break;
    }
    case castle::Fitting::PILLAR:
      lathe(0, 0, 0,
            {{w * 1.45f, 0.0f},
             {w * 1.45f, 0.25f},
             {w * 1.15f, 0.4f},
             {w * 0.95f, 0.5f},
             {w * 0.9f, h - 0.8f},
             {w * 1.0f, h - 0.7f},
             {w * 1.6f, h - 0.15f},
             {w * 1.6f, h}},
            8, quarry.trim, false);
      break;
    case castle::Fitting::DESK:
      box(0, h - 0.04f, 0, w, 0.04f, d, wood);
      for (const float side : {-1.0f, 1.0f}) {
        box(side * (w - 0.06f), (h - 0.08f) / 2.0f, 0, 0.04f,
            (h - 0.08f) / 2.0f, d - 0.05f, quarry.wood);
      }
      if (Dice(seed, 3, 3) < 0.7f) {
        Skin page = quarry.plaster;
        page.tint = {214, 202, 170, 255};
        box(-0.1f, h + 0.02f, 0, 0.2f, 0.02f, 0.14f, page);
        box(0.36f, h + 0.05f, -0.08f, 0.1f, 0.05f, 0.14f, quarry.cloth);
      }
      if (Dice(seed, 3, 4) < 0.6f) {
        Candle(works, quarry, own.At(0.5f * w, h, -0.5f * d), 0.18f);
        lamps.push_back({.at = own.At(0.5f * w, h + 0.5f, 0.0f),
                         .reach = 4.0f,
                         .power = 0.4f});
      }
      break;
    case castle::Fitting::BARREL:
      lathe(0, 0, 0,
            {{0.8f * w, 0.0f},
             {w, 0.32f * h},
             {w, 0.68f * h},
             {0.8f * w, h},
             {0.76f * w, h - 0.05f},
             {0.0f, h - 0.05f}},
            10, wood);
      for (const float up : {0.14f, 0.42f, 0.86f}) {
        const float r = w * (up > 0.3f && up < 0.7f ? 1.02f : 0.92f);
        lathe(0, up * h, 0, {{r, 0.0f}, {r + 0.012f, 0.02f}, {r, 0.06f}}, 10,
              quarry.iron);
      }
      break;
    case castle::Fitting::ARMOR: {
      // On a stand, with its hands on a sword.
      Skin steel = quarry.iron;
      steel.tint = {132, 136, 144, 255};
      box(0, 0.08f, 0, w, 0.08f, d, quarry.wood);
      const auto ring = [&](float x, float y, float z, float across, float up) {
        return Ring{own.At(x, y, z), across, up};
      };
      AddLoft(main,
              std::vector<Ring>{ring(0, 0.92f, 0, 0.2f, 0.14f),
                                ring(0, 1.1f, 0, 0.17f, 0.13f),
                                ring(0, 1.4f, 0.02f, 0.25f, 0.18f),
                                ring(0, 1.58f, 0, 0.17f, 0.12f),
                                ring(0, 1.66f, 0, 0.08f, 0.08f)},
              8, steel);
      AddLoft(main,
              std::vector<Ring>{ring(0, 1.64f, 0, 0.11f, 0.12f),
                                ring(0, 1.8f, 0.02f, 0.13f, 0.15f),
                                ring(0, 1.96f, 0, 0.06f, 0.07f)},
              7, steel);
      box(0, 1.8f, 0.15f, 0.09f, 0.012f, 0.02f, quarry.dark);
      for (const float side : {-1.0f, 1.0f}) {
        AddLoft(
            main,
            std::vector<Ring>{ring(side * 0.11f, 0.94f, 0, 0.1f, 0.11f),
                              ring(side * 0.12f, 0.56f, 0.02f, 0.07f, 0.08f),
                              ring(side * 0.12f, 0.2f, 0, 0.06f, 0.07f),
                              ring(side * 0.13f, 0.17f, 0.12f, 0.06f, 0.03f)},
            6, steel);
        AddLoft(
            main,
            std::vector<Ring>{ring(side * 0.29f, 1.52f, 0, 0.11f, 0.11f),
                              ring(side * 0.33f, 1.3f, 0.04f, 0.07f, 0.07f),
                              ring(side * 0.27f, 1.12f, 0.16f, 0.06f, 0.06f),
                              ring(side * 0.05f, 1.08f, 0.27f, 0.05f, 0.05f)},
            6, steel);
      }
      AddBeam(main, own.At(0, 0.17f, 0.3f), own.At(0, 1.0f, 0.3f), 0.035f,
              0.01f, steel);
      box(0, 1.02f, 0.3f, 0.13f, 0.02f, 0.025f, quarry.gold);
      break;
    }
    case castle::Fitting::GLOBE: {
      // The world in three rings of brass.
      lathe(0, 0, 0,
            {{0.34f * w, 0.0f},
             {0.24f * w, 0.1f},
             {0.1f * w, 0.4f},
             {0.14f * w, h - w}},
            8, quarry.wood);
      const Vector3 heart = own.At(0, h, 0);
      std::vector<Vector2> ball;
      for (int k = 0; k <= 8; ++k) {
        const float angle = PI * static_cast<float>(k) / 8.0f - PI / 2.0f;
        ball.push_back(
            {0.55f * w * std::cos(angle), 0.55f * w * std::sin(angle)});
      }
      Skin sea = quarry.trim;
      sea.tint = {70, 98, 112, 255};
      AddLathe(main, heart, ball, 12, true, sea);
      for (int hoop = 0; hoop < 3; ++hoop) {
        const float tilt = 0.4f + 1.0f * static_cast<float>(hoop);
        constexpr int kSides = 20;
        for (int k = 0; k < kSides; ++k) {
          const auto at = [&](int step) {
            const float angle = 2.0f * PI * static_cast<float>(step) / kSides;
            const float x = w * std::cos(angle);
            const float z = w * std::sin(angle);
            return Vector3{heart.x + x, heart.y + z * std::sin(tilt),
                           heart.z + z * std::cos(tilt)};
          };
          AddBeam(main, at(k), at(k + 1), 0.02f, 0.02f, quarry.gold);
        }
      }
      break;
    }
    case castle::Fitting::CELL:
      for (float x = -w + 0.08f; x < w; x += 0.16f) {
        AddBeam(main, own.At(x, 0, 0), own.At(x, h, 0), 0.022f, 0.022f,
                quarry.iron);
      }
      for (const float up : {0.12f, 1.2f, h - 0.1f}) {
        AddBeam(main, own.At(-w, up, 0), own.At(w, up, 0), 0.03f, 0.04f,
                quarry.iron);
      }
      break;
    case castle::Fitting::LAWN:
      break;
    case castle::Fitting::TREE: {
      // An old yew in a stone ring.
      lathe(0, 0, 0,
            {{1.5f, 0.0f},
             {1.5f, 0.5f},
             {1.2f, 0.54f},
             {1.2f, 0.4f},
             {0.0f, 0.42f}},
            10, quarry.trim, false);
      const auto limb = [&](Vector3 from, Vector3 to, float thick, float thin) {
        const Vector3 bend =
            Vector3Add(Vector3Lerp(from, to, 0.5f), {0.0f, 0.12f * h, 0.0f});
        AddLoft(main,
                std::vector<Ring>{
                    {from, thick, thick},
                    {bend, (thick + thin) / 2.0f, (thick + thin) / 2.0f},
                    {to, thin, thin}},
                6, quarry.wood);
      };
      limb(own.At(0, 0.3f, 0), own.At(0.15f, 0.42f * h, 0.1f), 0.34f, 0.22f);
      constexpr int kLimbs = 7;
      for (int k = 0; k < kLimbs; ++k) {
        const float angle = 2.0f * PI *
                            (static_cast<float>(k) + 0.4f * Dice(seed, k, 21)) /
                            kLimbs;
        const float out = (0.24f + 0.12f * Dice(seed, k, 22)) * h;
        const float up = (0.6f + 0.32f * Dice(seed, k, 23)) * h;
        const Vector3 end =
            own.At(out * std::cos(angle), up, out * std::sin(angle));
        limb(own.At(0.12f, 0.38f * h, 0.08f), end, 0.15f, 0.06f);
        constexpr int kLeaves = 90;
        for (int leaf = 0; leaf < kLeaves; ++leaf) {
          const auto roll = [&](int die) {
            return Dice(seed + 31 * static_cast<uint32_t>(k), leaf, die) - 0.5f;
          };
          const Vector3 way =
              Vector3Normalize({roll(1), roll(2) + 0.1f, roll(3)});
          const float far = (0.13f + 0.05f * roll(4)) * h;
          const Vector3 at = Vector3Add(end, Vector3Scale(way, far));
          const Vector3 side = Vector3Normalize(
              Vector3CrossProduct(way, {roll(5), roll(6), roll(7) + 0.01f}));
          const Vector3 tip = Vector3CrossProduct(way, side);
          Skin green = quarry.leaf;
          green.tint = Tinted(green.tint, 0.7f + 0.7f * (roll(8) + 0.5f));
          constexpr float kLeaf = 0.24f;
          const auto corner = [&](float u, float v) {
            return Masonry::Corner{
                Vector3Add(at, Vector3Add(Vector3Scale(side, u * kLeaf),
                                          Vector3Scale(tip, v * kLeaf))),
                way,
                {u, v},
                green.tint};
          };
          main.Add(corner(-1, 0), corner(0, -0.6f), corner(1, 0),
                   corner(0, 0.9f), green.stuff);
        }
      }
      break;
    }
    default:
      break;
  }
}

void AddIvy(Works& works, const Quarry& quarry, const WallFrame& frame,
            float from, float to, float foot, float tall,
            const std::vector<Gap>& gaps, uint32_t seed) {
  // Stems that wander up from the foot, with leaves along them.
  const float wide = to - from;
  const int stems = std::max(3, static_cast<int>(wide * 2.2f));
  const auto covered = [&](float u, float v) {
    for (const Gap& gap : gaps) {
      if (std::abs(u - gap.middle) < gap.half + 0.12f && v > gap.sill - 0.2f &&
          v < gap.top + 0.1f) {
        return true;
      }
    }
    return false;
  };
  for (int stem = 0; stem < stems; ++stem) {
    const uint32_t own = seed + 97u * static_cast<uint32_t>(stem);
    float u = from + wide * (static_cast<float>(stem) + Dice(own, 0, 1)) /
                         static_cast<float>(stems);
    const float middle = 1.0f - std::abs(2.0f * (u - from) / wide - 1.0f);
    const float reach =
        tall * (0.3f + 0.7f * middle) * (0.45f + 0.7f * Dice(own, 0, 2));
    float v = foot;
    float lean = 0.0f;
    constexpr float kStride = 0.13f;
    for (int step = 0; v < foot + reach; ++step) {
      lean = 0.8f * lean + 0.9f * (Dice(own, step, 3) - 0.5f);
      u += lean * kStride;
      v += kStride * (1.0f - 0.4f * std::abs(lean));
      const float thin = 1.0f - 0.55f * (v - foot) / reach;
      for (int leaf = 0; leaf < 2; ++leaf) {
        const auto roll = [&](int die) {
          return Dice(own, step, 10 * leaf + die) - 0.5f;
        };
        const float at_u = u + 0.7f * roll(4) * thin;
        const float at_v = v + 0.3f * roll(5);
        if (covered(at_u, at_v)) {
          continue;
        }
        const Vector3 at =
            frame.At(at_u, at_v, 0.05f + 0.1f * (roll(6) + 0.5f));
        const Vector3 out = frame.Out(at_u);
        const Vector3 normal =
            Vector3Normalize({out.x + 0.9f * roll(7), 0.35f + 0.5f * roll(8),
                              out.z + 0.9f * roll(9)});
        const Vector3 side =
            Vector3Normalize(Vector3CrossProduct({0, 1, 0}, normal));
        const Vector3 up = Vector3CrossProduct(normal, side);
        const float size =
            (0.13f + 0.1f * (roll(3) + 0.5f)) * (0.6f + 0.4f * thin);
        Skin green = quarry.leaf;
        const float shade = 0.62f + 0.75f * (roll(2) + 0.5f);
        green.tint = Tinted(green.tint, shade);
        // A few have turned.
        if (Dice(own, step, 10 * leaf + 1) > 0.94f) {
          green.tint = {static_cast<unsigned char>(128 * shade),
                        static_cast<unsigned char>(62 * shade), 34, 255};
        }
        const auto corner = [&](float x, float y) {
          return Masonry::Corner{
              Vector3Add(at, Vector3Add(Vector3Scale(side, x * size),
                                        Vector3Scale(up, y * size))),
              normal,
              {x, y},
              green.tint};
        };
        // Half of them stay from afar.
        Masonry& to_mesh = (step + leaf) % 2 == 0 ? works.main : works.fine;
        to_mesh.Add(corner(-1.0f, 0.25f), corner(0.0f, -1.1f),
                    corner(1.0f, 0.25f), corner(0.0f, 0.8f), green.stuff);
      }
    }
  }
}

}  // namespace nanommo
