#ifndef NANOMMO_SERVER_WORLD_GUILDS_H_
#define NANOMMO_SERVER_WORLD_GUILDS_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/protocol/nanommo.pb.h"
#include "server/storage/database.h"
#include "server/storage/redis.h"
#include "server/world/wars.h"

namespace nanommo {

/// 3 to 24 letters, with single spaces between words.
absl::Status CheckGuildName(std::string_view name);

struct Membership {
  uint32_t guild = 0;
  std::string name;
  protocol::Rank rank = protocol::RANK_MEMBER;
};

struct Left {
  uint32_t guild = 0;
  std::string name;
  /// The new leader, when the one who left led it and it goes on.
  uint32_t successor = 0;
  std::string successor_name;
  bool ended = false;
};

struct Changed {
  uint32_t guild = 0;
  std::string guild_name;
  std::string player_name;
};

/// The leader's place goes to the member there longest, officers first.
/// Joins the caller's transaction. An error if the guild's at war.
absl::StatusOr<Left> LeaveGuild(Database& database, uint32_t player);

/// MySQL has the guilds, as they change for others than the one who acts.
/// Invitations and asks to war are in Redis, where they expire.
class Guilds {
 public:
  static constexpr int kMostMembers = 100;
  static constexpr std::chrono::seconds kInvitationLife{60};
  static constexpr std::chrono::seconds kWarAskLife{60};
  static constexpr std::chrono::minutes kWarLength{30};

  Guilds(Database& database, Redis& redis)
      : database_(database), redis_(redis) {}

  absl::StatusOr<Membership> Of(uint32_t player);

  absl::StatusOr<Membership> Create(const std::string& world, uint32_t player,
                                    const std::string& name);

  absl::StatusOr<Membership> Invite(uint32_t from, uint32_t player);

  absl::StatusOr<Membership> Accept(uint32_t player);

  absl::Status Decline(uint32_t player);

  /// As LeaveGuild, in a transaction.
  absl::StatusOr<Left> Leave(uint32_t player);

  absl::StatusOr<Changed> SetRank(uint32_t from, uint32_t player,
                                  protocol::Rank rank);

  absl::StatusOr<Changed> Kick(uint32_t from, uint32_t player);

  absl::StatusOr<Membership> Disband(uint32_t from);

  /// The highest rank first. Levels are a few seconds behind the world's.
  absl::StatusOr<std::vector<protocol::GuildMember>> Roster(uint32_t guild);

  /// A yes to the other guild's ask, if there's one, starts the war.
  absl::StatusOr<War> AskToWar(const std::string& world, uint32_t from,
                               const std::string& name);

  absl::StatusOr<std::vector<War>> Wars(const std::string& world);

 private:
  absl::StatusOr<War> StartWar(const std::string& world, uint32_t from,
                               War war);

  Database& database_;
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_GUILDS_H_
