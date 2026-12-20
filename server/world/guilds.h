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

/// Whether a guild may be called that: 3 to 24 letters, with single spaces
/// between words, or an InvalidArgument error that says what's wrong.
absl::Status CheckGuildName(std::string_view name);

/// The guild a character is in, and its rank there.
struct Membership {
  uint32_t guild = 0;
  std::string name;
  protocol::Rank rank = protocol::RANK_MEMBER;
};

/// What leaving a guild did.
struct Left {
  uint32_t guild = 0;
  std::string name;
  /// Who leads it now, when the one who left led it, and someone's still in
  /// it, by their character's id and name.
  uint32_t successor = 0;
  std::string successor_name;
  /// Whether they were the last one in it, so it's gone.
  bool ended = false;
};

/// What a change to another member of a guild did, for the news.
struct Changed {
  uint32_t guild = 0;
  std::string guild_name;
  /// The member it changed, by their name.
  std::string player_name;
};

/// The character leaves their guild, which the longest member leads next,
/// officers first, and the last one out ends. Errors are NotFound or
/// FailedPrecondition at war, and it joins the caller's transaction.
absl::StatusOr<Left> LeaveGuild(Database& database, uint32_t player);

/// Guilds and members in MySQL, a guild in one world and a character in one
/// guild. A guild changes for others than the actor, which keeps it in MySQL
/// transactions, while expiring invitations and war asks live in Redis.
class Guilds {
 public:
  /// How many characters a guild can have.
  static constexpr int kMostMembers = 100;
  /// How long an invitation waits for an answer.
  static constexpr std::chrono::seconds kInvitationLife{60};
  /// How long a guild's ask to war waits for the other's yes.
  static constexpr std::chrono::seconds kWarAskLife{60};
  /// How long a war lasts, from the yes.
  static constexpr std::chrono::minutes kWarLength{30};

  Guilds(Database& database, Redis& redis)
      : database_(database), redis_(redis) {}

  /// The guild the character is in, or a NotFound error for none.
  absl::StatusOr<Membership> Of(uint32_t player);

  /// A new guild in the world, founded and led by the character. Errors are
  /// InvalidArgument for a bad name and AlreadyExists for a taken name or a
  /// character already in a guild.
  absl::StatusOr<Membership> Create(const std::string& world, uint32_t player,
                                    const std::string& name);

  /// Asks the player to join the asker's guild, as an officer or leader may,
  /// and returns it. Errors are NotFound without a guild, PermissionDenied for
  /// a member, AlreadyExists for a recent ask.
  absl::StatusOr<Membership> Invite(uint32_t from, uint32_t player);

  /// The player joins the guild that asked them, as a member. Errors are
  /// NotFound for a missing or expired ask or a gone guild, AlreadyExists when
  /// in a guild and ResourceExhausted when it's full.
  absl::StatusOr<Membership> Accept(uint32_t player);

  /// The player says no to the guild that asked, so that another can ask.
  absl::Status Decline(uint32_t player);

  /// The player leaves their guild, as LeaveGuild says, in a transaction.
  absl::StatusOr<Left> Leave(uint32_t player);

  /// The leader makes a member an officer, or an officer a member. Errors are
  /// PermissionDenied for a non-leader, NotFound for a player outside the guild
  /// and InvalidArgument for a rank they can't give.
  absl::StatusOr<Changed> SetRank(uint32_t from, uint32_t player,
                                  protocol::Rank rank);

  /// Removes a player of lower rank from the asker's guild, leaders removing
  /// officers and members, officers members. Errors are PermissionDenied,
  /// NotFound for an outsider and FailedPrecondition at war.
  absl::StatusOr<Changed> Kick(uint32_t from, uint32_t player);

  /// The leader ends their guild for all in it, which frees its name, and
  /// returns it. Errors are PermissionDenied for a non-leader and
  /// FailedPrecondition at war.
  absl::StatusOr<Membership> Disband(uint32_t from);

  /// Who's in the guild, the highest rank first, and by name, as MySQL has
  /// them: their levels are a few seconds behind a world's, and none of them
  /// online, which only a world knows.
  absl::StatusOr<std::vector<protocol::GuildMember>> Roster(uint32_t guild);

  /// The leader asks the named guild (case aside) to war, or accepts its ask of
  /// the last minute, starting the war. Errors are NotFound, PermissionDenied,
  /// InvalidArgument, AlreadyExists, FailedPrecondition.
  absl::StatusOr<War> AskToWar(const std::string& world, uint32_t from,
                               const std::string& name);

  /// The world's wars that haven't ended, with each side's kills, as MySQL
  /// has them.
  absl::StatusOr<std::vector<War>> Wars(const std::string& world);

 private:
  /// The leader of the guild the war's challenged says yes to the
  /// challenger's ask, and the war starts, in a transaction.
  absl::StatusOr<War> StartWar(const std::string& world, uint32_t from,
                               War war);

  Database& database_;
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_GUILDS_H_
