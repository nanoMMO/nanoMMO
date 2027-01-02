#include "client/scenery/canyon_fires.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "common/content/world.h"
#include "common/terrain/dais.h"
#include "common/terrain/place.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Meters, clear of the corners of the first row of columns.
constexpr float kFromWall = 1.5f;
// Meters to the nearest wall, which is closer in a tight corner.
constexpr float kClear = 0.8f;
// Meters from the top of a post to the rim of the bowl.
constexpr float kOverPost = 0.5f;

}  // namespace

std::vector<Frame> FiresOf(const Terrain& terrain,
                           const world::Canyons& canyons) {
  // Meters past the edge of a way or a court, to look for the wall.
  constexpr float kWander = 5.0f;
  constexpr float kStep = 0.1f;
  const float apart = canyons.fires().apart();
  std::vector<Frame> fires;
  if (apart <= 0.0f) {
    return fires;
  }
  const auto hang = [&](Vector2 from, Vector2 way, float reach) {
    float out = 0.0f;
    while (out < reach && terrain.FromCanyons(from.x + way.x * out,
                                              from.y + way.y * out) < 0.0f) {
      out += kStep;
    }
    const float at = out - kFromWall;
    const Vector3 rim{from.x + way.x * at,
                      canyons.floor() + canyons.fires().height(),
                      from.y + way.y * at};
    const bool close = std::ranges::any_of(fires, [&](const Frame& fire) {
      return Vector3Distance(fire.origin, rim) < 0.6f * apart;
    });
    if (out < reach && at > 0.0f && !close &&
        terrain.FromCanyons(rim.x, rim.z) < -kClear) {
      fires.push_back(FrameAt(rim, std::atan2(-way.x, way.y)));
    }
  };
  const auto in_court = [&](Vector2 at) {
    return std::ranges::any_of(
        terrain.shape().canyons.courts, [&](const Canyons::Court& court) {
          return court.Away({.x = at.x, .z = at.y}) < kWander;
        });
  };
  for (const world::Canyons::Court& court : canyons.courts()) {
    if (court.has_fort()) {
      continue;
    }
    const int count =
        static_cast<int>(std::lround(kTurn * court.radius() / apart));
    for (int k = 0; k < count; ++k) {
      const float angle = kTurn * static_cast<float>(k) / count;
      hang({court.x(), court.z()}, {std::sin(angle), -std::cos(angle)},
           court.radius() + kWander);
    }
  }
  for (const world::Canyons::Way& way : canyons.ways()) {
    float side = 1.0f;
    float walked = 0.0f;
    for (int k = 0; k + 1 < way.through_size(); ++k) {
      const Vector2 from{way.through(k).x(), way.through(k).z()};
      const Vector2 to{way.through(k + 1).x(), way.through(k + 1).z()};
      const int metres = static_cast<int>(std::ceil(Vector2Distance(from, to)));
      const Vector2 ahead = Vector2Normalize(Vector2Subtract(to, from));
      for (int on = 0; on < metres; ++on) {
        const Vector2 at =
            Vector2Add(from, Vector2Scale(ahead, static_cast<float>(on)));
        if (in_court(at)) {
          continue;
        }
        walked += 1.0f;
        if (walked < apart) {
          continue;
        }
        hang(at, {-ahead.y * side, ahead.x * side},
             way.width() / 2.0f + kWander);
        side = -side;
        walked = 0.0f;
      }
    }
  }
  return fires;
}

std::vector<Frame> PostFiresOf(const world::Canyons& canyons) {
  std::vector<Frame> fires;
  for (const world::Canyons::Court& court : canyons.courts()) {
    const Dais dais = DaisOf(court);
    if (dais.post <= 0.0f) {
      continue;
    }
    const float rim =
        canyons.floor() + dais.rise + dais.post_height + kOverPost;
    for (const Place& post : dais.Posts()) {
      fires.push_back(FrameAt({post.x, rim, post.z}, 0.0f));
    }
  }
  return fires;
}

std::vector<CanyonPiece> FireBowls(std::span<const Frame> fires,
                                   BowlMount mount) {
  constexpr Color kIron{58, 54, 52, 255};
  constexpr Color kCoals{255, 122, 48, 255};
  constexpr int kSides = 8;
  std::vector<CanyonPiece> pieces;
  pieces.reserve(fires.size());
  for (const Frame& fire : fires) {
    std::vector<Face> faces;
    const auto level = [&](float up, float radius) {
      return Around(fire, {0.0f, up, 0.0f}, radius, kSides, 0.0f);
    };
    AddSolid(faces, level(-0.42f, 0.14f), level(-0.26f, 0.34f), kIron, kIron);
    AddSolid(faces, level(-0.26f, 0.34f), level(-0.04f, 0.46f), kIron, kCoals);
    for (int k = 0; k < kSides; ++k) {
      const float turn = kTurn * static_cast<float>(k) / kSides;
      const Vector3 foot =
          fire.At(0.45f * std::cos(turn), -0.08f, 0.45f * std::sin(turn));
      const Vector3 tip =
          fire.At(0.54f * std::cos(turn), 0.16f, 0.54f * std::sin(turn));
      AddBar(faces, foot, tip, 0.035f, kIron);
    }
    if (mount == BowlMount::kWall) {
      constexpr float kInRock = -kFromWall - 1.6f;
      AddBar(faces, fire.At(0.0f, -0.36f, 0.0f), fire.At(0.0f, -0.36f, kInRock),
             0.06f, kIron);
      AddBar(faces, fire.At(0.0f, -0.4f, -0.2f), fire.At(0.0f, -1.7f, kInRock),
             0.05f, kIron);
    } else {
      AddBar(faces, fire.At(0.0f, -0.36f, 0.0f),
             fire.At(0.0f, -kOverPost - 0.1f, 0.0f), 0.1f, kIron);
    }
    pieces.push_back({.at = fire.origin, .faces = std::move(faces)});
  }
  return pieces;
}

std::vector<Flame> FireFlames(std::span<const Frame> fires,
                              const world::Canyons::Fires& look) {
  std::vector<Flame> flames;
  flames.reserve(fires.size());
  for (const Frame& fire : fires) {
    flames.push_back({.at = fire.At(0.0f, -0.05f, 0.0f),
                      .tall = look.flame(),
                      .wide = 0.36f,
                      .color = ColorOf(look.color())});
  }
  return flames;
}

}  // namespace nanommo
