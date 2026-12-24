#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/match.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/server.h"
#include "server/telemetry/tracing.h"
#include "server/world/levels.h"

namespace nanommo {

namespace {

// Ticks. 5 Hz.
constexpr int kPartyEvery = 4;

}  // namespace

void Server::ActInParty(uint32_t id, const protocol::PartyAction& action) {
  if (!limits_.at(id).duel.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  switch (action.action_case()) {
    case protocol::PartyAction::kInvite:
      InviteToParty(id, action.invite());
      break;
    case protocol::PartyAction::kAccept: {
      const absl::StatusOr<uint32_t> party =
          parties_.Accept(id, std::chrono::steady_clock::now());
      if (!party.ok()) {
        Refuse(id, party.status());
        party_news_.insert(id);
        break;
      }
      const Sentence joined =
          Msg("$0 joined the party.", Name(WorldOf(id)->players().at(id).name));
      for (const uint32_t member : parties_.all().at(*party).members) {
        Notify(member, joined);
      }
      break;
    }
    case protocol::PartyAction::kDecline:
      if (const uint32_t from = parties_.Decline(id);
          from != 0 && sessions_.contains(from)) {
        Notify(from, Msg("$0 said no to your party.",
                         Name(WorldOf(id)->players().at(id).name)));
      }
      party_news_.insert(id);
      break;
    case protocol::PartyAction::kLeave:
      if (parties_.Of(id) == 0) {
        Refuse(id, Msg("You're in no party."));
        break;
      }
      LeaveParty(id);
      Notify(id, Msg("You left the party."));
      break;
    case protocol::PartyAction::ACTION_NOT_SET:
      break;
  }
}

void Server::InviteToParty(uint32_t id, const std::string& name) {
  const uint32_t asked = PlayerNamed(name);
  if (asked == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const std::string& asked_name = WorldOf(asked)->players().at(asked).name;
  if (asked != id && parties_.Of(asked) != 0) {
    Refuse(id, Msg("$0 is in a party already.", Name(asked_name)));
    return;
  }
  if (const absl::Status invited =
          parties_.Invite(id, asked, std::chrono::steady_clock::now());
      !invited.ok()) {
    Refuse(id, invited);
    return;
  }
  party_news_.insert(asked);
  Notify(id, Msg("You asked $0 to join your party.", Name(asked_name)));
}

void Server::JoinLiveParty(uint32_t id, const std::string& name) {
  const bool leads = absl::EqualsIgnoreCase(name, live_party_);
  if (live_party_.empty() || (game_masters_.contains(name) && !leads)) {
    return;
  }
  if (!parties_.all().contains(live_party_id_)) {
    live_party_id_ = parties_.Start(id);
    parties_.Keep(live_party_id_);
  } else {
    parties_.Join(live_party_id_, id, leads);
  }
}

void Server::LeaveParty(uint32_t id) {
  const uint32_t party = parties_.Of(id);
  if (party == 0) {
    return;
  }
  const std::vector<uint32_t> members = parties_.all().at(party).members;
  parties_.Leave(id);
  const Sentence left =
      Msg("$0 left the party.", Name(WorldOf(id)->players().at(id).name));
  for (const uint32_t member : members) {
    party_news_.insert(member);
    if (member != id && party != live_party_id_) {
      Notify(member, left);
    }
  }
}

void Server::SendParties() {
  ZoneScoped;
  for (const uint32_t id : parties_.Expire(std::chrono::steady_clock::now())) {
    party_news_.insert(id);
  }
  if (party_news_.empty() && ++party_ticks_ % kPartyEvery != 0) {
    return;
  }
  for (const auto& [party_id, party] : parties_.all()) {
    protocol::World news;
    for (const uint32_t member : party.members) {
      const Player& player = WorldOf(member)->players().at(member);
      protocol::PartyMember* shown = news.mutable_party()->add_members();
      shown->set_id(member);
      shown->set_name(player.name);
      shown->set_level(
          static_cast<uint32_t>(LevelFor(player.experience).number));
      shown->set_health(static_cast<uint32_t>(std::max(player.health, 0)));
      shown->set_max_health(static_cast<uint32_t>(MaxHealthOf(player)));
    }
    const auto bytes =
        std::make_shared<const std::string>(news.SerializeAsString());
    std::string& sent = sent_parties_[party_id];
    const bool changed = *bytes != sent;
    for (const uint32_t member : party.members) {
      if (changed || party_news_.contains(member)) {
        metrics_.AddBytesSent(kHeaderSize + bytes->size());
        sessions_.at(member)->Send(bytes, {});
      }
      party_news_.erase(member);
    }
    sent = *bytes;
  }
  std::erase_if(sent_parties_, [this](const auto& sent) {
    return !parties_.all().contains(sent.first);
  });
  // Players without a party, who may have a pending invitation.
  for (const uint32_t id : party_news_) {
    const auto session = sessions_.find(id);
    if (session == sessions_.end()) {
      continue;
    }
    protocol::World news;
    protocol::Party* party = news.mutable_party();
    if (const uint32_t from = parties_.InvitedBy(id); from != 0) {
      party->set_invited_by(WorldOf(from)->players().at(from).name);
    }
    std::string frame = Frame(news);
    metrics_.AddBytesSent(frame.size());
    session->second->Send(std::move(frame));
  }
  party_news_.clear();
}

}  // namespace nanommo
