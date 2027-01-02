#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_COURTS_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_COURTS_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/castle/model.h"
#include "client/scenery/castle/parts.h"
#include "common/content/castle.pb.h"

namespace nanommo {

/// The ground between a castle's walls, which the mesh covers in place of
/// the land's.
class Courts {
 public:
  explicit Courts(const castle::Castle& castle);

  /// In meters.
  const Rectangle& ground() const { return ground_; }
  /// Whether a place is in one of the terrain's cells that the courts cover,
  /// which are all on the crag's level top.
  bool Cover(float x, float z) const;
  float height() const { return height_; }

  bool Grass(float x, float z) const;
  /// Under a wing or a tower, at least so far in from the walls.
  bool Built(float x, float z, float in) const;

  /// By x, z and radius, the paving round each fountain.
  const std::vector<Vector3>& fountains() const { return fountains_; }

 private:
  Rectangle ground_{};
  Crag crag_;
  float height_ = 0.0f;
  Rectangle walls_{};
  /// From outside to the gate.
  Rectangle way_in_{};
  std::vector<Rectangle> wings_;
  std::vector<Rectangle> lawns_;
  // By x, z and radius.
  std::vector<Vector3> towers_;
  std::vector<Vector3> fountains_;
};

void AddCourts(CastleModel& model, const Quarry& quarry, const Courts& courts,
               Color grass);

/// The paving of the castle's bridge.
void AddDeck(CastleModel& model, const Quarry& quarry,
             const castle::Castle& castle);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_COURTS_H_
