#include "server/net/campus_martius.h"

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/time/time.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "server/login/consul.h"
#include "server/world/field.h"
#include "server/world/weather.h"

namespace nanommo {

namespace {

constexpr std::chrono::seconds kReadWindowEvery{1};

// Seconds. A later arrival would find Campus Martius closing.
constexpr int64_t kLastMinute = 60;

}  // namespace

CampusMartius::CampusMartius(std::string world, Battles* battles,
                             Copies& copies, Clients& clients,
                             HeldPlayers& held)
    : world_(std::move(world)),
      battles_(battles),
      copies_(copies),
      clients_(clients),
      held_(held) {}

int64_t CampusMartius::closes() const {
  if (battles_ != nullptr) {
    return closes_.value_or(0);
  }
  return listing_ ? listing_->closes : 0;
}

int64_t CampusMartius::fights() const {
  if (battles_ != nullptr) {
    return closes_ ? fights_ : 0;
  }
  return listing_ ? listing_->fights : 0;
}

void CampusMartius::SetListing(std::optional<CampusListing> campus) {
  const int64_t now = UnixMs() / 1000;
  const bool was_open = closes() > now;
  listing_ = std::move(campus);
  if (was_open || !listing_ || listing_->closes <= now) {
    return;
  }
  LOG(INFO) << "Campus Martius is open, at " << listing_->host << ":"
            << listing_->port;
  const uint64_t minutes = (listing_->closes - now + 59) / 60;
  const uint64_t lobby =
      listing_->fights > now ? (listing_->fights - now + 59) / 60 : 0;
  const Sentence open =
      lobby > 0
          ? MsgN(
                "The lobbies of Campus Martius are open for $0 minute, and "
                "its fight starts after them. Each faction's herald in the "
                "Meadows sends its people there.",
                "The lobbies of Campus Martius are open for $0 minutes, and "
                "its fight starts after them. Each faction's herald in the "
                "Meadows sends its people there.",
                lobby, lobby)
          : MsgN(
                "Campus Martius is open for $0 minute. Each faction's herald "
                "in the Meadows sends its people there.",
                "Campus Martius is open for $0 minutes. Each faction's herald "
                "in the Meadows sends its people there.",
                minutes, minutes);
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      if (player.faction != 0 && held_.Holds(id)) {
        clients_.Notify(id, open);
      }
    }
  }
}

void CampusMartius::SetHome(std::optional<protocol::WorldListing> home) {
  home_ = std::move(home);
}

std::optional<Return> CampusMartius::PlaceAtBase(Player& player) const {
  const std::optional<Position> base =
      BaseOf(copies_.content().campus, player.faction);
  if (!base) {
    return std::nullopt;
  }
  const Return back{.land = player.land, .x = player.x, .z = player.z};
  player.land = BattleLand();
  MoveTo(player, *base);
  return back;
}

void CampusMartius::Greet(uint32_t id) {
  const Copy* copy = copies_.Of(id);
  if (copy == nullptr || copy->lobby == 0) {
    return;
  }
  const int64_t left = std::max<int64_t>(fights_ - UnixMs() / 1000, 0);
  clients_.Notify(id, MsgN("Your faction gathers in its lobby, and the fight "
                           "starts in $0 minute.",
                           "Your faction gathers in its lobby, and the fight "
                           "starts in $0 minutes.",
                           (left + 59) / 60, (left + 59) / 60));
}

void CampusMartius::Act(uint32_t id, const protocol::Input& input) {
  if (input.enlist() != 0) {
    Enlist(id, input.enlist());
  }
  if (input.march() != 0) {
    March(id, input.march());
  }
}

void CampusMartius::Step() {
  if (battles_ == nullptr) {
    return;
  }
  ReadWindow();
  StartFight();
}

protocol::Battle CampusMartius::Shown() const {
  protocol::Battle battle;
  const int64_t now = UnixMs() / 1000;
  if (const int64_t left = closes() - now; left > 0) {
    battle.set_left(static_cast<uint32_t>(left));
    if (const int64_t fights = this->fights(); fights != 0) {
      battle.set_lobby(
          static_cast<uint32_t>(std::max<int64_t>(fights - now, 0)));
    }
    const std::map<uint32_t, uint32_t> waiting = copies_.Waiting();
    battle.mutable_waiting()->insert(waiting.begin(), waiting.end());
    battle.mutable_kills()->insert(kills_.begin(), kills_.end());
    if (const Field* field = copies_.field(); field != nullptr) {
      battle.mutable_points()->insert(field->holders().begin(),
                                      field->holders().end());
      battle.mutable_score()->insert(field->score().begin(),
                                     field->score().end());
      const std::map<uint32_t, uint32_t> towers = field->Standing();
      battle.mutable_towers()->insert(towers.begin(), towers.end());
    }
  }
  return battle;
}

void CampusMartius::Enlist(uint32_t id, uint32_t npc) {
  World& land = *copies_.WorldOf(id);
  const absl::Status sworn = land.townsfolk().Enlist(id, npc);
  if (!sworn.ok()) {
    clients_.Refuse(id, SentenceOf(sworn));
    return;
  }
  const Player& player = land.players().at(id);
  LOG(INFO) << player.name << " joined faction " << player.faction;
}

void CampusMartius::March(uint32_t id, uint32_t npc) {
  World& land = *copies_.WorldOf(id);
  if (const absl::Status may = land.townsfolk().MayMarch(id, npc); !may.ok()) {
    clients_.Refuse(id, SentenceOf(may));
    return;
  }
  const std::optional<CampusListing> campus = listing_;
  const int64_t now = UnixMs() / 1000;
  if (!campus || campus->closes <= now) {
    clients_.Refuse(id, Msg("Campus Martius is closed."));
    return;
  }
  if (campus->fights > now && campus->fights - now <= kLastMinute) {
    clients_.Refuse(
        id, Msg("The lobbies of Campus Martius close in under a minute."));
    return;
  }
  if (campus->closes - now <= kLastMinute) {
    clients_.Refuse(id, Msg("Campus Martius closes in under a minute."));
    return;
  }
  // Cancels the trade and the duel, which notifies the other player.
  land.trading().Cancel(id);
  const Player& player = land.players().at(id);
  if (const uint32_t other = land.dueling().CallOff(id); other != 0) {
    clients_.Notify(other,
                    Msg("$0 has gone, so the duel's off.", Name(player.name)));
  }
  if (held_.Move({id}, campus->host, campus->port) == 1) {
    LOG(INFO) << player.name << " went to Campus Martius";
  }
}

void CampusMartius::ReadWindow() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (now - window_read_ < kReadWindowEvery) {
    return;
  }
  window_read_ = now;
  int64_t called_fights = 0;
  if (const absl::StatusOr<int64_t> called =
          battles_->Called(world_, &called_fights);
      called.ok()) {
    called_ = {.fights = called_fights, .closes = *called};
  } else {
    LOG(ERROR) << "couldn't read whether Campus Martius was called open: "
               << called.status();
  }
  const int64_t unix_now = UnixMs() / 1000;
  const std::optional<Opening> window =
      OpeningAt(copies_.content().campus, unix_now, called_);
  const std::optional<int64_t> closes =
      window ? std::optional<int64_t>(window->closes) : std::nullopt;
  if (closes != closes_) {
    if (!closes_) {
      kills_.clear();
      fights_ = window->fights;
      copies_.ResetField(fights_ > unix_now);
    }
    closes_ = closes;
    if (closes) {
      LOG(INFO) << "Campus Martius is open until "
                << absl::FormatTime("%H:%M UTC", absl::FromUnixSeconds(*closes),
                                    absl::UTCTimeZone());
    } else {
      LOG(INFO) << "Campus Martius has closed";
    }
  }
  if (!closes_) {
    SendHome();
    return;
  }
  if (const Field* field = copies_.field();
      field != nullptr && field->phase() == Phase::kLobby) {
    fights_ = window->fights;
  }
  if (*closes_ - unix_now > kLastMinute) {
    warned_ = false;
  } else if (!warned_) {
    warned_ = true;
    TellEveryone(Msg("Campus Martius closes in a minute."));
  }
}

void CampusMartius::StartFight() {
  const Field* field = copies_.field();
  if (!closes_ || field == nullptr || field->phase() != Phase::kLobby) {
    return;
  }
  if (const int64_t left = fights_ - UnixMs() / 1000; left > 0) {
    const int64_t minutes = (left + 59) / 60;
    if (minutes != told_ && (minutes % 5 == 0 || minutes == 1)) {
      told_ = minutes;
      TellEveryone(MsgN("The fight starts in $0 minute.",
                        "The fight starts in $0 minutes.", minutes, minutes));
    }
    return;
  }
  told_ = 0;
  const std::vector<uint32_t> mustered = copies_.Muster();
  TellEveryone(Msg("The lobbies have closed, and the fight has started."));
  LOG(INFO) << "Campus Martius's fight has started, with " << mustered.size()
            << " players";
}

void CampusMartius::SendHome() {
  const std::vector<uint32_t> going = held_.Ids();
  if (going.empty()) {
    return;
  }
  TellEveryone(Closed());
  if (!home_) {
    LOG(WARNING) << "no instance of " << world_ << " to send " << going.size()
                 << " players back to, so they leave";
    for (const uint32_t id : going) {
      clients_.Close(id);
    }
    return;
  }
  const protocol::WorldListing& home = *home_;
  const int told =
      held_.Move(going, home.host(), static_cast<uint16_t>(home.port()));
  LOG(INFO) << "sent " << told << " of " << going.size() << " players back to "
            << home.host() << ":" << home.port();
}

void CampusMartius::TellEveryone(const Sentence& said) {
  for (const uint32_t id : held_.Ids()) {
    clients_.Notify(id, said);
  }
}

Sentence CampusMartius::Closed() const {
  uint32_t most = 0;
  uint32_t ahead = 0;
  bool shared = false;
  if (const Field* field = copies_.field(); field != nullptr) {
    for (const auto& [faction, score] : field->score()) {
      if (score > most) {
        most = score;
        ahead = faction;
        shared = false;
      } else if (score == most) {
        shared = true;
      }
    }
  }
  const auto faction = copies_.content().factions.find(ahead);
  if (most == 0 || faction == copies_.content().factions.end()) {
    return Msg("Campus Martius has closed.");
  }
  if (shared) {
    // Translators: $0 is the score the factions ahead have.
    return Msg(
        "Campus Martius has closed, with the lead shared, on a score of "
        "$0.",
        most);
  }
  // Translators: $0 is a faction, as "Concordia", and $1 its score.
  return Msg("Campus Martius has closed, with $0 ahead, on a score of $1.",
             Of(faction->second), most);
}

}  // namespace nanommo
