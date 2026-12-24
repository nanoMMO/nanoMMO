#include "server/net/guild_service.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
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

GuildService::GuildService(std::string world, StorageThread& storage,
                           Copies& copies, Clients& clients)
    : world_(std::move(world)),
      storage_(storage),
      copies_(copies),
      clients_(clients) {}

void GuildService::Add(uint32_t id,
                       const absl::StatusOr<Membership>& membership) {
  if (membership.ok()) {
    members_[id] = *membership;
    SetGuild(id, membership->guild);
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

void GuildService::SetGuild(uint32_t id, uint32_t guild) {
  if (World* land = copies_.WorldOf(id); land != nullptr) {
    land->SetGuild(id, guild);
  }
}

template <typename Change, typename Done>
void GuildService::Run(uint32_t id, Change change, Done done) {
  storage_.Run(
      [change = std::move(change)](Stores& stores) {
        return change(stores.guilds);
      },
      [this, actor = Actor{.id = id, .name = copies_.PlayerOf(id).name},
       done = std::move(done)](const auto& changed) {
        if (!changed.ok()) {
          clients_.Refuse(actor.id, changed.status());
          return;
        }
        done(actor, *changed);
      });
}

void GuildService::Act(uint32_t id, const protocol::GuildAction& action) {
  if (!clients_.Allow(id, Limit::kGuild)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  switch (action.action_case()) {
    case protocol::GuildAction::kCreate:
      Run(
          id,
          [world = world_, id, name = action.create()](Guilds& guilds) {
            return guilds.Create(world, id, name);
          },
          [this](const Actor& actor, const Membership& founded) {
            Founded(actor, founded);
          });
      break;
    case protocol::GuildAction::kInvite:
      Ask(id, action.invite());
      break;
    case protocol::GuildAction::kAccept:
      Run(
          id, [id](Guilds& guilds) { return guilds.Accept(id); },
          [this](const Actor& actor, const Membership& joined) {
            Joined(actor, joined);
          });
      break;
    case protocol::GuildAction::kDecline:
      storage_.Run([id](Stores& stores) { return stores.guilds.Decline(id); },
                   [this, id](const absl::Status& declined) {
                     if (!declined.ok()) {
                       clients_.Refuse(id, declined);
                     }
                   });
      break;
    case protocol::GuildAction::kLeave:
      Run(
          id, [id](Guilds& guilds) { return guilds.Leave(id); },
          [this](const Actor& actor, const Left& left) { Quit(actor, left); });
      break;
    case protocol::GuildAction::kPromote:
    case protocol::GuildAction::kDemote: {
      const bool up = action.has_promote();
      const uint32_t player = up ? action.promote() : action.demote();
      const protocol::Rank rank =
          up ? protocol::RANK_OFFICER : protocol::RANK_MEMBER;
      Run(
          id,
          [id, player, rank](Guilds& guilds) {
            return guilds.SetRank(id, player, rank);
          },
          [this, player, rank](const Actor&, const Changed& changed) {
            Promoted(player, rank, changed);
          });
      break;
    }
    case protocol::GuildAction::kKick:
      Run(
          id,
          [id, player = action.kick()](Guilds& guilds) {
            return guilds.Kick(id, player);
          },
          [this, player = action.kick()](const Actor& actor,
                                         const Changed& kicked) {
            Kicked(actor, player, kicked);
          });
      break;
    case protocol::GuildAction::kDisband:
      Run(
          id, [id](Guilds& guilds) { return guilds.Disband(id); },
          [this](const Actor& actor, const Membership& ended) {
            Disbanded(actor, ended);
          });
      break;
    case protocol::GuildAction::kWar:
      Run(
          id,
          [world = world_, id, name = action.war()](Guilds& guilds) {
            return guilds.AskToWar(world, id, name);
          },
          [this](const Actor& actor, const War& war) {
            Challenged(actor, war);
          });
      break;
    case protocol::GuildAction::kSay:
    case protocol::GuildAction::ACTION_NOT_SET:
      break;
  }
}

void GuildService::Founded(const Actor& actor, const Membership& founded) {
  if (clients_.Has(actor.id)) {
    members_[actor.id] = founded;
    SetGuild(actor.id, founded.guild);
    news_.insert(actor.id);
  }
  LOG(INFO) << actor.name << " founded " << founded.name;
}

void GuildService::Ask(uint32_t id, const std::string& name) {
  const uint32_t asked = copies_.PlayerNamed(name);
  if (asked == 0) {
    clients_.Refuse(
        id, Msg("Nobody of that name is playing in $0 now.", Name(world_)));
    return;
  }
  const std::string asked_name = copies_.PlayerOf(asked).name;
  if (members_.contains(asked)) {
    clients_.Refuse(id, Msg("$0 is in a guild already.", Name(asked_name)));
    return;
  }
  Run(
      id, [id, asked](Guilds& guilds) { return guilds.Invite(id, asked); },
      [this, asked, asked_name](const Actor& actor, const Membership& guild) {
        protocol::World question;
        question.mutable_invite()->set_guild(guild.name);
        question.mutable_invite()->set_from(actor.name);
        clients_.Send(asked, question);
        clients_.Notify(actor.id, Msg("You asked $0 to join $1.",
                                      Name(asked_name), Name(guild.name)));
      });
}

void GuildService::Joined(const Actor& actor, const Membership& joined) {
  if (clients_.Has(actor.id)) {
    members_[actor.id] = joined;
    SetGuild(actor.id, joined.guild);
  }
  Refresh(joined.guild);
  Tell(joined.guild, Msg("$0 joined $1.", Name(actor.name), Name(joined.name)));
}

void GuildService::Quit(const Actor& actor, const Left& left) {
  if (members_.erase(actor.id) > 0) {
    SetGuild(actor.id, 0);
    news_.insert(actor.id);
  }
  Refresh(left.guild);
  const Part who = Name(actor.name);
  const Part guild = Name(left.name);
  if (left.successor != 0) {
    if (const auto next = members_.find(left.successor);
        next != members_.end()) {
      next->second.rank = protocol::RANK_LEADER;
      news_.insert(left.successor);
    }
    // Translators: $2 is who leads the guild after them.
    Tell(left.guild, Msg("$0 left $1. $2 leads it now.", who, guild,
                         Name(left.successor_name)));
  } else {
    Tell(left.guild, Msg("$0 left $1.", who, guild));
  }
  clients_.Notify(actor.id,
                  left.ended
                      ? Msg("You were the last in $0, so it's no more.", guild)
                      : Msg("You left $0.", guild));
}

void GuildService::Promoted(uint32_t player, protocol::Rank rank,
                            const Changed& changed) {
  if (const auto member = members_.find(player); member != members_.end()) {
    member->second.rank = rank;
  }
  Refresh(changed.guild);
  const Part who = Name(changed.player_name);
  Tell(changed.guild, rank == protocol::RANK_OFFICER
                          ? Msg("$0 is an officer now.", who)
                          : Msg("$0 is a member now.", who));
}

void GuildService::Kicked(const Actor& actor, uint32_t player,
                          const Changed& kicked) {
  if (members_.erase(player) > 0) {
    SetGuild(player, 0);
    news_.insert(player);
    clients_.Notify(player,
                    Msg("You were removed from $0.", Name(kicked.guild_name)));
  }
  Refresh(kicked.guild);
  Tell(kicked.guild, Msg("$0 removed $1 from $2.", Name(actor.name),
                         Name(kicked.player_name), Name(kicked.guild_name)));
}

void GuildService::Disbanded(const Actor& actor, const Membership& ended) {
  Tell(ended.guild,
       Msg("$0 disbanded $1.", Name(actor.name), Name(ended.name)));
  std::erase_if(members_, [&](const auto& member) {
    if (member.second.guild != ended.guild) {
      return false;
    }
    SetGuild(member.first, 0);
    news_.insert(member.first);
    return true;
  });
}

void GuildService::Challenged(const Actor& actor, const War& war) {
  if (war.id == 0) {
    // Translators: /war is the chat's command, which stays as it is, and $0
    // the guild that asks.
    Tell(war.challenged,
         Msg("$0 asks $1 to war. Your leader types /war $0 to say yes.",
             Name(war.challenger_name), Name(war.challenged_name)),
         protocol::CHANNEL_GUILD);
    clients_.Notify(actor.id,
                    Msg("You asked $0 to war.", Name(war.challenged_name)));
    return;
  }
  LOG(INFO) << war.challenger_name << " and " << war.challenged_name
            << " went to war";
  wars_.push_back(war);
  copies_.SetWars(wars_);
  const uint64_t minutes = Guilds::kWarLength.count();
  const Sentence news =
      MsgN("$0 and $1 are at war, for $2 minute.",
           "$0 and $1 are at war, for $2 minutes.", minutes,
           Name(war.challenger_name), Name(war.challenged_name), minutes);
  for (const uint32_t guild : {war.challenger, war.challenged}) {
    Tell(guild, news, protocol::CHANNEL_GUILD);
    Refresh(guild);
  }
}

void GuildService::ReadWars() {
  const auto now = std::chrono::steady_clock::now();
  if (reading_wars_ || now - wars_read_ < kReadWarsEvery) {
    return;
  }
  wars_read_ = now;
  reading_wars_ = true;
  storage_.Run(
      [world = world_](Stores& stores) { return stores.guilds.Wars(world); },
      [this](absl::StatusOr<std::vector<War>> read) {
        reading_wars_ = false;
        if (!read.ok()) {
          LOG(ERROR) << "couldn't read the wars: " << read.status();
          return;
        }
        TakeWars(*std::move(read));
      });
}

void GuildService::TakeWars(std::vector<War> read) {
  // Wars no longer in MySQL have ended.
  for (const War& war : wars_) {
    if (std::ranges::find(read, war.id, &War::id) != read.end()) {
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
  for (const War& war : read) {
    const auto before = std::ranges::find(wars_, war.id, &War::id);
    if (before == wars_.end() ||
        before->challenger_kills != war.challenger_kills ||
        before->challenged_kills != war.challenged_kills) {
      Refresh(war.challenger);
      Refresh(war.challenged);
    }
  }
  wars_ = std::move(read);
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

void GuildService::SendNews() {
  ZoneScoped;
  // The players who change meanwhile wait for the next read.
  if (news_.empty() || reading_rosters_) {
    return;
  }
  std::set<uint32_t> guilds;
  std::vector<uint32_t> readers;
  for (const uint32_t id : std::exchange(news_, {})) {
    if (const Membership* member = Of(id); member != nullptr) {
      guilds.insert(member->guild);
      readers.push_back(id);
    } else {
      Show(id, {});
    }
  }
  if (guilds.empty()) {
    return;
  }
  reading_rosters_ = true;
  storage_.Run(
      [guilds = std::move(guilds)](Stores& stores) {
        Rosters rosters;
        for (const uint32_t guild : guilds) {
          absl::StatusOr<std::vector<protocol::GuildMember>> roster =
              stores.guilds.Roster(guild);
          if (!roster.ok()) {
            LOG(ERROR) << "couldn't read guild " << guild
                       << "'s roster: " << roster.status();
          }
          rosters[guild] = roster.ok() ? *std::move(roster)
                                       : std::vector<protocol::GuildMember>();
        }
        return rosters;
      },
      [this, readers = std::move(readers)](Rosters rosters) {
        reading_rosters_ = false;
        for (auto& [guild, roster] : rosters) {
          for (protocol::GuildMember& member : roster) {
            if (copies_.Of(member.id()) != nullptr) {
              member.set_online(true);
              member.set_level(static_cast<uint32_t>(
                  LevelFor(copies_.PlayerOf(member.id()).experience).number));
            }
          }
        }
        for (const uint32_t id : readers) {
          Show(id, rosters);
        }
      });
}

void GuildService::Show(uint32_t id, const Rosters& rosters) {
  protocol::World news;
  protocol::Guild* guild = news.mutable_guild();
  if (const Membership* member = Of(id); member != nullptr) {
    const auto roster = rosters.find(member->guild);
    if (roster == rosters.end()) {
      // They changed guilds during the read.
      news_.insert(id);
      return;
    }
    guild->set_name(member->name);
    guild->set_rank(member->rank);
    guild->mutable_members()->Add(roster->second.begin(), roster->second.end());
    if (const War* war = WarOf(member->guild); war != nullptr) {
      const bool challenger = war->challenger == member->guild;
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

}  // namespace nanommo
