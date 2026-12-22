#ifndef NANOMMO_CLIENT_FIGURES_FOOTING_H_
#define NANOMMO_CLIENT_FIGURES_FOOTING_H_

#include <cstdint>
#include <map>

#include "common/terrain/terrain.h"

namespace nanommo {

/// The heights figures are drawn at, which on a stair go on from where they
/// were. A figure is drawn between two places the server sent, and there the
/// storey of either can have a floor of its own overhead.
class Footing {
 public:
  /// In seconds, how long a figure stays by its last height when the server
  /// has it on a floor far from there, as after a teleport up a tower.
  static constexpr float kDoubt = 0.3f;

  float HeightOf(uint64_t who, float x, float z, int storey,
                 const Terrain& terrain, float seconds);

  /// Forgets those not asked for since the last call.
  void Tidy();

 private:
  struct Last {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float doubt = 0.0f;
    bool asked = false;
  };
  std::map<uint64_t, Last> last_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FOOTING_H_
