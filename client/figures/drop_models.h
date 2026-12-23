#ifndef NANOMMO_CLIENT_FIGURES_DROP_MODELS_H_
#define NANOMMO_CLIENT_FIGURES_DROP_MODELS_H_

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/characters.h"
#include "client/figures/lying_drops.h"
#include "client/render/triangles.h"
#include "common/content/items.h"

namespace nanommo {

/// Turns an item from how it is held or worn to how it lies on the ground,
/// with its lowest point at y = 0 and its middle at x = z = 0.
///
/// ```
///   weapon, bone, fish    flat, along z, tipped onto its points of contact
///   flask                 on its side
///   shield                on its back
///   tunic, trousers       on their back, flattened
///   cloak                 rolled up
///   cap, boots, pet       upright
/// ```
///
/// A thin weapon is thickened.
void LayDown(const items::Item& item, Characters::ItemFaces& faces);

/// How a weapon sticks in the ground by its head, from how it lies. Identity
/// for another item.
Matrix HeadDown(const items::Item& item, const BoundingBox& lying);

/// Grows with the amount in three steps.
std::vector<Face> CoinHeap(uint32_t gold);

/// Draws the drops, one mesh per kind of drop.
class DropModels {
 public:
  using FacesOf = std::function<Characters::ItemFaces(uint32_t item)>;
  using Filter = std::function<bool(Vector3)>;

  /// The shader is world.vert with world.frag. Meshes are built on first use.
  DropModels(ItemTable items, FacesOf faces, Shader shader);
  ~DropModels();

  DropModels(const DropModels&) = delete;
  DropModels& operator=(const DropModels&) = delete;

  struct Work {
    int draws = 0;
    int triangles = 0;
  };
  Work Draw(const std::vector<LyingDrop>& drops, const Filter& shown) const;

  /// The stars that run over them, turned to the camera.
  Work DrawGlints(const std::vector<LyingDrop>& drops, const Camera3D& camera,
                  const Filter& shown) const;

  /// Height of its top over the ground, in meters.
  float TopOf(const LyingDrop& drop) const;

 private:
  struct Shape {
    Mesh mesh{};
    std::optional<Mesh> glowing;
    float light = 0.0f;
    BoundingBox box{};
    Matrix planted{};
    float planted_top = 0.0f;
  };

  /// Item and copies, or 0 and the step of the heap.
  using Key = std::pair<uint32_t, int>;

  const Shape& Of(const LyingDrop& drop) const;
  static Matrix At(const LyingDrop& drop, const Shape& shape);
  void Begin() const;
  void Place(const Matrix& at) const;
  void Light(float emission) const;
  void End() const;

  ItemTable items_;
  FacesOf faces_;
  Shader shader_;
  int emission_;
  int rimmed_;
  Mesh star_{};
  mutable std::map<Key, Shape> shapes_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_DROP_MODELS_H_
