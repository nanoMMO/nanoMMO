#include "client/render/shade.h"

#include <algorithm>

namespace nanommo {

Color Shade(Color color, float shade) {
  const auto scaled = [shade](unsigned char value) {
    return static_cast<unsigned char>(
        std::clamp(static_cast<float>(value) * shade, 0.0f, 255.0f));
  };
  return {scaled(color.r), scaled(color.g), scaled(color.b), color.a};
}

}  // namespace nanommo
