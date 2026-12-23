#include "common/terrain/height_field.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace nanommo {

namespace {

float At(const HeightField& field, const std::vector<float>& values, float x,
         float z) {
  const float east = (x - field.x0) / field.cell;
  const float south = (z - field.z0) / field.cell;
  const int i =
      std::clamp(static_cast<int>(std::floor(east)), 0, field.across - 2);
  const int j =
      std::clamp(static_cast<int>(std::floor(south)), 0, field.down - 2);
  const std::size_t nw = static_cast<std::size_t>(j) * field.across + i;
  const std::size_t sw = nw + field.across;
  return InCell(std::clamp(east - static_cast<float>(i), 0.0f, 1.0f),
                std::clamp(south - static_cast<float>(j), 0.0f, 1.0f),
                values[nw], values[nw + 1], values[sw], values[sw + 1]);
}

}  // namespace

bool HeightField::Has(float x, float z) const {
  return x >= x0 && x <= x1() && z >= z0 && z <= z1() &&
         At(*this, outs, x, z) <= 0.0f;
}

float HeightField::Height(float x, float z) const {
  return At(*this, heights, x, z);
}

}  // namespace nanommo
