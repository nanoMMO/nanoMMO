#ifndef NANOMMO_CLIENT_FIGURES_LYING_DROPS_H_
#define NANOMMO_CLIENT_FIGURES_LYING_DROPS_H_

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "common/protocol/drops.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A drop as it is drawn.
struct LyingDrop {
  uint32_t id = 0;
  /// 0 for gold.
  uint32_t item = 0;
  /// Of the stack, or coins.
  uint32_t count = 1;
  Vector3 at{};
  Quaternion turn{0.0f, 0.0f, 0.0f, 1.0f};
  float size = 1.0f;
  Vector3 rest{};
  int storey = 0;
  bool lies = false;
  /// Earth, which a weapon sticks in, and not paving or a floor.
  bool soft = false;
  /// Progress of the glint over it, [0, 1], or below 0 without one.
  float glint = -1.0f;
  /// The player may take it.
  bool yours = false;
};

/// Moves the drops on the client.
///
/// ```
///   new, with a monster ----hop kHop, bounce--> lies --taken--> flies, kFlight
///   new, from a bag ------- falls ------------>  |
///   first seen older than kHopWithin ----------->+--gone--> erased
/// ```
class LyingDrops {
 public:
  static constexpr float kHop = 0.5f;
  static constexpr float kBounce = 0.18f;
  static constexpr float kFlight = 0.34f;
  static constexpr float kHopWithin = 1.0f;

  void Update(const SeenDrops& drops,
              const std::vector<SeenDrops::Taken>& taken,
              const std::vector<Figure>& figures, const Terrain& terrain,
              uint32_t you, SeenDrops::Clock::time_point now, float seconds);

  /// Includes those in flight.
  const std::vector<LyingDrop>& shown() const { return shown_; }

  /// Those that ItemAction.pick_up_all takes from `here`.
  std::vector<LyingDrop> Near(Vector3 here, int storey) const;

  /// The first one that the ray hits within `reach` meters of `here`.
  std::optional<LyingDrop> Pick(const Ray& ray, Vector3 here,
                                float reach) const;

  /// Item of each drop that the player took, 0 for gold. Clears the queue.
  std::vector<uint32_t> TakeGathered();

 private:
  struct Resting {
    LyingDrop drop;
    Vector3 from{};
    Quaternion lies{0.0f, 0.0f, 0.0f, 1.0f};
    /// Below 0 before the hop.
    float time = 0.0f;
  };
  struct Flying {
    LyingDrop drop;
    Vector3 from{};
    Quaternion turned{0.0f, 0.0f, 0.0f, 1.0f};
    uint32_t taker = 0;
    float time = 0.0f;
  };

  std::map<uint32_t, Resting> resting_;
  std::vector<Flying> flying_;
  std::vector<LyingDrop> shown_;
  std::vector<uint32_t> gathered_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_LYING_DROPS_H_
