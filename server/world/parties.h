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

  /// Disbands a party of one, unless it's kept. Returns its id, or 0.
  uint32_t Leave(uint32_t player);

  /// Returns the players they had invited.
  std::vector<uint32_t> Forget(uint32_t player);

  /// Returns the players whose invitation expired.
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
