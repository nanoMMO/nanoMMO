#include "client/scenery/joinery.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

constexpr Color kBrass = {188, 146, 72, 255};
constexpr Color kLinen = {214, 200, 172, 255};
constexpr Color kPaper = {226, 212, 178, 255};
constexpr Color kInk = {38, 40, 58, 255};

// A piece that is lower than this stands under a window.
constexpr float kTall = 1.3f;

std::vector<Vector3> Level(const WallSpot& spot, Vector2 low, Vector2 high,
                           float y) {
  return {spot.At(low.x, y, low.y), spot.At(high.x, y, low.y),
          spot.At(high.x, y, high.y), spot.At(low.x, y, high.y)};
}

// Five petals round a heart, on a face toward the room.
void AddPosy(const WallSpot& spot, std::vector<Face>& faces, Vector3 at,
             float radius, Color petals) {
  const Vector3 out = Vector3Subtract(spot.At(at.x, at.y, at.z + 1.0f),
                                      spot.At(at.x, at.y, at.z));
  constexpr int kPetals = 5;
  for (int k = 0; k < kPetals; ++k) {
    const Vector2 way = Vector2Rotate(
        {0.0f, radius}, 2.0f * PI * static_cast<float>(k) / kPetals);
    const Vector2 side = {-0.42f * way.y, 0.42f * way.x};
    const auto on = [&](float along, float aside) {
      return spot.At(at.x + along * way.x + aside * side.x,
                     at.y + along * way.y + aside * side.y, at.z);
    };
    AddPanel(faces, on(0.15f, 0.0f), on(0.65f, 1.0f), on(1.0f, 0.0f),
             on(0.65f, -1.0f), out, petals);
  }
  AddKnob(faces, spot.At(at.x, at.y, at.z), 0.22f * radius, kBrass);
}

// A door that is closed, with a raised and painted panel or two.
void AddLeaf(const WallSpot& spot, std::vector<Face>& faces, Vector2 low,
             Vector2 high, float front, Color wood, Color paint) {
  constexpr float kStile = 0.05f;
  spot.Box(faces, {low.x, low.y, front - 0.02f},
           {high.x, high.y, front + 0.012f}, wood);
  const bool split = high.y - low.y > 0.9f;
  const float middle = low.y + 0.42f * (high.y - low.y);
  const auto panel = [&](float from, float to) {
    spot.Box(faces, {low.x + kStile, from + kStile, front},
             {high.x - kStile, to - kStile, front + 0.022f}, paint);
  };
  if (split) {
    panel(low.y, middle + kStile / 2.0f);
    panel(middle - kStile / 2.0f, high.y);
  } else {
    panel(low.y, high.y);
  }
  const float from = split ? middle : low.y;
  const float room = std::min(high.x - low.x, high.y - from) / 2.0f - kStile;
  AddPosy(spot, faces,
          {(low.x + high.x) / 2.0f, (from + high.y) / 2.0f, front + 0.025f},
          0.72f * room, Shade(ColorLerp(paint, kLinen, 0.6f), 1.05f));
}

// Leaves side by side from one end of a piece to the other.
void AddLeaves(const WallSpot& spot, std::vector<Face>& faces, float half,
               float low, float high, float front, Color wood, Color paint) {
  constexpr float kGap = 0.008f;
  for (const float hand : {-1.0f, 1.0f}) {
    const float in = hand * kGap;
    const float out = hand * half;
    AddLeaf(spot, faces, {std::min(in, out), low}, {std::max(in, out), high},
            front, wood, paint);
    AddKnob(faces, spot.At(hand * 0.04f, (low + high) / 2.0f, front + 0.03f),
            0.018f, kBrass);
  }
}

void AddPlate(const WallSpot& spot, std::vector<Face>& faces, Vector3 at,
              float radius, Color color) {
  const std::array<float, 2> rim = {0.7f * radius, radius};
  const std::array<float, 2> well = {0.6f * radius, 0.5f * radius};
  const auto disc = [&](float from, float to, const std::array<float, 2>& radii,
                        Color paint) {
    AddTurned(faces, spot.At(at.x, at.y + radius, at.z + from),
              spot.At(at.x, at.y + radius, at.z + to), radii, 10,
              {0.0f, 1.0f, 0.0f}, 1.0f, paint);
  };
  disc(0.0f, 0.02f, rim, color);
  disc(0.02f, 0.025f, well, Shade(ColorLerp(color, kLinen, 0.55f), 1.05f));
}

void AddChair(const WallSpot& spot, std::vector<Face>& faces, Color wood,
              Color cloth) {
  constexpr float kSeat = 0.44f;
  constexpr float kHalf = 0.19f;
  for (const float x : {-kHalf + 0.02f, kHalf - 0.02f}) {
    AddBar(faces, spot.At(x, 0.0f, -kHalf), spot.At(x, kSeat, -kHalf + 0.03f),
           0.02f, wood);
    AddBar(faces, spot.At(x, 0.0f, kHalf + 0.03f),
           spot.At(x, 0.98f, kHalf + 0.05f), 0.022f, wood);
  }
  spot.Box(faces, {-kHalf, kSeat - 0.03f, -kHalf},
           {kHalf, kSeat, kHalf + 0.03f}, Shade(wood, 1.1f));
  spot.Box(faces, {-kHalf + 0.02f, kSeat, -kHalf + 0.02f},
           {kHalf - 0.02f, kSeat + 0.035f, kHalf - 0.01f}, cloth);
  for (const float y : {0.62f, 0.76f, 0.9f}) {
    spot.Box(faces, {-kHalf, y, kHalf + 0.025f},
             {kHalf, y + 0.06f, kHalf + 0.045f}, Shade(wood, 1.12f));
  }
}

}  // namespace

void AddQuilt(const WallSpot& spot, std::vector<Face>& faces, Vector3 low,
              Vector3 high, Color cloth) {
  constexpr float kSquare = 0.24f;
  const auto across = [](float length) {
    return std::max(2, static_cast<int>(std::lround(length / kSquare)));
  };
  const int columns = across(high.x - low.x);
  const int rows = across(high.z - low.z);
  spot.Box(faces, low, {high.x, high.y - 0.004f, high.z}, Shade(cloth, 0.85f));
  const std::array<Color, 4> patches = {cloth, Shade(cloth, 1.25f),
                                        ColorLerp(cloth, kLinen, 0.55f),
                                        ColorLerp(cloth, kBrass, 0.5f)};
  const auto corner = [&](int column, int row) {
    return spot.At(
        std::lerp(low.x, high.x,
                  static_cast<float>(column) / static_cast<float>(columns)),
        high.y,
        std::lerp(low.z, high.z,
                  static_cast<float>(row) / static_cast<float>(rows)));
  };
  for (int column = 0; column < columns; ++column) {
    for (int row = 0; row < rows; ++row) {
      const int index = 16 * column + row;
      const bool odd = (column + row) % 2 != 0;
      const std::size_t pick =
          (odd ? 2U : 0U) + (spot.Dice(index, 81) < 0.5f ? 0U : 1U);
      AddPanel(faces, corner(column, row), corner(column + 1, row),
               corner(column + 1, row + 1), corner(column, row + 1),
               {0.0f, 1.0f, 0.0f},
               Shade(patches.at(pick), 0.92f + 0.16f * spot.Dice(index, 82)));
    }
  }
}

void AddWardrobe(const WallSpot& spot, std::vector<Face>& faces,
                 const PieceSize& size, Color wood, Color paint) {
  constexpr float kFoot = 0.09f;
  constexpr float kBase = 0.1f;
  const float half = size.half;
  const float front = size.deep - 0.05f;
  const bool tall = size.high > kTall;
  const float body = size.high - (tall ? 0.16f : 0.04f);
  for (const float x : {-half + 0.06f, half - 0.06f}) {
    for (const float z : {0.06f, front - 0.04f}) {
      spot.Box(faces, {x - 0.04f, 0.0f, z - 0.04f},
               {x + 0.04f, kFoot, z + 0.04f}, Shade(wood, 0.75f));
    }
  }
  spot.Box(faces, {-half, kFoot, 0.0f}, {half, kFoot + kBase, front + 0.03f},
           Shade(wood, 1.05f));
  spot.Box(faces, {-half + 0.03f, kFoot + kBase, 0.0f},
           {half - 0.03f, body, front}, Shade(wood, 0.85f));
  AddLeaves(spot, faces, half - 0.09f, kFoot + kBase + 0.03f, body - 0.04f,
            front, Shade(wood, 1.05f), paint);
  // A cornice that spreads up to the edge.
  AddSolid(faces,
           Level(spot, {-half + 0.03f, 0.0f}, {half - 0.03f, front}, body),
           Level(spot, {-half - 0.02f, 0.0f}, {half + 0.02f, front + 0.05f},
                 size.high - 0.03f),
           Shade(wood, 1.1f), Shade(wood, 1.1f));
  spot.Box(faces, {-half - 0.03f, size.high - 0.03f, 0.0f},
           {half + 0.03f, size.high, front + 0.06f}, Shade(wood, 1.2f));
  if (tall) {
    // Folded linen on top.
    const float x = (spot.Dice(0, 83) - 0.5f) * half;
    for (int k = 0; k < 3; ++k) {
      const float y = size.high + 0.05f * static_cast<float>(k);
      const float in = 0.012f * static_cast<float>(k);
      spot.Box(faces, {x - 0.2f + in, y, 0.1f + in},
               {x + 0.2f - in, y + 0.045f, 0.38f - in},
               k == 1 ? paint : Shade(kLinen, 0.95f));
    }
  }
}

void AddDresser(const WallSpot& spot, std::vector<Face>& faces,
                const PieceSize& size, Color wood, Color paint) {
  constexpr float kTop = 0.04f;
  constexpr float kDrawers = 0.17f;
  const float half = size.half;
  const float front = size.deep - 0.04f;
  const float base = std::min(size.high, 0.88f);
  const float body = base - kTop;
  spot.Box(faces, {-half + 0.02f, 0.0f, 0.0f},
           {half - 0.02f, 0.07f, front - 0.03f}, Shade(wood, 0.7f));
  spot.Box(faces, {-half + 0.02f, 0.07f, 0.0f}, {half - 0.02f, body, front},
           Shade(wood, 0.88f));
  AddLeaves(spot, faces, half - 0.06f, 0.1f, body - kDrawers - 0.02f, front,
            Shade(wood, 1.05f), paint);
  for (const float hand : {-1.0f, 1.0f}) {
    const float in = hand * 0.015f;
    const float out = hand * (half - 0.06f);
    spot.Box(faces, {std::min(in, out), body - kDrawers, front - 0.02f},
             {std::max(in, out), body - 0.02f, front + 0.016f},
             Shade(wood, 1.08f));
    AddKnob(faces,
            spot.At((in + out) / 2.0f, body - kDrawers / 2.0f, front + 0.03f),
            0.02f, kBrass);
  }
  spot.Box(faces, {-half - 0.02f, body, 0.0f}, {half + 0.02f, base, size.deep},
           Shade(wood, 1.2f));
  for (const float x : {-0.55f, 0.1f, 0.62f}) {
    AddCrockery(spot.Beside(x * half, base, 0.62f * size.deep,
                            10 + static_cast<int>(10.0f * x)),
                faces);
  }
  if (size.high < base + 0.5f) {
    return;
  }
  // The rack, which is less deep than the cupboard.
  constexpr float kRack = 0.2f;
  constexpr float kBoard = 0.03f;
  spot.Box(faces, {-half + 0.03f, base, 0.0f},
           {half - 0.03f, size.high - 0.05f, 0.02f}, Shade(wood, 0.72f));
  for (const float hand : {-1.0f, 1.0f}) {
    const float x = hand * (half - 0.03f);
    spot.Box(faces, {x - 0.02f, base, 0.0f},
             {x + 0.02f, size.high - 0.05f, kRack}, wood);
  }
  constexpr int kBoards = 2;
  const float gap = (size.high - 0.05f - base) / (kBoards + 0.35f);
  for (int row = 0; row < kBoards; ++row) {
    const float y = base + gap * (static_cast<float>(row) + 0.5f);
    spot.Box(faces, {-half + 0.03f, y, 0.0f}, {half - 0.03f, y + kBoard, kRack},
             Shade(wood, 1.08f));
    const int plates = std::max(2, static_cast<int>(2.0f * half / 0.3f));
    const float each = (2.0f * half - 0.16f) / static_cast<float>(plates);
    for (int k = 0; k < plates; ++k) {
      const int index = 8 * row + k;
      const float dice = spot.Dice(index, 84);
      if (dice < 0.1f) {
        continue;
      }
      const float x =
          -half + 0.08f + each * (static_cast<float>(k) + 0.45f + 0.1f * dice);
      const Color glaze = spot.Dice(index, 85) < 0.4f
                              ? ColorLerp(paint, kLinen, 0.25f)
                              : Color{118, 142, 160, 255};
      if (dice > 0.82f) {
        AddMug(spot.Beside(x, y + kBoard, 0.12f, index), faces);
      } else {
        AddPlate(spot, faces, {x, y + kBoard, 0.05f},
                 std::min(0.4f * each, 0.4f * gap), glaze);
      }
    }
  }
  spot.Box(faces, {-half - 0.02f, size.high - 0.05f, 0.0f},
           {half + 0.02f, size.high, kRack + 0.05f}, Shade(wood, 1.15f));
}

void AddDesk(const WallSpot& spot, std::vector<Face>& faces,
             const PieceSize& size, Color wood, Color cloth) {
  constexpr float kTop = 0.045f;
  constexpr float kChair = 0.36f;
  const float half = size.half;
  const float edge = size.deep - kChair;
  const float body = size.high - kTop;
  for (const float hand : {-1.0f, 1.0f}) {
    const float in = hand * (half - 0.34f);
    const float out = hand * (half - 0.03f);
    const float low = std::min(in, out);
    const float high = std::max(in, out);
    spot.Box(faces, {low, 0.0f, 0.02f}, {high, body, edge - 0.04f},
             Shade(wood, 0.85f));
    constexpr int kDrawers = 3;
    const float each = (body - 0.06f) / kDrawers;
    for (int k = 0; k < kDrawers; ++k) {
      const float y = 0.05f + each * static_cast<float>(k);
      spot.Box(faces, {low + 0.025f, y, edge - 0.05f},
               {high - 0.025f, y + each - 0.025f, edge - 0.025f},
               Shade(wood, 1.06f));
      AddKnob(faces,
              spot.At((low + high) / 2.0f, y + each / 2.0f, edge - 0.015f),
              0.016f, kBrass);
    }
  }
  spot.Box(faces, {-half, body, 0.0f}, {half, size.high, edge},
           Shade(wood, 1.18f));
  const float y = size.high;
  AddOpenBook(spot.Beside(0.05f, y, 0.62f * edge, 1), faces, cloth);
  AddPile(spot.Beside(-0.72f * half, y, 0.4f * edge, 2), faces, 4);
  AddCandle(spot.Beside(0.42f * half, y, 0.28f * edge, 3), faces);
  // Loose sheets, an ink pot and a quill.
  for (int k = 0; k < 3; ++k) {
    const float x = 0.72f * half + 0.05f * static_cast<float>(k - 1);
    const float z = (0.62f + 0.06f * static_cast<float>(k)) * edge;
    const float turn = 0.5f * (spot.Dice(k, 86) - 0.5f);
    const auto on = [&](float a, float b) {
      const Vector2 at = Vector2Rotate({a, b}, turn);
      return spot.At(x + at.x, y + 0.004f * static_cast<float>(k + 1),
                     z + at.y);
    };
    AddPanel(faces, on(-0.07f, -0.1f), on(0.07f, -0.1f), on(0.07f, 0.1f),
             on(-0.07f, 0.1f), {0.0f, 1.0f, 0.0f},
             Shade(kPaper, 0.94f + 0.05f * static_cast<float>(k)));
  }
  const WallSpot pot = spot.Beside(0.6f * half, y, 0.25f * edge, 4);
  pot.Turned(faces, {{0.035f, 0.0f}, {0.04f, 0.03f}, {0.02f, 0.055f}}, 7, kInk,
             kInk);
  AddBar(faces, pot.At(0.0f, 0.03f, 0.0f), pot.At(0.07f, 0.2f, 0.02f), 0.007f,
         kLinen);
  AddChair(spot.Beside(0.1f * (spot.Dice(0, 87) - 0.5f), 0.0f, edge + 0.1f, 5),
           faces, Shade(wood, 0.95f), cloth);
}

void AddBunk(const WallSpot& spot, std::vector<Face>& faces,
             const PieceSize& size, Color wood, Color cloth) {
  const float half = size.half;
  const float deep = size.deep;
  const bool both = size.high > kTall;
  constexpr float kPost = 0.04f;
  for (const float x : {-half + kPost, half - kPost}) {
    for (const float z : {kPost, deep - kPost}) {
      spot.Box(faces, {x - kPost, 0.0f, z - kPost},
               {x + kPost, both ? size.high : 0.7f, z + kPost}, wood);
    }
  }
  const int beds = both ? 2 : 1;
  for (int bed = 0; bed < beds; ++bed) {
    const float low = 0.22f + 0.88f * static_cast<float>(bed);
    spot.Box(faces, {-half + 0.02f, low, 0.02f},
             {half - 0.02f, low + 0.14f, deep - 0.01f}, Shade(wood, 0.9f));
    spot.Box(faces, {-half + 0.06f, low + 0.14f, 0.05f},
             {half - 0.06f, low + 0.23f, deep - 0.05f}, kLinen);
    const float pillow = 0.34f;
    const Color own = bed == 0 ? cloth : ColorLerp(cloth, kBrass, 0.45f);
    AddQuilt(spot.Beside(0.0f, 0.0f, 0.0f, bed), faces,
             {-half + pillow + 0.1f, low + 0.12f, 0.04f},
             {half - 0.07f, low + 0.27f, deep - 0.03f}, own);
    AddSolid(faces,
             Level(spot, {-half + 0.1f, 0.12f},
                   {-half + pillow + 0.04f, deep - 0.12f}, low + 0.23f),
             Level(spot, {-half + 0.13f, 0.16f}, {-half + pillow, deep - 0.16f},
                   low + 0.32f),
             Shade(kLinen, 1.08f), Shade(kLinen, 1.12f));
  }
  if (!both) {
    return;
  }
  spot.Box(faces, {-half + 0.06f, 1.5f, deep - 0.05f},
           {0.35f * half, 1.56f, deep - 0.01f}, Shade(wood, 1.1f));
  for (const float x : {0.5f * half, 0.5f * half + 0.3f}) {
    AddBar(faces, spot.At(x, 0.0f, deep + 0.05f),
           spot.At(x, 1.55f, deep - 0.01f), 0.02f, Shade(wood, 1.05f));
  }
  constexpr int kRungs = 5;
  for (int k = 0; k < kRungs; ++k) {
    const float y = 0.22f + 0.27f * static_cast<float>(k);
    const float z = std::lerp(deep + 0.05f, deep - 0.01f, y / 1.55f);
    AddBar(faces, spot.At(0.5f * half, y, z), spot.At(0.5f * half + 0.3f, y, z),
           0.016f, Shade(wood, 1.15f));
  }
}

void AddCradle(const WallSpot& spot, std::vector<Face>& faces,
               const PieceSize& size, Color wood, Color cloth) {
  const float half = size.half;
  const float middle = size.deep / 2.0f;
  const float in = 0.05f;
  for (const float x : {-half + 0.1f, half - 0.1f}) {
    // Rockers, which touch the floor in their middle.
    constexpr int kSteps = 4;
    for (int k = 0; k < kSteps; ++k) {
      const auto at = [&](int stop) {
        const float share = 2.0f * static_cast<float>(stop) / kSteps - 1.0f;
        return spot.At(x, 0.025f + 0.06f * share * share,
                       middle + share * (middle - 0.01f));
      };
      AddBar(faces, at(k), at(k + 1), 0.018f, Shade(wood, 0.8f));
    }
  }
  const float rim = 0.7f * size.high;
  AddSolid(
      faces,
      Level(spot, {-half + 0.09f, 0.1f}, {half - 0.09f, size.deep - 0.1f},
            0.08f),
      Level(spot, {-half + 0.02f, in}, {half - 0.02f, size.deep - in}, rim),
      wood, Shade(kLinen, 0.8f));
  AddQuilt(spot, faces, {-0.3f * half, rim - 0.04f, 0.09f},
           {half - 0.05f, rim + 0.025f, size.deep - 0.09f}, cloth);
  // The hood over the head.
  AddSolid(faces,
           Level(spot, {-half + 0.02f, in}, {-half + 0.05f, size.deep - in},
                 rim - 0.02f),
           Level(spot, {-half - 0.02f, in + 0.04f},
                 {-half + 0.01f, size.deep - in - 0.04f}, size.high),
           Shade(wood, 1.05f), Shade(wood, 1.05f));
  AddSolid(faces,
           Level(spot, {-half - 0.03f, in + 0.02f},
                 {-0.45f * half, size.deep - in - 0.02f}, size.high),
           Level(spot, {-half - 0.01f, in + 0.08f},
                 {-0.5f * half, size.deep - in - 0.08f}, size.high + 0.05f),
           Shade(wood, 1.15f), Shade(wood, 1.15f));
}

void AddBench(const WallSpot& spot, std::vector<Face>& faces,
              const PieceSize& size, Color wood, Color cloth) {
  const float half = size.half;
  const float seat = size.high - 0.04f;
  for (const float x : {-half + 0.12f, half - 0.12f}) {
    AddSolid(
        faces,
        Level(spot, {x - 0.03f, 0.03f}, {x + 0.03f, size.deep - 0.03f}, 0.0f),
        Level(spot, {x - 0.03f, 0.07f}, {x + 0.03f, size.deep - 0.07f},
              seat - 0.04f),
        Shade(wood, 0.85f), Shade(wood, 0.85f));
  }
  spot.Box(faces, {-half + 0.1f, 0.16f, size.deep / 2.0f - 0.015f},
           {half - 0.1f, 0.22f, size.deep / 2.0f + 0.015f}, Shade(wood, 0.8f));
  spot.Box(faces, {-half, seat - 0.04f, 0.01f}, {half, seat, size.deep}, wood,
           Shade(wood, 1.15f));
  const float x = (spot.Dice(0, 88) - 0.5f) * half;
  AddSolid(
      faces,
      Level(spot, {x - 0.19f, 0.04f}, {x + 0.19f, size.deep - 0.04f}, seat),
      Level(spot, {x - 0.17f, 0.06f}, {x + 0.17f, size.deep - 0.06f},
            seat + 0.06f),
      Shade(cloth, 0.9f), cloth);
}

}  // namespace nanommo
