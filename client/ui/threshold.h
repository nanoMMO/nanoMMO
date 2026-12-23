#ifndef NANOMMO_CLIENT_UI_THRESHOLD_H_
#define NANOMMO_CLIENT_UI_THRESHOLD_H_

#include <cstdint>
#include <optional>

#include <raylib.h>

#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The way through a gate, from the offer in reach to the request.
///
/// ```
///           in reach          Ask()          kTaking
///  far away ---------> offer -------> taken ---------> request to the server
///     |                                 ^                 | refused, kPatience
///     +-- Ask(), walks to the gate -----+      offer <----+
/// ```
class Threshold {
 public:
  /// Seconds.
  static constexpr float kTaking = 0.6f;
  static constexpr float kPatience = 1.0f;

  /// Returns the land to ask the server for, once per Ask().
  std::optional<uint32_t> Update(float seconds, int land, Place at, bool dead);

  /// Out of reach, waits until Cancel().
  void Ask(const Gate& gate);

  /// Gives up a gate that isn't in reach.
  void Cancel() { wanted_.reset(); }

  /// Index of the land behind the gate in reach. Loot in reach comes first,
  /// since both take the same key.
  std::optional<int> Offered(bool loot) const;

  /// From the start of kTaking until the player is in another land or refused.
  bool taken() const { return taken_.has_value(); }

 private:
  int land_ = -1;
  std::optional<int> offer_;
  std::optional<int> wanted_;
  /// Seconds.
  std::optional<float> taken_;
  int to_ = 0;
};

/// With its lower edge at `under`. True when it is clicked or tapped.
bool DrawPrompt(const Land& to, Vector2 under, bool touch);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_THRESHOLD_H_
