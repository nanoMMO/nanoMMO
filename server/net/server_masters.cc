#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

#include "absl/log/log.h"
#include "absl/strings/match.h"

#include "common/protocol/chat.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "server/net/server.h"
#include "server/telemetry/tracing.h"
#include "server/world/field.h"
#include "server/world/weather.h"

namespace nanommo {

bool Server::GameMaster(uint32_t id) {
  const World* land = WorldOf(id);
  return land != nullptr && game_masters_.contains(land->players().at(id).name);
}

void Server::Teleport(uint32_t id, const protocol::Position& to) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  const absl::Status moved = land.Teleport(id, FromProtocol(to));
  if (!moved.ok()) {
    Refuse(id, SentenceOf(moved));
  }
}

void Server::Summon(uint32_t id, const protocol::Summon& summon) {
  if (!GameMaster(id)) {
    return;
  }
  const uint32_t summoned = PlayerNamed(summon.name());
  const uint32_t to = summon.to().empty() ? id : PlayerNamed(summon.to());
  if (summoned == 0 || to == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  if (const absl::Status moved = copies_.Summon(summoned, to); !moved.ok()) {
    Refuse(id, SentenceOf(moved));
    return;
  }
  const std::string& summoned_name =
      WorldOf(summoned)->players().at(summoned).name;
  Notify(id, Msg("You've summoned $0.", Name(summoned_name)));
  LOG(INFO) << WorldOf(id)->players().at(id).name << " summoned "
            << summoned_name << " to " << WorldOf(to)->players().at(to).name;
}

void Server::SideWith(uint32_t id, const protocol::Side& side) {
  if (!GameMaster(id)) {
    return;
  }
  const uint32_t sided = PlayerNamed(side.name());
  const uint32_t with = PlayerNamed(side.with());
  if (sided == 0 || (with == 0 && side.faction() == 0)) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const uint32_t theirs = side.faction() != 0
                              ? side.faction()
                              : WorldOf(with)->players().at(with).faction;
  const auto faction = copies_.content().factions.find(theirs);
  if (faction == copies_.content().factions.end()) {
    Refuse(id, Msg("$0 isn't sworn to a faction.", Name(side.with())));
    return;
  }
  World& land = *WorldOf(sided);
  land.Swear(sided, faction->second);
  const std::string& sided_name = land.players().at(sided).name;
  Notify(id,
         Msg("You've sworn $0 to $1.", Name(sided_name), Of(faction->second)));
  LOG(INFO) << sided_name << " joined faction " << theirs;
}

void Server::Vanish(uint32_t id) {
  if (!GameMaster(id)) {
    return;
  }
  WorldOf(id)->Vanish(id);
}

void Server::Shield(uint32_t id) {
  if (!GameMaster(id)) {
    return;
  }
  WorldOf(id)->Shield(id);
}

void Server::CallBattle(uint32_t id, uint32_t minutes,
                        std::optional<uint32_t> lobby) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  if (minutes == 0) {
    minutes = copies_.content().campus.minutes();
  }
  minutes = std::min<uint32_t>(minutes, 24 * 60);
  const uint32_t waits = std::min<uint32_t>(
      lobby.value_or(copies_.content().campus.lobby_minutes()), 24 * 60);
  const int64_t now = UnixMs() / 1000;
  const int64_t fights = waits > 0 ? now + int64_t{waits} * 60 : 0;
  const int64_t closes = now + int64_t{waits + minutes} * 60;
  if (caller_ == nullptr || !caller_->Call(name_, closes, fights).ok()) {
    Refuse(id, Msg("That didn't work. Try again."));
    return;
  }
  if (waits == 0) {
    Notify(id, MsgN("You've called Campus Martius open for $0 minute.",
                    "You've called Campus Martius open for $0 minutes.",
                    minutes, minutes));
  } else {
    Notify(id, Msg("You've called the lobbies of Campus Martius open for $0, "
                   "and its fight for $1 after them.",
                   MsgN("$0 minute", "$0 minutes", waits, waits),
                   MsgN("$0 minute", "$0 minutes", minutes, minutes)));
  }
  LOG(INFO) << land.players().at(id).name << " called Campus Martius open for "
            << waits << " minutes of lobbies and " << minutes
            << " minutes of fighting";
}

void Server::SetTime(uint32_t id, const protocol::SetTime& time) {
  if (!GameMaster(id)) {
    return;
  }
  Pin(skies_[copies_.Of(id)->land], time);
}

void Server::SetWeather(uint32_t id, const protocol::SetWeather& weather) {
  if (!GameMaster(id)) {
    return;
  }
  Pin(skies_[copies_.Of(id)->land], weather);
}

void Server::GiveItem(uint32_t id, const protocol::Give& give) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  const absl::Status given = land.GiveItem(id, give.item(), give.count());
  if (!given.ok()) {
    Refuse(id, SentenceOf(given));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " gave themself "
            << std::max(give.count(), 1u) << " of item " << give.item();
}

void Server::GiveGold(uint32_t id, uint32_t gold) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  const absl::Status given = land.GiveGold(id, gold);
  if (!given.ok()) {
    Refuse(id, SentenceOf(given));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " gave themself " << gold
            << " gold";
}

void Server::Teach(uint32_t id, const std::string& skill) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  const absl::Status taught = land.Teach(id, skill);
  if (!taught.ok()) {
    Refuse(id, SentenceOf(taught));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " taught themself skill " << skill;
}

uint32_t Server::PlayerNamed(std::string_view name) const {
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      if (absl::EqualsIgnoreCase(player.name, name)) {
        return id;
      }
    }
  }
  return 0;
}

void Server::KickOut(uint32_t id, const std::string& name) {
  if (!GameMaster(id)) {
    return;
  }
  const uint32_t kicked = PlayerNamed(name);
  if (kicked == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const std::string& kicked_name = WorldOf(kicked)->players().at(kicked).name;
  Notify(id,
         Msg("You've kicked $0 out of $1.", Name(kicked_name), Name(name_)));
  LOG(INFO) << WorldOf(id)->players().at(id).name << " kicked " << kicked_name;
  sessions_.at(kicked)->Close();
}

void Server::Mute(uint32_t id, const protocol::Mute& mute) {
  if (!GameMaster(id)) {
    return;
  }
  const uint32_t muted = PlayerNamed(mute.name());
  if (muted == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const uint32_t minutes = std::clamp<uint32_t>(mute.minutes(), 1, 24 * 60);
  mutes_[muted] =
      std::chrono::steady_clock::now() + std::chrono::minutes(minutes);
  const std::string& muted_name = WorldOf(muted)->players().at(muted).name;
  Notify(id, MsgN("You've muted $0 for $1 minute.",
                  "You've muted $0 for $1 minutes.", minutes, Name(muted_name),
                  minutes));
  LOG(INFO) << WorldOf(id)->players().at(id).name << " muted " << muted_name
            << " for " << minutes << " minutes";
}

void Server::Ban(uint32_t id, const std::string& name, bool banned) {
  if (!GameMaster(id)) {
    return;
  }
  if (const absl::Status done = players_.Ban(name_, name, banned); !done.ok()) {
    Refuse(id, done);
    return;
  }
  Notify(id, banned ? Msg("You've banned $0.", Name(name))
                    : Msg("You've lifted the ban on $0.", Name(name)));
  LOG(INFO) << WorldOf(id)->players().at(id).name
            << (banned ? " banned " : " lifted the ban on ") << name;
  if (const uint32_t player = PlayerNamed(name); banned && player != 0) {
    sessions_.at(player)->Close();
  }
}

void Server::Report(uint32_t id, const protocol::Report& report) {
  if (!limits_.at(id).report.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const std::optional<std::string> reason = CleanChat(report.reason());
  if (!reason) {
    Refuse(id, Msg("A report needs a name, then what they did."));
    return;
  }
  if (const absl::Status kept =
          players_.Report(name_, id, report.name(), *reason);
      !kept.ok()) {
    Refuse(id, kept);
    return;
  }
  Notify(id,
         Msg("You've reported $0 to the game masters.", Name(report.name())));
  LOG(INFO) << WorldOf(id)->players().at(id).name << " reported "
            << report.name() << ": " << *reason;
}

}  // namespace nanommo
