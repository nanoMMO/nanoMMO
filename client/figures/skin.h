#ifndef NANOMMO_CLIENT_FIGURES_SKIN_H_
#define NANOMMO_CLIENT_FIGURES_SKIN_H_

#include <array>
#include <vector>

#include <raylib.h>

#include "client/figures/solids.h"

namespace nanommo {

struct SkinCorner {
  Vector3 at{};
  Vector3 normal{};
  Color color{};
  std::array<unsigned char, 4> bones{};
  std::array<float, 4> weights{};
  figures::Surface surface = figures::BARE;
};

/// Solids that flow into one another under one skin. The density at a place is
/// the sum of exp(-distance / blend) over the solids, 1 on the skin and more
/// below it, which is a smooth union of them.
class Flesh {
 public:
  Flesh(const std::vector<Solid>& solids, float blend);

  bool Covers(Vector3 p) const { return At(p).density > 1.0f; }

  /// The place on the skin that a point near it belongs to.
  Vector3 OntoSkin(Vector3 p) const;

  /// Three corners a triangle, of 6,000 triangles at most.
  std::vector<SkinCorner> Skin() const;

 private:
  struct Part {
    SolidField field;
    Vector4 color;
    int bone;
  };
  struct Reading {
    float density = 0.0f;
    /// Slope of the distance to the skin, with a length of 1 or less.
    Vector3 outward{};
  };

  Reading At(Vector3 p) const;
  SkinCorner CornerAt(Vector3 p) const;

  std::vector<Part> parts_;
  float blend_;
  Vector3 low_{};
  Vector3 high_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SKIN_H_
