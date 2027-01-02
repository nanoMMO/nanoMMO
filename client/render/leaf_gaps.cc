#include "client/render/leaf_gaps.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// Value noise on a grid that leans by 37 degrees, to the side of `lean`, 1 or
// -1. x and y are in cells.
//
// The sine and the cosine of that angle are 3/5 and 4/5. Where `around` is a
// multiple of 5, the grid therefore meets itself after that many cells along x
// and along y, and the corners of a cell are whole fifths along both.
float Leaning(uint32_t seed, float x, float y, int around, int lean) {
  const float side = 0.6f * static_cast<float>(lean);
  const float a = 0.8f * x + side * y;
  const float b = 0.8f * y - side * x;
  const int i = static_cast<int>(std::floor(a));
  const int j = static_cast<int>(std::floor(b));
  const auto corner = [&](int right, int down) {
    const int fifths = 5 * around;
    const auto wrapped = [fifths](int at) {
      return ((at % fifths) + fifths) % fifths;
    };
    const int k = i + right;
    const int l = j + down;
    return Fraction(Hash(seed, wrapped(4 * k - 3 * lean * l),
                         wrapped(3 * lean * k + 4 * l)));
  };
  const auto smooth = [](float t) { return t * t * (3.0f - 2.0f * t); };
  const float u = smooth(a - static_cast<float>(i));
  const float v = smooth(b - static_cast<float>(j));
  return std::lerp(std::lerp(corner(0, 0), corner(1, 0), u),
                   std::lerp(corner(0, 1), corner(1, 1), u), v);
}

}  // namespace

std::vector<unsigned char> LeafGaps::Drawn() {
  // Cells of 51 and 22 cm.
  constexpr int kWide = 40;
  constexpr int kFine = 95;
  std::vector<unsigned char> texels;
  texels.reserve(static_cast<std::size_t>(kSide) * kSide);
  for (int row = 0; row < kSide; ++row) {
    for (int column = 0; column < kSide; ++column) {
      const auto noise = [&](uint32_t seed, int cells, int lean) {
        const float each = static_cast<float>(cells) / kSide;
        return Leaning(seed, each * static_cast<float>(column),
                       each * static_cast<float>(row), cells, lean);
      };
      const float value =
          0.62f * noise(1, kWide, 1) + 0.38f * noise(2, kFine, -1);
      texels.push_back(static_cast<unsigned char>(255.0f * value));
    }
  }
  return texels;
}

LeafGaps::LeafGaps() {
  std::vector<unsigned char> texels = Drawn();
  texture_ =
      LoadTextureFromImage({.data = texels.data(),
                            .width = kSide,
                            .height = kSide,
                            .mipmaps = 1,
                            .format = PIXELFORMAT_UNCOMPRESSED_GRAYSCALE});
  SetTextureFilter(texture_, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(texture_, TEXTURE_WRAP_REPEAT);
}

LeafGaps::~LeafGaps() { UnloadTexture(texture_); }

}  // namespace nanommo
