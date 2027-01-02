#include "server/storage/guilds.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/ascii.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"

#include "common/protocol/messages.h"
#include "server/world/inventory.h"
#include "server/world/levels.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

// Redis key of a player's pending invitation. The value is the guild id.
std::string InvitationOf(uint32_t player) {
  return absl::StrCat("guild_invite:", player);
}

std::string WarAskOf(const std::string& world, uint32_t guild, uint32_t enemy) {
  return absl::StrCat("war_ask:", world, ":", guild, ":", enemy);
}

// A guild can be in one war at a time.
absl::Status NeitherAtWar(Database& database, uint32_t ours, uint32_t theirs,
                          std::string_view their_name) {
  const std::string a = absl::StrCat(ours);
  const std::string b = absl::StrCat(theirs);
  const absl::StatusOr<Result> wars = database.Run(
      "SELECT challenger, challenged FROM guild_wars WHERE ends_at > NOW() "
      "AND (challenger IN (?, ?) OR challenged IN (?, ?))",
      {a, b, a, b});
  if (!wars.ok()) {
    return wars.status();
  }
  for (const std::vector<std::string>& war : wars->rows) {
    if (war[0] == a || war[1] == a) {
      return Refusal(absl::StatusCode::kFailedPrecondition,
                     Msg("Your guild is at war already."));
    }
  }
  if (!wars->rows.empty()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 is at war already.", Name(their_name)));
  }
  return absl::OkStatus();
}

// No leaving during a war. The caller has locked the guild row, which blocks a
// concurrent StartWar.
absl::Status NotAtWar(Database& database, uint32_t guild, const Sentence& why) {
  const std::string id = absl::StrCat(guild);
  const absl::StatusOr<Result> wars = database.Run(
      "SELECT id FROM guild_wars WHERE ends_at > NOW() "
      "AND (challenger = ? OR challenged = ?)",
      {id, id});
  if (!wars.ok()) {
    return wars.status();
  }
  if (!wars->rows.empty()) {
    return Refusal(absl::StatusCode::kFailedPrecondition, why);
  }
  return absl::OkStatus();
}

absl::StatusOr<protocol::Rank> RankIn(Database& database, uint32_t guild,
                                      uint32_t player) {
  const absl::StatusOr<Result> member = database.Run(
      "SELECT grade FROM guild_members WHERE player = ? AND guild = ? "
      "FOR UPDATE",
      {absl::StrCat(player), absl::StrCat(guild)});
  if (!member.ok()) {
    return member.status();
  }
  int grade = 0;
  if (member->rows.empty()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("They're not in your guild."));
  }
  if (!absl::SimpleAtoi(member->rows.front()[0], &grade) ||
      !protocol::Rank_IsValid(grade)) {
    return absl::InternalError("a grade that isn't a rank");
  }
  return static_cast<protocol::Rank>(grade);
}

// Locks the guild row, then reads the member again, who may have changed.
absl::StatusOr<Membership> LockFor(Database& database, uint32_t player) {
  Membership membership;
  const absl::StatusOr<Result> in =
      database.Run("SELECT guild FROM guild_members WHERE player = ?",
                   {absl::StrCat(player)});
  if (!in.ok()) {
    return in.status();
  }
  if (in->rows.empty() ||
      !absl::SimpleAtoi(in->rows.front()[0], &membership.guild)) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You're in no guild."));
  }
  const absl::StatusOr<Result> guild =
      database.Run("SELECT name FROM guilds WHERE id = ? FOR UPDATE",
                   {absl::StrCat(membership.guild)});
  if (!guild.ok()) {
    return guild.status();
  }
  const absl::StatusOr<protocol::Rank> rank =
      RankIn(database, membership.guild, player);
  if (guild->rows.empty() || absl::IsNotFound(rank.status())) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You're in no guild."));
  }
  if (!rank.ok()) {
    return rank.status();
  }
  membership.name = guild->rows.front()[0];
  membership.rank = *rank;
  return membership;
}

// The caller has locked the guild row.
absl::StatusOr<uint32_t> GoldIn(Database& database, uint32_t guild) {
  const absl::StatusOr<Result> rows = database.Run(
      "SELECT gold FROM guilds WHERE id = ? FOR UPDATE", {absl::StrCat(guild)});
  if (!rows.ok()) {
    return rows.status();
  }
  uint32_t gold = 0;
  if (rows->rows.empty() || !absl::SimpleAtoi(rows->rows.front()[0], &gold)) {
    return absl::InternalError("a guild without a number of gold");
  }
  return gold;
}

// A row that News() returns until the saver has written a bag with it.
absl::Status PayOut(Database& database, uint32_t guild, uint32_t player,
                    uint32_t gold) {
  return database
      .Run(
          "INSERT INTO guild_gold (id, guild, player, gold) "
          "VALUES (?, ?, ?, ?)",
          {absl::StrCat(NewSerial()), absl::StrCat(guild), absl::StrCat(player),
           absl::StrCat(-int64_t{gold})})
      .status();
}

// Pays the bank out to the last member and deletes the guild. Returns the gold.
absl::StatusOr<uint32_t> EndGuild(Database& database, uint32_t guild,
                                  uint32_t last) {
  const absl::StatusOr<uint32_t> gold = GoldIn(database, guild);
  if (!gold.ok()) {
    return gold.status();
  }
  if (*gold > 0) {
    if (const absl::Status paid = PayOut(database, guild, last, *gold);
        !paid.ok()) {
      return paid;
    }
  }
  const absl::StatusOr<Result> ended =
      database.Run("DELETE FROM guilds WHERE id = ?", {absl::StrCat(guild)});
  if (!ended.ok()) {
    return ended.status();
  }
  return gold;
}

// `which` follows WHERE. The kills are counted over the index war_kills_score
// (war, guild).
absl::StatusOr<std::vector<War>> ReadWars(
    Database& database, std::string_view which,
    const std::vector<std::string>& parameters) {
  const absl::StatusOr<Result> rows = database.Run(
      absl::StrCat(
          "SELECT guild_wars.id, challenger, asking.name, challenged, "
          "asked.name, "
          "(SELECT COUNT(*) FROM war_kills WHERE war = guild_wars.id "
          "AND guild = challenger), "
          "(SELECT COUNT(*) FROM war_kills WHERE war = guild_wars.id "
          "AND guild = challenged), "
          "TIMESTAMPDIFF(SECOND, NOW(), ends_at), "
          "FLOOR(UNIX_TIMESTAMP(ends_at)) FROM guild_wars "
          "JOIN guilds AS asking ON asking.id = guild_wars.challenger "
          "JOIN guilds AS asked ON asked.id = guild_wars.challenged WHERE ",
          which),
      parameters);
  if (!rows.ok()) {
    return rows.status();
  }
  std::vector<War> wars;
  wars.reserve(rows->rows.size());
  for (const std::vector<std::string>& row : rows->rows) {
    War& war = wars.emplace_back();
    int64_t left = 0;
    if (!absl::SimpleAtoi(row[0], &war.id) ||
        !absl::SimpleAtoi(row[1], &war.challenger) ||
        !absl::SimpleAtoi(row[3], &war.challenged) ||
        !absl::SimpleAtoi(row[5], &war.challenger_kills) ||
        !absl::SimpleAtoi(row[6], &war.challenged_kills) ||
        !absl::SimpleAtoi(row[7], &left) ||
        !absl::SimpleAtoi(row[8], &war.ends_at)) {
      return absl::InternalError("a war that isn't numbers");
    }
    war.challenger_name = row[2];
    war.challenged_name = row[4];
    war.left = std::chrono::seconds(left);
  }
  return wars;
}

}  // namespace

absl::Status CheckGuildName(std::string_view name) {
  if (name.size() < 3 || name.size() > 24) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("Guild names are 3 to 24 characters long."));
  }
  // Single spaces, or names could differ by whitespace alone.
  for (size_t i = 0; i < name.size(); ++i) {
    const bool between_words =
        name[i] == ' ' && i > 0 && i + 1 < name.size() && name[i - 1] != ' ';
    if (!absl::ascii_isalpha(static_cast<unsigned char>(name[i])) &&
        !between_words) {
      return Refusal(
          absl::StatusCode::kInvalidArgument,
          Msg("Guild names are letters, with one space between words."));
    }
  }
  return absl::OkStatus();
}

absl::StatusOr<Membership> Guilds::Of(uint32_t player) {
  const absl::StatusOr<Result> rows = database_.Run(
      "SELECT guilds.id, guilds.name, guild_members.grade "
      "FROM guild_members JOIN guilds ON guilds.id = guild_members.guild "
      "WHERE guild_members.player = ?",
      {absl::StrCat(player)});
  if (!rows.ok()) {
    return rows.status();
  }
  if (rows->rows.empty()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You're in no guild."));
  }
  const std::vector<std::string>& row = rows->rows.front();
  Membership membership;
  int grade = 0;
  if (!absl::SimpleAtoi(row[0], &membership.guild) ||
      !absl::SimpleAtoi(row[2], &grade) || !protocol::Rank_IsValid(grade)) {
    return absl::InternalError("a guild member that isn't numbers");
  }
  membership.name = row[1];
  membership.rank = static_cast<protocol::Rank>(grade);
  return membership;
}

absl::StatusOr<Membership> Guilds::Create(const std::string& world,
                                          uint32_t player,
                                          const std::string& name) {
  if (const absl::Status checked = CheckGuildName(name); !checked.ok()) {
    return checked;
  }
  Membership membership{.name = name, .rank = protocol::RANK_LEADER};
  // In a transaction, so that a failure doesn't reserve the name.
  const absl::Status created = database_.Transaction([&]() -> absl::Status {
    const absl::StatusOr<Result> guild = database_.Run(
        "INSERT INTO guilds (world, name) VALUES (?, ?)", {world, name});
    if (absl::IsAlreadyExists(guild.status())) {
      return Refusal(
          absl::StatusCode::kAlreadyExists,
          Msg("There's a guild called that in $0 already.", Name(world)));
    }
    if (!guild.ok()) {
      return guild.status();
    }
    membership.guild = static_cast<uint32_t>(guild->insert_id);
    const absl::StatusOr<Result> leader = database_.Run(
        "INSERT INTO guild_members (player, guild, grade) VALUES (?, ?, ?)",
        {absl::StrCat(player), absl::StrCat(membership.guild),
         absl::StrCat(static_cast<int>(protocol::RANK_LEADER))});
    if (absl::IsAlreadyExists(leader.status())) {
      return Refusal(absl::StatusCode::kAlreadyExists,
                     Msg("You're in a guild already."));
    }
    return leader.status();
  });
  if (!created.ok()) {
    return created;
  }
  return membership;
}

absl::StatusOr<Membership> Guilds::Invite(uint32_t from, uint32_t player) {
  absl::StatusOr<Membership> asking = Of(from);
  if (!asking.ok()) {
    return asking.status();
  }
  if (asking->rank == protocol::RANK_MEMBER) {
    return Refusal(absl::StatusCode::kPermissionDenied,
                   Msg("Only officers and the leader can ask someone in."));
  }
  // NX lets one of two concurrent invitations win.
  const absl::StatusOr<std::string> asked =
      redis_.Command({"SET", InvitationOf(player), absl::StrCat(asking->guild),
                      "EX", absl::StrCat(kInvitationLife.count()), "NX"});
  if (absl::IsNotFound(asked.status())) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("They've been asked to join a guild."));
  }
  if (!asked.ok()) {
    return asked.status();
  }
  return asking;
}

absl::StatusOr<Membership> Guilds::Accept(uint32_t player) {
  // GET and not GETDEL, so that the player can retry if MySQL fails.
  const absl::StatusOr<std::string> invitation =
      redis_.Command({"GET", InvitationOf(player)});
  if (absl::IsNotFound(invitation.status())) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody's asked you, or it's run out."));
  }
  if (!invitation.ok()) {
    return invitation.status();
  }
  Membership membership;
  if (!absl::SimpleAtoi(*invitation, &membership.guild)) {
    return absl::InternalError("an invitation that isn't a number");
  }
  const absl::Status joined = database_.Transaction([&]() -> absl::Status {
    // Lock the guild, or it could be disbanded or filled concurrently.
    const absl::StatusOr<Result> guild =
        database_.Run("SELECT name FROM guilds WHERE id = ? FOR UPDATE",
                      {absl::StrCat(membership.guild)});
    if (!guild.ok()) {
      return guild.status();
    }
    if (guild->rows.empty()) {
      return Refusal(absl::StatusCode::kNotFound, Msg("That guild is gone."));
    }
    membership.name = guild->rows.front()[0];
    const absl::StatusOr<Result> members =
        database_.Run("SELECT COUNT(*) FROM guild_members WHERE guild = ?",
                      {absl::StrCat(membership.guild)});
    if (!members.ok()) {
      return members.status();
    }
    int count = 0;
    if (!absl::SimpleAtoi(members->rows.front()[0], &count)) {
      return absl::InternalError("a count that isn't a number");
    }
    if (count >= kMostMembers) {
      return Refusal(absl::StatusCode::kResourceExhausted,
                     Msg("$0 is full.", Name(membership.name)));
    }
    const absl::StatusOr<Result> member =
        database_.Run("INSERT INTO guild_members (player, guild) VALUES (?, ?)",
                      {absl::StrCat(player), absl::StrCat(membership.guild)});
    if (absl::IsAlreadyExists(member.status())) {
      return Refusal(absl::StatusCode::kAlreadyExists,
                     Msg("You're in a guild already."));
    }
    return member.status();
  });
  if (!absl::IsAborted(joined) && !absl::IsUnavailable(joined)) {
    redis_.Command({"DEL", InvitationOf(player)}).status().IgnoreError();
  }
  if (!joined.ok()) {
    return joined;
  }
  return membership;
}

absl::StatusOr<Changed> Guilds::SetRank(uint32_t from, uint32_t player,
                                        protocol::Rank rank) {
  if (rank == protocol::RANK_LEADER || from == player) {
    return Refusal(
        absl::StatusCode::kInvalidArgument,
        Msg("The leader makes members officers, and officers members."));
  }
  Changed changed;
  const absl::Status done = database_.Transaction([&]() -> absl::Status {
    const absl::StatusOr<Membership> leading = LockFor(database_, from);
    if (!leading.ok()) {
      return leading.status();
    }
    if (leading->rank != protocol::RANK_LEADER) {
      return Refusal(absl::StatusCode::kPermissionDenied,
                     Msg("Only the leader changes ranks."));
    }
    changed.guild = leading->guild;
    changed.guild_name = leading->name;
    const absl::StatusOr<protocol::Rank> now =
        RankIn(database_, leading->guild, player);
    if (!now.ok()) {
      return now.status();
    }
    const absl::StatusOr<Result> named = database_.Run(
        "SELECT name FROM players WHERE id = ?", {absl::StrCat(player)});
    if (!named.ok()) {
      return named.status();
    }
    changed.player_name = named->rows.empty() ? "" : named->rows.front()[0];
    return database_
        .Run("UPDATE guild_members SET grade = ? WHERE player = ?",
             {absl::StrCat(static_cast<int>(rank)), absl::StrCat(player)})
        .status();
  });
  if (!done.ok()) {
    return done;
  }
  return changed;
}

absl::StatusOr<Changed> Guilds::Kick(uint32_t from, uint32_t player) {
  if (from == player) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("To go, leave the guild."));
  }
  Changed changed;
  const absl::Status done = database_.Transaction([&]() -> absl::Status {
    const absl::StatusOr<Membership> acting = LockFor(database_, from);
    if (!acting.ok()) {
      return acting.status();
    }
    const absl::StatusOr<protocol::Rank> theirs =
        RankIn(database_, acting->guild, player);
    if (!theirs.ok()) {
      return theirs.status();
    }
    if (acting->rank <= *theirs) {
      return Refusal(absl::StatusCode::kPermissionDenied,
                     Msg("The leader removes officers and members, and "
                         "officers members."));
    }
    if (const absl::Status free = NotAtWar(
            database_, acting->guild,
            Msg("Nobody's removed from a guild at war until the war's over."));
        !free.ok()) {
      return free;
    }
    changed.guild = acting->guild;
    changed.guild_name = acting->name;
    const absl::StatusOr<Result> named = database_.Run(
        "SELECT name FROM players WHERE id = ?", {absl::StrCat(player)});
    if (!named.ok()) {
      return named.status();
    }
    changed.player_name = named->rows.empty() ? "" : named->rows.front()[0];
    return database_
        .Run("DELETE FROM guild_members WHERE player = ?",
             {absl::StrCat(player)})
        .status();
  });
  if (!done.ok()) {
    return done;
  }
  return changed;
}

absl::StatusOr<Left> Guilds::Disband(uint32_t from) {
  Left ended{.ended = true};
  const absl::Status done = database_.Transaction([&]() -> absl::Status {
    const absl::StatusOr<Membership> leading = LockFor(database_, from);
    if (!leading.ok()) {
      return leading.status();
    }
    if (leading->rank != protocol::RANK_LEADER) {
      return Refusal(absl::StatusCode::kPermissionDenied,
                     Msg("Only the leader disbands the guild."));
    }
    if (const absl::Status free =
            NotAtWar(database_, leading->guild,
                     Msg("A guild at war can't be disbanded until the war's "
                         "over."));
        !free.ok()) {
      return free;
    }
    ended.guild = leading->guild;
    ended.name = leading->name;
    const absl::StatusOr<uint32_t> gold =
        EndGuild(database_, leading->guild, from);
    if (gold.ok()) {
      ended.gold = *gold;
    }
    return gold.status();
  });
  if (!done.ok()) {
    return done;
  }
  return ended;
}

absl::StatusOr<Membership> Guilds::Withdraw(uint32_t from, uint32_t gold) {
  if (gold == 0) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("Say how many aurei."));
  }
  Membership membership;
  const absl::Status done = database_.Transaction([&]() -> absl::Status {
    const absl::StatusOr<Membership> leading = LockFor(database_, from);
    if (!leading.ok()) {
      return leading.status();
    }
    if (leading->rank != protocol::RANK_LEADER) {
      return Refusal(absl::StatusCode::kPermissionDenied,
                     Msg("Only the leader takes aurei out of the bank."));
    }
    const absl::StatusOr<uint32_t> held = GoldIn(database_, leading->guild);
    if (!held.ok()) {
      return held.status();
    }
    if (gold > *held) {
      return Refusal(absl::StatusCode::kFailedPrecondition,
                     Msg("The bank has $0.", Gold(*held)));
    }
    membership = *leading;
    const absl::StatusOr<Result> taken = database_.Run(
        "UPDATE guilds SET gold = ? WHERE id = ?",
        {absl::StrCat(*held - gold), absl::StrCat(leading->guild)});
    if (!taken.ok()) {
      return taken.status();
    }
    return PayOut(database_, leading->guild, from, gold);
  });
  if (!done.ok()) {
    return done;
  }
  return membership;
}

absl::StatusOr<Bank> Guilds::BankOf(uint32_t guild) {
  Bank bank;
  // One snapshot, or the log could have a deposit that the gold hasn't.
  const absl::Status read = database_.Transaction([&]() -> absl::Status {
    bank = {};
    const absl::StatusOr<Result> gold = database_.Run(
        "SELECT gold FROM guilds WHERE id = ?", {absl::StrCat(guild)});
    if (!gold.ok()) {
      return gold.status();
    }
    if (gold->rows.empty() ||
        !absl::SimpleAtoi(gold->rows.front()[0], &bank.gold)) {
      return absl::NotFoundError("no such guild");
    }
    const absl::StatusOr<Result> rows = database_.Run(
        absl::StrCat(
            "SELECT guild_gold.id, COALESCE(players.name, ''), "
            "guild_gold.gold, FLOOR(UNIX_TIMESTAMP(moved_at)) FROM guild_gold "
            "LEFT JOIN players ON players.id = guild_gold.player "
            "WHERE guild = ? ORDER BY moved_at DESC, guild_gold.id LIMIT ",
            kBankLog),
        {absl::StrCat(guild)});
    if (!rows.ok()) {
      return rows.status();
    }
    for (const std::vector<std::string>& row : rows->rows) {
      BankEntry& entry = bank.log.emplace_back();
      entry.name = row[1];
      if (!absl::SimpleAtoi(row[0], &entry.id) ||
          !absl::SimpleAtoi(row[2], &entry.gold) ||
          !absl::SimpleAtoi(row[3], &entry.at)) {
        return absl::InternalError("a bank entry that isn't numbers");
      }
    }
    return absl::OkStatus();
  });
  if (!read.ok()) {
    return read;
  }
  return bank;
}

absl::StatusOr<BankNews> Guilds::News(const std::vector<uint64_t>& moves) {
  BankNews news;
  const absl::StatusOr<Result> waiting = database_.Run(
      "SELECT id, player, -gold FROM guild_gold WHERE settled_at IS NULL "
      "ORDER BY moved_at, id");
  if (!waiting.ok()) {
    return waiting.status();
  }
  for (const std::vector<std::string>& row : waiting->rows) {
    Payout& payout = news.payouts.emplace_back();
    if (!absl::SimpleAtoi(row[0], &payout.id) ||
        !absl::SimpleAtoi(row[1], &payout.player) ||
        !absl::SimpleAtoi(row[2], &payout.gold)) {
      return absl::InternalError("a payout that isn't numbers");
    }
  }
  // A query each, since the text of a SELECT keeps its prepared statement.
  for (const uint64_t move : moves) {
    const absl::StatusOr<Result> settled = database_.Run(
        "SELECT id FROM guild_gold WHERE id = ? AND settled_at IS NOT NULL",
        {absl::StrCat(move)});
    if (!settled.ok()) {
      return settled.status();
    }
    if (!settled->rows.empty()) {
      news.settled.insert(move);
    }
  }
  return news;
}

absl::StatusOr<std::vector<protocol::GuildMember>> Guilds::Roster(
    uint32_t guild) {
  const absl::StatusOr<Result> rows = database_.Run(
      "SELECT guild_members.player, players.name, guild_members.grade, "
      "players.experience FROM guild_members "
      "JOIN players ON players.id = guild_members.player "
      "WHERE guild_members.guild = ? "
      "ORDER BY guild_members.grade DESC, players.name",
      {absl::StrCat(guild)});
  if (!rows.ok()) {
    return rows.status();
  }
  std::vector<protocol::GuildMember> roster;
  roster.reserve(rows->rows.size());
  for (const std::vector<std::string>& row : rows->rows) {
    uint32_t id = 0;
    int grade = 0;
    uint32_t experience = 0;
    if (!absl::SimpleAtoi(row[0], &id) || !absl::SimpleAtoi(row[2], &grade) ||
        !absl::SimpleAtoi(row[3], &experience) ||
        !protocol::Rank_IsValid(grade)) {
      return absl::InternalError("a guild member that isn't numbers");
    }
    protocol::GuildMember& member = roster.emplace_back();
    member.set_id(id);
    member.set_name(row[1]);
    member.set_rank(static_cast<protocol::Rank>(grade));
    member.set_level(static_cast<uint32_t>(LevelFor(experience).number));
  }
  return roster;
}

absl::StatusOr<War> Guilds::AskToWar(const std::string& world, uint32_t from,
                                     const std::string& name) {
  const absl::StatusOr<Membership> asking = Of(from);
  if (!asking.ok()) {
    return asking.status();
  }
  if (asking->rank != protocol::RANK_LEADER) {
    return Refusal(absl::StatusCode::kPermissionDenied,
                   Msg("Only the leader takes the guild to war."));
  }
  // The collation makes the comparison case-insensitive.
  const absl::StatusOr<Result> found =
      database_.Run("SELECT id, name FROM guilds WHERE world = ? AND name = ?",
                    {world, name});
  if (!found.ok()) {
    return found.status();
  }
  if (found->rows.empty()) {
    return Refusal(
        absl::StatusCode::kNotFound,
        Msg("There's no guild called $0 in $1.", Name(name), Name(world)));
  }
  War war{.challenger = asking->guild, .challenger_name = asking->name};
  if (!absl::SimpleAtoi(found->rows.front()[0], &war.challenged)) {
    return absl::InternalError("a guild that isn't a number");
  }
  war.challenged_name = found->rows.front()[1];
  if (war.challenged == war.challenger) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("You can't declare war on your guild."));
  }
  // A request back to the asking guild accepts.
  const absl::StatusOr<std::string> asked =
      redis_.Command({"GET", WarAskOf(world, war.challenged, war.challenger)});
  if (asked.ok()) {
    std::swap(war.challenger, war.challenged);
    std::swap(war.challenger_name, war.challenged_name);
    return StartWar(world, from, std::move(war));
  }
  if (!absl::IsNotFound(asked.status())) {
    return asked.status();
  }
  if (const absl::Status free = NeitherAtWar(
          database_, war.challenger, war.challenged, war.challenged_name);
      !free.ok()) {
    return free;
  }
  // NX keeps one pending request per pair of guilds.
  const absl::StatusOr<std::string> set = redis_.Command(
      {"SET", WarAskOf(world, war.challenger, war.challenged),
       absl::StrCat(from), "EX", absl::StrCat(kWarAskLife.count()), "NX"});
  if (absl::IsNotFound(set.status())) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You've asked $0 already.", Name(war.challenged_name)));
  }
  if (!set.ok()) {
    return set.status();
  }
  return war;
}

absl::StatusOr<War> Guilds::StartWar(const std::string& world, uint32_t from,
                                     War war) {
  const absl::Status started = database_.Transaction([&]() -> absl::Status {
    // Lock in id order, or two leaders accepting at once could deadlock.
    for (const uint32_t guild : {std::min(war.challenger, war.challenged),
                                 std::max(war.challenger, war.challenged)}) {
      const absl::StatusOr<Result> locked =
          database_.Run("SELECT id FROM guilds WHERE id = ? FOR UPDATE",
                        {absl::StrCat(guild)});
      if (!locked.ok()) {
        return locked.status();
      }
      if (locked->rows.empty()) {
        return Refusal(absl::StatusCode::kNotFound, Msg("That guild is gone."));
      }
    }
    // Check the rank again, now under the lock.
    const absl::StatusOr<protocol::Rank> rank =
        RankIn(database_, war.challenged, from);
    if (absl::IsNotFound(rank.status())) {
      return Refusal(absl::StatusCode::kNotFound, Msg("You're in no guild."));
    }
    if (!rank.ok()) {
      return rank.status();
    }
    if (*rank != protocol::RANK_LEADER) {
      return Refusal(absl::StatusCode::kPermissionDenied,
                     Msg("Only the leader takes the guild to war."));
    }
    if (const absl::Status free = NeitherAtWar(
            database_, war.challenged, war.challenger, war.challenger_name);
        !free.ok()) {
      return free;
    }
    const absl::StatusOr<Result> inserted = database_.Run(
        "INSERT INTO guild_wars (world, challenger, challenged, ends_at) "
        "VALUES (?, ?, ?, NOW() + INTERVAL ? SECOND)",
        {world, absl::StrCat(war.challenger), absl::StrCat(war.challenged),
         absl::StrCat(std::chrono::seconds(kWarLength).count())});
    if (!inserted.ok()) {
      return inserted.status();
    }
    war.id = static_cast<uint32_t>(inserted->insert_id);
    return absl::OkStatus();
  });
  // The request is used up. If DEL fails, its TTL removes it.
  if (!absl::IsAborted(started) && !absl::IsUnavailable(started)) {
    redis_.Command({"DEL", WarAskOf(world, war.challenger, war.challenged)})
        .status()
        .IgnoreError();
  }
  if (!started.ok()) {
    return started;
  }
  war.left = kWarLength;
  return war;
}

absl::StatusOr<std::vector<War>> Guilds::Wars(const std::string& world) {
  return ReadWars(database_, "guild_wars.world = ? AND ends_at > NOW()",
                  {world});
}

absl::StatusOr<War> Guilds::LastWar(uint32_t guild) {
  const std::string id = absl::StrCat(guild);
  absl::StatusOr<std::vector<War>> last =
      ReadWars(database_,
               "(challenger = ? OR challenged = ?) "
               "AND ends_at <= NOW() - INTERVAL ? SECOND "
               "ORDER BY ends_at DESC, guild_wars.id DESC LIMIT 1",
               {id, id, absl::StrCat(kWarSettles.count())});
  if (!last.ok()) {
    return last.status();
  }
  if (last->empty()) {
    return absl::NotFoundError("no war of that guild is over");
  }
  return std::move(last->front());
}

absl::Status Guilds::Decline(uint32_t player) {
  return redis_.Command({"DEL", InvitationOf(player)}).status();
}

absl::StatusOr<Left> Guilds::Leave(uint32_t player) {
  absl::StatusOr<Left> left;
  const absl::Status done = database_.Transaction([&]() -> absl::Status {
    left = LeaveGuild(database_, player);
    return left.status();
  });
  if (!done.ok()) {
    return done;
  }
  return left;
}

absl::StatusOr<Left> LeaveGuild(Database& database, uint32_t player) {
  const absl::StatusOr<Membership> leaving = LockFor(database, player);
  if (!leaving.ok()) {
    return leaving.status();
  }
  if (const absl::Status free =
          NotAtWar(database, leaving->guild,
                   Msg("Nobody leaves a guild at war until the war's over."));
      !free.ok()) {
    return free;
  }
  Left left;
  left.guild = leaving->guild;
  left.name = leaving->name;
  const absl::StatusOr<Result> gone = database.Run(
      "DELETE FROM guild_members WHERE player = ?", {absl::StrCat(player)});
  if (!gone.ok()) {
    return gone.status();
  }
  if (leaving->rank != protocol::RANK_LEADER) {
    return left;
  }
  // Highest rank first, then the longest membership.
  const absl::StatusOr<Result> next = database.Run(
      "SELECT guild_members.player, players.name FROM guild_members "
      "JOIN players ON players.id = guild_members.player "
      "WHERE guild_members.guild = ? "
      "ORDER BY guild_members.grade DESC, guild_members.joined_at, "
      "guild_members.player LIMIT 1 FOR UPDATE",
      {absl::StrCat(left.guild)});
  if (!next.ok()) {
    return next.status();
  }
  if (next->rows.empty()) {
    left.ended = true;
    const absl::StatusOr<uint32_t> gold =
        EndGuild(database, left.guild, player);
    if (!gold.ok()) {
      return gold.status();
    }
    left.gold = *gold;
    return left;
  }
  if (!absl::SimpleAtoi(next->rows.front()[0], &left.successor)) {
    return absl::InternalError("a member that isn't a number");
  }
  left.successor_name = next->rows.front()[1];
  const absl::StatusOr<Result> promoted =
      database.Run("UPDATE guild_members SET grade = ? WHERE player = ?",
                   {absl::StrCat(static_cast<int>(protocol::RANK_LEADER)),
                    absl::StrCat(left.successor)});
  if (!promoted.ok()) {
    return promoted.status();
  }
  return left;
}

}  // namespace nanommo
