#include "server/net/guild_service.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/strings/str_join.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "server/world/levels.h"

namespace nanommo {

namespace {

// Same as the saver's flush interval.
constexpr std::chrono::seconds kReadWarsEvery{5};

}  // namespace

GuildService::GuildService(std::string world, Guilds& guilds, Copies& copies,
                           Clients& clients)
    : world_(std::move(world)),
      guilds_(guilds),
      copies_(copies),
      clients_(clients) {}

void GuildService::Load(uint32_t id) {
  const absl::StatusOr<Membership> membership = guilds_.Of(id);
  if (membership.ok()) {
    members_[id] = *membership;
    copies_.WorldOf(id)->SetGuild(id, membership->guild);
    Refresh(membership->guild);
  } else if (!absl::IsNotFound(membership.status())) {
    LOG(ERROR) << "couldn't load player " << id
               << "'s guild: " << membership.status();
  }
  news_.insert(id);
}

void GuildService::Leave(uint32_t id) {
  if (const auto member = members_.find(id); member != members_.end()) {
    const uint32_t guild = member->second.guild;
    members_.erase(member);
    Refresh(guild);
  }
  news_.erase(id);
}

const Membership* GuildService::Of(uint32_t id) const {
  const auto member = members_.find(id);
  return member != members_.end() ? &member->second : nullptr;
}

void GuildService::Act(uint32_t id, const protocol::GuildAction& action) {
  if (!clients_.Allow(id, Limit::kGuild)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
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
        clients_.Refuse(id, declined);
      }
      break;
    case protocol::GuildAction::kLeave:
      Quit(id);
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

void GuildService::Found(uint32_t id, const std::string& name) {
  const absl::StatusOr<Membership> founded = guilds_.Create(world_, id, name);
  if (!founded.ok()) {
    clients_.Refuse(id, founded.status());
    return;
  }
  members_[id] = *founded;
  copies_.WorldOf(id)->SetGuild(id, founded->guild);
  news_.insert(id);
  LOG(INFO) << copies_.PlayerOf(id).name << " founded " << founded->name;
}

void GuildService::Ask(uint32_t id, const std::string& name) {
  const uint32_t asked = copies_.PlayerNamed(name);
  if (asked == 0) {
    clients_.Refuse(
        id, Msg("Nobody of that name is playing in $0 now.", Name(world_)));
    return;
  }
  const std::string& asked_name = copies_.PlayerOf(asked).name;
  if (members_.contains(asked)) {
    clients_.Refuse(id, Msg("$0 is in a guild already.", Name(asked_name)));
    return;
  }
  const absl::StatusOr<Membership> guild = guilds_.Invite(id, asked);
  if (!guild.ok()) {
    clients_.Refuse(id, guild.status());
    return;
  }
  protocol::World question;
  question.mutable_invite()->set_guild(guild->name);
  question.mutable_invite()->set_from(copies_.PlayerOf(id).name);
  clients_.Send(asked, question);
  clients_.Notify(
      id, Msg("You asked $0 to join $1.", Name(asked_name), Name(guild->name)));
}

void GuildService::Join(uint32_t id) {
  const absl::StatusOr<Membership> joined = guilds_.Accept(id);
  if (!joined.ok()) {
    clients_.Refuse(id, joined.status());
    return;
  }
  members_[id] = *joined;
  copies_.WorldOf(id)->SetGuild(id, joined->guild);
  Refresh(joined->guild);
  Tell(joined->guild, Msg("$0 joined $1.", Name(copies_.PlayerOf(id).name),
                          Name(joined->name)));
}

void GuildService::Quit(uint32_t id) {
  const absl::StatusOr<Left> left = guilds_.Leave(id);
  if (!left.ok()) {
    clients_.Refuse(id, left.status());
    return;
  }
  members_.erase(id);
  copies_.WorldOf(id)->SetGuild(id, 0);
  news_.insert(id);
  Refresh(left->guild);
  const Part who = Name(copies_.PlayerOf(id).name);
  const Part guild = Name(left->name);
  if (left->successor != 0) {
    if (const auto next = members_.find(left->successor);
        next != members_.end()) {
      next->second.rank = protocol::RANK_LEADER;
      news_.insert(left->successor);
    }
    // Translators: $2 is who leads the guild after them.
    Tell(left->guild, Msg("$0 left $1. $2 leads it now.", who, guild,
                          Name(left->successor_name)));
  } else {
    Tell(left->guild, Msg("$0 left $1.", who, guild));
  }
  clients_.Notify(
      id, left->ended ? Msg("You were the last in $0, so it's no more.", guild)
                      : Msg("You left $0.", guild));
}

void GuildService::SetRank(uint32_t id, uint32_t player, protocol::Rank rank) {
  const absl::StatusOr<Changed> changed = guilds_.SetRank(id, player, rank);
  if (!changed.ok()) {
    clients_.Refuse(id, changed.status());
    return;
  }
  if (const auto member = members_.find(player); member != members_.end()) {
    member->second.rank = rank;
  }
  Refresh(changed->guild);
  const Part who = Name(changed->player_name);
  Tell(changed->guild, rank == protocol::RANK_OFFICER
                           ? Msg("$0 is an officer now.", who)
                           : Msg("$0 is a member now.", who));
}

void GuildService::Kick(uint32_t id, uint32_t player) {
  const absl::StatusOr<Changed> kicked = guilds_.Kick(id, player);
  if (!kicked.ok()) {
    clients_.Refuse(id, kicked.status());
    return;
  }
  if (members_.erase(player) > 0) {
    copies_.WorldOf(player)->SetGuild(player, 0);
    news_.insert(player);
    clients_.Notify(player,
                    Msg("You were removed from $0.", Name(kicked->guild_name)));
  }
  Refresh(kicked->guild);
  Tell(kicked->guild,
       Msg("$0 removed $1 from $2.", Name(copies_.PlayerOf(id).name),
           Name(kicked->player_name), Name(kicked->guild_name)));
}

void GuildService::Disband(uint32_t id) {
  const absl::StatusOr<Membership> ended = guilds_.Disband(id);
  if (!ended.ok()) {
    clients_.Refuse(id, ended.status());
    return;
  }
  Tell(ended->guild, Msg("$0 disbanded $1.", Name(copies_.PlayerOf(id).name),
                         Name(ended->name)));
  std::erase_if(members_, [&](const auto& member) {
    if (member.second.guild != ended->guild) {
      return false;
    }
    copies_.WorldOf(member.first)->SetGuild(member.first, 0);
    news_.insert(member.first);
    return true;
  });
}

void GuildService::AskToWar(uint32_t id, const std::string& name) {
  const absl::StatusOr<War> war = guilds_.AskToWar(world_, id, name);
  if (!war.ok()) {
    clients_.Refuse(id, war.status());
    return;
  }
  if (war->id == 0) {
    // Translators: /war is the chat's command, which stays as it is, and $0
    // the guild that asks.
    Tell(war->challenged,
         Msg("$0 asks $1 to war. Your leader types /war $0 to say yes.",
             Name(war->challenger_name), Name(war->challenged_name)),
         protocol::CHANNEL_GUILD);
    clients_.Notify(id,
                    Msg("You asked $0 to war.", Name(war->challenged_name)));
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
    Tell(guild, news, protocol::CHANNEL_GUILD);
    Refresh(guild);
  }
}

void GuildService::ReadWars() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (now - wars_read_ < kReadWarsEvery) {
    return;
  }
  wars_read_ = now;
  absl::StatusOr<std::vector<War>> read = guilds_.Wars(world_);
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
      Tell(guild, news, protocol::CHANNEL_GUILD);
      Refresh(guild);
    }
  }
  for (const War& war : *read) {
    const auto before = std::ranges::find(wars_, war.id, &War::id);
    if (before == wars_.end() ||
        before->challenger_kills != war.challenger_kills ||
        before->challenged_kills != war.challenged_kills) {
      Refresh(war.challenger);
      Refresh(war.challenged);
    }
  }
  wars_ = *std::move(read);
  copies_.SetWars(wars_);
}

const War* GuildService::WarOf(uint32_t guild) const {
  const auto war = std::ranges::find_if(wars_, [guild](const War& war) {
    return war.challenger == guild || war.challenged == guild;
  });
  return war != wars_.end() ? &*war : nullptr;
}

void GuildService::Refresh(uint32_t guild) {
  for (const auto& [id, membership] : members_) {
    if (membership.guild == guild) {
      news_.insert(id);
    }
  }
}

void GuildService::Announce(uint32_t id, bool online) {
  const auto member = members_.find(id);
  if (member == members_.end()) {
    return;
  }
  const std::string& name = copies_.PlayerOf(id).name;
  std::vector<std::string> others;
  for (const auto& [other, membership] : members_) {
    if (other == id || membership.guild != member->second.guild ||
        !clients_.Has(other)) {
      continue;
    }
    others.push_back(copies_.PlayerOf(other).name);
    clients_.Notify(other,
                    online ? Msg("$0 came online.", Name(name))
                           : Msg("$0 went offline.", Name(name)),
                    protocol::CHANNEL_GUILD);
  }
  if (!online) {
    return;
  }
  std::ranges::sort(others);
  clients_.Notify(
      id,
      others.empty()
          ? Msg("Nobody else in your guild is online.")
          : MsgN("$0 of your guild is online.", "$0 of your guild are online.",
                 others.size(), Name(absl::StrJoin(others, ", "))),
      protocol::CHANNEL_GUILD);
}

void GuildService::Tell(uint32_t guild, const Sentence& news,
                        protocol::Channel channel) {
  for (const auto& [id, membership] : members_) {
    if (membership.guild == guild) {
      clients_.Notify(id, news, channel);
    }
  }
}

void GuildService::Send(uint32_t guild, const protocol::World& message) {
  const auto bytes =
      std::make_shared<const std::string>(message.SerializeAsString());
  for (const auto& [id, membership] : members_) {
    if (membership.guild == guild) {
      clients_.Send(id, bytes);
    }
  }
}

void GuildService::SendNews() {
  ZoneScoped;
  // Reads each guild's roster at most once per call.
  std::map<uint32_t, std::vector<protocol::GuildMember>> rosters;
  for (const uint32_t id : news_) {
    // Roster reads MySQL, so skip those who left.
    if (!clients_.Has(id)) {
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
    clients_.Send(id, news);
  }
  news_.clear();
}

void GuildService::TellKills(const std::vector<WarKill>& kills) {
  for (const WarKill& kill : kills) {
    const Sentence news =
        Msg("$0 killed $1.", Name(copies_.PlayerOf(kill.killer).name),
            Name(copies_.PlayerOf(kill.victim).name));
    LOG(INFO) << news.english;
    // Players are anonymous in a battle.
    if (Lands()[copies_.PlayerOf(kill.victim).land].battle) {
      continue;
    }
    Tell(kill.guild, news, protocol::CHANNEL_GUILD);
    if (const War* war = WarOf(kill.guild); war != nullptr) {
      Tell(war->Against(kill.guild), news, protocol::CHANNEL_GUILD);
    }
  }
}

std::vector<protocol::GuildMember> GuildService::Roster(uint32_t guild) {
  absl::StatusOr<std::vector<protocol::GuildMember>> roster =
      guilds_.Roster(guild);
  if (!roster.ok()) {
    LOG(ERROR) << "couldn't read guild " << guild
               << "'s roster: " << roster.status();
    return {};
  }
  for (protocol::GuildMember& member : *roster) {
    if (World* land = copies_.WorldOf(member.id()); land != nullptr) {
      member.set_online(true);
      member.set_level(static_cast<uint32_t>(
          LevelFor(land->players().at(member.id()).experience).number));
    }
  }
  return *std::move(roster);
}

}  // namespace nanommo
