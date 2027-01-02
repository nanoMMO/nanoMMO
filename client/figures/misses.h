#ifndef NANOMMO_CLIENT_FIGURES_MISSES_H_
#define NANOMMO_CLIENT_FIGURES_MISSES_H_

#include <cstdint>
#include <vector>

#include "client/figures/blows.h"

namespace nanommo {

/// Blows that the server let miss. The client predicts whom a blow strikes, and
/// draws the hit frame later than the event arrives by the delay of the
/// interpolation, which leaves time to take the target out of the contact.
class Misses {
 public:
  void Add(uint32_t player, uint32_t target, bool monster);

  void Update(float seconds);

  /// Takes the targets that were missed out of the contact, with one miss for
  /// each of them.
  void TakeFrom(Contact& contact);

 private:
  struct Missed {
    uint32_t player = 0;
    uint32_t target = 0;
    bool monster = false;
    /// In seconds.
    float age = 0.0f;
  };

  bool Take(uint32_t player, uint32_t target, bool monster);

  std::vector<Missed> missed_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_MISSES_H_
