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

  /// Index of the land behind the gate in reach.
  std::optional<int> offer() const { return taken_ ? std::nullopt : offer_; }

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

/// Prompt with the key and the name of a land, over a point in the world.
/// Returns true if clicked.
bool DrawPrompt(const Land& to, Vector3 over, const Camera3D& camera,
                bool touch);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_THRESHOLD_H_
