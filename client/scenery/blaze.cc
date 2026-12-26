#include "client/scenery/blaze.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

#include <raymath.h>

#include "client/figures/held_poses.h"

namespace nanommo {

namespace {

constexpr int kMostTriangles = 4000;

// Meters, of a player.
constexpr float kTall = 1.8f;

// Where a tongue stands on the body, in meters along it from the waist, to the
// side and toward the camera, with its height as a share of the figure's. The
// large ones burn behind the body, which stays dark before them.
struct Tongue {
  float along;
  float aside;
  float near;
  float tall;
};
constexpr std::array<Tongue, 7> kTongues = {{{-0.55f, 0.12f, -0.3f, 0.42f},
                                             {-0.1f, -0.2f, -0.3f, 0.56f},
                                             {0.3f, 0.2f, -0.3f, 0.5f},
                                             {0.62f, -0.04f, -0.3f, 0.42f},
                                             {-0.8f, -0.1f, 0.2f, 0.16f},
                                             {-0.3f, 0.12f, 0.2f, 0.2f},
                                             {0.3f, -0.18f, 0.2f, 0.18f}}};

// Half widths of a tongue from its foot to its tip, as shares of its widest.
constexpr std::array<float, 7> kOutline = {0.5f,  0.92f, 1.0f, 0.82f,
                                           0.54f, 0.26f, 0.0f};

struct Layer {
  Color color;
  float size;
  // Meters toward the camera.
  float near;
};
// An alpha of 249 has world.frag draw a color unlit.
constexpr std::array<Layer, 3> kLayers = {
    {{{44, 18, 34, 255}, 1.0f, 0.0f},
     {{214, 84, 22, 249}, 0.72f, 0.03f},
     {{250, 206, 128, 249}, 0.4f, 0.06f}}};

}  // namespace

Blaze::Blaze(Shader shader) : mesh_(kMostTriangles, shader) {}

void Blaze::Update(const std::vector<Figure>& figures, const Camera3D& camera,
                   const std::function<float(float x, float z)>& surface,
                   float seconds, const Territory& territory) {
  clock_ += seconds;
  held_ += seconds;
  if (held_ < 1.0f / kPosesASecond && mesh_.triangles() > 0) {
    return;
  }
  held_ = 0.0f;
  mesh_.Clear();
  const Vector3 toward =
      Vector3Normalize(Vector3Subtract(camera.position, camera.target));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct({0.0f, 1.0f, 0.0f}, toward));
  for (const Figure& figure : figures) {
    if (!figure.burning || figure.charred <= 0.0f || figure.dissolve >= 1.0f ||
        !territory.Has(figure.position.x, figure.position.z)) {
      continue;
    }
    const float phase = 2.3f * static_cast<float>(figure.id % 64);
    const float share = std::min(4.0f * figure.charred, 1.0f);
    for (std::size_t i = 0; i < kTongues.size(); ++i) {
      const Tongue& tongue = kTongues[i];
      const float own = phase + 1.7f * static_cast<float>(i);
      const float tall = share * kTall * tongue.tall *
                         (0.78f + 0.22f * std::sin(5.3f * clock_ + 2.0f * own));
      const float wide = 0.24f * tall + 0.05f;
      const float bend = 0.34f * tall * std::sin(3.1f * clock_ + own);
      Vector3 foot = Vector3Add(OnBody(figure, tongue.along),
                                Vector3Scale(right, tongue.aside));
      if (figure.lava) {
        foot.y = std::max(foot.y, surface(foot.x, foot.z)) - 0.06f;
      }
      for (const Layer& layer : kLayers) {
        const Vector3 base =
            Vector3Add(foot, Vector3Scale(toward, tongue.near + layer.near));
        const auto at = [&](std::size_t row, float side) {
          const float up = static_cast<float>(row) / (kOutline.size() - 1);
          const float aside = bend * up * up * layer.size +
                              side * wide * layer.size * kOutline[row];
          Vector3 place = Vector3Add(base, Vector3Scale(right, aside));
          place.y += up * tall * layer.size;
          return place;
        };
        for (std::size_t row = 0; row + 1 < kOutline.size(); ++row) {
          const Vector3 left_low = at(row, -1.0f);
          const Vector3 right_low = at(row, 1.0f);
          const Vector3 left_high = at(row + 1, -1.0f);
          const Vector3 right_high = at(row + 1, 1.0f);
          mesh_.Add(left_low, right_low, right_high, toward, layer.color);
          if (row + 2 < kOutline.size()) {
            mesh_.Add(left_low, right_high, left_high, toward, layer.color);
          }
        }
      }
    }
  }
  mesh_.Upload();
}

}  // namespace nanommo
