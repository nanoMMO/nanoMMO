#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_MECHANISMS_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_MECHANISMS_H_

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/castle/parts.h"
#include "common/content/dungeon.pb.h"
#include "common/content/world.pb.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// What the stages of a dungeon move, as protocol::Dungeon has them.
///
/// ```
///   stage     0          1            2          3
///   door      after 1    after 2                 after 4
///   devices              4 braziers              4 bells
///             cleared 1  the first door is up, the braziers can be lit
/// ```
class Mechanisms {
 public:
  /// Seconds for a gate to go up.
  static constexpr float kRaise = 3.2f;

  /// `land` is LandAt() for the middle, and `lamps` are those of the Castle and
  /// light the pieces.
  Mechanisms(const world::Land& land, const std::vector<Lamp>& lamps);
  ~Mechanisms();

  Mechanisms(const Mechanisms&) = delete;
  Mechanisms& operator=(const Mechanisms&) = delete;

  /// `at_once` skips the motion, for who arrives.
  void Update(float seconds, const protocol::Dungeon& shown, bool at_once);

  void Draw(const Material& material,
            const std::function<bool(const BoundingBox&)>& shown,
            const std::function<void(const Mesh&, const Material&,
                                     const Matrix&)>& draw) const;

  /// Those of the braziers that burn.
  void Lights(Vector3 at, float clock, std::vector<PointLight>& lights) const;

  /// Something that started to move or to burn since the last Update().
  struct Heard {
    enum class Kind { kGate, kFire, kBell };
    Kind kind = Kind::kGate;
    Vector3 at{};
    /// Height of a bell in meters.
    float size = 0.0f;
  };
  std::span<const Heard> heard() const { return heard_; }

 private:
  struct Gate {
    int after = 0;
    Vector3 at{};
    float lift = 0.0f;
    float raised = 0.0f;
    Mesh mesh{};
    BoundingBox box{};
  };
  struct Placed {
    dungeon::Device::Kind kind = dungeon::Device::BRAZIER;
    int stage = 0;
    /// In the stage, from 0.
    int number = 0;
    Vector3 at{};
    float size = 0.0f;
    /// Of a brazier's fire, from 0 to 1.
    float burning = 0.0f;
    /// Seconds since a bell was rung.
    float rung = 1000.0f;
    Mesh still{};
    /// The fire or the bell.
    Mesh live{};
    BoundingBox box{};
  };

  std::vector<Gate> gates_;
  std::vector<Placed> devices_;
  std::vector<Heard> heard_;
  int cleared_ = 0;
  uint32_t uses_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_MECHANISMS_H_
