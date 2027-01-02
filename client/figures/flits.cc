#include "client/figures/flits.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include <raymath.h>

#include "common/terrain/ground.h"

namespace nanommo {

namespace {

// Meters over the feet, about where the arms turn.
constexpr float kChest = 1.2f;

// Meters over the feet, which the pitch turns about.
constexpr float kMiddle = 1.1f;

// Added to the target's height before `up`, for a jump over a small one. An
// upright spot is measured from the head it lands on, without this.
constexpr float kOver = 0.6f;

float Ramp(float from, float to, float x) {
  const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// Meters from the middle of the body to the side, as an ellipse. `turn` is from
// the way it faces.
float EdgeOf(const Stature& mark, float turn) {
  const float along = std::cos(turn) / std::max(mark.half_long, 0.05f);
  const float across = std::sin(turn) / std::max(mark.half_wide, 0.05f);
  return 1.0f / std::hypot(along, across);
}

bool Open(const Terrain& terrain, const Stature& mark, Vector3 at) {
  constexpr float kLow = 1.5f;
  const Position to = terrain.Under(at.x, at.y, at.z);
  return WorldGround(terrain).Meets(
             terrain.Under(mark.at.x, mark.at.y, mark.at.z), to) &&
         (at.y > mark.at.y + kLow || terrain.Walkable(to));
}

Flit Fitted(const skills::Spot& spot, float around, const Stature& mark,
            Vector3 home, const Terrain* terrain) {
  constexpr float kSteepest = 1.25f;
  const float x = home.x - mark.at.x;
  const float z = home.z - mark.at.z;
  const float side = std::hypot(x, z) > 0.05f ? std::atan2(x, z) : mark.yaw;
  const float turn = side + around * DEG2RAD;
  const float over = Ramp(0.8f, 1.1f, spot.up());
  const float edge = (1.0f - over) * EdgeOf(mark, turn - mark.yaw);
  const float out = edge + spot.off();
  const float tall = mark.height + (spot.upright() ? 0.0f : kOver);
  Flit flit = {
      .at = {mark.at.x + out * std::sin(turn), mark.at.y + spot.up() * tall,
             mark.at.z + out * std::cos(turn)},
      .yaw = turn + PI};
  const float floor =
      terrain != nullptr
          ? terrain->HeightUnder(flit.at.x, std::max(flit.at.y, home.y),
                                 flit.at.z)
          : std::min(home.y, mark.at.y);
  flit.at.y = std::max(flit.at.y, floor);
  if (spot.upright()) {
    return flit;
  }
  const float chest = flit.at.y + kChest;
  const float aim = std::clamp(chest, mark.at.y + 0.25f * mark.height,
                               mark.at.y + 0.8f * mark.height);
  // On the ground a body leans, and in the air it dives.
  const float aloft = Ramp(0.0f, 0.6f, flit.at.y - floor);
  flit.pitch = std::lerp(0.3f, 1.0f, aloft) *
               std::clamp(std::atan2(chest - aim,
                                     std::max(0.4f * edge + spot.off(), 0.25f)),
                          -0.4f, kSteepest);
  return flit;
}

}  // namespace

Flit FitSpot(const skills::Spot& spot, const Stature& mark, Vector3 home,
             const Terrain* terrain) {
  Flit flit;
  for (const float around : {spot.around(), -spot.around(), 0.0f}) {
    flit = Fitted(spot, around, mark, home, terrain);
    if (terrain == nullptr || Open(*terrain, mark, flit.at)) {
      break;
    }
  }
  return flit;
}

Flit Between(const Flit& from, const Flit& to, float t) {
  const float turn = std::remainder(to.yaw - from.yaw, 2.0f * PI);
  return {.at = Vector3Lerp(from.at, to.at, t),
          .yaw = from.yaw + t * turn,
          .pitch = std::lerp(from.pitch, to.pitch, t),
          .spot = to.spot};
}

std::optional<Flit> FlitAt(const std::vector<Perch>& perches, const Flit& home,
                           float time) {
  const auto next = std::ranges::upper_bound(perches, time, {}, &Perch::at);
  if (next == perches.begin()) {
    return std::nullopt;
  }
  const auto here = next - 1;
  const float share = (time - here->at) / kArrives;
  if (share >= 1.0f) {
    return here->home ? std::nullopt : std::optional(here->place);
  }
  const Flit& from = here == perches.begin() ? home : (here - 1)->place;
  return Between(from, here->place, share * (2.0f - share));
}

Matrix Turned(const Flit& flit) {
  return MatrixMultiply(
      MatrixMultiply(MatrixTranslate(0.0f, -kMiddle, 0.0f),
                     MatrixRotateX(flit.pitch)),
      MatrixMultiply(
          MatrixRotateY(flit.yaw),
          MatrixTranslate(flit.at.x, flit.at.y + kMiddle, flit.at.z)));
}

Vector3 ShouldersAt(const Flit& flit) {
  return Vector3Transform({0.0f, kChest, 0.0f}, Turned(flit));
}

}  // namespace nanommo
