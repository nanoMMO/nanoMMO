#include "client/figures/blasts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include <raymath.h>

#include "client/figures/billows.h"
#include "client/scenery/ground.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kGoldenAngle = 2.39996f;
constexpr float kGravity = 9.8f;

// Seconds of the first frame's star, of the swelling, and of the freeze.
constexpr float kStar = 0.07f;
constexpr float kPeak = 0.17f;
constexpr float kFreeze = 0.1f;

/// Value of a curve through points in order of x.
float Through(std::initializer_list<Vector2> points, float x) {
  Vector2 last = *points.begin();
  for (const Vector2& point : points) {
    if (x < point.x) {
      return point.x > last.x
                 ? std::lerp(last.y, point.y,
                             std::max(x - last.x, 0.0f) / (point.x - last.x))
                 : point.y;
    }
    last = point;
  }
  return last.y;
}

}  // namespace

void AddStar(const Moment& m, Canvas& canvas, Vector3 at, const Star& star) {
  struct Spike {
    float turn;
    float far;
  };
  std::vector<Spike> spikes;
  for (int i = 0; i < star.spikes; ++i) {
    const auto k = static_cast<uint32_t>(i);
    const float turn = 2.0f * PI *
                       (static_cast<float>(i) + 0.7f * m.Random(k, 90)) /
                       static_cast<float>(star.spikes);
    // Longer up and to the sides than down.
    const float up = 0.86f + 0.24f * std::sin(turn);
    const float far = (i % 3 == 0 ? 0.85f : 0.55f) + 0.3f * m.Random(k, 91);
    spikes.push_back({turn, star.reach * up * far});
  }
  const auto point = [&](float turn, float far, Color color) {
    const Vector3 off =
        Vector3Add(Vector3Scale(canvas.right, far * std::cos(turn)),
                   Vector3Scale(canvas.up, far * std::sin(turn)));
    return Strokes::Corner{Vector3Add(at, off), 0.0f, 0.0f, color};
  };
  const auto fill = [&](float share, Color color, float bright) {
    canvas.strokes.Use({.style = Strokes::Style::kGlow, .bright = bright});
    const float valley = share * star.valley * star.reach;
    for (std::size_t i = 0; i < spikes.size(); ++i) {
      const Spike& spike = spikes[i];
      const Spike& next = spikes[(i + 1) % spikes.size()];
      const float gap = std::remainder(next.turn - spike.turn, 2.0f * PI);
      const auto middle = point(0.0f, 0.0f, color);
      const auto low = point(spike.turn + 0.5f * gap, valley, color);
      canvas.strokes.Add(middle, point(spike.turn, share * spike.far, color),
                         low);
      canvas.strokes.Add(middle, low,
                         point(next.turn, share * next.far, color));
    }
  };
  fill(1.0f, star.rim, 1.0f);
  fill(0.74f, star.middle, 1.9f * m.calm);
}

Vector3 ClearOf(const Canvas& canvas, Vector3 chest, Vector3 at, float radius) {
  const Vector3 toward = Vector3Normalize(Vector3Subtract(canvas.eye, chest));
  const Vector3 from = Vector3Subtract(at, chest);
  const float along = Vector3DotProduct(from, toward);
  if (along < -0.2f) {
    return at;
  }
  const Vector3 off = Vector3Subtract(from, Vector3Scale(toward, along));
  const float far = Vector3Length(off);
  const float room = radius + 0.75f;
  if (far >= room) {
    return at;
  }
  const Vector3 side =
      far > 0.1f ? Vector3Scale(off, 1.0f / far) : canvas.right;
  return Vector3Add(at, Vector3Scale(side, room - far));
}

float Frozen(float age) {
  constexpr float kCreep = 0.12f;
  if (age < kPeak) {
    return age;
  }
  if (age < kPeak + kFreeze) {
    return kPeak + kCreep * (age - kPeak);
  }
  return age - (1.0f - kCreep) * kFreeze;
}

float Posed(float seconds, float poses) {
  return poses > 0.0f ? std::floor(seconds * poses + 1e-3f) / poses : seconds;
}

void DrawFireball(const Moment& m, Canvas& canvas) {
  const float reach = m.fx.size();
  const float t = Frozen(m.age);
  const float life = m.span + m.stay;
  const Vector3 middle = m.at;
  if (m.age < kStar) {
    AddStar(m, canvas, Vector3Add(middle, {0.0f, 0.3f * reach, 0.0f}),
            {.reach = 1.3f * reach,
             .rim = {0x24, 0x08, 0x0E, 0xFF},
             .middle = {0xFF, 0xF4, 0xD6, 0xFF}});
  }
  // The pose holds what a lobe looks like, and its place moves on.
  const float posed = Posed(t, canvas.poses);
  const Vector3 chest = Vector3Add(m.feet, {0.0f, 1.0f, 0.0f});
  const Vector3 core = Vector3Add(middle, {0.0f, 0.35f * reach, 0.0f});
  const float swell = 1.0f - std::exp(-t / 0.045f);
  const Color soot = m.Main();
  const int count = m.Count();
  // Three kinds of lobes. A few large ones are the body, the small ones break
  // out of it a little later, and the low ones roll out over the ground.
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float share = (static_cast<float>(k) + 0.5f) / count;
    const bool body = share < 0.36f;
    const bool low = share > 0.78f;
    const float within = body  ? share / 0.36f
                         : low ? (share - 0.78f) / 0.22f
                               : (share - 0.36f) / 0.42f;
    const float late = body  ? 0.0f
                       : low ? 0.02f
                             : 0.03f + 0.16f * m.Random(i, 0);
    const float mine = t - late;
    if (mine <= 0.0f) {
      continue;
    }
    const float around =
        kGoldenAngle * static_cast<float>(k) + 0.7f * m.Random(i, 1);
    const float rises = low ? 0.05f : std::lerp(0.12f, 1.0f, within);
    const float flat = std::sqrt(std::max(1.0f - rises * rises, 0.0f));
    const Vector3 out{std::sin(around), 0.0f, std::cos(around)};
    const float far = reach * (body  ? 0.5f + 0.1f * m.Random(i, 2)
                               : low ? 0.68f + 0.22f * m.Random(i, 2)
                                     : 0.78f + 0.2f * m.Random(i, 2));
    const float grown = (1.0f - std::exp(-mine / 0.05f)) *
                        (1.0f + 0.12f * EaseOut(std::min(mine / 1.1f, 1.0f)));
    float radius = reach *
                   (body  ? 0.4f + 0.1f * m.Random(i, 3)
                    : low ? 0.17f + 0.1f * m.Random(i, 3)
                          : 0.2f + 0.14f * m.Random(i, 3)) *
                   grown;
    // The hot top climbs and pulls the rest up after it.
    const float climb = low ? 0.0f
                            : (0.35f + 0.8f * rises) * reach * 0.42f *
                                  Smooth((t - 0.15f) / 1.5f);
    const float gone = std::clamp(
        (t - 0.62f * life * (low ? 0.72f : 1.0f)) / (0.38f * life), 0.0f, 1.0f);
    const float drift = std::max(t - 0.4f, 0.0f);
    Vector3 at = Vector3Add(
        middle,
        Vector3Scale(out,
                     far * flat * (low ? 1.0f + 0.3f * swell : 1.0f) * grown));
    at.y += 0.12f * reach + 1.12f * far * rises * grown + climb;
    at.x += 0.45f * canvas.wind.x * drift * (0.5f + rises);
    at.z += 0.45f * canvas.wind.y * drift * (0.5f + rises);
    const float ground = canvas.terrain.HeightUnder(at.x, m.at.y, at.z);
    at.y = std::max(at.y, ground + 0.45f * radius);
    radius *= 1.0f - 0.35f * gone;
    at = ClearOf(canvas, chest, at, radius);

    const float look = std::max(posed - late, 0.0f);
    const float cools = low    ? 1.5f
                        : body ? 0.85f
                               : 1.0f + 0.5f * m.Random(i, 4);
    const float heat = Through({{0.0f, 1.1f},
                                {0.12f, 1.02f},
                                {0.3f, 0.78f},
                                {0.6f, 0.5f},
                                {0.95f, 0.26f},
                                {1.4f, 0.0f}},
                               look * cools);
    // Over the top and down the outside, as a ring of smoke turns.
    const Vector3 axis = Vector3CrossProduct(kUp, out);
    const float rolled = 1.7f * (1.0f - std::exp(-0.9f * look));
    const Quaternion first = QuaternionFromEuler(
        6.3f * m.Random(i, 5), 6.3f * m.Random(i, 6), 6.3f * m.Random(i, 7));
    canvas.billows.Add(
        {.at = at,
         .radius = radius,
         .turn =
             QuaternionMultiply(QuaternionFromAxisAngle(axis, rolled), first),
         .heat = heat,
         .left = 1.0f - Posed(gone, 0.5f * canvas.poses * life),
         .lumps = 0.35f + 0.65f * Smooth(look / 0.35f),
         .seed = m.Random(i, 8),
         .core = core,
         .lit = Through({{0.5f, 1.0f}, {1.3f, 0.35f}, {1.7f, 0.0f}}, posed),
         .smoke = low && m.fx.shades_size() > 0 ? m.Shade(0) : soot});
  }
}

Flight FlightOf(const Terrain& terrain, Vector3 from, Vector3 velocity,
                float seconds) {
  constexpr int kHops = 4;
  constexpr float kBounces = 0.34f;
  constexpr float kSlides = 0.55f;
  Flight flight{.at = from};
  for (int hop = 0; hop < kHops; ++hop) {
    // The ground where it lands is found in a few steps, from the height of
    // the start.
    float falls = 0.0f;
    float ground = terrain.HeightUnder(from.x, from.y + 0.5f, from.z);
    for (int step = 0; step < 3; ++step) {
      const float drop = std::max(from.y - ground, 0.0f);
      falls = (velocity.y +
               std::sqrt(velocity.y * velocity.y + 2.0f * kGravity * drop)) /
              kGravity;
      ground = terrain.HeightUnder(from.x + velocity.x * falls, from.y + 0.5f,
                                   from.z + velocity.z * falls);
    }
    const float then = std::min(falls, seconds);
    flight.at = {from.x + velocity.x * then,
                 from.y + velocity.y * then - 0.5f * kGravity * then * then,
                 from.z + velocity.z * then};
    flight.aloft += then;
    if (seconds <= falls) {
      flight.at.y = std::max(
          flight.at.y,
          terrain.HeightUnder(flight.at.x, flight.at.y + 0.5f, flight.at.z));
      return flight;
    }
    seconds -= falls;
    flight.at.y = ground;
    from = flight.at;
    velocity = {kSlides * velocity.x,
                kBounces * std::abs(velocity.y - kGravity * falls),
                kSlides * velocity.z};
    if (velocity.y < 0.6f) {
      break;
    }
  }
  flight.rests = true;
  return flight;
}

void DrawHurl(const Moment& m, Canvas& canvas) {
  const skills::Fx::Piece piece = m.fx.piece();
  const bool burns = piece == skills::Fx::SCRAP;
  const bool earth = piece == skills::Fx::CLOD && canvas.look.has_value();
  const float life = m.span + m.stay;
  const float tilt = m.fx.angle() * DEG2RAD;
  const int count = m.Count();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float t = m.age - 0.6f * m.span * m.Random(i, 0);
    const float mine = life * (0.65f + 0.35f * m.Random(i, 1));
    if (t <= 0.0f || t > mine) {
      continue;
    }
    const float turn = kGoldenAngle * static_cast<float>(k) + m.Random(i, 2);
    const float rise =
        Clamp(tilt + 0.75f * (m.Random(i, 3) - 0.5f), 0.12f, 0.48f * PI);
    const float reach = m.fx.size() * (0.4f + 0.6f * m.Random(i, 4));
    const float speed =
        std::sqrt(reach * kGravity / std::max(std::sin(2.0f * rise), 0.35f));
    const Vector3 velocity{speed * std::cos(rise) * std::sin(turn),
                           speed * std::sin(rise),
                           speed * std::cos(rise) * std::cos(turn)};
    const Vector3 from =
        Vector3Add(m.at, {0.4f * std::sin(turn), 0.3f, 0.4f * std::cos(turn)});
    const Flight flight = FlightOf(canvas.terrain, from, velocity, t);
    const float ending = std::clamp((mine - t) / (0.3f * mine), 0.0f, 1.0f);
    // A few large ones among many small.
    const float dice = m.Random(i, 5);
    const float size = (0.1f + 0.34f * dice * dice * dice) *
                       (0.5f + 0.5f * std::sqrt(ending)) *
                       std::min(t / 0.03f, 1.0f);
    const float spin = (7.0f + 6.0f * m.Random(i, 6)) * flight.aloft;
    const Vector3 tumble{m.Random(i, 7), m.Random(i, 8), m.Random(i, 9)};
    Vector3 at = flight.at;
    at.y += 0.35f * size;
    if (burns) {
      const float hot = std::clamp(1.0f - t / (0.8f * mine), 0.0f, 1.0f);
      const Color color = ColorLerp(m.Shade(1), m.Shade(0), hot);
      canvas.pieces.Add(
          Pieces::Shape::kFoil,
          Tumbled(at, tumble, spin, Vector3Scale({1, 1, 1.4f}, size)), color,
          color, {.glow = hot, .left = 0.4f + 0.6f * ending});
      // A tail along the way it came.
      constexpr float kTail = 0.16f;
      constexpr int kSteps = 6;
      if (hot > 0.0f && !flight.rests) {
        std::array<Vector3, kSteps + 1> tail;
        for (int j = 0; j <= kSteps; ++j) {
          const float back =
              t - kTail * (1.0f - static_cast<float>(j) / kSteps);
          tail[j] =
              FlightOf(canvas.terrain, from, velocity, std::max(back, 0.0f)).at;
          tail[j].y += 0.35f * size;
        }
        PaintLine(canvas, tail,
                  {.style = Strokes::Style::kFlame,
                   .wide = 0.9f * size,
                   .color = m.Shade(0),
                   .bright = 1.4f * m.calm,
                   .seed = m.Random(i, 10),
                   .swell = 0.8f,
                   .left = std::min(1.6f * hot, 1.0f),
                   .flow = -3.0f * t});
      }
      continue;
    }
    Color root = ColorLerp(m.Shade(i), BLACK, 0.3f * m.Random(i, 11));
    Color tip = m.Shade(i);
    if (earth) {
      root = ColorLerp(EarthOf(*canvas.look), BLACK, 0.45f);
      tip = m.Random(i, 12) < 0.4f
                ? PatchyGroundColor(canvas.terrain, *canvas.look, m.at, 1.0f)
                : EarthOf(*canvas.look);
    }
    canvas.pieces.Add(
        Pieces::Shape::kStone,
        Tumbled(at, tumble, spin, {1.1f * size, 0.8f * size, size}), root, tip,
        {.left = std::min(1.0f, 0.3f + 1.2f * ending)});
  }
}

void DrawScorch(const Moment& m, Canvas& canvas) {
  constexpr int kSides = 40;
  constexpr std::array<float, 5> kRings = {0.0f, 0.3f, 0.55f, 0.8f, 1.0f};
  const float reach = m.fx.size() * EaseOut(std::min(m.age / 0.06f, 1.0f));
  const float hot = 1.0f - Smooth(m.age / m.span);
  const float left = 1.0f - Smooth(m.Gone());
  canvas.strokes.Use({.style = Strokes::Style::kSoot,
                      .bright = 1.0f + 2.0f * hot,
                      .cover = 1.0f,
                      .seed = m.Random(0, 0)});
  for (std::size_t k = 1; k < kRings.size(); ++k) {
    for (int i = 0; i < kSides; ++i) {
      const auto corner = [&](float share, int j) {
        const float turn = 2.0f * PI * static_cast<float>(j) / kSides;
        const float far = share * reach;
        return Strokes::Corner{
            OnGround(canvas.terrain, m.at,
                     {far * std::sin(turn), far * std::cos(turn)}, 0.07f),
            share * std::sin(turn), share * std::cos(turn),
            Fade(m.Main(), left)};
      };
      canvas.strokes.Quad(corner(kRings[k - 1], i),
                          corner(kRings[k - 1], i + 1), corner(kRings[k], i),
                          corner(kRings[k], i + 1));
    }
  }
}

}  // namespace nanommo
