#ifndef NANOMMO_CLIENT_FIGURES_IDLES_H_
#define NANOMMO_CLIENT_FIGURES_IDLES_H_

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "google/protobuf/repeated_ptr_field.h"

#include "client/figures/animator.h"
#include "client/figures/rigged.h"
#include "common/content/rig.pb.h"

namespace nanommo {

/// Random number in [0, 1), the same for the same arguments.
float Chance(uint32_t id, uint32_t slot, uint32_t die);

/// Part of a timeline that the id divides unevenly. Times in seconds.
struct Slot {
  /// -1 before the first.
  int index = -1;
  float into = 0.0f;
  /// Until the next one.
  float left = 0.0f;
};

/// Slots of 16 to 30 seconds. The first starts 1 to 3 seconds after a figure
/// stops.
Slot StanceSlot(uint32_t id, float seconds);

/// Fidgets have slots of equal length, and start at a random time in them.
/// `longest` is the length of the longest fidget and `length` of this one.
int FidgetSlot(uint32_t id, float seconds, float longest);
float FidgetStart(uint32_t id, int slot, float length, float longest);

/// What limits the idles of a figure.
struct Hands {
  /// Weapon or shield in the hands of a figure that keeps it there.
  bool full = false;
  /// How far the ready stance has given way to the others, [0, 1].
  float calm = 1.0f;
  /// How far the hands have let go of what goes on the back, [0, 1].
  float free = 1.0f;
  /// Seconds into the ready stance.
  float ready = 0.0f;
  /// Kind of an NPC, 0 for others.
  uint32_t npc = 0;
  /// An NPC that walked or turned before it stood.
  bool stopped = false;
  /// How far an NPC has left the idles for a player, [0, 1].
  float heed = 0.0f;
};

/// How far a hand has let go of a weapon that is on the way to the back, from 0
/// to 1.
float LetsGo(const Stow& stow);

/// `leaving` is for the idle that a figure blends out of.
Hands HandsOf(const Figure& figure, bool weapon, bool off_hand, bool leaving);

/// Picks the idles of a rig.
///
/// ```
///   figure id, seconds standing, Hands
///     |
///     +-- StanceSlot()   --> stance, held for the slot, and the one before
///     +-- FidgetSlot()   --> fidget over it, once per slot
///     +-- Hands.ready    --> ready stance
///     v
///   Moves --> Rigging::Pose()
/// ```
class Idles {
 public:
  struct Playing {
    /// Index into the list of the rig or the body.
    int idle = 0;
    bool mirrored = false;
    float ms = 0.0f;
    float share = 1.0f;

    bool operator==(const Playing&) const = default;
  };

  Idles() = default;
  Idles(const google::protobuf::RepeatedPtrField<rig::Idle>& idles,
        const Rigging& rigging);

  bool empty() const { return idles_.empty(); }

  /// Has a ready stance, which the others wait for.
  bool readies() const { return !ready_.empty(); }

  /// In order of application. A function of the arguments alone.
  std::vector<Playing> At(uint32_t id, float seconds, const Hands& hands) const;

  /// The stance of that name on the last key. Empty for an unknown name.
  std::vector<Playing> Held(std::string_view name) const;

  /// The idle of a pet under the owner's hand. Empty once it's over.
  std::vector<Playing> Petted(float seconds) const;

  PlayedMove MoveOf(const Playing& playing) const;

  /// Share of the sway to keep, which is less during a fidget.
  float Calm(const std::vector<Playing>& playing) const;

  /// Share of an idle that turns the hand of the weapon.
  float Wielding(const std::vector<Playing>& playing) const;

 private:
  struct Idle {
    /// As authored, and mirrored.
    std::array<RiggedMove, 2> moves;
    uint32_t weight = 1;
    bool free_hands = false;
    bool either_side = false;
    int over = -1;
    std::vector<uint32_t> npcs;
    /// Turns the right hand.
    bool wields = false;

    bool For(uint32_t npc) const;
  };

  /// Index of an idle, or -1.
  int Pick(const std::vector<int>& those, uint32_t id, int slot, uint32_t die,
           const Hands& hands, int over) const;
  int StanceOf(uint32_t id, int slot, const Hands& hands) const;
  bool Mirrored(int idle, uint32_t id, int slot, uint32_t die) const;

  std::vector<Idle> idles_;
  /// Indices into idles_.
  std::map<std::string, int, std::less<>> places_;
  std::vector<int> stances_;
  std::vector<int> fidgets_;
  std::vector<int> ready_;
  int petted_ = -1;
  /// Fidgets that come first when an NPC stops.
  std::vector<int> firsts_;
  /// Seconds.
  float longest_ = 0.0f;
  /// The same by kind of NPC, for those that have fidgets of theirs.
  std::map<uint32_t, float> longest_of_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_IDLES_H_
