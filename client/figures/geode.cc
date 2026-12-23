#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/figures/billows.h"
#include "client/figures/blasts.h"
#include "client/figures/growth.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kGoldenAngle = 2.39996f;
/// Radius of the shell, as a share of the crystals' reach.
constexpr float kShell = 0.42f;
/// Height of the shell's middle over the ground, and its thickness, as shares
/// of its radius.
constexpr float kRaised = 0.68f;
constexpr float kThick = 0.3f;

/// Piece of the shell, for a radius of 1.
struct Plate {
  Vector3 middle;
  std::vector<std::array<Vector3, 3>> faces;
  /// Edges between this plate and others.
  std::vector<std::array<Vector3, 2>> rim;
};

/// A ball of 80 faces, broken into plates about evenly spread points.
const std::vector<Plate>& Plates() {
  static const auto* const kPlates = [] {
    constexpr int kCount = 15;
    constexpr float kGolden = 1.618034f;
    const std::array<Vector3, 12> corners = {
        Vector3{-1, kGolden, 0}, {1, kGolden, 0},   {-1, -kGolden, 0},
        {1, -kGolden, 0},        {0, -1, kGolden},  {0, 1, kGolden},
        {0, -1, -kGolden},       {0, 1, -kGolden},  {kGolden, 0, -1},
        {kGolden, 0, 1},         {-kGolden, 0, -1}, {-kGolden, 0, 1}};
    std::vector<std::array<Vector3, 3>> faces;
    // Three corners of an icosahedron that are next to each other.
    for (int i = 0; i < 12; ++i) {
      for (int j = i + 1; j < 12; ++j) {
        for (int k = j + 1; k < 12; ++k) {
          if (Vector3Distance(corners[i], corners[j]) > 2.1f ||
              Vector3Distance(corners[j], corners[k]) > 2.1f ||
              Vector3Distance(corners[i], corners[k]) > 2.1f) {
            continue;
          }
          const Vector3 a = Vector3Normalize(corners[i]);
          Vector3 b = Vector3Normalize(corners[j]);
          Vector3 c = Vector3Normalize(corners[k]);
          if (Vector3DotProduct(FaceNormal(a, b, c), a) < 0.0f) {
            std::swap(b, c);
          }
          const Vector3 ab = Vector3Normalize(Vector3Add(a, b));
          const Vector3 bc = Vector3Normalize(Vector3Add(b, c));
          const Vector3 ca = Vector3Normalize(Vector3Add(c, a));
          faces.insert(faces.end(),
                       {{a, ab, ca}, {ab, b, bc}, {ca, bc, c}, {ab, bc, ca}});
        }
      }
    }
    Dice dice(5);
    auto* plates = new std::vector<Plate>(kCount);
    std::vector<Vector3> middles;
    for (int i = 0; i < kCount; ++i) {
      const float y = 1.0f - 2.0f * (static_cast<float>(i) + 0.5f) / kCount;
      const float turn =
          kGoldenAngle * static_cast<float>(i) + dice.Between(-0.4f, 0.4f);
      const float flat = std::sqrt(1.0f - y * y);
      middles.push_back({flat * std::sin(turn), y, flat * std::cos(turn)});
      (*plates)[i].middle = middles.back();
    }
    // The corners go in and out a little, the same for all faces at one.
    const auto rough = [](Vector3 at) {
      const float wave = std::sin(9.7f * at.x + 1.3f) *
                         std::sin(11.1f * at.y + 0.4f) *
                         std::sin(8.9f * at.z + 2.1f);
      return Vector3Scale(at, 1.0f + 0.09f * wave);
    };
    const auto key = [](Vector3 at) {
      return std::array<int, 3>{static_cast<int>(std::lround(500.0f * at.x)),
                                static_cast<int>(std::lround(500.0f * at.y)),
                                static_cast<int>(std::lround(500.0f * at.z))};
    };
    std::map<std::array<std::array<int, 3>, 2>, std::size_t> owners;
    std::vector<std::size_t> owned;
    for (const std::array<Vector3, 3>& face : faces) {
      const Vector3 middle =
          Vector3Normalize(Vector3Add(Vector3Add(face[0], face[1]), face[2]));
      std::size_t nearest = 0;
      for (std::size_t i = 1; i < middles.size(); ++i) {
        if (Vector3Distance(middle, middles[i]) <
            Vector3Distance(middle, middles[nearest])) {
          nearest = i;
        }
      }
      owned.push_back(nearest);
      for (int i = 0; i < 3; ++i) {
        owners[{key(face[i]), key(face[(i + 1) % 3])}] = nearest;
      }
    }
    for (std::size_t f = 0; f < faces.size(); ++f) {
      Plate& plate = (*plates)[owned[f]];
      const auto& [a, b, c] = faces[f];
      plate.faces.push_back({rough(a), rough(b), rough(c)});
      for (int i = 0; i < 3; ++i) {
        const Vector3 from = faces[f][i];
        const Vector3 to = faces[f][(i + 1) % 3];
        if (owners.at({key(to), key(from)}) != owned[f]) {
          plate.rim.push_back({rough(from), rough(to)});
        }
      }
    }
    std::erase_if(*plates, [](const Plate& p) { return p.faces.empty(); });
    return plates;
  }();
  return *kPlates;
}

/// Colors of a plate from its outside to its inside. The rim shows them as the
/// bands of an agate.
struct Bands {
  Color stone;
  std::array<Color, 4> layers;
  Color inside;
};

/// `place` takes a point of the unit ball to the world.
void AddPlate(Canvas& canvas, const Plate& plate, const Matrix& place,
              const Bands& bands, float glow, float left) {
  const auto at = [&](Vector3 corner, float depth) {
    return Vector3Transform(Vector3Scale(corner, 1.0f - depth), place);
  };
  uint32_t i = 0;
  for (const auto& [a, b, c] : plate.faces) {
    // Each face has a tone, as if it were hewn.
    const float tone =
        Random(3, 0, i++, static_cast<uint32_t>(plate.faces.size()));
    canvas.pieces.Add(at(a, 0.0f), at(b, 0.0f), at(c, 0.0f),
                      ColorLerp(bands.stone, BLACK, 0.32f * tone),
                      {.left = left});
    canvas.pieces.Add(at(a, kThick), at(c, kThick), at(b, kThick), bands.inside,
                      {.glow = glow, .left = left});
  }
  constexpr std::array<float, 5> kDepths = {0.0f, 0.22f, 0.5f, 0.68f, 1.0f};
  for (const auto& [from, to] : plate.rim) {
    for (std::size_t k = 0; k < bands.layers.size(); ++k) {
      const float outer = kThick * kDepths[k];
      const float inner = kThick * kDepths[k + 1];
      const Finish how{.glow = k == 0 ? 0.0f : glow, .left = left};
      canvas.pieces.Add(at(from, outer), at(from, inner), at(to, outer),
                        bands.layers[k], how);
      canvas.pieces.Add(at(to, outer), at(from, inner), at(to, inner),
                        bands.layers[k], how);
    }
  }
}

struct Crystal {
  Vector3 root;
  Vector3 way;
  float length = 1.0f;
  float wide = 0.1f;
  float turn = 0.0f;
};

/// Six sides in flat tones, and a tip cut to one side.
void AddCrystal(const Moment& m, Canvas& canvas, const Crystal& crystal,
                const Finish& how) {
  constexpr int kSides = 6;
  const Color deep = m.Shade(0);
  const Color pale = m.Shade(1);
  const std::array<Color, kSides> tones = {pale,
                                           m.Main(),
                                           deep,
                                           m.Main(),
                                           ColorLerp(m.Main(), deep, 0.5f),
                                           ColorLerp(m.Main(), pale, 0.45f)};
  const Vector3 side = Vector3Perpendicular(crystal.way);
  const Vector3 other = Vector3CrossProduct(crystal.way, side);
  const auto ring = [&](int i, float along, float share) {
    const float turn =
        crystal.turn + 2.0f * PI * static_cast<float>(i % kSides) / kSides;
    const float wide = crystal.wide * share;
    return Vector3Add(
        Vector3Add(crystal.root,
                   Vector3Scale(crystal.way, crystal.length * along)),
        Vector3Add(Vector3Scale(side, wide * std::cos(turn)),
                   Vector3Scale(other, wide * std::sin(turn))));
  };
  const Vector3 tip = Vector3Add(
      Vector3Add(crystal.root, Vector3Scale(crystal.way, crystal.length)),
      Vector3Scale(side, 0.4f * crystal.wide));
  for (int i = 0; i < kSides; ++i) {
    const Color tone = tones[i];
    const Color root = ColorLerp(tone, deep, 0.45f);
    // The corners of the shoulder are at two heights.
    const float here = i % 2 == 0 ? 0.76f : 0.84f;
    const float there = i % 2 == 0 ? 0.84f : 0.76f;
    const Vector3 a = ring(i, 0.0f, 0.62f);
    const Vector3 b = ring(i + 1, 0.0f, 0.62f);
    const Vector3 c = ring(i, here, 1.0f);
    const Vector3 d = ring(i + 1, there, 1.0f);
    canvas.pieces.Add({a, b, c}, {root, root, tone}, how);
    canvas.pieces.Add({c, b, d}, {tone, root, tone}, how);
    canvas.pieces.Add(c, d, tip, ColorLerp(tone, pale, 0.55f), how);
  }
}

Bands BandsOf(const Moment& m, Color stone, Color inside) {
  if (m.fx.shades_size() < 5) {
    const Color dark = ColorLerp(stone, BLACK, 0.45f);
    return {stone, {dark, dark, dark, dark}, inside};
  }
  return {stone,
          {ColorLerp(stone, BLACK, 0.4f), m.Shade(3), m.Shade(4), m.Shade(3)},
          inside};
}

// Smaller about its middle, which leaves a seam between it and the next.
Matrix Gapped(const Plate& plate) {
  constexpr float kSize = 0.93f;
  const Vector3 off = Vector3Scale(plate.middle, 1.0f - kSize);
  return MatrixMultiply(MatrixScale(kSize, kSize, kSize),
                        MatrixTranslate(off.x, off.y, off.z));
}

}  // namespace

void DrawShell(const Moment& m, Canvas& canvas) {
  constexpr float kFlies = 0.15f;
  const float radius = m.fx.size();
  const float gone = m.Gone();
  // It swells by a little before it bursts, and trembles.
  const float swells = 1.0f + 0.07f * EaseIn(gone);
  const float shakes = 0.03f * radius * gone * gone;
  Vector3 middle = {m.at.x, std::max(m.at.y, Terrain::kSeaLevel), m.at.z};
  middle.y += kRaised * radius;
  middle.x += shakes * std::sin(97.0f * m.age);
  middle.z += shakes * std::sin(83.0f * m.age + 1.0f);
  const std::vector<Plate>& plates = Plates();
  const float shut = std::clamp((m.age - m.span) / 0.08f, 0.0f, 1.0f);
  const Color light = ColorLerp(m.Main(), WHITE, 0.75f * EaseIn(gone));
  for (std::size_t i = 0; i < plates.size(); ++i) {
    const Plate& plate = plates[i];
    // From the ground up. The lowest are under it.
    const float turn = std::clamp((plate.middle.y + 0.4f) / 1.4f, 0.0f, 1.0f);
    const float starts =
        (m.span - kFlies) * (0.85f * turn + 0.15f * m.Random(i, 0));
    const float u = (m.age - starts) / kFlies;
    if (u <= 0.0f) {
      continue;
    }
    const float in = EaseIn(std::min(u, 1.0f));
    // A slab stands up out of the ground beside it and slams shut.
    const Vector3 flat =
        Vector3Normalize({plate.middle.x, 0.001f, plate.middle.z});
    const Vector3 from = {1.5f * radius * flat.x, -1.25f * radius,
                          1.5f * radius * flat.z};
    const Vector3 off = Vector3Scale(from, 1.0f - in);
    const Vector3 axis = Vector3CrossProduct(kUp, flat);
    const float apart = 1.0f + 0.06f * EaseIn(gone);
    const float size = radius * swells;
    Matrix place = MatrixMultiply(Gapped(plate), MatrixScale(size, size, size));
    place = MatrixMultiply(place, MatrixRotate(axis, 1.5f * (1.0f - in)));
    place = MatrixMultiply(
        place, MatrixTranslate(
                   middle.x + off.x + plate.middle.x * size * (apart - 1.0f),
                   middle.y + off.y + plate.middle.y * size * (apart - 1.0f),
                   middle.z + off.z + plate.middle.z * size * (apart - 1.0f)));
    AddPlate(canvas, plate, place,
             BandsOf(m, m.Shade(static_cast<uint32_t>(i % 3)), light),
             shut * (0.35f + 0.65f * gone), 1.0f);
  }
  if (shut > 0.0f) {
    // What's inside shines out of the seams.
    for (const Plate& plate : plates) {
      for (const auto& [a, b, c] : plate.faces) {
        const auto at = [&](Vector3 corner) {
          return Vector3Add(middle,
                            Vector3Scale(corner, 0.9f * radius * swells));
        };
        canvas.pieces.Add(at(a), at(b), at(c), light, {.glow = 1.0f});
      }
    }
  }
}

void DrawGeode(const Moment& m, Canvas& canvas) {
  constexpr float kStar = 0.07f;
  constexpr float kShoots = 0.07f;
  // Keeps the bands pale on the side away from the sun.
  constexpr float kRimGlow = 0.25f;
  const float reach = m.fx.size();
  const float radius = kShell * reach;
  const float t = Frozen(m.age);
  const Vector3 base = {m.at.x, std::max(m.at.y, Terrain::kSeaLevel), m.at.z};
  const Vector3 middle = Vector3Add(base, {0.0f, kRaised * radius, 0.0f});
  if (m.age < kStar) {
    AddStar(m, canvas, middle,
            {.reach = 1.35f * reach,
             .spikes = 11,
             .valley = 0.24f,
             .rim = m.Shade(0),
             .middle = {0xF8, 0xF2, 0xFF, 0xFF}});
  }
  const std::vector<Plate>& plates = Plates();
  const float falls = m.Gone();
  for (std::size_t i = 0; i < plates.size(); ++i) {
    const Plate& plate = plates[i];
    const auto k = static_cast<uint32_t>(i);
    const Bands bands = BandsOf(
        m, ColorLerp(m.Shade(2), BLACK, 0.2f * m.Random(k, 0)), m.Shade(0));
    const Vector3 flat =
        Vector3Normalize({plate.middle.x, 0.001f, plate.middle.z});
    Matrix place = MatrixScale(radius, radius, radius);
    if (plate.middle.y < 0.3f) {
      // The lower half opens like a flower, about the ground under it.
      const float open = Overshoot(std::min(t / 0.12f, 1.0f)) *
                         (0.55f + 0.5f * std::max(plate.middle.y + 0.3f, 0.0f));
      const Vector3 axis = Vector3CrossProduct(kUp, flat);
      const Vector3 hinge = Vector3Scale(flat, 0.35f * radius);
      place = MatrixMultiply(
          place, MatrixTranslate(-hinge.x, (kRaised)*radius, -hinge.z));
      place = MatrixMultiply(place, MatrixRotate(axis, open));
      place = MatrixMultiply(
          place,
          MatrixTranslate(base.x + hinge.x + 0.12f * radius * flat.x, base.y,
                          base.z + hinge.z + 0.12f * radius * flat.z));
      AddPlate(canvas, plate, place, bands, kRimGlow,
               1.0f - Smooth((falls - 0.45f) / 0.55f));
      continue;
    }
    const float turn = std::atan2(flat.x, flat.z);
    const float rise = std::lerp(0.6f, 1.25f, m.Random(k, 1));
    const float speed = 7.0f + 3.0f * m.Random(k, 2);
    const Vector3 velocity{speed * std::cos(rise) * std::sin(turn),
                           speed * std::sin(rise),
                           speed * std::cos(rise) * std::cos(turn)};
    const Vector3 from =
        Vector3Add(middle, Vector3Scale(plate.middle, 0.8f * radius));
    const Flight flight = FlightOf(canvas.terrain, from, velocity, t);
    const Vector3 back = Vector3Scale(plate.middle, -0.88f * radius);
    place = MatrixMultiply(place, MatrixTranslate(back.x, back.y, back.z));
    place = MatrixMultiply(
        place, MatrixRotate(Vector3Normalize(Vector3Add(
                                Vector3CrossProduct(kUp, flat),
                                {0.0f, m.Random(k, 3) - 0.5f, 0.0f})),
                            (4.0f + 4.0f * m.Random(k, 4)) * flight.aloft));
    place = MatrixMultiply(
        place, MatrixTranslate(flight.at.x, flight.at.y + 0.15f * radius,
                               flight.at.z));
    AddPlate(canvas, plate, place, bands, kRimGlow,
             1.0f - Smooth((falls - 0.35f) / 0.5f));
  }
  const float grows = Overshoot(std::min(m.age / kShoots, 1.0f));
  const float flares = 1.0f - Smooth(t / 0.45f);
  const int count = m.Count();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float share = (static_cast<float>(k) + 0.5f) / count;
    const float up = std::lerp(0.97f, 0.1f, share);
    const float turn =
        kGoldenAngle * static_cast<float>(k) + 0.5f * m.Random(i, 10);
    const float across = std::sqrt(1.0f - up * up);
    const float large = m.Random(i, 11);
    Crystal crystal{
        .root =
            Vector3Add(base, {0.12f * reach * across * std::sin(turn), 0.05f,
                              0.12f * reach * across * std::cos(turn)}),
        .way = {across * std::sin(turn), up, across * std::cos(turn)},
        .length = reach * std::lerp(0.4f, 1.0f, large * large) *
                  std::lerp(0.86f, 1.12f, up) * grows,
        .wide = reach * std::lerp(0.045f, 0.1f, large),
        .turn = 6.3f * m.Random(i, 12)};
    // Each cracks off its root at a different time, tips over and crumbles.
    const float drops =
        std::max(falls * (m.stay) - 0.3f * m.stay * m.Random(i, 13), 0.0f);
    if (drops > 0.0f) {
      const Vector3 axis = {std::cos(turn), 0.0f, -std::sin(turn)};
      const float tips = std::min(4.5f * drops * drops, 1.45f - std::acos(up));
      crystal.way =
          Vector3RotateByAxisAngle(crystal.way, axis, std::max(tips, 0.0f));
      crystal.root.y -= 1.2f * drops * drops;
    }
    AddCrystal(m, canvas, crystal,
               {.glow = 0.75f * flares,
                .gloss = 0.5f,
                .left = 1.0f - Smooth(drops / (0.65f * m.stay))});
  }
  // Pale dust rolls out along the ground. The top of a lobe shows, low and
  // flat.
  constexpr int kDust = 24;
  for (int k = 0; k < kDust; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float turn =
        2.0f * PI * (static_cast<float>(k) + m.Random(i, 20)) / kDust;
    const float out = 1.0f - std::exp(-t / 0.12f);
    const float far =
        reach * (0.4f + (0.45f + 0.35f * m.Random(i, 24)) * out + 0.2f * t);
    const float size = reach * (0.12f + 0.12f * m.Random(i, 21)) *
                       (1.0f - std::exp(-t / 0.05f)) * (1.0f + 0.3f * t);
    Vector3 at = {base.x + far * std::sin(turn), 0.0f,
                  base.z + far * std::cos(turn)};
    at.y = canvas.terrain.HeightUnder(at.x, base.y, at.z) - 0.55f * size;
    const float posed = Posed(t, canvas.poses);
    canvas.billows.Add({.at = at,
                        .radius = size,
                        .turn = QuaternionFromAxisAngle(
                            {std::cos(turn), 0.0f, -std::sin(turn)},
                            6.3f * m.Random(i, 22) + 1.6f * posed),
                        .heat = 0.0f,
                        .left = 1.0f - Smooth((posed - 0.15f) / 0.55f),
                        .lumps = 0.4f + 0.6f * Smooth(posed / 0.3f),
                        .seed = m.Random(i, 23),
                        .core = middle,
                        .smoke = ColorLerp(m.Shade(1), m.Shade(3), 0.6f)});
  }
}

}  // namespace nanommo
