#include "client/scenery/wares.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <string>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr Color kHoop = {74, 70, 70, 255};
constexpr Color kString = {112, 82, 52, 255};
constexpr Color kPaper = {214, 196, 160, 255};
constexpr Color kCrust = {186, 122, 62, 255};
constexpr Color kLeather = {104, 66, 42, 255};
constexpr Color kScales = {126, 146, 156, 255};
constexpr Color kWax = {226, 212, 178, 255};
constexpr std::array<Color, 8> kCovers = {{{132, 48, 42, 255},
                                           {50, 78, 104, 255},
                                           {66, 96, 64, 255},
                                           {160, 112, 52, 255},
                                           {92, 58, 92, 255},
                                           {168, 144, 104, 255},
                                           {60, 54, 58, 255},
                                           {120, 76, 46, 255}}};
constexpr std::array<Color, 6> kGlass = {{{78, 120, 88, 255},
                                          {150, 74, 118, 255},
                                          {70, 104, 140, 255},
                                          {190, 134, 58, 255},
                                          {112, 82, 140, 255},
                                          {168, 72, 58, 255}}};
constexpr std::array<Color, 4> kClay = {{{170, 104, 72, 255},
                                         {196, 180, 152, 255},
                                         {92, 112, 126, 255},
                                         {150, 128, 88, 255}}};

constexpr Color kSoil = {74, 54, 42, 255};
constexpr Color kLogBark = {104, 78, 58, 255};
constexpr Color kSplit = {196, 156, 104, 255};
constexpr std::array<Color, 4> kLeafGreens = {{{84, 122, 66, 255},
                                               {62, 108, 82, 255},
                                               {118, 134, 62, 255},
                                               {74, 98, 58, 255}}};

template <std::size_t kCount>
Color Pick(const std::array<Color, kCount>& colors, float dice) {
  return colors.at(std::min(
      kCount - 1, static_cast<std::size_t>(dice * static_cast<float>(kCount))));
}

}  // namespace

WallSpot::WallSpot(const Carpenter& carpenter, Vector3 at, int quarter,
                   uint32_t seed)
    : carpenter_(carpenter), at_(at), quarter_(quarter % 4), seed_(seed) {}

WallSpot WallSpot::Beside(float x, float y, float z, int index) const {
  const std::array<Vector2, 4> right = {
      {{-1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}}};
  const Vector2 way = right.at(quarter_);
  // Out of the wall is a quarter turn from along it.
  return {
      carpenter_,
      {at_.x + x * way.x - z * way.y, at_.y + y, at_.z + x * way.y + z * way.x},
      quarter_,
      31 * seed_ + static_cast<uint32_t>(index) + 1};
}

Vector3 WallSpot::At(float x, float y, float z) const {
  const Vector3 at = Beside(x, y, z, 0).at_;
  return carpenter_.At(at.x, at.y, at.z);
}

float WallSpot::Dice(int i, int die) const { return Roll(seed_, i, die); }

void WallSpot::Box(std::vector<Face>& faces, Vector3 low, Vector3 high,
                   Color color) const {
  Box(faces, low, high, color, color);
}

void WallSpot::Box(std::vector<Face>& faces, Vector3 low, Vector3 high,
                   Color sides, Color top) const {
  const Vector3 a = Beside(low.x, low.y, low.z, 0).at_;
  const Vector3 b = Beside(high.x, high.y, high.z, 0).at_;
  carpenter_.Box(faces, Vector3Min(a, b), Vector3Max(a, b), sides, top);
}

void WallSpot::Turned(std::vector<Face>& faces,
                      const std::vector<Vector2>& rings, int sides, Color color,
                      Color top) const {
  std::vector<Vector2> raised = rings;
  for (Vector2& ring : raised) {
    ring.y += at_.y;
  }
  carpenter_.Turned(faces, at_.x, at_.z, raised, sides, color, top);
}

void AddBarrel(const Carpenter& carpenter, std::vector<Face>& staves,
               std::vector<Face>& hoops, Vector3 at, float radius, float tall,
               Color wood) {
  carpenter.Turned(staves, at.x, at.z,
                   {{0.84f * radius, at.y},
                    {0.98f * radius, at.y + 0.3f * tall},
                    {0.98f * radius, at.y + 0.7f * tall},
                    {0.84f * radius, at.y + tall}},
                   10, wood, Shade(wood, 0.8f));
  for (const float share : {0.12f, 0.36f, 0.64f, 0.88f}) {
    const float wide = radius * (0.86f + 0.14f * std::sin(kPi * share));
    const float y = at.y + share * tall;
    carpenter.Turned(hoops, at.x, at.z,
                     {{wide + 0.012f, y - 0.022f}, {wide + 0.012f, y + 0.022f}},
                     10, kHoop, kHoop);
  }
}

void AddSack(const Carpenter& carpenter, std::vector<Face>& cloth,
             std::vector<Face>& string, Vector3 at, float radius, float tall,
             Color color) {
  carpenter.Turned(cloth, at.x, at.z,
                   {{0.86f * radius, at.y},
                    {1.02f * radius, at.y + 0.3f * tall},
                    {0.86f * radius, at.y + 0.66f * tall},
                    {0.3f * radius, at.y + 0.9f * tall},
                    {0.42f * radius, at.y + 1.05f * tall}},
                   8, color, Shade(color, 0.7f));
  carpenter.Turned(string, at.x, at.z,
                   {{0.36f * radius, at.y + 0.87f * tall},
                    {0.36f * radius, at.y + 0.93f * tall}},
                   8, kString, kString);
}

void AddBooks(const WallSpot& spot, std::vector<Face>& faces, float wide,
              float room) {
  constexpr float kPile = 0.24f;
  float x = 0.0f;
  for (int k = 0; x < wide - 0.03f; ++k) {
    const float dice = spot.Dice(k, 1);
    if (dice < 0.07f) {
      x += 0.05f + 0.1f * spot.Dice(k, 2);
      continue;
    }
    if (dice > 0.94f && x + kPile < wide) {
      AddPile(spot.Beside(x + kPile / 2.0f, 0.0f, 0.12f, k), faces,
              2 + static_cast<int>(2.0f * spot.Dice(k, 3)));
      x += kPile + 0.02f;
      continue;
    }
    const float thick = std::min(0.032f + 0.036f * spot.Dice(k, 2), wide - x);
    const float tall = room * (0.62f + 0.27f * spot.Dice(k, 4));
    const float front = 0.17f + 0.05f * spot.Dice(k, 5);
    const Color cover =
        Shade(Pick(kCovers, spot.Dice(k, 6)), 0.85f + 0.3f * spot.Dice(k, 7));
    // The last one before a gap leans on the ones beside it.
    const bool leans = x > 0.08f && spot.Dice(k + 1, 1) < 0.07f;
    const float lean = leans ? -0.055f : 0.0f;
    const auto ring = [&](float y, float shift) {
      return std::vector<Vector3>{
          spot.At(x + shift, y, 0.0f), spot.At(x + thick + shift, y, 0.0f),
          spot.At(x + thick + shift, y, front), spot.At(x + shift, y, front)};
    };
    x += leans ? 0.055f : 0.0f;
    AddSolid(faces, ring(0.0f, 0.0f), ring(tall, lean), cover, kPaper, false);
    x += thick + 0.003f;
  }
}

void AddPile(const WallSpot& spot, std::vector<Face>& faces, int count) {
  float y = 0.0f;
  for (int k = 0; k < count; ++k) {
    const float tall = 0.035f + 0.025f * spot.Dice(k, 11);
    const float half_x = 0.1f + 0.025f * spot.Dice(k, 12);
    const float half_z = 0.075f + 0.02f * spot.Dice(k, 13);
    const float turn = 0.7f * (spot.Dice(k, 14) - 0.5f);
    const auto ring = [&](float at, float grow) {
      std::vector<Vector3> corners;
      for (const Vector2 way : {Vector2{-1.0f, -1.0f}, Vector2{1.0f, -1.0f},
                                Vector2{1.0f, 1.0f}, Vector2{-1.0f, 1.0f}}) {
        const Vector2 corner = Vector2Rotate(
            {way.x * (half_x + grow), way.y * (half_z + grow)}, turn);
        corners.push_back(spot.At(corner.x, at, corner.y));
      }
      return corners;
    };
    const Color cover = Pick(kCovers, spot.Dice(k, 15));
    AddSolid(faces, ring(y, -0.008f), ring(y + tall - 0.01f, -0.008f), kPaper,
             kPaper, false);
    AddSolid(faces, ring(y + tall - 0.01f, 0.0f), ring(y + tall, 0.0f), cover,
             cover);
    y += tall;
  }
}

void AddOpenBook(const WallSpot& spot, std::vector<Face>& faces, Color cover) {
  for (const float hand : {-1.0f, 1.0f}) {
    const auto page = [&](float drop, float grow) {
      return std::vector<Vector3>{
          spot.At(0.0f, 0.015f + drop, -0.1f - grow),
          spot.At(hand * (0.15f + grow), 0.03f + drop, -0.1f - grow),
          spot.At(hand * (0.15f + grow), 0.03f + drop, 0.1f + grow),
          spot.At(0.0f, 0.015f + drop, 0.1f + grow)};
    };
    AddSolid(faces, page(-0.012f, 0.012f), page(0.0f, 0.012f), cover, cover);
    AddSolid(faces, page(0.0f, 0.0f), page(0.014f, 0.0f), kPaper, kPaper);
  }
}

void AddBottle(const WallSpot& spot, std::vector<Face>& faces, float tall) {
  const float radius = tall * (0.2f + 0.14f * spot.Dice(0, 21));
  const float neck = 0.5f + 0.2f * spot.Dice(0, 22);
  const Color glass = Pick(kGlass, spot.Dice(0, 23));
  spot.Turned(faces,
              {{0.8f * radius, 0.0f},
               {radius, 0.3f * neck * tall},
               {0.9f * radius, 0.75f * neck * tall},
               {0.32f * radius, neck * tall},
               {0.32f * radius, 0.88f * tall}},
              7, glass, glass);
  spot.Turned(faces, {{0.4f * radius, 0.88f * tall}, {0.36f * radius, tall}}, 6,
              kLeather, kLeather);
}

void AddLoaf(const WallSpot& spot, std::vector<Face>& faces, float radius) {
  const Color crust = Shade(kCrust, 0.85f + 0.3f * spot.Dice(0, 31));
  spot.Turned(faces,
              {{0.78f * radius, 0.0f},
               {radius, 0.3f * radius},
               {0.8f * radius, 0.66f * radius},
               {0.4f * radius, 0.84f * radius}},
              8, crust, Shade(crust, 1.15f));
}

void AddBoots(const WallSpot& spot, std::vector<Face>& faces) {
  const Color own = Shade(kLeather, 0.75f + 0.6f * spot.Dice(0, 41));
  const float tall = 0.2f + 0.08f * spot.Dice(0, 42);
  for (const float hand : {-1.0f, 1.0f}) {
    const float x = 0.065f * hand;
    const float toe = 0.02f * spot.Dice(hand > 0.0f ? 1 : 2, 43);
    spot.Box(faces, {x - 0.045f, 0.0f, 0.0f}, {x + 0.045f, 0.02f, 0.25f + toe},
             Shade(own, 0.6f));
    spot.Box(faces, {x - 0.043f, 0.02f, 0.01f},
             {x + 0.043f, 0.095f, 0.24f + toe}, own);
    spot.Box(faces, {x - 0.045f, 0.095f, 0.005f}, {x + 0.045f, tall, 0.115f},
             own);
    spot.Box(faces, {x - 0.052f, tall - 0.04f, 0.0f},
             {x + 0.052f, tall + 0.01f, 0.122f}, Shade(own, 1.3f));
  }
}

void AddMug(const WallSpot& spot, std::vector<Face>& faces) {
  const Color clay = Pick(kClay, spot.Dice(0, 51));
  spot.Turned(faces, {{0.042f, 0.0f}, {0.05f, 0.05f}, {0.046f, 0.12f}}, 7, clay,
              Shade(clay, 0.5f));
  spot.Box(faces, {0.045f, 0.035f, -0.01f}, {0.085f, 0.09f, 0.01f},
           Shade(clay, 0.9f));
}

void AddCrockery(const WallSpot& spot, std::vector<Face>& faces) {
  const float dice = spot.Dice(0, 52);
  const Color clay = Pick(kClay, spot.Dice(0, 53));
  if (dice < 0.3f) {
    AddMug(spot, faces);
  } else if (dice < 0.55f) {
    const int plates = 3 + static_cast<int>(4.0f * spot.Dice(0, 54));
    for (int k = 0; k < plates; ++k) {
      const float y = 0.018f * static_cast<float>(k);
      spot.Turned(faces, {{0.05f, y}, {0.105f, y + 0.022f}}, 9,
                  Shade(clay, k % 2 == 0 ? 1.0f : 0.88f), Shade(clay, 1.1f));
    }
  } else {
    const float tall = 0.16f + 0.1f * spot.Dice(0, 55);
    spot.Turned(faces,
                {{0.06f, 0.0f},
                 {0.088f, 0.35f * tall},
                 {0.08f, 0.75f * tall},
                 {0.055f, 0.86f * tall}},
                8, clay, clay);
    spot.Turned(faces, {{0.065f, 0.86f * tall}, {0.06f, tall}}, 8,
                Shade(clay, 0.7f), Shade(clay, 0.78f));
  }
}

void AddFish(const WallSpot& spot, std::vector<Face>& faces, float half) {
  const Color own = Shade(kScales, 0.85f + 0.3f * spot.Dice(0, 61));
  const float high = 0.17f * half;
  constexpr std::array<float, 5> kBody = {0.12f, 0.26f, 0.32f, 0.26f, 0.08f};
  std::array<float, 5> radii = kBody;
  for (float& radius : radii) {
    radius *= half;
  }
  AddTurned(faces, spot.At(-0.65f * half, high, 0.0f),
            spot.At(half, high, 0.0f), std::span<const float>(radii), 7,
            {0.0f, 1.0f, 0.0f}, 0.55f, own);
  const auto fin = [&](float y) {
    return std::vector<Vector3>{
        spot.At(-0.62f * half, y, 0.0f), spot.At(-half, y, -0.26f * half),
        spot.At(-0.9f * half, y, 0.0f), spot.At(-half, y, 0.26f * half)};
  };
  AddSolid(faces, fin(high - 0.008f), fin(high + 0.008f), Shade(own, 0.8f),
           Shade(own, 0.8f));
}

void AddCandle(const WallSpot& spot, std::vector<Face>& faces) {
  const float tall = 0.1f + 0.08f * spot.Dice(0, 71);
  spot.Turned(faces, {{0.05f, 0.0f}, {0.062f, 0.018f}}, 8, kHoop, kHoop);
  spot.Turned(faces, {{0.02f, 0.018f}, {0.018f, tall}}, 6, kWax, kWax);
}

void AddPotPlant(const WallSpot& spot, std::vector<Face>& faces, float radius,
                 float tall) {
  const float pot = std::min(0.36f * tall, 1.5f * radius);
  const Color clay = Pick(kClay, spot.Dice(0, 91));
  spot.Turned(faces,
              {{0.62f * radius, 0.0f},
               {0.86f * radius, 0.82f * pot},
               {0.96f * radius, 0.84f * pot},
               {0.94f * radius, pot}},
              9, clay, kSoil);
  constexpr int kLeaves = 13;
  const Color green = Pick(kLeafGreens, spot.Dice(0, 92));
  for (int k = 0; k < kLeaves; ++k) {
    // Inner leaves stand and outer ones bow over the rim.
    const float out = static_cast<float>(k) / kLeaves;
    const float turn = 2.4f * static_cast<float>(k) + spot.Dice(k, 93);
    const float reach = radius * (0.35f + 1.05f * out);
    const float rise = (tall - pot) * (1.0f - 0.45f * out) *
                       (0.85f + 0.15f * spot.Dice(k, 94));
    const Vector2 way = {std::cos(turn), std::sin(turn)};
    const float wide = 0.05f + 0.035f * spot.Dice(k, 95);
    const auto at = [&](float along, float up, float aside) {
      return spot.At(along * reach * way.x - aside * wide * way.y,
                     pot + up * rise,
                     along * reach * way.y + aside * wide * way.x);
    };
    const Color own = Shade(green, 0.8f + 0.45f * spot.Dice(k, 96));
    const Vector3 root = at(0.12f, -0.05f, 0.0f);
    const Vector3 left = at(0.55f, 0.75f, -1.0f);
    const Vector3 right = at(0.55f, 0.75f, 1.0f);
    const Vector3 rib = at(0.62f, 0.7f, 0.0f);
    const Vector3 tip = at(1.1f, 0.95f - 0.2f * out, 0.0f);
    // Both sides, folded along the rib.
    const std::array<std::array<Vector3, 3>, 4> halves = {{{root, left, rib},
                                                           {root, rib, right},
                                                           {left, tip, rib},
                                                           {rib, tip, right}}};
    for (std::size_t half = 0; half < halves.size(); ++half) {
      const auto& [a, b, c] = halves.at(half);
      const Color lit = Shade(own, half % 2 == 0 ? 1.0f : 0.82f);
      faces.push_back({.a = a, .b = b, .c = c, .color = lit});
      faces.push_back({.a = a, .b = c, .c = b, .color = Shade(lit, 0.8f)});
    }
  }
}

void AddLogs(const WallSpot& spot, std::vector<Face>& faces, float half,
             float deep, float high) {
  constexpr float kRadius = 0.065f;
  const float each = 2.05f * kRadius;
  const int rows = std::max(1, static_cast<int>(high / (0.9f * each)));
  for (int row = 0; row < rows; ++row) {
    const float shift = row % 2 == 0 ? 0.0f : 0.5f * each;
    const float y = kRadius + 0.9f * each * static_cast<float>(row);
    const int logs =
        1 + static_cast<int>((2.0f * (half - kRadius) - shift) / each);
    for (int k = 0; k < logs; ++k) {
      const float x = -half + kRadius + shift + each * static_cast<float>(k);
      const int index = 16 * row + k;
      const float radius = kRadius * (0.8f + 0.2f * spot.Dice(index, 97));
      const float from = 0.02f + 0.04f * spot.Dice(index, 98);
      const float to = deep - 0.05f * spot.Dice(index, 99);
      const std::array<float, 2> radii = {radius, 0.96f * radius};
      const Color bark = Shade(kLogBark, 0.8f + 0.4f * spot.Dice(index, 100));
      AddTurned(faces, spot.At(x, y, from), spot.At(x, y, to), radii, 6,
                {0.0f, 1.0f, 0.0f}, 1.0f, bark);
      const std::array<float, 2> cut = {0.86f * radius, 0.84f * radius};
      AddTurned(faces, spot.At(x, y, to), spot.At(x, y, to + 0.006f), cut, 6,
                {0.0f, 1.0f, 0.0f}, 1.0f,
                Shade(kSplit, 0.85f + 0.3f * spot.Dice(index, 101)));
    }
  }
}

}  // namespace nanommo
