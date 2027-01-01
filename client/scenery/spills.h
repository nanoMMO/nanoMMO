#ifndef NANOMMO_CLIENT_SCENERY_SPILLS_H_
#define NANOMMO_CLIENT_SCENERY_SPILLS_H_

#include <raylib.h>

#include "client/render/parting.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/pools.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Falling water and pools of a town's fountains, in one mesh.
class Spills {
 public:
  Spills(ProgramPool& programs, const FountainWater& water,
         const Liquid& liquid);
  ~Spills();

  Spills(const Spills&) = delete;
  Spills& operator=(const Spills&) = delete;

  /// For after the sea. `gives` thins it out as street furniture, and null
  /// leaves it whole. Writes depth, and lowers the alpha of the frame, which
  /// masks the outlines, by how much the water hides.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere, float seconds,
            const Parting* gives) const;

  int triangles() const { return model_.meshes[0].triangleCount; }

  const Program& program() const { return program_; }

 private:
  Program program_;
  Model model_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SPILLS_H_
