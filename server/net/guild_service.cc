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
#include "server/world/inventory.h"
#include "server/world/levels.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

// Same as the saver's flush interval.
constexpr std::chrono::seconds kReadWarsEvery{5};
constexpr std::chrono::seconds kReadGoldEvery{10};
constexpr std::chrono::seconds kSettleEvery{1};

// As the members of `guild` see it.
protocol::GuildWar SeenBy(uint32_t guild, const War& war) {
  const bool challenger = war.challenger == guild;
  protocol::GuildWar seen;
  seen.set_enemy(challenger ? war.challenged_name : war.challenger_name);
  seen.set_kills(challenger ? war.challenger_kills : war.challenged_kills);
  seen.set_enemy_kills(challenger ? war.challenged_kills
                                  : war.challenger_kills);
  return seen;
}

}  // namespace

GuildService::GuildService(std::string world, StorageThread& storage,
                           Copies& copies, Clients& clients, HeldPlayers& held)
    : world_(std::move(world)),
      storage_(storage),
      copies_(copies),
      clients_(clients),
      held_(held) {}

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
  gold_waits_ = true;
  if (World* land = copies_.WorldOf(id); land != nullptr) {
    land->bags().ResaveBankMoves(id);
  }
}

void GuildService::Leave(uint32_t id) {
  here_.erase(id);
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
      Create(id, action.create());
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
          [this](const Actor& actor, const Left& ended) {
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
    case protocol::GuildAction::kDeposit:
      PutInBank(id, action.deposit());
      break;
    case protocol::GuildAction::kWithdraw:
      Withdraw(id, action.withdraw());
      break;
    case protocol::GuildAction::kSay:
    case protocol::GuildAction::ACTION_NOT_SET:
      break;
  }
}

void GuildService::Create(uint32_t id, const std::string& name) {
  if (!held_.BeginFounding(id)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::Status reserved = copies_.WorldOf(id)->bags().ReserveGuildFee(id);
  if (!reserved.ok()) {
    held_.EndFounding(id);
    clients_.Refuse(id, reserved);
    return;
  }
  storage_.Run(
      [world = world_, id, name](Stores& stores) {
        return stores.guilds.Create(world, id, name);
      },
      [this, id](const absl::StatusOr<Membership>& founded) {
        copies_.WorldOf(id)->bags().SettleGuildFee(id, founded.ok());
        if (founded.ok()) {
          Founded({.id = id, .name = copies_.PlayerOf(id).name}, *founded);
        } else {
          clients_.Refuse(id, founded.status());
        }
        held_.EndFounding(id);
      });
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

void GuildService::PutInBank(uint32_t id, uint32_t gold) {
  const Membership* member = Of(id);
  World* land = copies_.WorldOf(id);
  if (member == nullptr || land == nullptr) {
    clients_.Refuse(id, Msg("You're in no guild."));
    return;
  }
  const absl::Status put = land->bags().PutInBank(id, member->guild, gold);
  if (!put.ok()) {
    clients_.Refuse(id, SentenceOf(put));
    return;
  }
  LOG(INFO) << copies_.PlayerOf(id).name << " put " << gold
            << " gold in the bank of " << member->name;
  Refresh(member->guild);
}

void GuildService::Withdraw(uint32_t id, uint32_t gold) {
  if (uint64_t{copies_.PlayerOf(id).inventory.gold()} + gold >
      Inventory::kMostGold) {
    clients_.Refuse(id, SentenceOf(NoPurse()));
    return;
  }
  Run(
      id, [id, gold](Guilds& guilds) { return guilds.Withdraw(id, gold); },
      [this, gold](const Actor& actor, const Membership& guild) {
        LOG(INFO) << actor.name << " took " << gold
                  << " gold out of the bank of " << guild.name;
        gold_waits_ = true;
        Refresh(guild.guild);
        Tell(guild.guild,
             Msg("$0 took $1 out of the guild's bank.", Name(actor.name),
                 Gold(gold)),
             protocol::CHANNEL_GUILD);
      });
}

void GuildService::SettleGold(const std::vector<uint32_t>& here) {
  const auto now = std::chrono::steady_clock::now();
  if (reading_gold_ || here.empty()) {
    return;
  }
  if (!gold_waits_ && now - gold_read_ < kSettleEvery) {
    return;
  }
  std::vector<uint64_t> moves;
  for (const uint32_t id : here) {
    for (const protocol::BankMove& move :
         copies_.PlayerOf(id).inventory.items().bank_moves()) {
      moves.push_back(move.id());
    }
  }
  if (!gold_waits_ && moves.empty() && now - gold_read_ < kReadGoldEvery) {
    return;
  }
  gold_waits_ = false;
  gold_read_ = now;
  reading_gold_ = true;
  here_ = {here.begin(), here.end()};
  storage_.Run([moves = std::move(moves)](
                   Stores& stores) { return stores.guilds.News(moves); },
               [this](const absl::StatusOr<BankNews>& news) {
                 reading_gold_ = false;
                 if (!news.ok()) {
                   LOG(ERROR)
                       << "couldn't read the banks' gold: " << news.status();
                   return;
                 }
                 TakeNews(*news);
               });
}

void GuildService::TakeNews(const BankNews& news) {
  for (const Payout& payout : news.payouts) {
    World* land = here_.contains(payout.player) ? copies_.WorldOf(payout.player)
                                                : nullptr;
    if (land == nullptr) {
      continue;
    }
    const absl::Status paid =
        land->bags().PayOut(payout.player, payout.id, payout.gold);
    if (paid.ok()) {
      told_.erase(payout.id);
    } else if (told_.insert(payout.id).second) {
      clients_.Notify(payout.player, SentenceOf(paid));
    }
  }
  if (news.settled.empty()) {
    return;
  }
  for (const uint32_t id : here_) {
    World* land = copies_.WorldOf(id);
    if (land == nullptr) {
      continue;
    }
    for (const protocol::BankMove& move :
         copies_.PlayerOf(id).inventory.items().bank_moves()) {
      if (move.guild() != 0 && news.settled.contains(move.id())) {
        Refresh(move.guild());
      }
    }
    land->bags().Settle(id, news.settled);
  }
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
  gold_waits_ = gold_waits_ || left.gold > 0;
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

void GuildService::Disbanded(const Actor& actor, const Left& ended) {
  gold_waits_ = gold_waits_ || ended.gold > 0;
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

void GuildService::ShowResults() {
  const auto now = std::chrono::steady_clock::now();
  for (auto counted = counted_at_.begin(); counted != counted_at_.end();) {
    if (now < counted->second) {
      ++counted;
      continue;
    }
    Refresh(counted->first);
    counted = counted_at_.erase(counted);
  }
}

void GuildService::ReadWars() {
  ShowResults();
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
  // Wars that the read leaves out have ended.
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
      counted_at_[guild] =
          std::chrono::steady_clock::now() + Guilds::kWarSettles;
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
          absl::StatusOr<Bank> bank = stores.guilds.BankOf(guild);
          absl::StatusOr<War> last_war = stores.guilds.LastWar(guild);
          Read& read = rosters[guild];
          if (roster.ok()) {
            read.roster = *std::move(roster);
          } else {
            LOG(ERROR) << "couldn't read guild " << guild
                       << "'s roster: " << roster.status();
          }
          if (bank.ok()) {
            read.bank = *std::move(bank);
          } else if (!absl::IsNotFound(bank.status())) {
            LOG(ERROR) << "couldn't read guild " << guild
                       << "'s bank: " << bank.status();
          }
          if (last_war.ok()) {
            read.last_war = *std::move(last_war);
          } else if (!absl::IsNotFound(last_war.status())) {
            LOG(ERROR) << "couldn't read guild " << guild
                       << "'s last war: " << last_war.status();
          }
        }
        return rosters;
      },
      [this, readers = std::move(readers)](Rosters rosters) {
        reading_rosters_ = false;
        for (auto& [guild, read] : rosters) {
          for (protocol::GuildMember& member : read.roster) {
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

protocol::GuildBank GuildService::Shown(uint32_t guild,
                                        const Bank& bank) const {
  protocol::GuildBank shown;
  shown.set_gold(bank.gold);
  for (const auto& [id, membership] : members_) {
    if (membership.guild != guild || copies_.Of(id) == nullptr) {
      continue;
    }
    const Player& member = copies_.PlayerOf(id);
    for (const protocol::BankMove& move :
         member.inventory.items().bank_moves()) {
      if (move.guild() == guild &&
          std::ranges::find(bank.log, move.id(), &BankEntry::id) ==
              bank.log.end()) {
        protocol::BankEntry& entry = *shown.add_log();
        entry.set_name(member.name);
        entry.set_gold(static_cast<int32_t>(move.gold()));
      }
    }
  }
  for (const BankEntry& done : bank.log) {
    protocol::BankEntry& entry = *shown.add_log();
    entry.set_name(done.name);
    entry.set_gold(done.gold);
    entry.set_at(done.at);
  }
  return shown;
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
    const Read& read = roster->second;
    guild->mutable_members()->Add(read.roster.begin(), read.roster.end());
    *guild->mutable_bank() = Shown(member->guild, read.bank);
    if (const War* war = WarOf(member->guild); war != nullptr) {
      *guild->mutable_war() = SeenBy(member->guild, *war);
      guild->mutable_war()->set_left(static_cast<uint32_t>(war->left.count()));
    }
    if (read.last_war) {
      *guild->mutable_last_war() = SeenBy(member->guild, *read.last_war);
      guild->mutable_last_war()->set_ended(read.last_war->ends_at);
    }
  }
  clients_.Send(id, news);
}

}  // namespace nanommo
