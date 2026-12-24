#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/time/time.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "server/login/consul.h"
#include "server/net/server.h"
#include "server/telemetry/tracing.h"
#include "server/world/field.h"
#include "server/world/weather.h"

namespace nanommo {

namespace {

constexpr std::chrono::seconds kReadWindowEvery{1};

// Seconds. A later arrival would find Campus Martius closing.
constexpr int64_t kLastMinute = 60;

}  // namespace

void Server::SetCampus(std::optional<CampusListing> campus) {
  const int64_t now = UnixMs() / 1000;
  const bool was_open = closes() > now;
  campus_ = std::move(campus);
  if (was_open || !campus_ || campus_->closes <= now) {
    return;
  }
  LOG(INFO) << "Campus Martius is open, at " << campus_->host << ":"
            << campus_->port;
  const uint64_t minutes = (campus_->closes - now + 59) / 60;
  const uint64_t lobby =
      campus_->fights > now ? (campus_->fights - now + 59) / 60 : 0;
  const Sentence open =
      lobby > 0
          ? MsgN(
                "The lobbies of Campus Martius are open for $0 minute, and "
                "its fight starts after them. Each faction's herald in the "
                "Meadows sends its own there.",
                "The lobbies of Campus Martius are open for $0 minutes, and "
                "its fight starts after them. Each faction's herald in the "
                "Meadows sends its own there.",
                lobby, lobby)
          : MsgN(
                "Campus Martius is open for $0 minute. Each faction's herald "
                "in the Meadows sends its own there.",
                "Campus Martius is open for $0 minutes. Each faction's herald "
                "in the Meadows sends its own there.",
                minutes, minutes);
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      if (player.faction != 0 && leases_.contains(id)) {
        Notify(id, open);
      }
    }
  }
}

void Server::SetHome(std::optional<protocol::WorldListing> home) {
  home_ = std::move(home);
}

void Server::Enlist(uint32_t id, uint32_t npc) {
  World& land = *WorldOf(id);
  const absl::Status sworn = land.Enlist(id, npc);
  if (!sworn.ok()) {
    Refuse(id, SentenceOf(sworn));
    return;
  }
  const Player& player = land.players().at(id);
  LOG(INFO) << player.name << " joined faction " << player.faction;
}

void Server::March(uint32_t id, uint32_t npc) {
  World& land = *WorldOf(id);
  if (const absl::Status may = land.MayMarch(id, npc); !may.ok()) {
    Refuse(id, SentenceOf(may));
    return;
  }
  const std::optional<CampusListing> campus = campus_;
  const int64_t now = UnixMs() / 1000;
  if (!campus || campus->closes <= now) {
    Refuse(id, Msg("Campus Martius is closed."));
    return;
  }
  if (campus->fights > now && campus->fights - now <= kLastMinute) {
    Refuse(id, Msg("The lobbies of Campus Martius close in under a minute."));
    return;
  }
  if (campus->closes - now <= kLastMinute) {
    Refuse(id, Msg("Campus Martius closes in under a minute."));
    return;
  }
  // Cancels the trade and the duel, which notifies the other player.
  land.CancelTrade(id);
  const Player& player = land.players().at(id);
  if (const uint32_t other = land.CallOffDuel(id); other != 0) {
    Notify(other, Msg("$0 has gone, so the duel's off.", Name(player.name)));
  }
  if (Move({id}, campus->host, campus->port) == 1) {
    LOG(INFO) << player.name << " went to Campus Martius";
  }
}

int Server::Move(const std::vector<uint32_t>& ids, const std::string& host,
                 uint16_t port) {
  if (!Save(ids).ok()) {
    return 0;
  }
  // Tokens before leases, so a failure leaves the players here.
  std::map<uint32_t, std::string> tokens;
  std::map<uint32_t, std::string> leases;
  for (const uint32_t id : ids) {
    const auto lease = leases_.find(id);
    if (lease == leases_.end()) {
      continue;
    }
    absl::StatusOr<std::string> token = tokens_.Issue(id);
    if (!token.ok()) {
      LOG(ERROR) << "couldn't move player " << id << ": " << token.status();
      continue;
    }
    tokens[id] = *std::move(token);
    leases[id] = lease->second;
  }
  // The next instance rejects a Hello while the lease names this one.
  const absl::StatusOr<std::set<uint32_t>> passed =
      players_.Pass(name_, leases, InstanceId({.name = name_, .port = port}));
  if (!passed.ok()) {
    LOG(ERROR) << "couldn't pass the leases on: " << passed.status();
    return 0;
  }
  int told = 0;
  for (const auto& [id, token] : tokens) {
    if (!passed->contains(id)) {
      LOG(ERROR) << "couldn't move player " << id
                 << ": their lease isn't this instance's";
      continue;
    }
    // Held by the next instance now, so Leave must not release it.
    leases_.erase(id);
    protocol::World move;
    move.mutable_move()->set_host(host);
    move.mutable_move()->set_port(port);
    move.mutable_move()->set_token(token);
    sessions_.at(id)->Send(Frame(move));
    ++told;
  }
  return told;
}

const Return* Server::ReturnOf(uint32_t id) const {
  const auto back = returns_.find(id);
  return back != returns_.end() ? &back->second : nullptr;
}

void Server::TellKills(const std::vector<WarKill>& kills) {
  for (const WarKill& kill : kills) {
    const Sentence news =
        Msg("$0 killed $1.",
            Name(WorldOf(kill.killer)->players().at(kill.killer).name),
            Name(WorldOf(kill.victim)->players().at(kill.victim).name));
    LOG(INFO) << news.english;
    // Players are anonymous in a battle.
    if (Lands()[WorldOf(kill.victim)->players().at(kill.victim).land].battle) {
      continue;
    }
    TellGuild(kill.guild, news, protocol::CHANNEL_GUILD);
    if (const War* war = WarOf(kill.guild); war != nullptr) {
      TellGuild(war->Against(kill.guild), news, protocol::CHANNEL_GUILD);
    }
  }
}

void Server::ReadWindow() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (battles_ == nullptr || now - window_read_ < kReadWindowEvery) {
    return;
  }
  window_read_ = now;
  int64_t called_fights = 0;
  if (const absl::StatusOr<int64_t> called =
          battles_->Called(name_, &called_fights);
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

void Server::StartFight() {
  const Field* field = copies_.field();
  if (battles_ == nullptr || !closes_ || field == nullptr ||
      field->phase() != Phase::kLobby) {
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

void Server::SendHome() {
  std::vector<uint32_t> going;
  going.reserve(leases_.size());
  for (const auto& [id, lease] : leases_) {
    going.push_back(id);
  }
  if (going.empty()) {
    return;
  }
  TellEveryone(Closed());
  if (!home_) {
    LOG(WARNING) << "no instance of " << name_ << " to send " << going.size()
                 << " players back to, so they leave";
    for (const uint32_t id : going) {
      sessions_.at(id)->Close();
    }
    return;
  }
  const protocol::WorldListing& home = *home_;
  const int told = Move(going, home.host(), static_cast<uint16_t>(home.port()));
  LOG(INFO) << "sent " << told << " of " << going.size() << " players back to "
            << home.host() << ":" << home.port();
}

void Server::TellEveryone(const Sentence& said) {
  for (const auto& [id, lease] : leases_) {
    Notify(id, said);
  }
}

Sentence Server::Closed() const {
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
