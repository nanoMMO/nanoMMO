#ifndef NANOMMO_CLIENT_NET_REHEARSAL_H_
#define NANOMMO_CLIENT_NET_REHEARSAL_H_

#include <cstdint>
#include <memory>
#include <vector>

#include "absl/status/status.h"

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/world/units.h"
#include "server/world/world.h"

namespace nanommo {

/// The character of `--view` and a creature for it to strike, by the rules of
/// the game in a World of the two. Each take is a new World.
class Rehearsal {
 public:
  /// Player id of the character in the snapshots.
  static constexpr uint32_t kId = 2;

  /// Meters. The farthest that a target stands.
  static constexpr float kFar = 10.0f;

  Rehearsal(const Content& content, const Terrain& terrain, int land);

  /// Goes on with the character of an earlier rehearsal, in what it wears.
  void Follow(const Rehearsal& earlier);
  /// Puts the item in the slot, or takes it off if it's there.
  absl::Status Wear(items::Slot slot, uint32_t item);
  bool Wears(items::Slot slot, uint32_t item) const;

  /// Starts a take at this place, against a creature of the kind `target`.
  /// `which` is the id of a skill or an EmoteSkill(), for MOTION_SKILL. The
  /// creature stands within `farthest` meters.
  absl::Status Begin(Place at, uint32_t target, protocol::Motion motion,
                     uint32_t which, float farthest = kFar);
  /// The movement keys, which come before a walk or a run.
  void Steer(const protocol::Input& keys) { keys_ = keys; }
  void Ride();
  /// An attack goes on with its combo while it repeats.
  void Step(float seconds, bool repeats);

  /// The attack, the skill or the emote is over.
  bool done() const { return done_; }
  Position at() const { return At(character()); }

  void Show(protocol::World& world) const;
  std::vector<protocol::Event> TakeEvents();

 private:
  /// Keeps the counts that tell clients of a new cast or dash.
  void Count(const Player& before);
  const Player& character() const { return world_->players().at(kId); }
  const items::Weapon* weapon() const;
  bool dead() const { return motion_ == protocol::MOTION_DEAD && !done_; }

  std::shared_ptr<const Content> content_;
  Terrain terrain_;
  std::shared_ptr<Paths> paths_;
  std::unique_ptr<World> world_;
  /// As it enters the next take.
  Player player_;
  protocol::Input keys_;
  protocol::Motion motion_ = protocol::MOTION_IDLE;
  uint32_t which_ = 0;
  /// Player::casts as the take began.
  uint32_t casts_ = 0;
  /// Radians, on a round of kRing.
  float yaw_ = 0.0f;
  /// Seconds.
  float lain_ = 0.0f;
  bool done_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_REHEARSAL_H_
