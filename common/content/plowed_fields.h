#ifndef NANOMMO_COMMON_CONTENT_PLOWED_FIELDS_H_
#define NANOMMO_COMMON_CONTENT_PLOWED_FIELDS_H_

#include "absl/status/status.h"

#include "common/content/world.pb.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The plan of a world::PlowedField. Meters.
class FieldPlan {
 public:
  /// Width of the line.
  static constexpr float kLine = 0.42f;

  explicit FieldPlan(const world::PlowedField& field);

  /// A place by how far it's to the right of the middle, as the plow went, and
  /// past the line. Before the line `past` is below 0.
  struct Spot {
    float right = 0.0f;
    float past = 0.0f;
  };
  Spot At(float x, float z) const;
  Place Of(Spot spot) const;

  /// To the nearest edge, and below 0 inside.
  float Outside(float x, float z) const;
  /// The same for the plowed part alone.
  float FromFurrows(float x, float z) const;

  /// From the middle of its furrow.
  Spot plow() const { return plow_; }
  /// Radians, clockwise from north.
  float yaw() const { return yaw_; }

 private:
  Place middle_;
  float yaw_ = 0.0f;
  float half_ = 0.0f;
  float furrows_ = 0.0f;
  float rows_ = 0.0f;
  Spot plow_;
};

/// How many furrows a field has next to one another.
int FurrowsIn(const world::PlowedField& field);

Footprint PlowOf(const world::PlowedField& field);

/// A circle round all of it, which trees and boulders keep off.
LandmarkGround GroundOf(const world::PlowedField& field);

absl::Status CheckPlowedFields(const world::World& world,
                               const world::Land& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_PLOWED_FIELDS_H_
