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
};

float Density(const std::vector<Solid>& solids, Vector3 p, float blend);

Vector3 OntoSkin(const std::vector<Solid>& solids, Vector3 p, float blend);

std::vector<SkinCorner> Skin(const std::vector<Solid>& solids, float blend);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SKIN_H_
