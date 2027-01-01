#ifndef NANOMMO_CLIENT_FIGURES_STRAPS_H_
#define NANOMMO_CLIENT_FIGURES_STRAPS_H_

#include <array>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/skin.h"

namespace nanommo {

/// A place on a figure in the bind pose, before a face gives it a normal.
struct SkinSpot {
  Vector3 at{};
  /// Unit vector away from the axis of what it's on.
  Vector3 out{};
  std::array<unsigned char, 4> bones{};
  std::array<float, 4> weights{};
};

/// Faces that share their corners.
class SkinSheet {
 public:
  int Add(const SkinSpot& spot);

  /// Wound to face toward `out`.
  void Add(int a, int b, int c, Vector3 out, Color color);
  void Add(int a, int b, int c, int d, Vector3 out, Color color);

  /// Adds three corners a triangle, with smooth normals short of a crease.
  void Take(figures::Surface surface, std::vector<SkinCorner>& corners) const;

 private:
  struct Face {
    std::array<int, 3> corners;
    Vector3 normal;
    float area;
    Color color;
  };

  std::vector<SkinSpot> spots_;
  std::vector<std::vector<int>> around_;
  std::vector<Face> faces_;
};

/// A place along a strap, with unit vectors out of the surface, along the strap
/// and across it.
struct StrapPlace {
  SkinSpot spot;
  Vector3 normal{};
  Vector3 along{};
  Vector3 side{};
};

/// A strap through the places, `width` wide and `height` off the surface. With
/// `loop` the last place joins the first.
void LayStrap(std::span<const StrapPlace> places, float width, float height,
              Color color, figures::Surface surface,
              std::vector<SkinCorner>& corners, bool loop = false);

/// A frame across the strap, with a prong. `metre` is a meter in model units.
void AddBuckle(const StrapPlace& place, float width, float height, float metre,
               Color color, std::vector<SkinCorner>& corners);

void AddStud(const StrapPlace& place, float radius, float height, Color color,
             std::vector<SkinCorner>& corners);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_STRAPS_H_
