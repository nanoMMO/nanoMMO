#include "server/net/game_masters.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include "absl/log/log.h"

#include "common/protocol/chat.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/world/weather.h"

namespace nanommo {

GameMasters::GameMasters(std::string world, Battles* caller,
                         StorageThread& storage, Copies& copies,
                         Clients& clients, ChatService& chat)
    : world_(std::move(world)),
      caller_(caller),
      storage_(storage),
      copies_(copies),
      clients_(clients),
      chat_(chat) {}

bool GameMasters::IsMaster(uint32_t id) const {
  return copies_.Of(id) != nullptr && Contains(copies_.PlayerOf(id).name);
}

void GameMasters::Act(uint32_t id, const protocol::Input& input) {
  if (!IsMaster(id)) {
    return;
  }
  if (input.has_teleport()) {
    Teleport(id, input.teleport());
  }
  if (input.has_summon()) {
    Summon(id, input.summon());
  }
  if (input.has_side()) {
    SideWith(id, input.side());
  }
  if (!input.start_over().empty()) {
    StartOver(id, input.start_over());
  }
  if (input.vanish()) {
    copies_.WorldOf(id)->Vanish(id);
  }
  if (input.invincible()) {
    copies_.WorldOf(id)->Shield(id);
  }
  if (input.has_battle()) {
    CallBattle(id, input.battle(),
               input.has_lobby() ? std::optional<uint32_t>(input.lobby())
                                 : std::nullopt);
  }
  if (input.has_time()) {
    Pin(skies_[copies_.PlayerOf(id).land], input.time());
  }
  if (input.has_weather()) {
    Pin(skies_[copies_.PlayerOf(id).land], input.weather());
  }
  if (input.has_give()) {
    GiveItem(id, input.give());
  }
  if (input.gold() != 0) {
    GiveGold(id, input.gold());
  }
  if (!input.teach().empty()) {
    Teach(id, input.teach());
  }
}

void GameMasters::Moderate(uint32_t id, const protocol::Input& input) {
  const bool master = IsMaster(id);
  if (master && input.has_mute()) {
    Mute(id, input.mute());
  }
  if (input.has_report()) {
    Report(id, input.report());
  }
  if (!master) {
    return;
  }
  if (!input.kick().empty()) {
    Kick(id, input.kick());
  }
  if (!input.ban().empty()) {
    Ban(id, input.ban(), true);
  }
  if (!input.unban().empty()) {
    Ban(id, input.unban(), false);
  }
}

void GameMasters::Teleport(uint32_t id, const protocol::Position& to) {
  World& land = *copies_.WorldOf(id);
  const absl::Status moved =
      land.Teleport(id, InWorld(copies_.PlayerOf(id).land, FromProtocol(to)));
  if (!moved.ok()) {
    clients_.Refuse(id, SentenceOf(moved));
  }
}

void GameMasters::Summon(uint32_t id, const protocol::Summon& summon) {
  const uint32_t summoned = copies_.PlayerNamed(summon.name());
  const uint32_t to =
      summon.to().empty() ? id : copies_.PlayerNamed(summon.to());
  if (summoned == 0 || to == 0) {
    clients_.Refuse(
        id, Msg("Nobody of that name is playing in $0 now.", Name(world_)));
    return;
  }
  if (const absl::Status moved = copies_.Summon(summoned, to); !moved.ok()) {
    clients_.Refuse(id, SentenceOf(moved));
    return;
  }
  const std::string& summoned_name = copies_.PlayerOf(summoned).name;
  clients_.Notify(id, Msg("You've summoned $0.", Name(summoned_name)));
  LOG(INFO) << copies_.PlayerOf(id).name << " summoned " << summoned_name
            << " to " << copies_.PlayerOf(to).name;
}

void GameMasters::SideWith(uint32_t id, const protocol::Side& side) {
  const uint32_t sided = copies_.PlayerNamed(side.name());
  const uint32_t with = copies_.PlayerNamed(side.with());
  if (sided == 0 || (with == 0 && side.faction() == 0)) {
    clients_.Refuse(
        id, Msg("Nobody of that name is playing in $0 now.", Name(world_)));
    return;
  }
  const uint32_t theirs =
      side.faction() != 0 ? side.faction() : copies_.PlayerOf(with).faction;
  const auto faction = copies_.content().factions.find(theirs);
  if (faction == copies_.content().factions.end()) {
    clients_.Refuse(id, Msg("$0 isn't sworn to a faction.", Name(side.with())));
    return;
  }
  World& land = *copies_.WorldOf(sided);
  land.townsfolk().Swear(sided, faction->second);
  const std::string& sided_name = land.players().at(sided).name;
  clients_.Notify(
      id, Msg("You've sworn $0 to $1.", Name(sided_name), Of(faction->second)));
  LOG(INFO) << sided_name << " joined faction " << theirs;
}

void GameMasters::StartOver(uint32_t id, const std::string& name) {
  const uint32_t whose = copies_.PlayerNamed(name);
  if (whose == 0) {
    clients_.Refuse(
        id, Msg("Nobody of that name is playing in $0 now.", Name(world_)));
    return;
  }
  World& land = *copies_.WorldOf(whose);
  land.quests().StartOver(whose);
  const std::string& whose_name = land.players().at(whose).name;
  clients_.Notify(id, Msg("The quests of $0 start over.", Name(whose_name)));
  LOG(INFO) << copies_.PlayerOf(id).name << " started the quests of "
            << whose_name << " over";
}

void GameMasters::CallBattle(uint32_t id, uint32_t minutes,
                             std::optional<uint32_t> lobby) {
  World& land = *copies_.WorldOf(id);
  if (minutes == 0) {
    minutes = copies_.content().campus.minutes();
  }
  minutes = std::min<uint32_t>(minutes, 24 * 60);
  const uint32_t waits = std::min<uint32_t>(
      lobby.value_or(copies_.content().campus.lobby_minutes()), 24 * 60);
  const int64_t now = UnixMs() / 1000;
  const int64_t fights = waits > 0 ? now + int64_t{waits} * 60 : 0;
  const int64_t closes = now + int64_t{waits + minutes} * 60;
  if (caller_ == nullptr || !caller_->Call(world_, closes, fights).ok()) {
    clients_.Refuse(id, Msg("That didn't work. Try again."));
    return;
  }
  if (waits == 0) {
    clients_.Notify(
        id, MsgN("You've called Campus Martius open for $0 minute.",
                 "You've called Campus Martius open for $0 minutes.", minutes,
                 minutes));
  } else {
    clients_.Notify(
        id, Msg("You've called the lobbies of Campus Martius open for $0, "
                "and the fight for $1 after them.",
                MsgN("$0 minute", "$0 minutes", waits, waits),
                MsgN("$0 minute", "$0 minutes", minutes, minutes)));
  }
  LOG(INFO) << land.players().at(id).name << " called Campus Martius open for "
            << waits << " minutes of lobbies and " << minutes
            << " minutes of fighting";
}

void GameMasters::GiveItem(uint32_t id, const protocol::Give& give) {
  World& land = *copies_.WorldOf(id);
  const absl::Status given = land.GiveItem(id, give.item(), give.count());
  if (!given.ok()) {
    clients_.Refuse(id, SentenceOf(given));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " gave themself "
            << std::max(give.count(), 1u) << " of item " << give.item();
}

void GameMasters::GiveGold(uint32_t id, uint32_t gold) {
  World& land = *copies_.WorldOf(id);
  const absl::Status given = land.GiveGold(id, gold);
  if (!given.ok()) {
    clients_.Refuse(id, SentenceOf(given));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " gave themself " << gold
            << " gold";
}

void GameMasters::Teach(uint32_t id, const std::string& skill) {
  World& land = *copies_.WorldOf(id);
  const absl::Status taught = land.Teach(id, skill);
  if (!taught.ok()) {
    clients_.Refuse(id, SentenceOf(taught));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " taught themself skill " << skill;
}

void GameMasters::Kick(uint32_t id, const std::string& name) {
  const uint32_t kicked = copies_.PlayerNamed(name);
  if (kicked == 0) {
    clients_.Refuse(
        id, Msg("Nobody of that name is playing in $0 now.", Name(world_)));
    return;
  }
  const std::string& kicked_name = copies_.PlayerOf(kicked).name;
  clients_.Notify(
      id, Msg("You've kicked $0 out of $1.", Name(kicked_name), Name(world_)));
  LOG(INFO) << copies_.PlayerOf(id).name << " kicked " << kicked_name;
  clients_.Close(kicked);
}

void GameMasters::Mute(uint32_t id, const protocol::Mute& mute) {
  const uint32_t muted = copies_.PlayerNamed(mute.name());
  if (muted == 0) {
    clients_.Refuse(
        id, Msg("Nobody of that name is playing in $0 now.", Name(world_)));
    return;
  }
  const uint32_t minutes = std::clamp<uint32_t>(mute.minutes(), 1, 24 * 60);
  chat_.Mute(muted, std::chrono::minutes(minutes));
  const std::string& muted_name = copies_.PlayerOf(muted).name;
  clients_.Notify(id, MsgN("You've muted $0 for $1 minute.",
                           "You've muted $0 for $1 minutes.", minutes,
                           Name(muted_name), minutes));
  LOG(INFO) << copies_.PlayerOf(id).name << " muted " << muted_name << " for "
            << minutes << " minutes";
}

void GameMasters::Ban(uint32_t id, const std::string& name, bool banned) {
  storage_.Run(
      [world = world_, name, banned](Stores& stores) {
        return stores.players.Ban(world, name, banned);
      },
      [this, id, name, banned,
       master = copies_.PlayerOf(id).name](const absl::Status& done) {
        if (!done.ok()) {
          clients_.Refuse(id, done);
          return;
        }
        clients_.Notify(
            id, banned ? Msg("You've banned $0.", Name(name))
                       : Msg("You've lifted the ban on $0.", Name(name)));
        LOG(INFO) << master << (banned ? " banned " : " lifted the ban on ")
                  << name;
        if (const uint32_t player = copies_.PlayerNamed(name);
            banned && player != 0) {
          clients_.Close(player);
        }
      });
}

void GameMasters::Report(uint32_t id, const protocol::Report& report) {
  if (!clients_.Allow(id, Limit::kReport)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const std::optional<std::string> reason = CleanChat(report.reason());
  if (!reason) {
    clients_.Refuse(id, Msg("A report needs a name, then what they did."));
    return;
  }
  storage_.Run(
      [world = world_, id, name = report.name(),
       reason = *reason](Stores& stores) {
        return stores.players.Report(world, id, name, reason);
      },
      [this, id, name = report.name(), reason = *reason,
       reporter = copies_.PlayerOf(id).name](const absl::Status& kept) {
        if (!kept.ok()) {
          clients_.Refuse(id, kept);
          return;
        }
        clients_.Notify(
            id, Msg("You've reported $0 to the game masters.", Name(name)));
        LOG(INFO) << reporter << " reported " << name << ": " << reason;
      });
}

}  // namespace nanommo
