#include "server/net/party_service.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/match.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "server/world/levels.h"

namespace nanommo {

namespace {

// Ticks. 5 Hz.
constexpr int kPartyEvery = 4;
// A multiple of it, 1 Hz.
constexpr int kPlacesEvery = 20;

}  // namespace

PartyService::PartyService(std::string world, Copies& copies, Clients& clients,
                           const GuildService& guilds)
    : world_(std::move(world)),
      copies_(copies),
      clients_(clients),
      guilds_(guilds) {}

void PartyService::Act(uint32_t id, const protocol::PartyAction& action) {
  if (!clients_.Allow(id, Limit::kDuel)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  switch (action.action_case()) {
    case protocol::PartyAction::kInvite:
      Invite(id, action.invite());
      break;
    case protocol::PartyAction::kAccept:
      Accept(id);
      break;
    case protocol::PartyAction::kDecline:
      Decline(id);
      break;
    case protocol::PartyAction::kLeave:
      if (parties_.Of(id) == 0) {
        clients_.Refuse(id, Msg("You're in no party."));
        break;
      }
      parties_.StayOut(id, copies_.IdOf(id));
      if (parties_.Musters(id)) {
        parties_.StayHome(id, copies_.PlayerOf(id).guild);
      }
      Quit(id);
      clients_.Notify(id, Msg("You left the party."));
      break;
    case protocol::PartyAction::ACTION_NOT_SET:
      break;
  }
}

void PartyService::Invite(uint32_t id, const std::string& name) {
  const uint32_t asked = copies_.PlayerNamed(name);
  if (asked == 0) {
    clients_.Refuse(
        id, Msg("Nobody of that name is playing in $0 now.", Name(world_)));
    return;
  }
  const std::string& asked_name = copies_.PlayerOf(asked).name;
  if (asked != id && parties_.Of(asked) != 0) {
    clients_.Refuse(id, Msg("$0 is in a party already.", Name(asked_name)));
    return;
  }
  if (const absl::Status invited =
          parties_.Invite(id, asked, std::chrono::steady_clock::now());
      !invited.ok()) {
    clients_.Refuse(id, invited);
    return;
  }
  news_.insert(asked);
  clients_.Notify(id,
                  Msg("You asked $0 to join your party.", Name(asked_name)));
}

void PartyService::Accept(uint32_t id) {
  const absl::StatusOr<uint32_t> party =
      parties_.Accept(id, std::chrono::steady_clock::now());
  if (!party.ok()) {
    clients_.Refuse(id, party.status());
    news_.insert(id);
    return;
  }
  const Sentence joined =
      Msg("$0 joined the party.", Name(copies_.PlayerOf(id).name));
  for (const uint32_t member : parties_.all().at(*party).members) {
    clients_.Notify(member, joined);
  }
}

void PartyService::Decline(uint32_t id) {
  if (const uint32_t from = parties_.Decline(id); from != 0) {
    clients_.Notify(from, Msg("$0 said no to your party.",
                              Name(copies_.PlayerOf(id).name)));
  }
  news_.insert(id);
}

void PartyService::JoinLiveParty(uint32_t id, const std::string& name,
                                 bool game_master) {
  const bool leads = absl::EqualsIgnoreCase(name, live_leader_);
  if (live_leader_.empty() || (game_master && !leads)) {
    return;
  }
  if (!parties_.all().contains(live_party_)) {
    live_party_ = parties_.Start(id);
    parties_.Keep(live_party_);
  } else {
    parties_.Join(live_party_, id, leads);
  }
}

void PartyService::Quit(uint32_t id) {
  const uint32_t party = parties_.Of(id);
  if (party == 0) {
    return;
  }
  const std::vector<uint32_t> members = parties_.all().at(party).members;
  const bool quiet =
      party == live_party_ || parties_.Shares(id) || parties_.Musters(id);
  parties_.Leave(id);
  const Sentence left =
      Msg("$0 left the party.", Name(copies_.PlayerOf(id).name));
  for (const uint32_t member : members) {
    news_.insert(member);
    if (member != id && !quiet) {
      clients_.Notify(member, left);
    }
  }
}

void PartyService::ShareDungeons() {
  std::set<uint32_t> open;
  for (const auto& [copy_id, copy] : copies_.all()) {
    open.insert(copy_id);
  }
  for (const uint32_t id : parties_.Finished(open)) {
    Quit(id);
  }
  for (const auto& [copy_id, copy] : copies_.all()) {
    if (!Lands()[copy.land].dungeon) {
      continue;
    }
    std::vector<uint32_t> inside;
    for (const auto& [id, player] : copy.world.players()) {
      if (!player.unseen) {
        inside.push_back(id);
      }
    }
    // Whoever made the dungeon leads.
    std::ranges::partition(inside,
                           [&](uint32_t id) { return id == copy.owner; });
    parties_.Share(copy_id, inside);
  }
}

void PartyService::MusterGuilds() {
  std::map<uint32_t, std::vector<uint32_t>> at_war;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      // Players are anonymous in a battle.
      if (copy.world.wars().AtWar(player.guild) && !player.unseen &&
          !Lands()[player.land].battle) {
        at_war[player.guild].push_back(id);
      }
    }
  }
  std::set<uint32_t> guilds;
  for (const auto& [guild, members] : at_war) {
    guilds.insert(guild);
  }
  for (const uint32_t id : parties_.Discharged(guilds)) {
    Quit(id);
  }
  for (auto& [guild, members] : at_war) {
    // The highest rank leads, and has a place in a guild with more members than
    // a party holds.
    std::ranges::stable_sort(members, std::ranges::greater(), [&](uint32_t id) {
      const Membership* member = guilds_.Of(id);
      return member != nullptr ? member->rank : protocol::RANK_MEMBER;
    });
    for (const uint32_t id : parties_.Called(guild, members)) {
      const bool had = parties_.Of(id) != 0;
      Quit(id);
      parties_.Muster(guild, id);
      clients_.Notify(
          id, had ? Msg("Your guild is at war, and you've left your party for "
                        "the guild's.")
                  : Msg("Your guild is at war, and you're in the war party."));
    }
  }
}

void PartyService::Leave(uint32_t id) {
  Quit(id);
  for (const uint32_t asked : parties_.Forget(id)) {
    news_.insert(asked);
  }
  news_.erase(id);
}

void PartyService::SendNews() {
  ZoneScoped;
  for (const uint32_t id : parties_.Expire(std::chrono::steady_clock::now())) {
    news_.insert(id);
  }
  ++ticks_;
  if (ticks_ % kPlacesEvery == 0) {
    places_.clear();
  }
  if (ticks_ % kPartyEvery == 0) {
    MusterGuilds();
    ShareDungeons();
  } else if (news_.empty()) {
    return;
  }
  for (const auto& [party_id, party] : parties_.all()) {
    protocol::World news;
    for (const uint32_t member : party.members) {
      const Player& player = copies_.PlayerOf(member);
      protocol::PartyMember* shown = news.mutable_party()->add_members();
      shown->set_id(member);
      shown->set_name(player.name);
      shown->set_level(
          static_cast<uint32_t>(LevelFor(player.experience).number));
      shown->set_health(static_cast<uint32_t>(std::max(player.health, 0)));
      shown->set_max_health(static_cast<uint32_t>(MaxHealthOf(player)));
      const auto [place, moved] = places_.try_emplace(member);
      if (moved) {
        place->second.set_land(static_cast<uint32_t>(player.land));
        place->second.set_x(std::round(player.x.metres()));
        place->second.set_z(std::round(player.z.metres()));
      }
      *shown->mutable_at() = place->second;
    }
    const auto bytes =
        std::make_shared<const std::string>(news.SerializeAsString());
    std::string& sent = sent_[party_id];
    const bool changed = *bytes != sent;
    for (const uint32_t member : party.members) {
      if (changed || news_.contains(member)) {
        clients_.Send(member, bytes);
      }
      news_.erase(member);
    }
    sent = *bytes;
  }
  std::erase_if(sent_, [this](const auto& sent) {
    return !parties_.all().contains(sent.first);
  });
  // Players without a party, who may have a pending invitation.
  for (const uint32_t id : news_) {
    protocol::World news;
    protocol::Party* party = news.mutable_party();
    if (const uint32_t from = parties_.InvitedBy(id); from != 0) {
      party->set_invited_by(copies_.PlayerOf(from).name);
    }
    clients_.Send(id, news);
  }
  news_.clear();
}

std::span<const uint32_t> PartyService::MembersWith(uint32_t id) const {
  const auto party = parties_.all().find(parties_.Of(id));
  if (party == parties_.all().end()) {
    return {};
  }
  return party->second.members;
}

}  // namespace nanommo
