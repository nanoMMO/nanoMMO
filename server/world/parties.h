#ifndef NANOMMO_SERVER_WORLD_PARTIES_H_
#define NANOMMO_SERVER_WORLD_PARTIES_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

inline constexpr std::size_t kMaxParty = 40;

inline constexpr std::chrono::seconds kPartyInvitation{60};

/// The leader comes first.
struct Party {
  std::vector<uint32_t> members;
};

/// In-memory parties. Logging out leaves the party.
class Parties {
 public:
  using Time = std::chrono::steady_clock::time_point;

  const std::map<uint32_t, Party>& all() const { return parties_; }

  uint32_t Of(uint32_t player) const;

  uint32_t InvitedBy(uint32_t player) const;

  uint32_t Start(uint32_t leader);

  /// Returns false if the party is full.
  bool Join(uint32_t party, uint32_t player, bool lead);

  /// Exempts the party from being disbanded with one member left.
  void Keep(uint32_t party) { kept_ = party; }

  absl::Status Invite(uint32_t from, uint32_t to, Time now);

  /// Joins the inviter's party, creating it if needed.
  absl::StatusOr<uint32_t> Accept(uint32_t player, Time now);

  uint32_t Decline(uint32_t player);

  /// Puts the players of a dungeon who are in no party in the one that somebody
  /// there is in, or in a new one led by the first, up to kMaxParty. The party
  /// of a guild at war takes nobody in that way.
  void Share(uint32_t dungeon, std::span<const uint32_t> players);

  /// Whether Share() put the player in their party.
  bool Shares(uint32_t player) const { return shared_.contains(player); }

  /// Share() leaves the player out in this dungeon from now on.
  void StayOut(uint32_t player, uint32_t dungeon);

  /// Returns the players in a party for a dungeon that isn't in `open`.
  std::vector<uint32_t> Finished(const std::set<uint32_t>& open);

  /// The members of a guild at war who have yet to come to the party, as many
  /// as it has room for. Empty for one member alone.
  std::vector<uint32_t> Called(uint32_t guild,
                               std::span<const uint32_t> members) const;

  /// Puts a player without a party in that of their guild at war. The first one
  /// leads.
  void Muster(uint32_t guild, uint32_t player);

  /// Whether Muster() put the player in their party.
  bool Musters(uint32_t player) const { return mustered_.contains(player); }

  /// Called() leaves the player out until the war of the guild is over.
  void StayHome(uint32_t player, uint32_t guild);

  /// Returns the players in the party of a guild that isn't in `at_war`.
  std::vector<uint32_t> Discharged(const std::set<uint32_t>& at_war);

  /// Disbands a party of one, unless it's kept. Returns the id, or 0.
  uint32_t Leave(uint32_t player);

  /// Returns the players they had invited.
  std::vector<uint32_t> Forget(uint32_t player);

  /// Returns the players whose invitation expired.
  std::vector<uint32_t> Expire(Time now);

 private:
  /// Of a guild at war, or 0.
  uint32_t PartyOf(uint32_t guild) const;

  struct Invitation {
    uint32_t from = 0;
    Time until;
  };

  std::map<uint32_t, Party> parties_;
  std::map<uint32_t, uint32_t> of_;
  std::map<uint32_t, Invitation> invitations_;
  /// Dungeon ids by player.
  std::map<uint32_t, uint32_t> shared_;
  std::map<uint32_t, uint32_t> out_;
  /// Parties of the guilds at war, which end before the war with their last two
  /// members.
  std::map<uint32_t, uint32_t> of_guild_;
  /// Guild ids by player.
  std::map<uint32_t, uint32_t> mustered_;
  std::map<uint32_t, uint32_t> home_;
  uint32_t next_ = 1;
  uint32_t kept_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_PARTIES_H_
