#ifndef NANOMMO_CLIENT_FIGURES_CLOAKS_H_
#define NANOMMO_CLIENT_FIGURES_CLOAKS_H_

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include <raylib.h>

#include "client/figures/characters.h"
#include "common/content/items.h"

namespace nanommo {

class Cloth {
 public:
  static constexpr int kAcross = 9;
  static constexpr int kDown = 11;
  /// The rows from the collar over the shoulders, which the body carries.
  static constexpr int kMantle = 3;

  explicit Cloth(const items::Cloak& cloak);

  /// A cloth that isn't `fine` moves in one coarse step.
  void Update(const Torso& torso, Vector3 wind, float seconds,
              bool fine = true);

  void Drop();

  const std::vector<Vector3>& points() const { return points_; }

 private:
  struct Link {
    int a;
    int b;
    float length;
    float pull;
  };

  std::vector<Vector3> shape_;
  std::vector<Vector3> points_;
  std::vector<Vector3> speeds_;
  std::vector<Link> links_;
  float drag_;
  float clock_ = 0.0f;
  Vector3 rear_{};
};

class Cloaks {
 public:
  Cloaks(const ItemTable& items, Shader shader);
  ~Cloaks();

  /// The backs of the mounts are by their riders.
  void Update(const std::vector<Figure>& figures, const Characters& characters,
              const std::map<uint64_t, Limb>& mounts, const Camera3D& camera,
              Vector3 wind, float seconds);

  void Draw(const Figure& figure, Color color) const;

 private:
  struct Worn {
    uint32_t item;
    Cloth cloth;
    std::shared_ptr<Mesh> mesh;
    Vector3 position;
    float yaw;
    float waited = 0.0f;
    float left = 0.0f;
  };

  std::map<uint32_t, items::Look> looks_;
  std::map<uint64_t, Worn> worn_;
  int frame_ = 0;
  std::map<uint32_t, std::shared_ptr<Mesh>> pictures_;
  Material material_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CLOAKS_H_
