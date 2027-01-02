#include "client/figures/scroll_models.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <span>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

// Meters, of a sheet.
constexpr float kThick = 0.008f;

constexpr Color kPaperEdge{255, 240, 200, 255};
constexpr Color kPaperInside{120, 72, 34, 255};
constexpr Color kPaperAged{172, 108, 50, 255};
constexpr Color kEnamel{150, 18, 26, 255};
constexpr Color kSignInk{176, 24, 18, 255};

/// The color of a surface that faces up by `up`, from -1 to 1.
struct Tone {
  float up;
  Color color;
};

// The light is part of the colors, since a print has two tones for a whole
// roll.
Color Toned(std::span<const Tone> tones, float up) {
  for (std::size_t i = 1; i < tones.size(); ++i) {
    if (up <= tones[i].up) {
      const Tone& low = tones[i - 1];
      return ColorLerp(
          low.color, tones[i].color,
          std::clamp((up - low.up) / (tones[i].up - low.up), 0.0f, 1.0f));
    }
  }
  return tones.back().color;
}

// Polished, with a dark line where it mirrors the horizon.
Color Gold(Vector3 normal) {
  constexpr std::array<Tone, 7> kTones = {{{-1.0f, {226, 132, 30, 255}},
                                           {-0.62f, {184, 92, 16, 255}},
                                           {-0.22f, {122, 58, 12, 255}},
                                           {0.12f, {226, 142, 22, 255}},
                                           {0.5f, {255, 206, 72, 255}},
                                           {0.72f, {255, 250, 206, 255}},
                                           {1.0f, {250, 190, 60, 255}}}};
  return Toned(kTones, normal.y);
}

Color Parchment(Vector3 normal) {
  constexpr std::array<Tone, 5> kTones = {{{-1.0f, {164, 100, 48, 255}},
                                           {-0.5f, {194, 130, 66, 255}},
                                           {0.0f, {238, 192, 120, 255}},
                                           {0.5f, {255, 230, 174, 255}},
                                           {1.0f, {255, 246, 214, 255}}}};
  return Toned(kTones, normal.y);
}

Color Satin(Vector3 normal) {
  constexpr std::array<Tone, 5> kTones = {{{-1.0f, {104, 8, 20, 255}},
                                           {-0.1f, {164, 16, 28, 255}},
                                           {0.4f, {206, 28, 34, 255}},
                                           {0.7f, {250, 104, 84, 255}},
                                           {1.0f, {206, 30, 36, 255}}}};
  return Toned(kTones, normal.y);
}

Color Wax(Vector3 normal) {
  constexpr std::array<Tone, 4> kTones = {{{-1.0f, {92, 6, 14, 255}},
                                           {-0.1f, {158, 14, 22, 255}},
                                           {0.35f, {196, 26, 28, 255}},
                                           {1.0f, {255, 122, 96, 255}}}};
  return Toned(kTones, normal.y);
}

Color Enamel(Vector3 normal) {
  return ColorLerp(kEnamel, {255, 96, 60, 255},
                   0.55f * std::max(normal.y, 0.0f));
}

using Coat = Color (*)(Vector3 normal);

void AddQuad(std::vector<Face>& faces, const std::array<Vector3, 4>& corners,
             Vector3 inside, Color color) {
  AddFacing(faces, corners[0], corners[1], corners[2], inside, color);
  AddFacing(faces, corners[0], corners[2], corners[3], inside, color);
}

/// A sheet of rows and columns of points, which are in the middle of the
/// thickness.
struct Sheet {
  std::size_t rows = 0;
  std::size_t columns = 0;
  float thick = kThick;
  std::function<Vector3(std::size_t row, std::size_t column)> at;
  /// Of the piece from a row and a column to the next ones, on the side that
  /// the normal is on.
  std::function<Color(std::size_t row, std::size_t column, Vector3 normal)>
      color;
  Color edge = kPaperEdge;
};

void AddSheet(std::vector<Face>& faces, const Sheet& sheet) {
  const std::size_t rows = sheet.rows;
  const std::size_t columns = sheet.columns;
  std::vector<Vector3> middles;
  std::vector<Vector3> offs;
  middles.reserve(rows * columns);
  offs.reserve(rows * columns);
  for (std::size_t row = 0; row < rows; ++row) {
    for (std::size_t column = 0; column < columns; ++column) {
      const Vector3 down =
          Vector3Subtract(sheet.at(std::min(row + 1, rows - 1), column),
                          sheet.at(row > 0 ? row - 1 : 0, column));
      const Vector3 across =
          Vector3Subtract(sheet.at(row, std::min(column + 1, columns - 1)),
                          sheet.at(row, column > 0 ? column - 1 : 0));
      middles.push_back(sheet.at(row, column));
      offs.push_back(Vector3Normalize(Vector3CrossProduct(across, down)));
    }
  }
  const auto point = [&](std::size_t row, std::size_t column, float side) {
    const std::size_t i = row * columns + column;
    return Vector3Add(middles[i],
                      Vector3Scale(offs[i], 0.5f * side * sheet.thick));
  };
  for (std::size_t row = 0; row + 1 < rows; ++row) {
    for (std::size_t column = 0; column + 1 < columns; ++column) {
      for (const float side : {-1.0f, 1.0f}) {
        const Vector3 normal = Vector3Scale(offs[row * columns + column], side);
        AddQuad(
            faces,
            {point(row, column, side), point(row, column + 1, side),
             point(row + 1, column + 1, side), point(row + 1, column, side)},
            point(row, column, 0.0f), sheet.color(row, column, normal));
      }
    }
    for (const std::size_t end : {std::size_t{0}, columns - 1}) {
      AddQuad(faces,
              {point(row, end, 1.0f), point(row + 1, end, 1.0f),
               point(row + 1, end, -1.0f), point(row, end, -1.0f)},
              point(row, end == 0 ? 1 : end - 1, 0.0f), sheet.edge);
    }
  }
  for (const std::size_t end : {std::size_t{0}, rows - 1}) {
    for (std::size_t column = 0; column + 1 < columns; ++column) {
      AddQuad(faces,
              {point(end, column, 1.0f), point(end, column + 1, 1.0f),
               point(end, column + 1, -1.0f), point(end, column, -1.0f)},
              point(end == 0 ? 1 : end - 1, column, 0.0f), sheet.edge);
    }
  }
}

/// A ring around an axis along x. Meters.
struct Hoop {
  float x;
  float radius;
  /// From here to the next one.
  Coat coat = Gold;
};

// Through the hoops, whose x goes up. `side` -1 is the mirror image.
void AddHoops(std::vector<Face>& faces, std::span<const Hoop> hoops,
              Vector2 axis, float side = 1.0f, int sides = 20) {
  const auto at = [&](const Hoop& hoop, float turn) {
    return Vector3{side * hoop.x, axis.y + hoop.radius * std::sin(turn),
                   axis.x + hoop.radius * std::cos(turn)};
  };
  for (std::size_t i = 0; i + 1 < hoops.size(); ++i) {
    const Hoop& from = hoops[i];
    const Hoop& to = hoops[i + 1];
    const Vector2 out =
        Vector2Normalize({side * (from.radius - to.radius), to.x - from.x});
    for (int k = 0; k < sides; ++k) {
      const float step = 2.0f * PI / static_cast<float>(sides);
      const float turn = step * static_cast<float>(k);
      const std::array<Vector3, 4> corners = {
          at(from, turn), at(from, turn + step), at(to, turn + step),
          at(to, turn)};
      const Vector3 normal{out.x, out.y * std::sin(turn + 0.5f * step),
                           out.y * std::cos(turn + 0.5f * step)};
      const Vector3 middle = Vector3Lerp(corners[0], corners[2], 0.5f);
      AddQuad(faces, corners,
              Vector3Subtract(middle, Vector3Scale(normal, 0.01f)),
              from.coat(normal));
    }
  }
}

// The end of a rod, from `from` outward.
void AddFinial(std::vector<Face>& faces, Vector2 axis, float from, float rod,
               float side) {
  const std::array<Hoop, 14> hoops = {{{from - 2.6f * rod, rod},
                                       {from, rod},
                                       {from + 0.11f * rod, 1.7f * rod},
                                       {from + 0.53f * rod, 1.9f * rod},
                                       {from + 0.95f * rod, 1.7f * rod},
                                       {from + 1.11f * rod, 0.9f * rod},
                                       {from + 1.58f * rod, 0.8f * rod, Enamel},
                                       {from + 1.89f * rod, 1.2f * rod, Enamel},
                                       {from + 2.32f * rod, 1.5f * rod},
                                       {from + 2.79f * rod, 2.1f * rod},
                                       {from + 3.47f * rod, 2.2f * rod},
                                       {from + 4.21f * rod, 1.5f * rod},
                                       {from + 4.74f * rod, 0.7f * rod},
                                       {from + 5.53f * rod, 0.0f}}};
  AddHoops(faces, hoops, axis, side, 12);
}

/// A stroke of a broad pen, in the plane of the sign, with the width at each
/// point.
struct PenPoint {
  Vector2 at;
  float wide;
};

/// The place on a sheet, for a place in the plane of the sign and a height over
/// the sheet.
using Onto = std::function<Vector3(Vector2 at, float off)>;

void AddStroke(std::vector<Face>& faces, const std::vector<PenPoint>& stroke,
               const Onto& onto, Color color) {
  constexpr float kRaised = 0.012f;
  const auto side = [&](std::size_t i, float way) {
    const Vector2 from = stroke[i > 0 ? i - 1 : 0].at;
    const Vector2 to = stroke[std::min(i + 1, stroke.size() - 1)].at;
    const Vector2 along = Vector2Normalize(Vector2Subtract(to, from));
    const float half = 0.5f * way * stroke[i].wide;
    return Vector2{stroke[i].at.x - half * along.y,
                   stroke[i].at.y + half * along.x};
  };
  for (std::size_t i = 0; i + 1 < stroke.size(); ++i) {
    const std::array<Vector2, 4> outline = {side(i, 1.0f), side(i + 1, 1.0f),
                                            side(i + 1, -1.0f), side(i, -1.0f)};
    const Vector2 middle = Vector2Lerp(stroke[i].at, stroke[i + 1].at, 0.5f);
    std::array<Vector3, 4> top{};
    std::array<Vector3, 4> foot{};
    for (std::size_t k = 0; k < 4; ++k) {
      top[k] = onto(outline[k], kRaised);
      foot[k] = onto(outline[k], 0.0f);
    }
    const Vector3 inside = onto(middle, 0.0f);
    AddQuad(faces, top, inside, color);
    AddQuad(faces, {top[0], top[1], foot[1], foot[0]}, inside, color);
    AddQuad(faces, {top[2], top[3], foot[3], foot[2]}, inside, color);
  }
}

// The dot of a sign, as a pen sets it down on a corner.
std::vector<PenPoint> DotOf(float tall) {
  return {{{0.0f, 0.19f * tall}, 0.004f},
          {{0.0f, 0.095f * tall}, 0.2f * tall},
          {{0.0f, 0.0f}, 0.004f}};
}

// `tall` meters, from y = 0 up.
std::vector<std::vector<PenPoint>> Question(float tall) {
  std::vector<PenPoint> hook;
  constexpr int kSteps = 11;
  for (int i = 0; i <= kSteps; ++i) {
    const float share = static_cast<float>(i) / kSteps;
    // Clockwise from the left, over the top and in under the bow.
    const float angle = std::lerp(1.02f * PI, -0.42f * PI, share);
    hook.push_back({{tall * 0.235f * std::cos(angle),
                     tall * (0.745f + 0.215f * std::sin(angle))},
                    tall * (0.09f + 0.1f * std::sin(PI * share))});
  }
  hook.push_back({{0.0f, 0.4f * tall}, 0.13f * tall});
  hook.push_back({{0.0f, 0.27f * tall}, 0.07f * tall});
  return {hook, DotOf(tall)};
}

// Of a scroll that is rolled up. Meters. The radius of the roll, and of the
// rod.
constexpr float kRoll = 0.106f;
constexpr float kRod = 0.023f;
constexpr float kBandFrom = 0.278f;
constexpr float kBandTo = 0.374f;
// Half the width of the ribbon.
constexpr float kTied = 0.037f;

// The ribbon draws the roll together, and the ends stand open.
float Girth(float x) {
  const float far = std::abs(x);
  const float waist = std::exp(-(x * x) / (0.12f * 0.12f));
  const float open =
      std::clamp((far - kBandTo) / (kRolledHalf - kBandTo), 0.0f, 1.0f);
  return 1.0f - 0.3f * waist + 0.14f * open * open;
}

// From 0 where the ribbon and the bands hold the paper to 1 between them.
float Loose(float x) {
  const float share = std::abs(x) / kBandFrom;
  return share < 1.0f ? std::pow(std::sin(PI * share), 2.0f) : 0.0f;
}

// Darker beside what is tied around it, and brown toward the ends.
Color Worn(Color paper, float x) {
  const float far = std::abs(x);
  const float near = std::min({std::abs(far - kTied), std::abs(far - kBandFrom),
                               std::abs(far - kBandTo)});
  const float shut = 0.42f * std::exp(-near / 0.019f);
  const float aged =
      0.4f * std::clamp((far - kBandTo) / (kRolledHalf - kBandTo), 0.0f, 1.0f);
  // Patches, as old paper has them.
  const float patch = 0.1f * std::sin(23.0f * x + 1.3f) * std::sin(41.0f * x);
  return ColorLerp(paper, kPaperAged,
                   std::clamp(shut + aged + patch, 0.0f, 1.0f));
}

void AddRoll(std::vector<Face>& faces) {
  constexpr float kTurns = 2.6f;
  constexpr std::size_t kPerTurn = 16;
  constexpr auto kRows = static_cast<std::size_t>(kTurns * kPerTurn) + 1;
  constexpr std::size_t kColumns = 27;
  // Where the lip ends, in front and below the middle. 0 points to the front
  // and a quarter turn up. The sheet comes over the top.
  constexpr float kLip = -0.2f * PI;
  const auto along = [](std::size_t row) {
    return static_cast<float>(row) / static_cast<float>(kRows - 1);
  };
  const auto x_of = [](std::size_t column) {
    return kRolledHalf *
           (2.0f * static_cast<float>(column) / (kColumns - 1) - 1.0f);
  };
  // Radians that are left to the lip.
  const auto left = [&](std::size_t row) {
    return 2.0f * PI * kTurns * (1.0f - along(row));
  };
  AddSheet(faces,
           {.rows = kRows,
            .columns = kColumns,
            .at =
                [&](std::size_t row, std::size_t column) {
                  float x = x_of(column);
                  const auto down = static_cast<float>(row);
                  if (column == 0 || column == kColumns - 1) {
                    x += 0.006f * std::sin(1.9f * down + 9.0f * x) +
                         0.004f * std::sin(5.1f * down - 7.0f * x);
                  }
                  const float lifted = std::max(1.0f - left(row) / 0.9f, 0.0f);
                  const float torn = row == kRows - 1
                                         ? 0.05f * std::sin(47.0f * x) +
                                               0.04f * std::sin(83.0f * x)
                                         : 0.0f;
                  const float turn = kLip + left(row) - torn;
                  const float radius =
                      Girth(x) * std::lerp(2.2f * kRod, kRoll, along(row)) +
                      0.031f * Loose(x) * lifted * lifted;
                  return Vector3{x, kRolledMiddle + radius * std::sin(turn),
                                 radius * std::cos(turn)};
                },
            .color =
                [&](std::size_t row, std::size_t column, Vector3 normal) {
                  const float x = x_of(column);
                  const float to_lip = left(row);
                  if (to_lip > 2.0f * PI + 0.5f) {
                    return kPaperInside;
                  }
                  // The lip has a shadow on the turn under it.
                  const float under = std::max(to_lip - 2.0f * PI, 0.0f);
                  const float lip = to_lip < 0.3f ? 0.25f : 0.0f;
                  return ColorLerp(Worn(Parchment(normal), x), kPaperAged,
                                   under > 0.0f ? 0.8f : lip);
                }});
}

void AddBand(std::vector<Face>& faces, float side) {
  const auto on = [](float x, float over) {
    return kRoll * Girth(x) + 0.5f * kThick + over;
  };
  constexpr float kEdge = 0.024f;
  constexpr float kIn = kBandFrom + kEdge;
  constexpr float kOut = kBandTo - kEdge;
  const std::array<Hoop, 12> hoops = {
      {{kBandFrom, on(kBandFrom, -0.004f)},
       {kBandFrom, on(kBandFrom, 0.012f)},
       {kBandFrom + 0.3f * kEdge, on(kBandFrom, 0.02f)},
       {kBandFrom + 0.7f * kEdge, on(kBandFrom, 0.02f)},
       {kIn, on(kIn, 0.011f)},
       {kIn + 0.002f, on(kIn, 0.007f), Enamel},
       {kOut - 0.002f, on(kOut, 0.007f)},
       {kOut, on(kOut, 0.011f)},
       {kBandTo - 0.7f * kEdge, on(kBandTo, 0.02f)},
       {kBandTo - 0.3f * kEdge, on(kBandTo, 0.02f)},
       {kBandTo, on(kBandTo, 0.012f)},
       {kBandTo, on(kBandTo, -0.004f)}}};
  AddHoops(faces, hoops, {0.0f, kRolledMiddle}, side);
  // Gilt studs around the enamel.
  constexpr int kStuds = 8;
  constexpr float kMiddle = 0.5f * (kIn + kOut);
  for (int k = 0; k < kStuds; ++k) {
    const float turn = 2.0f * PI * (static_cast<float>(k)) / kStuds;
    const Vector3 out{0.0f, std::sin(turn), std::cos(turn)};
    const Vector3 along{0.0f, std::cos(turn), -std::sin(turn)};
    const Vector3 foot = Vector3Add({side * kMiddle, kRolledMiddle, 0.0f},
                                    Vector3Scale(out, on(kMiddle, 0.006f)));
    const Vector3 top = Vector3Add(foot, Vector3Scale(out, 0.014f));
    const std::array<Vector3, 4> rim = {
        Vector3Add(foot, {0.02f, 0.0f, 0.0f}),
        Vector3Add(foot, Vector3Scale(along, 0.023f)),
        Vector3Add(foot, {-0.02f, 0.0f, 0.0f}),
        Vector3Subtract(foot, Vector3Scale(along, 0.023f))};
    for (std::size_t c = 0; c < rim.size(); ++c) {
      const Vector3& from = rim.at(c);
      const Vector3& to = rim.at((c + 1) % rim.size());
      const Vector3 faced = Vector3Normalize(
          Vector3Add(out, Vector3Subtract(Vector3Lerp(from, to, 0.5f), foot)));
      AddFacing(faces, from, to, top, Vector3Subtract(foot, out), Gold(faced));
    }
  }
}

// From under the roll, in front of it by `front`, and away from the middle by
// `side`.
void AddTail(std::vector<Face>& faces, float side, float front, float tall) {
  constexpr std::size_t kRows = 8;
  constexpr std::size_t kColumns = 5;
  constexpr float kHalf = 0.03f;
  AddSheet(
      faces,
      {.rows = kRows,
       .columns = kColumns,
       .thick = 0.006f,
       .at =
           [&](std::size_t row, std::size_t column) {
             const float down = static_cast<float>(row) / (kRows - 1);
             const float across =
                 2.0f * static_cast<float>(column) / (kColumns - 1) - 1.0f;
             // Cut to two points.
             const float cut =
                 row == kRows - 1 ? 0.035f * (1.0f - std::abs(across)) : 0.0f;
             const float out =
                 0.014f + 0.06f * down + 0.018f * std::sin(5.0f * down);
             return Vector3{side * out + kHalf * (0.7f + 0.3f * down) * across,
                            kRolledMiddle - 0.6f * kRoll - tall * down + cut -
                                0.006f * side * across,
                            front * (0.5f * kRoll +
                                     0.018f * std::sin(6.5f * down + side)) +
                                0.008f * across * std::sin(4.0f * down)};
           },
       .color =
           [&](std::size_t row, std::size_t, Vector3 normal) {
             const float down = static_cast<float>(row) / (kRows - 1);
             const float fold = 0.5f + 0.5f * std::sin(6.5f * down + side);
             return ColorLerp(Satin({0.0f, 0.15f + 0.5f * normal.y, 0.0f}),
                              {92, 6, 18, 255}, 0.45f * fold);
           },
       .edge = {214, 44, 44, 255}});
}

void AddRibbon(std::vector<Face>& faces) {
  constexpr float kHalf = kTied;
  const auto on = [](float x, float over) {
    return kRoll * Girth(x) + 0.5f * kThick + over;
  };
  const std::array<Hoop, 8> hoops = {{{-kHalf, on(kHalf, -0.004f), Satin},
                                      {-kHalf, on(kHalf, 0.007f), Satin},
                                      {-0.5f * kHalf, on(0.0f, 0.011f), Satin},
                                      {-0.15f * kHalf, on(0.0f, 0.006f), Satin},
                                      {0.15f * kHalf, on(0.0f, 0.006f), Satin},
                                      {0.5f * kHalf, on(0.0f, 0.011f), Satin},
                                      {kHalf, on(kHalf, 0.007f), Satin},
                                      {kHalf, on(kHalf, -0.004f), Satin}}};
  AddHoops(faces, hoops, {0.0f, kRolledMiddle});
}

// Pressed onto the ribbon, in front for 1 and behind for -1. The rim ran a
// little, and a star is in the middle of it.
void AddSeal(std::vector<Face>& faces, float front) {
  constexpr int kSides = 18;
  constexpr float kWide = 0.072f;
  const float foot = 0.7f * kRoll + 0.006f;
  const auto at = [&](int k, float share, float high) {
    const float turn =
        2.0f * PI * static_cast<float>(k % kSides) / static_cast<float>(kSides);
    const float ran = share > 0.75f
                          ? 1.0f + 0.07f * std::sin(3.0f * turn + 0.6f) +
                                0.05f * std::sin(7.0f * turn)
                          : 1.0f;
    return Vector3{kWide * share * ran * std::cos(turn),
                   kRolledMiddle + kWide * share * ran * std::sin(turn),
                   front * (foot + high)};
  };
  // Of the seal's width, and meters over the ribbon.
  constexpr std::array<Vector2, 6> kSteps = {{{0.97f, -0.012f},
                                              {1.0f, 0.004f},
                                              {0.9f, 0.013f},
                                              {0.74f, 0.012f},
                                              {0.68f, 0.005f},
                                              {0.0f, 0.005f}}};
  const Vector3 behind{0.0f, kRolledMiddle, 0.0f};
  for (std::size_t i = 0; i + 1 < kSteps.size(); ++i) {
    const Vector2 from = kSteps.at(i);
    const Vector2 to = kSteps.at(i + 1);
    for (int k = 0; k < kSides; ++k) {
      const std::array<Vector3, 4> corners = {
          at(k, from.x, from.y), at(k + 1, from.x, from.y),
          at(k + 1, to.x, to.y), at(k, to.x, to.y)};
      const float turn = 2.0f * PI * (static_cast<float>(k) + 0.5f) /
                         static_cast<float>(kSides);
      const Vector2 out =
          Vector2Normalize({to.y - from.y, kWide * (from.x - to.x)});
      AddQuad(faces, corners, behind,
              Wax({0.0f, out.x * std::sin(turn) + 0.2f * out.y, 0.0f}));
    }
  }
  constexpr int kPoints = 5;
  const Vector3 top{0.0f, kRolledMiddle, front * (foot + 0.016f)};
  for (int k = 0; k < 2 * kPoints; ++k) {
    const auto point = [&](int n) {
      const float turn = PI * (static_cast<float>(n) / kPoints + 0.5f);
      const float share = n % 2 == 0 ? 0.58f : 0.24f;
      return Vector3{kWide * share * std::cos(turn),
                     kRolledMiddle + kWide * share * std::sin(turn),
                     front * (foot + 0.005f)};
    };
    const Vector3 from = point(k);
    const Vector3 to = point(k + 1);
    const float up = (0.5f * (from.y + to.y) - kRolledMiddle) / kWide;
    AddFacing(
        faces, from, to, top, behind,
        Wax({0.0f, 0.45f + 1.4f * up + (k % 2 == 0 ? 0.2f : -0.2f), 0.0f}));
  }
}

}  // namespace

std::vector<Face> ClosedScroll() {
  std::vector<Face> faces;
  AddRoll(faces);
  AddRibbon(faces);
  for (const float side : {-1.0f, 1.0f}) {
    AddBand(faces, side);
    AddFinial(faces, {0.0f, kRolledMiddle}, kRolledHalf + 0.004f, kRod, side);
    AddTail(faces, side, side, side > 0.0f ? 0.23f : 0.27f);
    AddSeal(faces, side);
  }
  return faces;
}

std::vector<Face> OpenScroll() {
  constexpr float kHalf = 0.195f;
  constexpr float kOuter = 0.056f;
  constexpr float kInner = 0.024f;
  constexpr float kTurns = 1.8f;
  constexpr float kTop = kScrollTall - kOuter - kThick;
  constexpr float kFoot = kOuter + kThick;
  constexpr std::size_t kWound = 28;
  constexpr std::size_t kHangs = 14;
  constexpr std::size_t kRows = 2 * kWound + kHangs - 1;
  const auto hangs = [](float share) {
    return -kOuter - 0.034f * std::sin(PI * share) +
           0.02f * std::sin(2.0f * PI * share);
  };
  // Of the way down the part that hangs, from 0 to 1.
  const auto down = [](std::size_t row) {
    return static_cast<float>(row - (kWound - 1)) / static_cast<float>(kHangs);
  };
  // Seen from the end, in z and y.
  const auto profile = [&](std::size_t row) {
    const auto wound = [&](float share, float middle, float way) {
      const float turn = PI + way * 2.0f * PI * kTurns * (1.0f - share);
      const float radius = std::lerp(kInner, kOuter, share);
      return Vector2{radius * std::cos(turn), middle + radius * std::sin(turn)};
    };
    if (row < kWound) {
      return wound(static_cast<float>(row) / (kWound - 1), kTop, -1.0f);
    }
    if (row < kWound - 1 + kHangs) {
      return Vector2{hangs(down(row)), std::lerp(kTop, kFoot, down(row))};
    }
    return wound(static_cast<float>(kRows - 1 - row) / (kWound - 1), kFoot,
                 1.0f);
  };
  constexpr float kGilt = kHalf - 0.02f;
  constexpr float kLine = kGilt - 0.016f;
  constexpr std::array<float, 8> kColumns = {
      -kHalf, -kGilt, -kLine, -0.5f * kLine, 0.5f * kLine, kLine, kGilt, kHalf};
  std::vector<Face> faces;
  AddSheet(
      faces,
      {.rows = kRows,
       .columns = kColumns.size(),
       .at =
           [&](std::size_t row, std::size_t column) {
             const Vector2 at = profile(row);
             float x = kColumns.at(column);
             // The sides of old paper are uneven.
             if (column == 0 || column == kColumns.size() - 1) {
               const auto along = static_cast<float>(row);
               x += 0.006f * std::sin(1.9f * along + 9.0f * x) +
                    0.005f * std::sin(5.1f * along - 7.0f * x);
             }
             return Vector3{x, at.y, at.x};
           },
       .color =
           [&](std::size_t row, std::size_t column, Vector3 normal) {
             if (column == 1 || column == kColumns.size() - 3) {
               return Gold({0.0f, 0.42f + 0.4f * normal.y, 0.0f});
             }
             const bool flat = row >= kWound - 1 && row < kWound - 1 + kHangs;
             const bool side = column == 0 || column == kColumns.size() - 2;
             if (!flat) {
               return ColorLerp(Parchment(normal), kPaperAged,
                                side ? 0.35f : 0.0f);
             }
             // In the shadow of the upper roll, and brown toward the lower one.
             const float share = down(row);
             const float dim = 0.62f * std::exp(-9.0f * share) +
                               0.4f * std::pow(share, 7.0f) +
                               (side ? 0.35f : 0.0f);
             return ColorLerp(Parchment({0.0f, 0.55f, 0.0f}), kPaperAged,
                              std::min(dim, 1.0f));
           }});
  for (const float middle : {kTop, kFoot}) {
    const std::array<Hoop, 2> rod = {{{-kHalf, 0.018f}, {kHalf, 0.018f}}};
    AddHoops(faces, rod, {0.0f, middle}, 1.0f, 12);
    for (const float side : {-1.0f, 1.0f}) {
      AddFinial(faces, {0.0f, middle}, kHalf + 0.004f, 0.018f, side);
    }
  }
  constexpr float kSign = 0.35f;
  for (const float side : {-1.0f, 1.0f}) {
    for (const std::vector<PenPoint>& stroke : Question(kSign)) {
      AddStroke(
          faces, stroke,
          [&](Vector2 at, float raised) {
            const float y = at.y + 0.5f * (kScrollTall - kSign);
            const float share = (kTop - y) / (kTop - kFoot);
            return Vector3{side * at.x, y,
                           hangs(share) + side * (0.5f * kThick + raised)};
          },
          kSignInk);
    }
  }
  return faces;
}

}  // namespace nanommo
