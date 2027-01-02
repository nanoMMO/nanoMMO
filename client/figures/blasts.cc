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
#include "client/figures/held_poses.h"
#include "client/scenery/ground.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kGoldenAngle = 2.39996f;
constexpr float kGravity = 14.0f;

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

void DrawFireball(const Moment& m, Canvas& canvas) {
  // A few large lobes are the body, the next ones fill the gaps between them,
  // the small ones break out of the rim and the low ones roll over the ground.
  constexpr int kLarge = 7;
  constexpr int kMiddling = 13;
  constexpr int kLow = 12;
  const float reach = m.fx.size();
  const float t = Frozen(m.age);
  const Vector3 middle = {m.at.x, std::max(m.at.y, Terrain::kSeaLevel), m.at.z};
  if (m.age < kStar) {
    AddStar(m, canvas, Vector3Add(middle, {0.0f, 0.3f * reach, 0.0f}),
            {.reach = 1.3f * reach,
             .rim = {0x24, 0x08, 0x0E, 0xFF},
             .middle = {0xFF, 0xF4, 0xD6, 0xFF}});
  }
  // The pose holds what a lobe looks like, and the place moves on.
  const float posed = std::floor(t * kPosesASecond + 1e-3f) / kPosesASecond;
  const Vector3 chest = Vector3Add(m.feet, {0.0f, 0.9f, 0.0f});
  const Vector3 core = Vector3Add(middle, {0.0f, 0.4f * reach, 0.0f});
  // The mass lifts off the ground within half a second, which clears the view
  // of the fight under it.
  const float lifts = reach * (0.5f * Smooth((t - 0.24f) / 0.4f) +
                               0.2f * Smooth((t - 0.55f) / 1.5f));
  const float life = m.span + m.stay;
  struct Body {
    Vector3 at;
    float radius;
  };
  std::vector<Body> bodies;
  const int small = Seen(std::max(m.Count() - kLarge - kMiddling - kLow, 0),
                         Vector3Distance(canvas.eye, middle));
  const int count = kLarge + kMiddling + kLow + small;
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const bool large = k < kLarge;
    const bool low = k >= kLarge + kMiddling && k < kLarge + kMiddling + kLow;
    const bool rim = k >= kLarge + kMiddling + kLow;
    const float late = large  ? 0.0f
                       : low  ? 0.01f
                       : !rim ? 0.02f + 0.05f * m.Random(i, 0)
                              : 0.05f + 0.2f * m.Random(i, 0);
    const float mine = std::max(t - late, 0.0f);
    const float grown = (1.0f - std::exp(-mine / 0.045f)) *
                        (1.0f + 0.1f * EaseOut(std::min(mine / 1.1f, 1.0f)));
    float turn = kGoldenAngle * static_cast<float>(k) + 0.6f * m.Random(i, 1);
    Vector3 out{std::sin(turn), 0.0f, std::cos(turn)};
    Vector3 at = middle;
    float radius = 0.0f;
    // Share of the life at which it has broken up, and at which it starts to.
    float starts = 0.0f;
    float ends = 0.0f;
    if (large) {
      const bool top = k == 0;
      const float far = top ? 0.08f : 0.44f + 0.1f * m.Random(i, 2);
      const float high = top ? 0.74f : 0.28f + 0.24f * m.Random(i, 3);
      radius = reach * (top ? 0.5f : 0.42f + 0.12f * m.Random(i, 4));
      at = Vector3Add(at, Vector3Scale(out, reach * far * grown));
      at.y += reach * high * grown + lifts;
      starts = 0.27f + 0.09f * m.Random(i, 5);
      ends = 0.76f + 0.16f * m.Random(i, 6);
    } else if (low) {
      // They lie at the foot of the ball at first, and roll outward.
      const float far = 0.45f + 0.2f * m.Random(i, 2) + 0.95f * mine;
      radius = reach * (0.17f + 0.11f * m.Random(i, 4));
      at = Vector3Add(at, Vector3Scale(out, reach * far * grown));
      starts = 0.08f + 0.03f * m.Random(i, 5);
      ends = 0.2f + 0.05f * m.Random(i, 6);
    } else if (!rim) {
      const float share = (static_cast<float>(k - kLarge) + 0.5f) /
                          static_cast<float>(kMiddling);
      const float high = std::lerp(1.0f, 0.12f, share);
      const float flat = std::sqrt(1.0f - high * high);
      radius = reach * (0.22f + 0.12f * m.Random(i, 4));
      at = Vector3Add(at, Vector3Scale(out, reach * 0.8f * flat * grown));
      at.y += reach * (0.08f + 1.02f * high) * grown +
              lifts * std::lerp(0.8f, 1.1f, high);
      starts = std::lerp(0.16f, 0.32f, high);
      ends = starts + 0.42f;
    } else {
      const Body& parent = bodies[static_cast<std::size_t>(k) % bodies.size()];
      const float high = -0.25f + 1.2f * m.Random(i, 3);
      const float flat = std::sqrt(std::max(1.0f - high * high, 0.0f));
      // Out of the side of the parent that is away from the middle.
      const Vector3 away = Vector3Subtract(parent.at, middle);
      turn = std::atan2(away.x, away.z) + 2.6f * (m.Random(i, 1) - 0.5f);
      out = {std::sin(turn), 0.0f, std::cos(turn)};
      // Sunk into it, the more so as it turns to smoke.
      radius = reach * (0.08f + 0.17f * m.Random(i, 4) * m.Random(i, 7));
      const Vector3 way = {flat * out.x, std::min(high, 1.0f), flat * out.z};
      at = Vector3Add(
          parent.at,
          Vector3Scale(way, parent.radius * (0.66f + 0.26f * grown -
                                             0.14f * Smooth(t / 0.9f))));
      starts = 0.2f + 0.22f * m.Random(i, 5);
      ends = starts + 0.22f;
    }
    radius *= grown;
    if (large || (!low && !rim)) {
      bodies.push_back({at, std::max(radius, 0.01f)});
    }
    if (mine <= 0.0f) {
      continue;
    }
    const float ground = std::max(
        canvas.terrain.HeightUnder(at.x, m.at.y, at.z), Terrain::kSeaLevel);
    if (low) {
      // Half in the ground, which makes a bank of them and not a row of balls.
      at.y = ground + 0.05f * radius;
    }
    const float drift =
        std::max(t - 0.4f, 0.0f) * (0.6f + 0.1f * (at.y - ground));
    at.x += 0.4f * canvas.wind.x * drift;
    at.z += 0.4f * canvas.wind.y * drift;
    const float gone =
        std::clamp((t / life - starts) / (ends - starts), 0.0f, 1.0f);
    radius *= 1.0f - 0.25f * gone;
    at = ClearOf(canvas, chest, at, radius);

    const float cools = rim ? 1.1f + 0.35f * m.Random(i, 8) : 1.0f;
    const float heat = Through({{0.0f, 1.15f},
                                {0.12f, 1.02f},
                                {0.28f, 0.76f},
                                {0.52f, 0.5f},
                                {0.8f, 0.24f},
                                {1.1f, 0.0f}},
                               posed * cools);
    // Over the top and down the outside, as a ring of smoke turns.
    const Vector3 axis = Vector3CrossProduct(kUp, out);
    const float rolled = 1.9f * (1.0f - std::exp(-0.9f * posed));
    const Quaternion first = QuaternionFromEuler(
        6.3f * m.Random(i, 9), 6.3f * m.Random(i, 10), 6.3f * m.Random(i, 11));
    canvas.billows.Add(
        {.at = at,
         .radius = radius,
         .turn =
             QuaternionMultiply(QuaternionFromAxisAngle(axis, rolled), first),
         .heat = heat,
         .left = 1.0f - gone,
         .lumps = 0.3f + 0.7f * Smooth(posed / 0.35f),
         .seed = m.Random(i, 12),
         .core = core,
         .lit = Through({{0.5f, 1.0f}, {1.0f, 0.3f}, {1.3f, 0.0f}}, posed),
         .smoke = m.Main()});
  }
}

int Seen(int count, float away) {
  constexpr float kNear = 30.0f;
  constexpr float kLeast = 0.35f;
  return static_cast<int>(std::ceil(static_cast<float>(count) *
                                    std::clamp(kNear / away, kLeast, 1.0f)));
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

namespace {

struct Thrown {
  Vector3 from;
  Vector3 velocity;
  float now = 0.0f;
  float size = 0.0f;
};

// A tail along the way a piece came.
void Trail(Canvas& canvas, const Thrown& thrown, const Paint& paint) {
  constexpr float kTail = 0.18f;
  constexpr int kSteps = 6;
  std::array<Vector3, kSteps + 1> tail;
  for (int j = 0; j <= kSteps; ++j) {
    const float back =
        thrown.now - kTail * (1.0f - static_cast<float>(j) / kSteps);
    tail[j] = FlightOf(canvas.terrain, thrown.from, thrown.velocity,
                       std::max(back, 0.0f))
                  .at;
    tail[j].y += 0.35f * thrown.size;
  }
  PaintLine(canvas, tail, paint);
}

}  // namespace

void DrawHurl(const Moment& m, Canvas& canvas) {
  const skills::Fx::Piece piece = m.fx.piece();
  const bool burns = piece == skills::Fx::SCRAP;
  const bool earth = piece == skills::Fx::CLOD && canvas.look.has_value();
  const float life = m.span + m.stay;
  const float tilt = m.fx.angle() * DEG2RAD;
  const int count = Seen(m.Count(), Vector3Distance(canvas.eye, m.at));
  // Meters. Over a shorter reach the pieces are chips.
  constexpr float kFullSize = 4.0f;
  const float share = std::min(m.fx.size() / kFullSize, 1.0f);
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
        std::sqrt(reach * kGravity / std::max(std::sin(2.0f * rise), 0.45f));
    const Vector3 velocity{speed * std::cos(rise) * std::sin(turn),
                           speed * std::sin(rise),
                           speed * std::cos(rise) * std::cos(turn)};
    const float out = 0.4f * share;
    const Vector3 from =
        Vector3Add(m.at, {out * std::sin(turn), 0.3f, out * std::cos(turn)});
    const Flight flight = FlightOf(canvas.terrain, from, velocity, t);
    const float ending = std::clamp((mine - t) / (0.3f * mine), 0.0f, 1.0f);
    // A few large ones among many small.
    const float dice = m.Random(i, 5);
    const float size = share * (0.14f + 0.42f * dice * dice * dice) *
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
      if (hot > 0.0f && !flight.rests) {
        Trail(canvas,
              {.from = from, .velocity = velocity, .now = t, .size = size},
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
    if (const float smokes = std::clamp(1.0f - t / 0.75f, 0.0f, 1.0f);
        dice > 0.55f && smokes > 0.0f && !flight.rests) {
      Trail(canvas,
            {.from = from, .velocity = velocity, .now = t, .size = size},
            {.style = Strokes::Style::kGlow,
             .wide = 0.75f * size * std::sqrt(smokes),
             .color = Color{0x5C, 0x4E, 0x54, 0xFF},
             .bright = 1.0f,
             .swell = 0.85f});
    }
    Color tip = ShadeOn(m, canvas, i);
    Color root = ColorLerp(tip, BLACK, 0.3f * m.Random(i, 11));
    if (earth) {
      root = ColorLerp(EarthOf(*canvas.look), BLACK, 0.25f);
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

void DrawInrush(const Moment& m, Canvas& canvas) {
  constexpr int kSteps = 6;
  constexpr float kFlies = 0.45f;
  const float reach = m.fx.size();
  const float whole = m.Done();
  const int count = m.Count();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float u = (whole - (1.0f - kFlies) * m.Random(i, 0)) / kFlies;
    if (u <= 0.0f || u >= 1.0f) {
      continue;
    }
    const float first = kGoldenAngle * static_cast<float>(k) + m.Random(i, 1);
    const float high = 0.2f + 1.5f * m.Random(i, 2);
    const float starts = reach * (0.7f + 0.3f * m.Random(i, 3));
    std::array<Vector3, kSteps + 1> line;
    for (int j = 0; j <= kSteps; ++j) {
      const float late = 0.35f * (1.0f - static_cast<float>(j) / kSteps);
      const float in = std::pow(std::max(u - late, 0.0f), 1.6f);
      const float far = starts * (1.0f - in);
      const float turn = first + 1.1f * in;
      line[j] = OnGround(canvas.terrain, m.at,
                         {far * std::sin(turn), far * std::cos(turn)},
                         std::lerp(high, 0.3f, in));
    }
    PaintLine(canvas, line,
              {.style = Strokes::Style::kGlow,
               .wide = 0.07f + 0.09f * m.Random(i, 4),
               .color = m.Main(),
               .bright = 1.5f * m.calm,
               .swell = 0.75f});
  }
  const float glint = EaseIn(whole);
  AddStar(m, canvas, Vector3Add(m.at, {0.0f, 0.35f, 0.0f}),
          {.reach = 1.2f * glint,
           .spikes = 9,
           .valley = 0.3f,
           .rim = m.Shade(0),
           .middle = {0xFF, 0xF4, 0xD6, 0xFF}});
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
                     {far * std::sin(turn), far * std::cos(turn)}, 0.14f),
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
