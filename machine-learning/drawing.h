#ifndef NANOMMO_MACHINE_LEARNING_DRAWING_H_
#define NANOMMO_MACHINE_LEARNING_DRAWING_H_

#include <raylib.h>
#include "machine-learning/body.h"
#include "machine-learning/creature.h"

namespace nanommo {

/// MuJoCo is z-up, raylib y-up.
Vector3 ToScreen(const double* p);

/// Draws the geometry of a MuJoCo model with raylib. Needs a window.
class Painter {
 public:
  Painter();
  ~Painter();
  Painter(const Painter&) = delete;
  Painter& operator=(const Painter&) = delete;

  void Ellipsoid(const double* p, const double* r, const double* size,
                 Color color);
  void Capsule(Vector3 a, Vector3 b, float radius, Color color);
  void Ball(Vector3 p, float radius, Color color);

 private:
  void Draw(const Mesh& mesh, const Matrix& m, Color color);

  Mesh sphere_;
  Mesh cylinder_;
  Material material_;
};

/// Feet on the ground are green, the others red.
void DrawCreature(Painter& painter, const CreatureBody& body);

/// Looks at the creature from ahead and from the side.
Camera3D CameraAt(const CreatureBody& body);

/// W A S D to walk and Q E to turn, at the easy speeds of the creature.
WalkCommand FromKeys(const Creature& creature);

}  // namespace nanommo

#endif  // NANOMMO_MACHINE_LEARNING_DRAWING_H_
