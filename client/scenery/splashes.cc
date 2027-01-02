#include "client/scenery/splashes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/held_poses.h"

namespace nanommo {

namespace {

constexpr int kMostTriangles = 3000;
constexpr std::size_t kMostCrowns = 24;
constexpr std::size_t kMostDrops = 220;

// Radii of the crowns in meters.
constexpr float kEnters = 0.42f;
constexpr float kDives = 0.7f;
constexpr float kComesUp = 0.6f;
constexpr float kKicks = 0.26f;

// Behind each claw of a mount that skims the water, by the second, with the
// meters to the side of the middle and ahead of it.
constexpr float kTrails = 0.26f;
constexpr float kTrailing = 0.09f;
constexpr float kClawAside = 0.24f;
constexpr float kClawAhead = 0.55f;

// Radians round one who comes up.
constexpr float kTongue = 1.25f;

// Meters from the waist along the body.
constexpr float kHead = 0.6f;
constexpr float kFeet = -1.0f;

// Seconds.
constexpr float kBubbles = 0.4f;
// Between two crowns of one who stays at the edge of deep water.
constexpr float kApart = 0.5f;

constexpr float kGravity = 9.8f;
// m/s and seconds.
constexpr float kBubbleRise = 0.7f;
constexpr float kEmberRise = 1.1f;
constexpr float kEmberLasts = 1.1f;

// Figure::wet above which a figure drips, and drops or embers per second.
constexpr float kDripping = 0.75f;
constexpr float kDrips = 14.0f;
constexpr float kEmbers = 9.0f;

// An alpha of 249 has world.frag draw a color unlit.
constexpr Color kEmber = {240, 130, 44, 249};
constexpr Color kCrust = {48, 24, 32, 255};

float Dice(uint32_t seed, int petal, int die) {
  uint32_t x = (seed * 37u + static_cast<uint32_t>(petal)) * 0x9E3779B9u +
               static_cast<uint32_t>(die) * 0x85EBCA6Bu;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 13;
  return static_cast<float>(x & 0xffff) / 65535.0f;
}

float Eased(float t) { return t * t * (3.0f - 2.0f * t); }

// Height of a crown over the time it lasts, with the peak at a third of it.
float RiseAt(float t) {
  constexpr float kPeak = 0.34f;
  return t < kPeak ? std::sin(0.5f * PI * t / kPeak)
                   : 1.0f - Eased((t - kPeak) / (1.0f - kPeak));
}

}  // namespace

Splashes::Splashes(const Liquid& liquid, bool lava, Shader shader)
    : lava_(lava),
      pale_(lava ? kEmber : ColorLerp(liquid.edge, liquid.deep, 0.08f)),
      tint_(lava ? kCrust : ColorLerp(liquid.edge, liquid.deep, 0.6f)),
      mesh_(kMostTriangles, shader) {
  if (!lava) {
    pale_.a = tint_.a = 255;
  }
}

float Splashes::Roll() {
  uint32_t x = ++rolls_ * 0x9E3779B9u;
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  return static_cast<float>(x >> 8) * (1.0f / 16777216.0f);
}

void Splashes::Follow(const std::vector<Figure>& figures,
                      const Territory& territory) {
  const float step = clock_ - std::exchange(followed_, clock_);
  for (auto& [who, swimmer] : swimmers_) {
    swimmer.seen = false;
  }
  for (const Figure& figure : figures) {
    if (figure.tower || figure.dissolve > 0.0f ||
        !territory.Has(figure.position.x, figure.position.z) ||
        (figure.depth <= 0.0f && figure.wet <= 0.0f && figure.charred <= 0.0f &&
         figure.leap.dips < 1.0f)) {
      continue;
    }
    Swimmer& was =
        swimmers_
            .try_emplace(Who(figure), Swimmer{.swim = figure.swim,
                                              .strokes = figure.strokes})
            .first->second;
    was.seen = true;
    if (figure.swim != was.swim && figure.swim != Swim::kNone &&
        clock_ - was.threw > kApart) {
      was.threw = clock_;
      if (figure.swim == Swim::kUnder) {
        Throw(OnBody(figure, kFeet), kDives);
      } else if (was.swim == Swim::kUnder) {
        // Leaves a gap before the face.
        for (const auto& [turn, size] :
             {std::pair{1.7f, 0.8f}, {3.2f, 0.6f}, {4.6f, 1.0f}}) {
          Throw(OnBody(figure, kHead), size * kComesUp,
                figure.yaw + turn + 0.4f * (Roll() - 0.5f), kTongue);
        }
      } else {
        const bool jumped = figure.leap.down < kApart;
        Throw(figure.position,
              std::lerp(kEnters, kDives, jumped ? figure.leap.impact : 0.0f));
      }
    }
    if (figure.leap.dips >= 1.0f && clock_ - was.threw > kTrailing) {
      was.threw = clock_;
      Trail(figure);
    }
    const Stroke stroke = StrokeOf(figure);
    // The crawl has a strong kick with each arm.
    const float kicks = stroke.crawl > 0.5f ? 2.0f : 1.0f;
    const bool kicked =
        std::floor(kicks * figure.strokes) > std::floor(kicks * was.strokes);
    if (kicked && figure.swim == Swim::kSurface && stroke.share > 0.6f) {
      Throw(OnBody(figure, kFeet), kKicks * (1.0f + 0.35f * stroke.crawl),
            figure.yaw + PI, 0.7f * PI);
    }
    if (figure.swim == Swim::kUnder && !lava_ &&
        (kicked || clock_ - was.bubbled > kBubbles)) {
      was.bubbled = clock_;
      Bubble(OnBody(figure, kHead));
    }
    if (figure.charred > 0.0f && figure.burning) {
      was.dripped += kEmbers * step;
    } else if (figure.wet > kDripping && figure.depth < figure.soaked) {
      was.dripped +=
          kDrips * step * (figure.wet - kDripping) / (1.0f - kDripping);
    }
    if (was.dripped >= 1.0f) {
      was.dripped = 0.0f;
      Drip(figure);
    }
    was.swim = figure.swim;
    was.strokes = figure.strokes;
  }
  std::erase_if(swimmers_,
                [](const auto& entry) { return !entry.second.seen; });
}

void Splashes::Throw(Vector3 at, float size, float yaw, float arc) {
  if (crowns_.size() >= kMostCrowns) {
    return;
  }
  crowns_.push_back(
      {.at = at, .size = size, .yaw = yaw, .arc = arc, .seed = ++rolls_});
  fresh_ = true;
}

void Splashes::Trail(const Figure& figure) {
  const float ahead_x = std::sin(figure.yaw);
  const float ahead_z = std::cos(figure.yaw);
  for (const float side : {-kClawAside, kClawAside}) {
    Throw({figure.position.x + kClawAhead * ahead_x - side * ahead_z,
           figure.position.y,
           figure.position.z + kClawAhead * ahead_z + side * ahead_x},
          kTrails * (0.7f + 0.6f * Roll()), figure.yaw + PI, 0.8f * PI);
  }
}

void Splashes::Spatter(const Crown& crown) {
  const int drops = static_cast<int>(std::lround(4.0f + 8.0f * crown.size));
  for (int i = 0; i < drops && drops_.size() < kMostDrops; ++i) {
    const float way = crown.yaw + crown.arc * (Roll() - 0.5f);
    const float out = crown.size * (0.8f + 1.1f * Roll());
    const float up = (1.9f + 2.2f * Roll()) * std::sqrt(crown.size + 0.25f);
    const Vector3 speed{out * std::sin(way), lava_ ? 0.5f * up : up,
                        out * std::cos(way)};
    drops_.push_back(
        {.kind = lava_ ? Drop::Kind::kEmber : Drop::Kind::kWater,
         .at = Vector3Add(crown.at, {0.35f * speed.x, 0.0f, 0.35f * speed.z}),
         .speed = speed,
         .size = 0.022f + 0.03f * crown.size * (0.5f + Roll()),
         .phase = 6.28f * Roll()});
  }
}

void Splashes::Bubble(Vector3 at) {
  for (int i = 0; i < 2 && drops_.size() < kMostDrops; ++i) {
    drops_.push_back(
        {.kind = Drop::Kind::kBubble,
         .at = Vector3Add(
             at, {0.24f * (Roll() - 0.5f), 0.1f * i, 0.24f * (Roll() - 0.5f)}),
         .speed = {0.0f, kBubbleRise * (0.8f + 0.5f * Roll()), 0.0f},
         .size = 0.03f + 0.05f * Roll(),
         .phase = 6.28f * Roll()});
  }
}

void Splashes::Drip(const Figure& figure) {
  if (drops_.size() >= kMostDrops) {
    return;
  }
  const bool ember = figure.charred > 0.0f;
  const float turn = 2.0f * PI * Roll();
  const float along = std::min(0.65f, figure.soaked - kWaist) - 0.9f * Roll();
  const Vector3 at =
      Vector3Add(OnBody(figure, ember ? 0.7f - 1.4f * Roll() : along),
                 {0.22f * std::sin(turn), 0.0f, 0.22f * std::cos(turn)});
  if (ember) {
    drops_.push_back(
        {.kind = Drop::Kind::kEmber,
         .at = at,
         .speed = {0.4f * std::sin(turn), 0.9f, 0.4f * std::cos(turn)},
         .size = 0.02f + 0.025f * Roll(),
         .phase = turn});
    return;
  }
  drops_.push_back({.at = at,
                    .speed = {0.0f, -0.3f, 0.0f},
                    .size = 0.016f + 0.01f * Roll(),
                    .end = figure.position.y});
}

void Splashes::Update(float seconds, const Surface& surface) {
  clock_ += seconds;
  held_ += seconds;
  if (crowns_.empty() && drops_.empty()) {
    held_ = 0.0f;
    mesh_.Clear();
    mesh_.Upload();
    return;
  }
  if (!fresh_ && held_ < 1.0f / kPosesASecond) {
    return;
  }
  const float step = held_;
  held_ = 0.0f;
  fresh_ = false;
  for (Crown& crown : crowns_) {
    crown.at.y = surface(crown.at.x, crown.at.z);
    if (crown.age <= 0.0f) {
      Spatter(crown);
    }
    crown.age += step;
  }
  std::erase_if(crowns_,
                [](const Crown& crown) { return crown.age >= kLasts; });
  for (Drop& drop : drops_) {
    drop.age += step;
    if (drop.kind == Drop::Kind::kWater) {
      drop.speed.y -= kGravity * step;
    } else if (drop.kind == Drop::Kind::kEmber) {
      drop.speed = Vector3Lerp(drop.speed, {0.0f, kEmberRise, 0.0f},
                               std::min(2.5f * step, 1.0f));
    }
    drop.at = Vector3Add(drop.at, Vector3Scale(drop.speed, step));
  }
  std::erase_if(drops_, [&surface](const Drop& drop) {
    if (drop.kind == Drop::Kind::kEmber) {
      return drop.age >= kEmberLasts;
    }
    const float over =
        drop.at.y - std::max(surface(drop.at.x, drop.at.z), drop.end);
    return drop.kind == Drop::Kind::kBubble
               ? over >= 0.0f
               : drop.speed.y < 0.0f && over <= 0.0f;
  });
  mesh_.Clear();
  for (const Crown& crown : crowns_) {
    Add(crown);
  }
  for (const Drop& drop : drops_) {
    Add(drop);
  }
  mesh_.Upload();
}

void Splashes::Add(const Crown& crown) {
  if (crown.arc < 6.0f) {
    AddSheet(crown);
    return;
  }
  const auto dice = [&crown](int petal, int die) {
    return Dice(crown.seed, petal, die);
  };
  const float t = std::clamp(crown.age / kLasts, 0.0f, 1.0f);
  constexpr int kPetals = 10;
  const float wide = crown.arc / static_cast<float>(kPetals);
  const float foot = crown.size * (0.45f + 0.4f * t);
  const auto at = [&crown](float out, float way, float up) {
    return Vector3{crown.at.x + out * std::sin(way), crown.at.y + up,
                   crown.at.z + out * std::cos(way)};
  };
  // Where two petals part. The foot is under the waves.
  struct Parting {
    float way;
    Vector3 foot;
    Vector3 rim;
  };
  const auto parting = [&](int i) {
    const int die = i % kPetals;
    const float way = crown.yaw - 0.5f * crown.arc +
                      wide * (static_cast<float>(i) + 0.5f * dice(die, 1));
    const float rim =
        crown.size * (0.12f + 0.2f * dice(die, 2)) * RiseAt(t) - 0.12f * t;
    return Parting{way, at(foot, way, -0.15f), at(1.2f * foot, way, rim)};
  };
  Parting left = parting(0);
  for (int i = 0; i < kPetals; ++i) {
    const Parting right = parting(i + 1);
    const float way = 0.5f * (left.way + right.way);
    const float half = 0.5f * (right.way - left.way);
    const float tall = crown.size * (0.35f + 0.6f * dice(i, 3)) * RiseAt(t);
    const float leans = foot * (1.45f + 0.5f * dice(i, 4));
    const Vector3 bend_left = at(0.8f * leans, way - 0.4f * half, 0.75f * tall);
    const Vector3 bend_right =
        at(0.8f * leans, way + 0.4f * half, 0.75f * tall);
    const Vector3 tip =
        at(1.25f * leans, way + half * (dice(i, 5) - 0.5f), tall);
    const Vector3 normal =
        Vector3Normalize({std::sin(way), 0.9f, std::cos(way)});
    Add(left.foot, right.foot, right.rim, normal, tint_);
    Add(left.foot, right.rim, left.rim, normal, tint_);
    Add(left.rim, right.rim, bend_right, normal, pale_);
    Add(left.rim, bend_right, bend_left, normal, pale_);
    Add(bend_left, bend_right, tip, normal, pale_);
    left = right;
  }
}

// A torn sheet that leans out, highest off the middle.
//
//        /\  _
//     /\/  \/ \    pale
//    /___________\  foot
void Splashes::AddSheet(const Crown& crown) {
  constexpr int kPieces = 5;
  const float t = std::clamp(crown.age / kLasts, 0.0f, 1.0f);
  const float foot = crown.size * (0.45f + 0.4f * t);
  const float peak = 0.3f + 0.4f * Dice(crown.seed, 0, 1);
  struct Rib {
    Vector3 foot;
    Vector3 middle;
    Vector3 edge;
  };
  const auto rib = [&](int i) {
    const float along = static_cast<float>(i) / kPieces;
    const float way = crown.yaw + crown.arc * (along - 0.5f);
    const auto at = [&](float out, float up) {
      return Vector3{crown.at.x + out * std::sin(way), crown.at.y + up,
                     crown.at.z + out * std::cos(way)};
    };
    const float tall = std::min(along / peak, (1.0f - along) / (1.0f - peak)) *
                       (i % 2 == 1 ? 1.0f : 0.55f) *
                       (0.8f + 0.35f * Dice(crown.seed, i, 2));
    const float out = foot + crown.size * tall * (0.4f + 0.5f * t);
    const float up = crown.size * tall * RiseAt(t);
    return Rib{at(foot, -0.15f), at(std::lerp(foot, out, 0.35f), 0.6f * up),
               at(out, up - 0.1f * t)};
  };
  const Vector3 normal =
      Vector3Normalize({std::sin(crown.yaw), 0.9f, std::cos(crown.yaw)});
  Rib left = rib(0);
  for (int i = 1; i <= kPieces; ++i) {
    const Rib right = rib(i);
    Add(left.foot, right.foot, right.middle, normal, tint_);
    Add(left.foot, right.middle, left.middle, normal, tint_);
    Add(left.middle, right.middle, right.edge, normal, pale_);
    Add(left.middle, right.edge, left.edge, normal, pale_);
    left = right;
  }
}

void Splashes::Add(const Drop& drop) {
  const bool falls = drop.kind == Drop::Kind::kWater;
  Vector3 at = drop.at;
  float size = drop.size;
  if (drop.kind == Drop::Kind::kBubble) {
    at.x += 0.05f * std::sin(5.0f * drop.age + drop.phase);
    at.z += 0.05f * std::cos(4.1f * drop.age + drop.phase);
  } else if (drop.kind == Drop::Kind::kEmber) {
    at.x += 0.08f * std::sin(4.0f * drop.age + drop.phase);
    size *= 1.2f * (1.0f - drop.age / kEmberLasts);
  }
  const Vector3 along = falls && Vector3Length(drop.speed) > 0.1f
                            ? Vector3Normalize(drop.speed)
                            : Vector3{0.0f, 1.0f, 0.0f};
  const Vector3 side = Vector3Normalize(Vector3CrossProduct(
      along, std::abs(along.y) > 0.9f ? Vector3{1.0f, 0.0f, 0.0f}
                                      : Vector3{0.0f, 1.0f, 0.0f}));
  const Vector3 across = Vector3CrossProduct(along, side);
  const Vector3 front = Vector3Add(at, Vector3Scale(along, size));
  const Vector3 back =
      Vector3Subtract(at, Vector3Scale(along, (falls ? 2.4f : 1.0f) * size));
  const std::array<Vector3, 4> round = {
      Vector3Add(at, Vector3Scale(side, size)),
      Vector3Add(at, Vector3Scale(across, size)),
      Vector3Subtract(at, Vector3Scale(side, size)),
      Vector3Subtract(at, Vector3Scale(across, size))};
  for (std::size_t i = 0; i < round.size(); ++i) {
    const Vector3& a = round[i];
    const Vector3& b = round[(i + 1) % round.size()];
    for (const Vector3& end : {front, back}) {
      const Vector3 out = Vector3Normalize(Vector3Subtract(
          Vector3Scale(Vector3Add(Vector3Add(a, b), end), 1.0f / 3.0f), at));
      Add(a, b, end, out, drop.kind == Drop::Kind::kEmber ? kEmber : pale_);
    }
  }
}

// Both sides show.
void Splashes::Add(Vector3 a, Vector3 b, Vector3 c, Vector3 normal,
                   Color color) {
  mesh_.Add(a, b, c, normal, color);
  mesh_.Add(a, c, b, normal, color);
}

}  // namespace nanommo
