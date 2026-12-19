#ifndef NANOMMO_SERVER_WORLD_PARTIES_H_
#define NANOMMO_SERVER_WORLD_PARTIES_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

/// The most players a party holds, as many as a stream's town has viewers.
inline constexpr std::size_t kMaxParty = 40;

/// How long an invitation to a party lasts.
inline constexpr std::chrono::seconds kPartyInvitation{60};

/// A party's players, by their ids, its leader first.
struct Party {
  std::vector<uint32_t> members;
};

/// The parties of the players on an instance, kept in memory, which a player
/// leaves as they log out, and the invitations to join one, for a minute.
class Parties {
 public:
  using Time = std::chrono::steady_clock::time_point;

  const std::map<uint32_t, Party>& all() const { return parties_; }

  /// The id of the player's party, or 0 for none.
  uint32_t Of(uint32_t player) const;

  /// Who asked the player to join their party, or 0.
  uint32_t InvitedBy(uint32_t player) const;

  /// A party of one, its leader, who's in none. Returns its id.
  uint32_t Start(uint32_t leader);

  /// Puts a player in none into the party, first, as its leader, or last.
  /// False when the party's full.
  bool Join(uint32_t party, uint32_t player, bool lead);

  /// A party that stays with one player, as the stream's does, which waits
  /// for its viewers.
  void Keep(uint32_t party) { kept_ = party; }

  /// The leader of a party, or a player in none, asks a player in none.
  absl::Status Invite(uint32_t from, uint32_t to, Time now);

  /// The player joins the party of whoever asked them, which starts one, led
  /// by them, while they were in none. Returns the party's id.
  absl::StatusOr<uint32_t> Accept(uint32_t player, Time now);

  /// The player says no. Returns who asked them, or 0.
  uint32_t Decline(uint32_t player);

  /// Takes the player out of their party, which the next player leads, and
  /// which ends once one is left, unless it's kept. Returns its id, or 0.
  uint32_t Leave(uint32_t player);

  /// Drops the invitations to and from a player who's logged out. Returns
  /// those they'd asked.
  std::vector<uint32_t> Forget(uint32_t player);

  /// Drops the invitations that have run out by now. Returns who they were
  /// to.
  std::vector<uint32_t> Expire(Time now);

 private:
  struct Invitation {
    uint32_t from = 0;
    Time until;
  };

  std::map<uint32_t, Party> parties_;
  std::map<uint32_t, uint32_t> of_;
  std::map<uint32_t, Invitation> invitations_;
  uint32_t next_ = 1;
  uint32_t kept_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_PARTIES_H_
