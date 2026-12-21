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

/// As many as a stream's town has viewers.
inline constexpr std::size_t kMaxParty = 40;

inline constexpr std::chrono::seconds kPartyInvitation{60};

/// Its leader comes first.
struct Party {
  std::vector<uint32_t> members;
};

/// Kept in memory, with a player in their party until they log out.
class Parties {
 public:
  using Time = std::chrono::steady_clock::time_point;

  const std::map<uint32_t, Party>& all() const { return parties_; }

  uint32_t Of(uint32_t player) const;

  uint32_t InvitedBy(uint32_t player) const;

  uint32_t Start(uint32_t leader);

  /// Returns false when the party's full.
  bool Join(uint32_t party, uint32_t player, bool lead);

  /// Keeps the party going with one player, as the stream's does.
  void Keep(uint32_t party) { kept_ = party; }

  absl::Status Invite(uint32_t from, uint32_t to, Time now);

  /// Joins whoever asked, whose party starts if they were in none.
  absl::StatusOr<uint32_t> Accept(uint32_t player, Time now);

  uint32_t Decline(uint32_t player);

  /// Ends the party once one is left, unless it's kept. Returns its id, or 0.
  uint32_t Leave(uint32_t player);

  /// Returns the players they'd invited.
  std::vector<uint32_t> Forget(uint32_t player);

  /// Returns who the expired invitations were to.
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
