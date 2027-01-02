#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/castle/parts.h"

namespace nanommo {

namespace {

// Rows of corners, as many in each.
struct Sheet {
  struct Spot {
    Vector3 at{};
    // Of the stone's color, for the shade in a fold.
    float shade = 1.0f;
  };

  int columns = 0;
  // Whether the last column joins the first one.
  bool closed = false;
  std::vector<Spot> spots;

  int rows() const { return static_cast<int>(spots.size()) / columns; }
  const Spot& Of(int row, int column) const {
    return spots[row * columns + column];
  }
};

// Smooth, and seen from the side that the normals leave by.
void AddSheet(Masonry& masonry, const Sheet& sheet, const Skin& skin,
              bool inward = false) {
  const int rows = sheet.rows();
  const auto wrap = [&](int column) {
    return sheet.closed ? (column + sheet.columns) % sheet.columns
                        : std::clamp(column, 0, sheet.columns - 1);
  };
  const auto normal = [&](int row, int column) {
    const Vector3 up =
        Vector3Subtract(sheet.Of(std::min(row + 1, rows - 1), column).at,
                        sheet.Of(std::max(row - 1, 0), column).at);
    const Vector3 along = Vector3Subtract(sheet.Of(row, wrap(column + 1)).at,
                                          sheet.Of(row, wrap(column - 1)).at);
    return Vector3CrossProduct(along, up);
  };
  // The middle of a row that has shrunk to a point has none.
  std::vector<Masonry::Corner> corners(sheet.spots.size());
  for (int row = 0; row < rows; ++row) {
    for (int column = 0; column < sheet.columns; ++column) {
      Vector3 out = normal(row, column);
      if (Vector3Length(out) < 1e-9f) {
        out = normal(row > 0 ? row - 1 : row + 1, column);
      }
      if (Vector3Length(out) < 1e-9f) {
        out = {0.0f, 1.0f, 0.0f};
      }
      out = Vector3Normalize(inward ? Vector3Negate(out) : out);
      const Sheet::Spot& spot = sheet.Of(row, column);
      corners[row * sheet.columns + column] = {
          spot.at, out, {}, Shade(skin.tint, spot.shade)};
    }
  }
  const auto of = [&](int row, int column) {
    return corners[row * sheet.columns + wrap(column)];
  };
  for (int row = 0; row + 1 < rows; ++row) {
    const int last = sheet.closed ? sheet.columns : sheet.columns - 1;
    for (int k = 0; k < last; ++k) {
      masonry.Add(of(row, k), of(row, k + 1), of(row + 1, k + 1),
                  of(row + 1, k), skin.stuff);
    }
  }
}

// From 1 on a fold's back to -1 between two, which is narrower.
float Fold(float turn) {
  const float wave = std::cos(turn);
  return wave > 0.0f ? std::sqrt(wave) : -std::pow(-wave, 0.7f);
}

// A keeper of the castle in a hood and a cloak, who rests both hands on a sword
// or holds a candle. In shares of `size`, with y up from the feet and z ahead.
//
//        _
//       /^\      hood, open to the front and empty
//      (   )
//     /|\_/|\    mantle
//    / | o | \   hands
//   /  | | |  \  robe in folds, under a cloak that is open in front
//  /___|_|_|___\ .
//
class Keeper {
 public:
  Keeper(Works& works, const Quarry& quarry, Vector3 foot, float yaw,
         float size)
      : fine_(works.fine),
        main_(works.main),
        quarry_(quarry),
        stone_(quarry.plain),
        foot_(foot),
        right_{std::cos(yaw), 0.0f, -std::sin(yaw)},
        ahead_{std::sin(yaw), 0.0f, std::cos(yaw)},
        size_(size) {}

  Vector3 At(float x, float y, float z) const {
    return Vector3Add(
        foot_, Vector3Scale(Vector3Add(Vector3Add(Vector3Scale(right_, x),
                                                  {0.0f, y, 0.0f}),
                                       Vector3Scale(ahead_, z)),
                            size_));
  }

  // Corners round a part, with fewer on the small ones in the rooms.
  int Fine(int corners) const {
    constexpr float kSmall = 0.95f;
    return size_ < kSmall ? 5 * corners / 8 : corners;
  }

  void Build(bool armed) {
    AddCore();
    AddRobe();
    AddCloak();
    AddMantle();
    AddHood();
    AddSleeves();
    AddHands();
    if (armed) {
      AddSword();
    } else {
      AddDish();
    }
  }

 private:
  struct Belt {
    float y;
    float x;
    float z;
    float ahead;
    float folds;
  };

  // Between the rows of a table from the foot up.
  static Belt Between(const std::vector<Belt>& belts, float y) {
    std::size_t k = 0;
    while (k + 2 < belts.size() && belts[k + 1].y < y) {
      ++k;
    }
    const Belt& a = belts[k];
    const Belt& b = belts[k + 1];
    float t = std::clamp((y - a.y) / (b.y - a.y), 0.0f, 1.0f);
    t = t * t * (3.0f - 2.0f * t);
    return {y, std::lerp(a.x, b.x, t), std::lerp(a.z, b.z, t),
            std::lerp(a.ahead, b.ahead, t), std::lerp(a.folds, b.folds, t)};
  }

  // What is seen of it from afar, inside of the rest.
  void AddCore() {
    const auto ring = [&](float y, float z, float across, float deep) {
      return Ring{At(0.0f, y, z), across * size_, deep * size_};
    };
    AddLoft(main_,
            std::vector<Ring>{ring(0.0f, -0.02f, 0.41f, 0.34f),
                              ring(0.6f, -0.02f, 0.32f, 0.26f),
                              ring(1.2f, -0.01f, 0.28f, 0.2f),
                              ring(1.6f, -0.01f, 0.32f, 0.17f),
                              ring(1.8f, -0.01f, 0.15f, 0.12f)},
            10, stone_);
  }

  void AddRobe() {
    const std::vector<Belt> belts = {{0.0f, 0.4f, 0.35f, 0.02f, 0.04f},
                                     {0.1f, 0.37f, 0.32f, 0.02f, 0.036f},
                                     {0.6f, 0.29f, 0.25f, 0.02f, 0.028f},
                                     {1.12f, 0.24f, 0.19f, 0.02f, 0.014f},
                                     {1.2f, 0.24f, 0.185f, 0.02f, 0.004f},
                                     {1.62f, 0.31f, 0.2f, 0.0f, 0.004f},
                                     {1.8f, 0.14f, 0.13f, 0.0f, 0.0f}};
    constexpr int kFolds = 13;
    Sheet robe{.columns = Fine(8) * kFolds, .closed = true};
    for (const float y : {0.0f, 0.05f, 0.2f, 0.4f, 0.65f, 0.9f, 1.1f, 1.2f,
                          1.35f, 1.5f, 1.62f, 1.72f, 1.8f}) {
      const Belt belt = Between(belts, y);
      for (int k = 0; k < robe.columns; ++k) {
        const float turn = 2.0f * PI * static_cast<float>(k) /
                           static_cast<float>(robe.columns);
        const float fold = Fold(kFolds * turn + 0.5f * std::sin(2.0f * y));
        const float out = belt.folds * fold;
        robe.spots.push_back(
            {At((belt.x + out) * std::sin(turn), y,
                belt.ahead + (belt.z + out) * std::cos(turn)),
             1.0f - std::min(9.0f * belt.folds, 0.3f) * (0.5f - 0.5f * fold)});
      }
    }
    AddSheet(fine_, robe, stone_);
    // A cord round the waist, with the ends hanging.
    AddTube({{0.246f, 1.17f, 0.02f, 0.02f}}, 0.195f);
    for (const float x : {-0.035f, 0.03f}) {
      AddBeam(fine_, At(x, 1.17f, 0.225f), At(1.5f * x, 0.72f, 0.27f),
              0.012f * size_, 0.012f * size_, stone_);
      AddKnob(At(1.5f * x, 0.7f, 0.27f), 0.024f, stone_);
    }
  }

  struct Loop {
    float x;
    float y;
    float z;
    float thick;
  };

  // A cord in a loop round the body.
  void AddTube(const std::vector<Loop>& loops, float deep) {
    for (const Loop& loop : loops) {
      constexpr int kRound = 28;
      constexpr int kSides = 6;
      Sheet cord{.columns = kRound, .closed = true};
      for (int side = 0; side <= kSides; ++side) {
        const float over =
            -2.0f * PI * static_cast<float>(side) / static_cast<float>(kSides);
        for (int k = 0; k < kRound; ++k) {
          const float turn = 2.0f * PI * static_cast<float>(k) / kRound;
          const float out = loop.thick * std::cos(over);
          cord.spots.push_back({At((loop.x + out) * std::sin(turn),
                                   loop.y - loop.thick * std::sin(over),
                                   loop.z + (deep + out) * std::cos(turn))});
        }
      }
      AddSheet(fine_, cord, stone_);
    }
  }

  void AddKnob(Vector3 at, float radius, const Skin& skin) {
    const float r = radius * size_;
    AddLathe(fine_, {at.x, at.y - r, at.z},
             std::vector<Vector2>{{0.0f, 0.0f},
                                  {0.7f * r, 0.3f * r},
                                  {r, r},
                                  {0.7f * r, 1.7f * r},
                                  {0.0f, 2.0f * r}},
             10, true, skin);
  }

  // From the shoulders to the ground, round the back.
  void AddCloak() {
    const std::vector<Belt> belts = {{0.02f, 0.53f, 0.47f, -0.05f, 0.045f},
                                     {0.5f, 0.45f, 0.38f, -0.04f, 0.04f},
                                     {1.1f, 0.4f, 0.29f, -0.03f, 0.026f},
                                     {1.5f, 0.4f, 0.24f, -0.02f, 0.012f},
                                     {1.72f, 0.3f, 0.19f, -0.02f, 0.0f}};
    constexpr int kFolds = 9;
    const int across = Fine(8) * kFolds;
    constexpr float kThick = 0.028f;
    Sheet outer{.columns = across + 1};
    Sheet inner{.columns = across + 1};
    for (const float y :
         {0.02f, 0.08f, 0.25f, 0.5f, 0.8f, 1.1f, 1.3f, 1.5f, 1.62f, 1.72f}) {
      const Belt belt = Between(belts, y);
      // Closed at the neck, and open by a third of a turn at the ground.
      const float open = std::lerp(0.98f, 0.5f, y / 1.72f);
      for (int k = 0; k <= across; ++k) {
        const float share = static_cast<float>(k) / static_cast<float>(across);
        const float turn = std::lerp(open, 2.0f * PI - open, share);
        const float fold = Fold(2.0f * PI * kFolds * share);
        const auto spot = [&](float in) {
          const float out = belt.folds * fold - in;
          return Sheet::Spot{
              At((belt.x + out) * std::sin(turn), y,
                 belt.ahead + (belt.z + out) * std::cos(turn)),
              (in > 0.0f ? 0.62f : 1.0f) -
                  std::min(7.0f * belt.folds, 0.28f) * (0.5f - 0.5f * fold)};
        };
        outer.spots.push_back(spot(0.0f));
        inner.spots.push_back(spot(kThick));
      }
    }
    AddSheet(fine_, outer, stone_);
    AddSheet(fine_, inner, stone_, true);
    // The hems, in front and along the ground.
    const auto hem = [&](const Sheet::Spot& a, const Sheet::Spot& b,
                         const Sheet::Spot& c, const Sheet::Spot& d,
                         Vector3 out) {
      fine_.AddFlat(a.at, b.at, c.at, d.at, out, stone_);
    };
    for (int row = 0; row + 1 < outer.rows(); ++row) {
      for (const int column : {0, across}) {
        hem(outer.Of(row, column), outer.Of(row + 1, column),
            inner.Of(row + 1, column), inner.Of(row, column), ahead_);
      }
    }
  }

  // Over the shoulders, down to a point on the chest.
  void AddMantle() {
    constexpr int kFolds = 8;
    Sheet mantle{.columns = Fine(8) * kFolds, .closed = true};
    struct Row {
      float y;
      float x;
      float z;
      float ahead;
      float folds;
      float dips;
    };
    const std::vector<Row> rows = {{1.47f, 0.4f, 0.255f, 0.0f, 0.0f, 0.11f},
                                   {1.475f, 0.425f, 0.275f, 0.0f, 0.02f, 0.11f},
                                   {1.6f, 0.4f, 0.255f, 0.0f, 0.016f, 0.07f},
                                   {1.7f, 0.33f, 0.225f, 0.0f, 0.009f, 0.03f},
                                   {1.77f, 0.24f, 0.19f, 0.01f, 0.004f, 0.0f},
                                   {1.83f, 0.185f, 0.17f, 0.02f, 0.0f, 0.0f},
                                   {1.87f, 0.16f, 0.15f, 0.02f, 0.0f, 0.0f},
                                   // Closed under the empty hood.
                                   {1.882f, 0.1f, 0.09f, 0.02f, 0.0f, 0.0f},
                                   {1.886f, 0.0f, 0.0f, 0.02f, 0.0f, 0.0f}};
    for (const Row& row : rows) {
      for (int k = 0; k < mantle.columns; ++k) {
        const float turn = 2.0f * PI * static_cast<float>(k) /
                           static_cast<float>(mantle.columns);
        const float fold = Fold(kFolds * turn);
        const float front = std::pow(std::max(std::cos(turn), 0.0f), 6.0f);
        const float out = row.folds * fold;
        mantle.spots.push_back(
            {At((row.x + out) * std::sin(turn), row.y - row.dips * front,
                row.ahead + (row.z + out) * std::cos(turn)),
             1.0f - 9.0f * row.folds * (0.5f - 0.5f * fold)});
      }
    }
    AddSheet(fine_, mantle, stone_);
  }

  // Of an arch with a point, by the turn from the top.
  static Vector2 Rim(float turn, float wide, float tall) {
    const float x = std::sin(turn);
    const float y = std::cos(turn);
    const float peak = std::pow(std::max(y, 0.0f), 7.0f);
    return {wide * x * (1.0f - 0.16f * std::max(y, 0.0f)),
            tall * (y + 0.12f * peak)};
  }

  // Rings from the edge to the back of it. Nobody is in it.
  void AddHood() {
    struct Row {
      float ahead;
      float up;
      float wide;
      float tall;
      float shade;
    };
    const int around = Fine(40);
    const auto rings = [&](const std::vector<Row>& rows) {
      Sheet sheet{.columns = around, .closed = true};
      for (const Row& row : rows) {
        for (int k = 0; k < around; ++k) {
          const Vector2 rim = Rim(
              2.0f * PI * static_cast<float>(k) / static_cast<float>(around),
              row.wide, row.tall);
          // The top reaches further ahead than the foot.
          const float lean = 0.17f * rim.y;
          sheet.spots.push_back(
              {At(rim.x, row.up + rim.y, row.ahead + lean), row.shade});
        }
      }
      return sheet;
    };
    const Sheet outside = rings({{0.175f, 2.03f, 0.142f, 0.2f, 0.8f},
                                 {0.192f, 2.03f, 0.158f, 0.218f, 1.0f},
                                 {0.182f, 2.03f, 0.176f, 0.236f, 1.05f},
                                 {0.15f, 2.03f, 0.182f, 0.24f, 0.9f},
                                 {0.12f, 2.032f, 0.19f, 0.244f, 1.0f},
                                 {0.04f, 2.035f, 0.202f, 0.25f, 1.0f},
                                 {-0.05f, 2.03f, 0.198f, 0.242f, 1.0f},
                                 {-0.13f, 2.015f, 0.17f, 0.212f, 1.0f},
                                 {-0.19f, 1.995f, 0.118f, 0.155f, 0.97f},
                                 {-0.215f, 1.98f, 0.06f, 0.08f, 0.95f},
                                 {-0.222f, 1.975f, 0.0f, 0.0f, 0.95f}});
    // Darker toward the back, which light reaches least.
    const Sheet lining = rings({{0.175f, 2.03f, 0.142f, 0.2f, 0.78f},
                                {0.13f, 2.03f, 0.16f, 0.212f, 0.62f},
                                {0.04f, 2.032f, 0.176f, 0.226f, 0.5f},
                                {-0.05f, 2.028f, 0.174f, 0.22f, 0.41f},
                                {-0.12f, 2.015f, 0.15f, 0.194f, 0.36f},
                                {-0.17f, 1.998f, 0.1f, 0.138f, 0.34f},
                                {-0.192f, 1.985f, 0.05f, 0.07f, 0.33f},
                                {-0.198f, 1.98f, 0.0f, 0.0f, 0.33f}});
    AddSheet(main_, outside, stone_);
    AddSheet(main_, lining, stone_, true);
  }

  // Wide at the wrists, where they hang open.
  void AddSleeves() {
    const int around = Fine(24);
    for (const float side : {-1.0f, 1.0f}) {
      const std::vector<Vector3> path = {{side * 0.3f, 1.6f, -0.01f},
                                         {side * 0.37f, 1.42f, 0.04f},
                                         {side * 0.35f, 1.25f, 0.13f},
                                         {side * 0.23f, 1.2f, 0.25f},
                                         {side * 0.12f, 1.23f, 0.32f}};
      const std::vector<Vector2> round = {{0.1f, 0.1f},
                                          {0.105f, 0.11f},
                                          {0.1f, 0.125f},
                                          {0.085f, 0.13f},
                                          {0.075f, 0.13f}};
      Sheet sleeve{.columns = around, .closed = true};
      Sheet lining{.columns = around, .closed = true};
      for (std::size_t k = 0; k < path.size(); ++k) {
        const Vector3 way = Vector3Normalize(Vector3Subtract(
            path[std::min(k + 1, path.size() - 1)], path[k > 0 ? k - 1 : 0]));
        const Vector3 across =
            Vector3Normalize(Vector3CrossProduct(way, {0.0f, 1.0f, 0.001f}));
        const Vector3 over = Vector3CrossProduct(across, way);
        for (int c = 0; c < around; ++c) {
          const float turn = -side * 2.0f * PI * static_cast<float>(c) /
                             static_cast<float>(around);
          const float up = std::sin(turn);
          // The cloth hangs, in folds below the arm.
          const float hangs = up < 0.0f ? 1.25f : 0.8f;
          const float fold =
              1.0f +
              0.05f * std::cos(5.0f * turn + 1.4f * static_cast<float>(k));
          const auto spot = [&](float share) {
            return Vector3Add(
                path[k],
                Vector3Add(Vector3Scale(across, share * fold * round[k].x *
                                                    std::cos(turn)),
                           Vector3Scale(
                               over, share * fold * hangs * round[k].y * up)));
          };
          const Vector3 at = spot(1.0f);
          sleeve.spots.push_back(
              {At(at.x, at.y, at.z), up < -0.4f ? 0.86f : 1.0f});
          const Vector3 in = spot(0.82f);
          lining.spots.push_back({At(in.x, in.y, in.z), 0.42f});
        }
      }
      AddSheet(fine_, sleeve, stone_, side < 0.0f);
      AddSheet(fine_, lining, stone_, side > 0.0f);
    }
  }

  // Closed one over the other, with the fingers round what they hold.
  void AddHands() {
    const int around = Fine(24);
    const int up = Fine(12);
    for (const float side : {-1.0f, 1.0f}) {
      Sheet hand{.columns = around, .closed = true};
      const Vector3 heart{side * 0.045f, side > 0.0f ? 1.27f : 1.2f, 0.345f};
      for (int row = 0; row <= up; ++row) {
        const float v = std::lerp(
            -1.0f, 1.0f, static_cast<float>(row) / static_cast<float>(up));
        const float wide = std::sqrt(std::max(1.0f - v * v, 0.0f));
        for (int k = 0; k < around; ++k) {
          const float turn =
              2.0f * PI * static_cast<float>(k) / static_cast<float>(around);
          const float ahead = std::max(std::cos(turn), 0.0f);
          // Four fingers lie across the front.
          const float finger = std::abs(std::sin(2.0f * PI * v));
          const float out = 1.0f + 0.09f * ahead * (finger - 0.5f);
          hand.spots.push_back(
              {At(heart.x + 0.068f * wide * out * std::sin(turn),
                  heart.y + 0.052f * v,
                  heart.z + 0.054f * wide * out * std::cos(turn)),
               1.0f - 0.38f * ahead * (1.0f - finger)});
        }
      }
      AddSheet(fine_, hand, stone_);
    }
  }

  // The point stands on the plinth.
  void AddSword() {
    constexpr float kAhead = 0.36f;
    constexpr float kGuard = 1.1f;
    const auto blade = [&](float y, float wide, float thick) {
      return std::vector<Vector3>{
          At(-wide, y, kAhead), At(0.0f, y, kAhead + thick),
          At(wide, y, kAhead), At(0.0f, y, kAhead - thick)};
    };
    const std::vector<std::vector<Vector3>> rows = {
        blade(0.0f, 0.004f, 0.004f), blade(0.12f, 0.036f, 0.013f),
        blade(kGuard, 0.05f, 0.017f)};
    for (std::size_t row = 0; row + 1 < rows.size(); ++row) {
      for (std::size_t k = 0; k < 4; ++k) {
        const std::size_t next = (k + 1) % 4;
        const Vector3 out =
            Vector3Subtract(Vector3Lerp(rows[row][k], rows[row][next], 0.5f),
                            At(0.0f, row == 0 ? 0.0f : 0.12f, kAhead));
        fine_.AddFlat(rows[row][k], rows[row][next], rows[row + 1][next],
                      rows[row + 1][k], out, stone_);
      }
    }
    for (const float side : {-1.0f, 1.0f}) {
      AddBeam(fine_, At(0.0f, kGuard, kAhead),
              At(side * 0.2f, kGuard + 0.035f, kAhead), 0.022f * size_,
              0.026f * size_, stone_);
      AddKnob(At(side * 0.215f, kGuard + 0.038f, kAhead), 0.034f, quarry_.gold);
    }
    AddBeam(fine_, At(0.0f, kGuard, kAhead), At(0.0f, 1.36f, kAhead),
            0.02f * size_, 0.02f * size_, stone_);
    AddKnob(At(0.0f, 1.38f, kAhead), 0.042f, quarry_.gold);
  }

  // A candle that burns, whose light reaches into the hood.
  void AddDish() {
    const auto turned = [&](float y, std::vector<Vector2> profile,
                            const Skin& skin) {
      for (Vector2& point : profile) {
        point = Vector2Scale(point, size_);
      }
      AddLathe(fine_, At(0.0f, y, 0.36f), profile, 14, true, skin);
    };
    turned(1.29f,
           {{0.02f, 0.0f},
            {0.05f, 0.02f},
            {0.11f, 0.05f},
            {0.115f, 0.065f},
            {0.1f, 0.06f},
            {0.0f, 0.045f}},
           quarry_.gold);
    Skin wax = quarry_.plain;
    wax.tint = {226, 212, 180, 255};
    turned(1.33f,
           {{0.036f, 0.0f}, {0.034f, 0.15f}, {0.026f, 0.165f}, {0.0f, 0.155f}},
           wax);
  }

  Masonry& fine_;
  Masonry& main_;
  const Quarry& quarry_;
  Skin stone_;
  Vector3 foot_;
  Vector3 right_;
  Vector3 ahead_;
  float size_;
};

}  // namespace

void AddStatue(Works& works, const Quarry& quarry, const CastleFitting& fitting,
               Vector3 foot, float yaw, std::vector<Lamp>& lamps,
               uint32_t seed) {
  const float half = fitting.width / 2.0f;
  const float deep = fitting.depth / 2.0f;
  float up = 0.0f;
  // Steps and moldings from the ground, each as a height and what it is drawn
  // in by.
  const auto step = [&](float tall, float in, Masonry& masonry) {
    AddBox(masonry, {foot.x, foot.y + up + tall / 2.0f, foot.z},
           {half - in, tall / 2.0f, deep - in}, yaw, quarry.trim);
    up += tall;
  };
  step(0.14f, 0.0f, works.main);
  step(0.08f, 0.05f, works.main);
  step(0.46f, 0.11f, works.main);
  step(0.05f, 0.07f, works.main);
  step(0.09f, 0.02f, works.main);
  step(0.04f, 0.09f, works.main);
  const Vector3 ahead{std::sin(yaw), 0.0f, std::cos(yaw)};
  AddBox(works.fine,
         Vector3Add({foot.x, foot.y + 0.45f, foot.z},
                    Vector3Scale(ahead, deep - 0.1f)),
         {0.5f * half, 0.1f, 0.02f}, yaw, quarry.gold);

  constexpr float kTall = 2.28f;
  const float size = (fitting.height - up) / kTall;
  Keeper keeper(works, quarry, {foot.x, foot.y + up, foot.z}, yaw, size);
  const bool armed = seed % 2 == 0;
  keeper.Build(armed);
  if (!armed) {
    AddFlame(works, quarry, keeper.At(0.0f, 1.49f, 0.36f), 0.17f * size,
             0.075f * size);
    lamps.push_back(
        {.at = keeper.At(0.0f, 1.62f, 0.62f), .reach = 4.5f, .power = 0.7f});
  }
}

}  // namespace nanommo
