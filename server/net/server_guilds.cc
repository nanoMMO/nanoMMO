#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/strings/str_join.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/server.h"
#include "server/telemetry/tracing.h"
#include "server/world/levels.h"

namespace nanommo {

namespace {

// Same as the saver's flush interval.
constexpr std::chrono::seconds kReadWarsEvery{5};

}  // namespace

void Server::Guild(uint32_t id, const protocol::GuildAction& action,
                   const items::Stack& link, bool mark) {
  if (handing_over_) {
    return;
  }
  // Guild chat has a separate limit and doesn't touch MySQL.
  if (action.has_say()) {
    GuildSay(id, action.say(), link, mark);
    return;
  }
  if (!limits_.at(id).guild.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  switch (action.action_case()) {
    case protocol::GuildAction::kCreate:
      Found(id, action.create());
      break;
    case protocol::GuildAction::kInvite:
      Ask(id, action.invite());
      break;
    case protocol::GuildAction::kAccept:
      Join(id);
      break;
    case protocol::GuildAction::kDecline:
      if (const absl::Status declined = guilds_.Decline(id); !declined.ok()) {
        Refuse(id, declined);
      }
      break;
    case protocol::GuildAction::kLeave:
      QuitGuild(id);
      break;
    case protocol::GuildAction::kPromote:
      SetRank(id, action.promote(), protocol::RANK_OFFICER);
      break;
    case protocol::GuildAction::kDemote:
      SetRank(id, action.demote(), protocol::RANK_MEMBER);
      break;
    case protocol::GuildAction::kKick:
      Kick(id, action.kick());
      break;
    case protocol::GuildAction::kDisband:
      Disband(id);
      break;
    case protocol::GuildAction::kWar:
      AskToWar(id, action.war());
      break;
    case protocol::GuildAction::kSay:
    case protocol::GuildAction::ACTION_NOT_SET:
      break;
  }
}

void Server::Found(uint32_t id, const std::string& name) {
  const absl::StatusOr<Membership> founded = guilds_.Create(name_, id, name);
  if (!founded.ok()) {
    Refuse(id, founded.status());
    return;
  }
  members_[id] = *founded;
  WorldOf(id)->SetGuild(id, founded->guild);
  guild_news_.insert(id);
  LOG(INFO) << WorldOf(id)->players().at(id).name << " founded "
            << founded->name;
}

void Server::Ask(uint32_t id, const std::string& name) {
  const uint32_t asked = PlayerNamed(name);
  if (asked == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const std::string& asked_name = WorldOf(asked)->players().at(asked).name;
  if (members_.contains(asked)) {
    Refuse(id, Msg("$0 is in a guild already.", Name(asked_name)));
    return;
  }
  const absl::StatusOr<Membership> guild = guilds_.Invite(id, asked);
  if (!guild.ok()) {
    Refuse(id, guild.status());
    return;
  }
  protocol::World question;
  question.mutable_invite()->set_guild(guild->name);
  question.mutable_invite()->set_from(WorldOf(id)->players().at(id).name);
  sessions_.at(asked)->Send(Frame(question));
  Notify(id,
         Msg("You asked $0 to join $1.", Name(asked_name), Name(guild->name)));
}

void Server::Join(uint32_t id) {
  const absl::StatusOr<Membership> joined = guilds_.Accept(id);
  if (!joined.ok()) {
    Refuse(id, joined.status());
    return;
  }
  members_[id] = *joined;
  WorldOf(id)->SetGuild(id, joined->guild);
  RefreshGuild(joined->guild);
  TellGuild(joined->guild,
            Msg("$0 joined $1.", Name(WorldOf(id)->players().at(id).name),
                Name(joined->name)));
}

void Server::QuitGuild(uint32_t id) {
  const absl::StatusOr<Left> left = guilds_.Leave(id);
  if (!left.ok()) {
    Refuse(id, left.status());
    return;
  }
  members_.erase(id);
  WorldOf(id)->SetGuild(id, 0);
  guild_news_.insert(id);
  RefreshGuild(left->guild);
  const Part who = Name(WorldOf(id)->players().at(id).name);
  const Part guild = Name(left->name);
  if (left->successor != 0) {
    if (const auto next = members_.find(left->successor);
        next != members_.end()) {
      next->second.rank = protocol::RANK_LEADER;
      guild_news_.insert(left->successor);
    }
    // Translators: $2 is who leads the guild after them.
    TellGuild(left->guild, Msg("$0 left $1. $2 leads it now.", who, guild,
                               Name(left->successor_name)));
  } else {
    TellGuild(left->guild, Msg("$0 left $1.", who, guild));
  }
  Notify(id, left->ended
                 ? Msg("You were the last in $0, so it's no more.", guild)
                 : Msg("You left $0.", guild));
}

void Server::SetRank(uint32_t id, uint32_t player, protocol::Rank rank) {
  const absl::StatusOr<Changed> changed = guilds_.SetRank(id, player, rank);
  if (!changed.ok()) {
    Refuse(id, changed.status());
    return;
  }
  if (const auto member = members_.find(player); member != members_.end()) {
    member->second.rank = rank;
  }
  RefreshGuild(changed->guild);
  const Part who = Name(changed->player_name);
  TellGuild(changed->guild, rank == protocol::RANK_OFFICER
                                ? Msg("$0 is an officer now.", who)
                                : Msg("$0 is a member now.", who));
}

void Server::Kick(uint32_t id, uint32_t player) {
  const absl::StatusOr<Changed> kicked = guilds_.Kick(id, player);
  if (!kicked.ok()) {
    Refuse(id, kicked.status());
    return;
  }
  if (members_.erase(player) > 0) {
    WorldOf(player)->SetGuild(player, 0);
    guild_news_.insert(player);
    Notify(player, Msg("You were removed from $0.", Name(kicked->guild_name)));
  }
  RefreshGuild(kicked->guild);
  TellGuild(
      kicked->guild,
      Msg("$0 removed $1 from $2.", Name(WorldOf(id)->players().at(id).name),
          Name(kicked->player_name), Name(kicked->guild_name)));
}

void Server::Disband(uint32_t id) {
  const absl::StatusOr<Membership> ended = guilds_.Disband(id);
  if (!ended.ok()) {
    Refuse(id, ended.status());
    return;
  }
  TellGuild(ended->guild,
            Msg("$0 disbanded $1.", Name(WorldOf(id)->players().at(id).name),
                Name(ended->name)));
  std::erase_if(members_, [&](const auto& member) {
    if (member.second.guild != ended->guild) {
      return false;
    }
    WorldOf(member.first)->SetGuild(member.first, 0);
    guild_news_.insert(member.first);
    return true;
  });
}

void Server::AskToWar(uint32_t id, const std::string& name) {
  const absl::StatusOr<War> war = guilds_.AskToWar(name_, id, name);
  if (!war.ok()) {
    Refuse(id, war.status());
    return;
  }
  if (war->id == 0) {
    // Translators: /war is the chat's command, which stays as it is, and $0
    // the guild that asks.
    TellGuild(war->challenged,
              Msg("$0 asks $1 to war. Your leader types /war $0 to say yes.",
                  Name(war->challenger_name), Name(war->challenged_name)),
              protocol::CHANNEL_GUILD);
    Notify(id, Msg("You asked $0 to war.", Name(war->challenged_name)));
    return;
  }
  LOG(INFO) << war->challenger_name << " and " << war->challenged_name
            << " went to war";
  wars_.push_back(*war);
  copies_.SetWars(wars_);
  const uint64_t minutes = Guilds::kWarLength.count();
  const Sentence news =
      MsgN("$0 and $1 are at war, for $2 minute.",
           "$0 and $1 are at war, for $2 minutes.", minutes,
           Name(war->challenger_name), Name(war->challenged_name), minutes);
  for (const uint32_t guild : {war->challenger, war->challenged}) {
    TellGuild(guild, news, protocol::CHANNEL_GUILD);
    RefreshGuild(guild);
  }
}

void Server::ReadWars() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (now - wars_read_ < kReadWarsEvery) {
    return;
  }
  wars_read_ = now;
  absl::StatusOr<std::vector<War>> read = guilds_.Wars(name_);
  if (!read.ok()) {
    LOG(ERROR) << "couldn't read the wars: " << read.status();
    return;
  }
  // Wars no longer in MySQL have ended.
  for (const War& war : wars_) {
    if (std::ranges::find(*read, war.id, &War::id) != read->end()) {
      continue;
    }
    const Sentence news =
        Msg("The war between $0 and $1 is over.", Name(war.challenger_name),
            Name(war.challenged_name));
    for (const uint32_t guild : {war.challenger, war.challenged}) {
      TellGuild(guild, news, protocol::CHANNEL_GUILD);
      RefreshGuild(guild);
    }
  }
  for (const War& war : *read) {
    const auto before = std::ranges::find(wars_, war.id, &War::id);
    if (before == wars_.end() ||
        before->challenger_kills != war.challenger_kills ||
        before->challenged_kills != war.challenged_kills) {
      RefreshGuild(war.challenger);
      RefreshGuild(war.challenged);
    }
  }
  wars_ = *std::move(read);
  copies_.SetWars(wars_);
}

const War* Server::WarOf(uint32_t guild) const {
  const auto war = std::ranges::find_if(wars_, [guild](const War& war) {
    return war.challenger == guild || war.challenged == guild;
  });
  return war != wars_.end() ? &*war : nullptr;
}

void Server::RefreshGuild(uint32_t guild) {
  for (const auto& [id, membership] : members_) {
    if (membership.guild == guild) {
      guild_news_.insert(id);
    }
  }
}

void Server::GuildOnline(uint32_t id, bool online) {
  const auto member = members_.find(id);
  if (member == members_.end()) {
    return;
  }
  const std::string& name = WorldOf(id)->players().at(id).name;
  std::vector<std::string> others;
  for (const auto& [other, membership] : members_) {
    if (other == id || membership.guild != member->second.guild ||
        !sessions_.contains(other)) {
      continue;
    }
    others.push_back(WorldOf(other)->players().at(other).name);
    Notify(other,
           online ? Msg("$0 came online.", Name(name))
                  : Msg("$0 went offline.", Name(name)),
           protocol::CHANNEL_GUILD);
  }
  if (!online) {
    return;
  }
  std::ranges::sort(others);
  Notify(id,
         others.empty() ? Msg("Nobody else in your guild is online.")
                        : MsgN("$0 of your guild is online.",
                               "$0 of your guild are online.", others.size(),
                               Name(absl::StrJoin(others, ", "))),
         protocol::CHANNEL_GUILD);
}

void Server::TellGuild(uint32_t guild, const Sentence& news,
                       protocol::Channel channel) {
  for (const auto& [id, membership] : members_) {
    if (membership.guild == guild) {
      Notify(id, news, channel);
    }
  }
}

void Server::SendGuilds() {
  ZoneScoped;
  // Reads each guild's roster at most once per call.
  std::map<uint32_t, std::vector<protocol::GuildMember>> rosters;
  for (const uint32_t id : guild_news_) {
    const auto session = sessions_.find(id);
    if (session == sessions_.end()) {
      continue;
    }
    // An empty Guild tells the client that the player has none.
    protocol::World news;
    protocol::Guild* guild = news.mutable_guild();
    if (const auto member = members_.find(id); member != members_.end()) {
      guild->set_name(member->second.name);
      guild->set_rank(member->second.rank);
      auto roster = rosters.find(member->second.guild);
      if (roster == rosters.end()) {
        roster =
            rosters.emplace(member->second.guild, Roster(member->second.guild))
                .first;
      }
      guild->mutable_members()->Add(roster->second.begin(),
                                    roster->second.end());
      if (const War* war = WarOf(member->second.guild); war != nullptr) {
        const bool challenger = war->challenger == member->second.guild;
        protocol::GuildWar* shown = guild->mutable_war();
        shown->set_enemy(challenger ? war->challenged_name
                                    : war->challenger_name);
        shown->set_kills(challenger ? war->challenger_kills
                                    : war->challenged_kills);
        shown->set_enemy_kills(challenger ? war->challenged_kills
                                          : war->challenger_kills);
        shown->set_left(static_cast<uint32_t>(war->left.count()));
      }
    }
    std::string frame = Frame(news);
    metrics_.AddBytesSent(frame.size());
    session->second->Send(std::move(frame));
  }
  guild_news_.clear();
}

std::vector<protocol::GuildMember> Server::Roster(uint32_t guild) {
  absl::StatusOr<std::vector<protocol::GuildMember>> roster =
      guilds_.Roster(guild);
  if (!roster.ok()) {
    LOG(ERROR) << "couldn't read guild " << guild
               << "'s roster: " << roster.status();
    return {};
  }
  for (protocol::GuildMember& member : *roster) {
    if (World* land = WorldOf(member.id()); land != nullptr) {
      member.set_online(true);
      member.set_level(static_cast<uint32_t>(
          LevelFor(land->players().at(member.id()).experience).number));
    }
  }
  return *std::move(roster);
}

}  // namespace nanommo
