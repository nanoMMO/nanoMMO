#include "client/scenery/street.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/firs.h"
#include "client/scenery/palisade.h"
#include "common/content/buildings.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr Color kHoop = {74, 70, 70, 255};
constexpr Color kPaper = {236, 226, 200, 255};
constexpr Color kSoil = {74, 56, 42, 255};
constexpr Color kLeaf = {70, 108, 58, 255};

// A stave barrel, standing or lying along z.
void AddBarrel(Carpenter& carpenter, Vector3 at, float radius, float tall,
               Color wood, int index) {
  BuiltParts& parts = carpenter.parts();
  const Color own = Shade(wood, 0.85f + 0.3f * carpenter.Dice(index, 100));
  carpenter.Turned(parts.solid, at.x, at.z,
                   {{0.84f * radius, at.y},
                    {0.98f * radius, at.y + 0.3f * tall},
                    {0.98f * radius, at.y + 0.7f * tall},
                    {0.84f * radius, at.y + tall}},
                   10, own, Shade(own, 0.8f));
  for (const float share : {0.12f, 0.36f, 0.64f, 0.88f}) {
    const float wide =
        radius *
        (0.86f + 0.14f * std::sin(kPi * std::clamp(share, 0.0f, 1.0f)));
    const float y = at.y + share * tall;
    carpenter.Turned(parts.fine, at.x, at.z,
                     {{wide + 0.012f, y - 0.022f}, {wide + 0.012f, y + 0.022f}},
                     10, kHoop, kHoop);
  }
  const float s = 0.6f * radius;
  carpenter.SnowOn({at.x - s, at.y + tall - 0.01f, at.z - s},
                   {at.x + s, at.y + tall + 0.07f, at.z + s});
}

void AddCrate(Carpenter& carpenter, Vector3 at, float half, float tall,
              float yaw, Color wood, Color goods, int index) {
  BuiltParts& parts = carpenter.parts();
  carpenter.Shift(at.x, at.z, yaw);
  const Color own = Shade(wood, 0.9f + 0.3f * carpenter.Dice(index, 101));
  carpenter.Box(parts.solid, {-half, at.y, -half}, {half, at.y + tall, half},
                Shade(own, 0.75f));
  constexpr float kBoard = 0.045f;
  for (int quarter = 0; quarter < 4; ++quarter) {
    const Side side = {.quarter = quarter, .half = half, .out = half};
    for (const float y : {0.02f, 0.38f, 0.72f}) {
      carpenter.Plate(
          parts.fine, side, -half - 0.01f, at.y + y * tall, half + 0.01f,
          at.y + (y + 0.26f) * tall, 0.02f,
          Shade(own, 0.95f + 0.2f * carpenter.Dice(8 * index + quarter, 102)));
    }
    for (const float hand : {-1.0f, 1.0f}) {
      const float u = hand * (half - kBoard);
      carpenter.Plate(parts.fine, side, u - kBoard, at.y, u + kBoard,
                      at.y + tall, 0.04f, Shade(own, 0.88f));
    }
  }
  const float dice = carpenter.Dice(index, 103);
  if (dice < 0.6f) {
    for (int k = 0; k < 9; ++k) {
      const int column = k % 3;
      const int row = k / 3;
      const float x = 0.62f * half * static_cast<float>(column - 1);
      const float z = 0.62f * half * static_cast<float>(row - 1);
      AddKnob(parts.fine,
              carpenter.At(x,
                           at.y + tall + 0.03f +
                               0.05f * carpenter.Dice(16 * index + k, 104),
                           z),
              0.36f * half,
              Shade(goods, 0.8f + 0.4f * carpenter.Dice(16 * index + k, 105)));
    }
  } else {
    carpenter.SnowOn({-half, at.y + tall - 0.01f, -half},
                     {half, at.y + tall + 0.09f, half});
  }
  carpenter.Shift(0.0f, 0.0f, 0.0f);
}

void AddSackful(Carpenter& carpenter, Vector3 at, float radius, Color cloth,
                int index) {
  const Color own = Shade(cloth, 0.85f + 0.25f * carpenter.Dice(index, 106));
  const float tall = radius * (1.7f + 0.4f * carpenter.Dice(index, 107));
  carpenter.Turned(carpenter.parts().solid, at.x, at.z,
                   {{0.86f * radius, at.y},
                    {1.02f * radius, at.y + 0.3f * tall},
                    {0.86f * radius, at.y + 0.66f * tall},
                    {0.3f * radius, at.y + 0.9f * tall},
                    {0.42f * radius, at.y + 1.05f * tall}},
                   8, own, Shade(own, 0.7f));
  carpenter.Turned(carpenter.parts().fine, at.x, at.z,
                   {{0.36f * radius, at.y + 0.87f * tall},
                    {0.36f * radius, at.y + 0.93f * tall}},
                   8, {112, 82, 52, 255}, {112, 82, 52, 255});
}

void AddWheel(Carpenter& carpenter, float x, float y, float z, float radius,
              Color wood) {
  constexpr int kSpokes = 8;
  constexpr float kHalf = 0.05f;
  BuiltParts& parts = carpenter.parts();
  const auto at = [&](int k, float reach, float aside) {
    const float turn = 2.0f * kPi * static_cast<float>(k) / (2 * kSpokes);
    return carpenter.At(x + aside, y + reach * std::sin(turn),
                        z + reach * std::cos(turn));
  };
  for (int k = 0; k < 2 * kSpokes; ++k) {
    const auto ring = [&](float aside) {
      return std::vector<Vector3>{
          at(k, 0.8f * radius, aside), at(k + 1, 0.8f * radius, aside),
          at(k + 1, radius, aside), at(k, radius, aside)};
    };
    AddSolid(parts.trim, ring(-kHalf), ring(kHalf), wood, Shade(wood, 1.1f));
    if (k % 2 == 0) {
      AddBar(parts.trim, at(k, 0.0f, 0.0f), at(k, 0.84f * radius, 0.0f), 0.028f,
             Shade(wood, 0.9f));
    }
  }
  AddBar(parts.trim, carpenter.At(x - 0.1f, y, z), carpenter.At(x + 0.1f, y, z),
         0.09f, Shade(wood, 0.7f));
}

void BuildCart(Carpenter& carpenter, Color wood, Color goods, float foot) {
  BuiltParts& parts = carpenter.parts();
  constexpr float kBed = 0.62f;
  carpenter.Box(parts.solid, {-0.55f, kBed, -1.0f}, {0.55f, kBed + 0.07f, 1.0f},
                Shade(wood, 0.9f));
  for (const float hand : {-1.0f, 1.0f}) {
    for (int plank = 0; plank < 3; ++plank) {
      const float y = kBed + 0.08f + 0.15f * static_cast<float>(plank);
      const float x = hand * (0.56f + 0.03f * static_cast<float>(plank));
      carpenter.Box(parts.solid, {x - 0.025f, y, -1.0f},
                    {x + 0.025f, y + 0.13f, 1.0f},
                    Shade(wood, 0.95f + 0.1f * static_cast<float>(plank % 2)));
    }
    AddBar(parts.trim, carpenter.At(hand * 0.42f, kBed, 0.9f),
           carpenter.At(hand * 0.36f, foot + 0.1f, 1.5f), 0.04f, wood);
    AddWheel(carpenter, hand * 0.7f, 0.5f, -0.15f, 0.52f, Shade(wood, 0.8f));
  }
  carpenter.Box(parts.trim, {-0.6f, kBed + 0.08f, -1.03f},
                {0.6f, kBed + 0.5f, -0.98f}, wood);
  AddBar(parts.trim, carpenter.At(-0.75f, 0.5f, -0.15f),
         carpenter.At(0.75f, 0.5f, -0.15f), 0.04f, kHoop);
  for (int k = 0; k < 3; ++k) {
    AddSackful(carpenter,
               {0.24f * (k % 2 == 0 ? -1.0f : 1.0f), kBed + 0.06f,
                -0.65f + 0.45f * static_cast<float>(k)},
               0.27f, {190, 164, 118, 255}, k);
  }
  for (int k = 0; k < 12; ++k) {
    AddKnob(parts.fine,
            carpenter.At(0.8f * (carpenter.Dice(k, 108) - 0.5f),
                         kBed + 0.16f + 0.08f * carpenter.Dice(k, 109),
                         0.62f + 0.6f * (carpenter.Dice(k, 110) - 0.5f)),
            0.11f, Shade(goods, 0.8f + 0.4f * carpenter.Dice(k, 111)));
  }
}

void BuildBench(Carpenter& carpenter, Color wood) {
  BuiltParts& parts = carpenter.parts();
  for (const float x : {-0.68f, 0.68f}) {
    carpenter.Box(parts.solid, {x - 0.05f, -0.15f, -0.2f},
                  {x + 0.05f, 0.42f, 0.2f}, kHoop);
    carpenter.Box(parts.trim, {x - 0.04f, 0.4f, -0.27f},
                  {x + 0.04f, 0.95f, -0.2f}, kHoop);
  }
  for (int k = 0; k < 3; ++k) {
    const float z = -0.17f + 0.15f * static_cast<float>(k);
    carpenter.Box(parts.solid, {-0.88f, 0.42f, z - 0.065f},
                  {0.88f, 0.47f, z + 0.065f},
                  Shade(wood, 0.9f + 0.2f * carpenter.Dice(k, 112)));
  }
  for (const float y : {0.58f, 0.78f}) {
    carpenter.Box(parts.trim, {-0.88f, y, -0.21f}, {0.88f, y + 0.13f, -0.17f},
                  Shade(wood, 1.05f));
  }
  carpenter.SnowOn({-0.86f, 0.9f, -0.22f}, {0.55f, 0.95f, -0.16f});
  carpenter.SnowOn({-0.85f, 0.465f, -0.2f}, {-0.52f, 0.52f, 0.15f});
}

void BuildNoticeBoard(Carpenter& carpenter, Color wood, Color tiles) {
  BuiltParts& parts = carpenter.parts();
  for (const float x : {-0.95f, 0.95f}) {
    carpenter.Box(parts.solid, {x - 0.08f, -0.3f, -0.08f},
                  {x + 0.08f, 2.15f, 0.08f}, wood);
  }
  carpenter.Box(parts.solid, {-0.88f, 0.75f, -0.05f}, {0.88f, 1.95f, 0.04f},
                Shade(wood, 1.3f));
  const Side front = {.quarter = 0, .half = 0.9f, .out = 0.045f};
  for (const float y : {0.72f, 1.9f}) {
    carpenter.Plate(parts.trim, front, -0.92f, y, 0.92f, y + 0.1f, 0.05f, wood);
  }
  struct Sheet {
    float x, y, wide, tall;
  };
  int k = 0;
  for (const Sheet& sheet : {Sheet{-0.66f, 1.36f, 0.34f, 0.44f},
                             {-0.2f, 1.28f, 0.4f, 0.52f},
                             {0.36f, 1.42f, 0.36f, 0.36f},
                             {-0.7f, 0.9f, 0.4f, 0.32f},
                             {-0.16f, 0.88f, 0.3f, 0.32f},
                             {0.3f, 0.92f, 0.44f, 0.4f}}) {
    const float curl = 0.05f * (carpenter.Dice(k, 113) - 0.5f);
    const Color own = Shade(kPaper, 0.84f + 0.2f * carpenter.Dice(k, 114));
    AddPanel(parts.trim, carpenter.On(front, sheet.x, sheet.y + curl, 0.03f),
             carpenter.On(front, sheet.x + sheet.wide, sheet.y - curl, 0.02f),
             carpenter.On(front, sheet.x + sheet.wide,
                          sheet.y + sheet.tall - curl, 0.012f),
             carpenter.On(front, sheet.x, sheet.y + sheet.tall + curl, 0.012f),
             Vector3Subtract(carpenter.On(front, 0.0f, 1.0f, 1.0f),
                             carpenter.On(front, 0.0f, 1.0f, 0.0f)),
             own);
    for (int line = 0; line < 3; ++line) {
      const float y = sheet.y + sheet.tall * (0.72f - 0.2f * line);
      AddPanel(
          parts.fine, carpenter.On(front, sheet.x + 0.05f, y, 0.034f),
          carpenter.On(front, sheet.x + sheet.wide - 0.06f, y, 0.034f),
          carpenter.On(front, sheet.x + sheet.wide - 0.06f, y + 0.022f, 0.034f),
          carpenter.On(front, sheet.x + 0.05f, y + 0.022f, 0.034f),
          Vector3Subtract(carpenter.On(front, 0.0f, 1.0f, 1.0f),
                          carpenter.On(front, 0.0f, 1.0f, 0.0f)),
          {92, 78, 66, 255});
    }
    ++k;
  }
  for (const float hand : {-1.0f, 1.0f}) {
    const auto ring = [&](float x) {
      return std::vector<Vector3>{
          carpenter.At(x, 2.42f, 0.0f), carpenter.At(x, 2.1f, hand * 0.36f),
          carpenter.At(x, 2.16f, hand * 0.38f), carpenter.At(x, 2.5f, 0.0f)};
    };
    AddSolid(parts.solid, ring(-1.2f), ring(1.2f), tiles, Shade(wood, 1.1f));
    if (carpenter.snow() > 0.2f) {
      const auto drift = [&](float x) {
        return std::vector<Vector3>{
            carpenter.At(x, 2.48f, 0.0f), carpenter.At(x, 2.2f, hand * 0.31f),
            carpenter.At(x, 2.27f, hand * 0.29f), carpenter.At(x, 2.58f, 0.0f)};
      };
      AddSolid(parts.trim, drift(-1.12f), drift(1.14f), kSnowWhite, kSnowWhite);
    }
  }
}

void BuildWoodpile(Carpenter& carpenter, Color wood) {
  BuiltParts& parts = carpenter.parts();
  constexpr float kRadius = 0.13f;
  int i = 0;
  carpenter.Box(parts.solid, {-0.86f, -0.2f, -0.34f}, {0.86f, 0.9f, 0.3f},
                Shade(wood, 0.45f));
  for (int row = 0; row < 4; ++row) {
    for (int k = 0; k < 7 - row % 2; ++k) {
      const float x =
          -0.8f + 0.268f * (static_cast<float>(k) + 0.5f * (row % 2));
      const float y = kRadius + 0.235f * static_cast<float>(row);
      const float r = kRadius * (0.82f + 0.3f * carpenter.Dice(i, 115));
      const float out = 0.33f + 0.08f * carpenter.Dice(i, 116);
      const Color bark = Shade(wood, 0.7f + 0.3f * carpenter.Dice(i, 117));
      const auto ring = [&](float z) {
        std::vector<Vector3> round;
        for (int side = 0; side < 7; ++side) {
          const float turn = 2.0f * kPi * static_cast<float>(side) / 7.0f;
          round.push_back(
              carpenter.At(x + r * std::cos(turn), y + r * std::sin(turn), z));
        }
        return round;
      };
      AddSolid(parts.trim, ring(0.2f), ring(out), bark, {206, 168, 118, 255});
      ++i;
    }
  }
  for (const float x : {-0.93f, 0.93f}) {
    carpenter.Box(parts.trim, {x - 0.05f, -0.2f, -0.3f},
                  {x + 0.05f, 1.2f, 0.3f}, wood);
  }
  const auto roof = [&](float x) {
    return std::vector<Vector3>{
        carpenter.At(x, 1.32f, -0.42f), carpenter.At(x, 1.08f, 0.52f),
        carpenter.At(x, 1.15f, 0.54f), carpenter.At(x, 1.4f, -0.42f)};
  };
  AddSolid(parts.solid, roof(-1.05f), roof(1.05f), Shade(wood, 0.85f), wood);
  if (carpenter.snow() > 0.1f) {
    const auto drift = [&](float x) {
      return std::vector<Vector3>{
          carpenter.At(x, 1.39f, -0.4f), carpenter.At(x, 1.16f, 0.48f),
          carpenter.At(x, 1.25f, 0.44f), carpenter.At(x, 1.52f, -0.36f)};
    };
    AddSolid(parts.trim, drift(-1.0f), drift(1.0f), kSnowWhite, kSnowWhite);
  }
}

void BuildPlanter(Carpenter& carpenter, Color wood, Color flowers) {
  BuiltParts& parts = carpenter.parts();
  const auto ring = [&](float y, float grow) {
    return std::vector<Vector3>{carpenter.At(-0.54f - grow, y, -0.22f - grow),
                                carpenter.At(0.54f + grow, y, -0.22f - grow),
                                carpenter.At(0.54f + grow, y, 0.22f + grow),
                                carpenter.At(-0.54f - grow, y, 0.22f + grow)};
  };
  AddSolid(parts.solid, ring(-0.15f, -0.03f), ring(0.42f, 0.04f), wood, kSoil);
  const Side front = {.quarter = 0, .half = 0.55f, .out = 0.22f};
  carpenter.Plate(parts.fine, front, -0.6f, 0.34f, 0.6f, 0.44f, 0.07f,
                  Shade(wood, 1.2f));
  for (int k = 0; k < 11; ++k) {
    const float x = -0.46f + 0.092f * static_cast<float>(k);
    const float z = 0.22f * (carpenter.Dice(k, 118) - 0.5f);
    const float y = 0.5f + 0.16f * carpenter.Dice(k, 119);
    AddKnob(parts.trim, carpenter.At(x, y - 0.06f, z), 0.14f,
            Shade(kLeaf, 0.8f + 0.45f * carpenter.Dice(k, 120)));
    AddKnob(parts.fine, carpenter.At(x + 0.03f, y + 0.08f, z + 0.05f), 0.055f,
            Shade(flowers, 0.8f + 0.35f * carpenter.Dice(k, 121)));
  }
}

}  // namespace

BuiltParts BuildLamp(const Placed& placed, float snow) {
  BuiltParts parts;
  parts.open = true;
  const world::Lamp& lamp = placed.building.lamp();
  Carpenter carpenter(placed.frame, QuirksOf(placed.building), 0.0f, snow,
                      parts);
  const Color iron = ColorOf(lamp.iron());
  const float height = lamp.height();
  carpenter.Turned(parts.solid, 0.0f, 0.0f,
                   {{0.2f, placed.foot - 0.3f}, {0.2f, 0.12f}, {0.13f, 0.2f}},
                   8, {128, 122, 114, 255}, {140, 134, 126, 255});
  carpenter.Turned(parts.solid, 0.0f, 0.0f,
                   {{0.085f, 0.18f},
                    {0.085f, 0.5f},
                    {0.05f, 0.62f},
                    {0.042f, height - 0.55f},
                    {0.085f, height - 0.5f},
                    {0.085f, height - 0.42f},
                    {0.03f, height - 0.36f}},
                   8, iron, iron);
  for (const float hand : {-1.0f, 1.0f}) {
    AddBar(parts.trim, carpenter.At(0.0f, height - 0.62f, 0.0f),
           carpenter.At(hand * 0.3f, height - 0.56f, 0.0f), 0.017f, iron);
    AddKnob(parts.fine, carpenter.At(hand * 0.31f, height - 0.56f, 0.0f),
            0.035f, iron);
  }
  carpenter.Lantern({0.0f, height, 0.0f}, 0.34f, iron, ColorOf(lamp.glass()),
                    lamp.reach(), 1.0f);
  return parts;
}

BuiltParts BuildProp(const Placed& placed, float snow) {
  BuiltParts parts;
  const world::Prop& prop = placed.building.prop();
  Carpenter carpenter(placed.frame, QuirksOf(placed.building), 0.0f, snow,
                      parts);
  const Color wood = ColorOf(prop.wood(), kWood);
  const Color color = ColorOf(prop.color());
  const int count = static_cast<int>(prop.count());
  const float reach = PropReach(prop).x;
  // One in the middle, or a ring of them.
  const auto spot = [&](int k, float radius) {
    if (count == 1) {
      return Vector3{0.0f, placed.foot, 0.0f};
    }
    const float turn =
        2.0f * kPi * static_cast<float>(k) / static_cast<float>(count) +
        carpenter.Dice(0, 122);
    return Vector3{(reach - radius) * std::cos(turn), placed.foot,
                   (reach - radius) * std::sin(turn)};
  };
  switch (prop.kind()) {
    case world::Prop::BARRELS:
      for (int k = 0; k < count; ++k) {
        AddBarrel(carpenter, spot(k, 0.26f), 0.27f,
                  0.72f + 0.14f * carpenter.Dice(k, 123), wood, k);
      }
      break;
    case world::Prop::CRATES:
      for (int k = 0; k < count; ++k) {
        const float half = 0.21f + 0.05f * carpenter.Dice(k, 124);
        const Vector3 at = spot(k, 1.2f * half);
        AddCrate(carpenter, at, half, 1.7f * half,
                 0.8f * (carpenter.Dice(k, 125) - 0.5f), wood, color, k);
        if (k == 0 && count > 2) {
          AddCrate(carpenter, {0.4f * at.x, at.y + 1.7f * half, 0.4f * at.z},
                   0.2f, 0.3f, 0.6f, wood, color, 9);
        }
      }
      break;
    case world::Prop::SACKS:
      for (int k = 0; k < count; ++k) {
        AddSackful(carpenter, spot(k, 0.24f), 0.25f, color, k);
      }
      break;
    case world::Prop::CART:
      BuildCart(carpenter, wood, color, placed.foot);
      break;
    case world::Prop::BENCH:
      BuildBench(carpenter, wood);
      break;
    case world::Prop::NOTICE_BOARD:
      BuildNoticeBoard(carpenter, wood, color);
      break;
    case world::Prop::WOODPILE:
      BuildWoodpile(carpenter, wood);
      break;
    case world::Prop::PLANTER:
      BuildPlanter(carpenter, wood, color);
      break;
    default:
      break;
  }
  return parts;
}

std::vector<Raised> HangGarlands(const Terrain& terrain,
                                 const world::Town& town) {
  std::vector<Raised> hung;
  for (const world::Garland& garland : town.garlands()) {
    const Vector3 from = {
        garland.from().x(),
        terrain.Height(garland.from().x(), garland.from().z()) +
            garland.height(),
        garland.from().z()};
    const Vector3 to = {
        garland.to().x(),
        terrain.Height(garland.to().x(), garland.to().z()) + garland.height(),
        garland.to().z()};
    const auto at = [&](float share) {
      Vector3 on = Vector3Lerp(from, to, share);
      on.y -= 4.0f * garland.sag() * share * (1.0f - share);
      return on;
    };
    Raised raised{.at = at(0.5f)};
    HungLine line{.from = from, .to = to};
    constexpr int kPieces = 14;
    for (int k = 0; k < kPieces; ++k) {
      AddBar(line.faces, at(static_cast<float>(k) / kPieces),
             at(static_cast<float>(k + 1) / kPieces), 0.012f,
             {44, 48, 40, 255});
    }
    const int bulbs = static_cast<int>(garland.bulbs());
    for (int k = 0; k < bulbs; ++k) {
      const Vector3 socket =
          at((static_cast<float>(k) + 0.5f) / static_cast<float>(bulbs));
      AddBar(line.faces, socket, Vector3Add(socket, {0.0f, -0.07f, 0.0f}),
             0.014f, {44, 48, 40, 255});
      AddBulb(line.faces, Vector3Add(socket, {0.0f, -0.13f, 0.0f}), 0.06f,
              ColorOf(garland.colors(k % garland.colors_size())), k);
    }
    raised.parts.lines.push_back(std::move(line));
    raised.parts.lights.push_back(
        {.at = at(0.5f), .reach = 6.0f, .strength = 0.5f});
    hung.push_back(std::move(raised));
  }
  return hung;
}

std::vector<Raised> DriftSnow(const Terrain& terrain,
                              const std::vector<Placed>& placed,
                              const Paved& paved, float snow) {
  std::vector<Raised> drifts;
  if (snow <= 0.0f) {
    return drifts;
  }
  for (const Placed& building : placed) {
    if (!building.building.has_house() &&
        !building.building.has_clock_tower()) {
      continue;
    }
    const uint32_t seed = QuirksOf(building.building) + 77;
    Raised raised{.at = building.frame.origin};
    constexpr int kHeaps = 16;
    for (int k = 0; k < kHeaps; ++k) {
      if (Roll(seed, k, 1) > snow) {
        continue;
      }
      const int quarter = k % 4;
      const bool wide = quarter % 2 == 0;
      const float half = wide ? building.half_x : building.half_z;
      const float out = (wide ? building.half_z : building.half_x) + 0.12f;
      const float u = (half - 0.1f) * (2.0f * Roll(seed, k, 2) - 1.0f);
      const float x = quarter == 0   ? u
                      : quarter == 1 ? out
                      : quarter == 2 ? -u
                                     : -out;
      const float z = quarter == 0   ? out
                      : quarter == 1 ? -u
                      : quarter == 2 ? -out
                                     : u;
      const float long_way = 0.35f + 0.6f * Roll(seed, k, 3);
      const float deep = 0.24f + 0.22f * Roll(seed, k, 4);
      const float tall = 0.1f + 0.22f * Roll(seed, k, 5);
      const auto spot = [&](float along, float away) {
        const Vector3 at = wide ? building.frame.At(x + along, 0.0f, z + away)
                                : building.frame.At(x + away, 0.0f, z + along);
        return at;
      };
      const Vector3 middle = spot(0.0f, 0.0f);
      if (paved.Inside(middle.x, middle.z) > -0.35f ||
          (quarter == 0 && building.building.has_house())) {
        continue;
      }
      constexpr int kSides = 9;
      const auto ring = [&](int side, float reach, float lift) {
        const float turn =
            2.0f * kPi * static_cast<float>(side % kSides) / kSides;
        const float grow = 0.85f + 0.3f * Roll(seed, 16 * k + side % kSides, 6);
        Vector3 at = spot(reach * grow * long_way * std::cos(turn),
                          reach * grow * deep * std::sin(turn));
        at.y = terrain.Height(at.x, at.z) + lift;
        return at;
      };
      Vector3 top = middle;
      top.y = terrain.Height(top.x, top.z) + tall;
      const Vector3 under = Vector3Add(top, {0.0f, -2.0f, 0.0f});
      for (int side = 0; side < kSides; ++side) {
        const Color own =
            Shade(kSnowWhite, 0.93f + 0.07f * Roll(seed, 16 * k + side, 7));
        const Vector3 low = ring(side, 1.0f, -0.1f);
        const Vector3 low_next = ring(side + 1, 1.0f, -0.1f);
        const Vector3 high = ring(side, 0.62f, 0.72f * tall);
        const Vector3 high_next = ring(side + 1, 0.62f, 0.72f * tall);
        AddFacing(raised.parts.trim, low, low_next, high_next, under, own);
        AddFacing(raised.parts.trim, low, high_next, high, under, own);
        AddFacing(raised.parts.trim, high, high_next, top, under, own);
      }
    }
    if (!raised.parts.trim.empty()) {
      drifts.push_back(std::move(raised));
    }
  }
  return drifts;
}

}  // namespace nanommo
