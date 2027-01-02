#include "common/content/plowed_fields.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "absl/strings/str_cat.h"

namespace nanommo {

namespace {

constexpr float kDegree = std::numbers::pi_v<float> / 180.0f;
// Share of the width from the middle to the plow, which leaves the middle of
// the line free for a player who looks at it.
constexpr float kAside = 0.13f;
// Half the size of a plow, and its height.
constexpr float kPlowHalf = 0.4f;
constexpr float kPlowLong = 1.4f;
constexpr float kPlowTall = 1.1f;

}  // namespace

FieldPlan::FieldPlan(const world::PlowedField& field)
    : middle_({.x = field.x(), .z = field.z()}),
      yaw_(field.facing() * kDegree),
      half_(field.across() / 2.0f),
      furrows_(field.furrows()),
      rows_(field.rows()) {
  // Between two ridges.
  const float furrow = field.furrow();
  const int count = FurrowsIn(field);
  const float first = -0.5f * static_cast<float>(count) * furrow;
  const float nth = std::round((kAside * field.across() - first) / furrow);
  plow_ = {.right = first + nth * furrow, .past = -kPlowLong + 0.35f};
}

FieldPlan::Spot FieldPlan::At(float x, float z) const {
  const float dx = x - middle_.x;
  const float dz = z - middle_.z;
  return {.right = dx * std::cos(yaw_) + dz * std::sin(yaw_),
          .past = dx * std::sin(yaw_) - dz * std::cos(yaw_)};
}

Place FieldPlan::Of(Spot spot) const {
  return {
      .x = middle_.x + spot.right * std::cos(yaw_) + spot.past * std::sin(yaw_),
      .z =
          middle_.z + spot.right * std::sin(yaw_) - spot.past * std::cos(yaw_)};
}

float FieldPlan::Outside(float x, float z) const {
  const Spot at = At(x, z);
  return std::max(
      {std::abs(at.right) - half_, -at.past - furrows_, at.past - rows_});
}

float FieldPlan::FromFurrows(float x, float z) const {
  return std::max(Outside(x, z), At(x, z).past);
}

int FurrowsIn(const world::PlowedField& field) {
  return static_cast<int>(field.across() / field.furrow());
}

Footprint PlowOf(const world::PlowedField& field) {
  const FieldPlan plan(field);
  const Place at = plan.Of(plan.plow());
  return {.x = at.x,
          .z = at.z,
          .half_x = kPlowHalf,
          .half_z = kPlowLong,
          .yaw = plan.yaw(),
          .clear = true,
          .top = kPlowTall,
          .carries = false};
}

LandmarkGround GroundOf(const world::PlowedField& field) {
  constexpr float kBeside = 1.0f;
  const Place middle =
      FieldPlan(field).Of({.past = 0.5f * (field.rows() - field.furrows())});
  return {.x = middle.x,
          .z = middle.z,
          .reach = 0.5f * std::hypot(field.across(),
                                     field.rows() + field.furrows()) +
                   kBeside};
}

absl::Status CheckPlowedFields(const world::World& world,
                               const world::Land& land) {
  for (const world::PlowedField& field : land.plowed_fields()) {
    const auto refuse = [&](const auto&... why) {
      return absl::InvalidArgumentError(
          absl::StrCat(land.name(), " has a field at ", field.x(), ", ",
                       field.z(), " ", why...));
    };
    if (!(field.across() > 0.0f && field.furrows() > 0.0f &&
          field.rows() > 0.0f)) {
      return refuse("whose width, furrows and rows each need a length above 0");
    }
    if (!(field.furrow() >= 0.3f && field.furrow() <= field.across())) {
      return refuse("with a furrow each ", field.furrow(),
                    " m, which goes from 0.3 m to its width");
    }
    if (!(field.spacing() >= 0.2f)) {
      return refuse("with a plant each ", field.spacing(),
                    " m, where the closest is 0.2 m");
    }
    const auto biome =
        std::ranges::find(world.biomes(), land.biome(), &world::Biome::name);
    if (biome == world.biomes().end() ||
        std::ranges::find(biome->plants(), field.plant(),
                          &world::Plant::name) == biome->plants().end()) {
      return refuse("with rows of \"", field.plant(),
                    "\", which is none of the plants of the ", land.biome(),
                    " biome");
    }
  }
  return absl::OkStatus();
}

}  // namespace nanommo
