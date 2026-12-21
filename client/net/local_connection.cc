#include "client/net/local_connection.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <deque>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_join.h"
#include "absl/strings/strip.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "common/protocol/clock.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/net/shown.h"
#include "server/world/field.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
#include "server/world/weather.h"

namespace nanommo {
namespace {

// The server's tick, 20 a second.
constexpr std::chrono::milliseconds kTick{50};

// After a long frame, the world catches up a few ticks at once, and no more.
constexpr int kMostTicksAFrame = 5;

// The NPCs, who don't move, go once a second, as from a server.
constexpr int kFullEvery = 20;

constexpr std::size_t kChatLines = 50;

}  // namespace

LocalConnection::LocalConnection(const Content& content, std::string name,
                                 int land)
    : land_(land),
      content_(std::make_shared<const Content>(content)),
      world_(
          kSeed,
          Terrain(kSeed + Lands()[land_].seed, ShapeOf(content.world, land_)),
          content_),
      next_tick_(std::chrono::steady_clock::now()) {
  Spawn();
  Player you{.name = std::move(name), .land = land_};
  if (Lands()[land_].battle && !content_->campus.bases().empty()) {
    you.x = content_->campus.bases(0).x();
    you.z = content_->campus.bases(0).z();
    you.faction = content_->campus.bases(0).faction();
  }
  world_.Join(kYou, std::move(you));
  std::cout << "nanommo client: offline, with " << world_.monsters().size()
            << " monsters and " << world_.npcs().size() << " NPCs\n";
  Notify(
      Tr("You're playing offline: the world is yours alone, and nothing is "
         "saved."));
}

void LocalConnection::Reload(const absl::StatusOr<Content>& content,
                             const std::vector<std::string>& saved) {
  if (!content.ok()) {
    std::cerr << "nanommo client: " << content.status() << "\n";
    Notify(
        absl::Substitute(Tr("$0. The game keeps the content it had."),
                         absl::StripSuffix(content.status().message(), ".")));
    return;
  }
  Player you = world_.players().at(kYou);
  content_ = std::make_shared<const Content>(*content);
  world_ = World(
      kSeed,
      Terrain(kSeed + Lands()[land_].seed, ShapeOf(content_->world, land_)),
      content_);
  Spawn();
  world_.Join(kYou, std::move(you));
  Notify(absl::Substitute(Tr("Reloaded $0."), absl::StrJoin(saved, ", ")));
}

void LocalConnection::Spawn() {
  SpawnMonsters(world_, land_, content_->monsters);
  SpawnNpcs(world_, land_, content_->npcs);
  LightFires(world_, land_, content_->world);
  npc_cells_ = CellsOf(world_.npcs());
  if (Lands()[land_].battle) {
    world_.ResetField();
  }
}

void LocalConnection::KeepChat(const std::deque<protocol::Chat>& earlier) {
  chat_.insert(chat_.begin(), earlier.begin(), earlier.end());
  while (chat_.size() > kChatLines) {
    chat_.pop_front();
  }
}

void LocalConnection::Poll() {
  const auto now = std::chrono::steady_clock::now();
  for (int ticks = 0; now >= next_tick_ && ticks < kMostTicksAFrame; ++ticks) {
    Tick();
    next_tick_ += kTick;
  }
  // Too far behind, as after the page was hidden: on from now.
  if (now >= next_tick_) {
    next_tick_ = now + kTick;
  }
}

void LocalConnection::Send(const protocol::Input& input) {
  inputs_.Take(world_, kYou, input);
  if (input.respawn()) {
    world_.Respawn(kYou);
  }
  if (input.vanish()) {
    world_.Vanish(kYou);
  }
  if (input.invincible()) {
    world_.Shield(kYou);
  }
  if (input.has_time()) {
    Pin(sky_, input.time());
  }
  if (input.has_weather()) {
    Pin(sky_, input.weather());
  }
  if (input.has_walk_to()) {
    world_.WalkTo(kYou, FromProtocol(input.walk_to()));
  }
  if (input.skill() != 0) {
    world_.UseSkill(kYou, input.skill());
  }
  absl::Status done;
  if (input.has_learn()) {
    done.Update(world_.Learn(kYou, input.learn().npc(), input.learn().skill()));
  }
  if (input.has_buy()) {
    done.Update(world_.Buy(kYou, input.buy().npc(), input.buy().item()));
  }
  if (input.has_design()) {
    done.Update(world_.Design(kYou, input.design()));
  }
  if (input.has_take()) {
    done.Update(
        world_.TakeQuest(kYou, input.take().npc(), input.take().quest()));
  }
  if (input.has_turn_in()) {
    done.Update(
        world_.TurnIn(kYou, input.turn_in().npc(), input.turn_in().quest()));
  }
  if (input.give_up() != 0) {
    done.Update(world_.GiveUp(kYou, input.give_up()));
  }
  if (input.has_teleport()) {
    done.Update(world_.Teleport(kYou, FromProtocol(input.teleport())));
  }
  if (input.has_give()) {
    done.Update(
        world_.GiveItem(kYou, input.give().item(), input.give().count()));
  }
  if (input.gold() != 0) {
    done.Update(world_.GiveGold(kYou, input.gold()));
  }
  if (!input.teach().empty()) {
    done.Update(world_.Teach(kYou, input.teach()));
  }
  if (input.enlist() != 0) {
    done.Update(world_.Enlist(kYou, input.enlist()));
  }
  if (input.has_item()) {
    done.Update(DoItem(world_, kYou, input.item()));
  }
  if (input.has_craft()) {
    done.Update(DoCraft(world_, kYou, input.craft()));
  }
  if (input.has_fish()) {
    done.Update(DoFish(world_, kYou, input.fish()));
  }
  if (input.ride()) {
    done.Update(world_.Ride(kYou));
  }
  if (input.emote() != 0) {
    // The player is the one player nearby offline.
    const absl::StatusOr<Sentence> struck = world_.Emote(kYou, input.emote());
    if (struck.ok()) {
      Notify(struck->message, protocol::CHANNEL_NEARBY);
    } else {
      done.Update(struck.status());
    }
  }
  if (input.roll() != 0) {
    const absl::StatusOr<Sentence> rolled = world_.Roll(kYou, input.roll());
    if (rolled.ok()) {
      Notify(rolled->message, protocol::CHANNEL_NEARBY);
    } else {
      done.Update(rolled.status());
    }
  }
  if (!done.ok()) {
    Notify(SentenceOf(done).message, protocol::CHANNEL_WORLD, true);
  }
  if (!input.say().empty()) {
    Say(world_.players().at(kYou).name, input.say());
  }
  if (!input.nearby().empty()) {
    Say(world_.players().at(kYou).name, input.nearby(),
        protocol::CHANNEL_NEARBY);
  }
  // Offline the bag is the client's own, which needs no check.
  if (input.has_link() && (!input.say().empty() || !input.nearby().empty())) {
    *chat_.back().mutable_item() = input.link();
  }
  if (input.mark() && (!input.say().empty() || !input.nearby().empty())) {
    const Player& you = world_.players().at(kYou);
    protocol::Mark* mark = chat_.back().mutable_mark();
    mark->set_land(static_cast<uint32_t>(you.land));
    mark->set_x(you.x.metres());
    mark->set_z(you.z.metres());
  }
  if (input.has_talk()) {
    Refuse(
        Tr("The stories come from a server's storyteller, and there's none "
           "offline."));
  }
  if (input.has_guild()) {
    Refuse(Tr("Guilds are kept by the servers, so there are none offline."));
  }
  if (input.has_trade()) {
    Refuse(
        Tr("A trade takes another player, and there's nobody else offline."));
  }
  if (input.has_duel()) {
    Refuse(Tr("A duel takes another player, and there's nobody else offline."));
  }
  if (input.has_party()) {
    Refuse(
        Tr("A party takes another player, and there's nobody else offline."));
  }
  if (input.has_whisper()) {
    Refuse(
        Tr("A whisper takes another player, and there's nobody else "
           "offline."));
  }
}

std::vector<protocol::Event> LocalConnection::TakeEvents() {
  return std::exchange(events_, {});
}

std::optional<protocol::GuildInvite> LocalConnection::TakeInvite() {
  return std::nullopt;
}

void LocalConnection::Tick() {
  inputs_.Apply([this](uint32_t) { return &world_; });
  world_.Step(kTick);
  for (const Notice& notice : world_.TakeNotices()) {
    Notify(notice.message, notice.channel, notice.refused);
  }
  const Player& you = world_.players().at(kYou);
  // What happens near us, as a world server shows it.
  for (const Event& event : world_.TakeEvents()) {
    const std::optional<protocol::Event> seen = ForPlayers(event);
    if (seen && Near(CellOf(you.x, you.z), CellOf(event.x, event.z))) {
      events_.push_back(*seen);
    }
  }
  // A gate takes a player to another land's world, which only a server has.
  const bool in_gate = std::ranges::any_of(Gates(), [this,
                                                     &you](const Gate& gate) {
    return gate.land == land_ && InGate(gate, you.x.metres(), you.z.metres());
  });
  if (in_gate && !in_gate_) {
    Refuse(
        Tr("The gates lead to the servers' other lands, and there are none "
           "offline."));
  }
  in_gate_ = in_gate;
  Show();
  inventory_ = BagOf(you).inventory();
  quests_ = QuestsOf(you).quests();
}

void LocalConnection::Show() {
  const bool full = ticks_ == 0;
  ticks_ = (ticks_ + 1) % kFullEvery;
  protocol::World world;
  views_.Fill(world_.players(), world_.monsters(), npc_cells_);
  for (const auto& [cell, view] : views_) {
    if (std::ranges::find(view.here, kYou) == view.here.end()) {
      continue;
    }
    for (const uint32_t id : view.players) {
      *world.add_players() = ToProtocol(id, world_.players().at(id));
    }
    for (const uint32_t id : view.monsters) {
      *world.add_monsters() = ToProtocol(id, world_.monsters().at(id));
    }
    if (full) {
      for (const uint32_t id : view.npcs) {
        *world.add_npcs() = ToProtocol(id, world_.npcs().at(id));
      }
    }
  }
  if (const Field* field = world_.field(); field != nullptr) {
    const entt::registry& units = field->units();
    units.view<const Unit, const Monster, const Side>().each(
        [&world](const Unit& unit, const Monster& boss, const Side& side) {
          protocol::Monster& shown = *world.add_monsters();
          shown = ToProtocol(unit.id, boss);
          shown.set_faction(side.faction);
        });
    units.view<const Unit, const Tower, const Side>().each(
        [&world, &units](entt::entity entity, const Unit& unit,
                         const Tower& tower, const Side& side) {
          protocol::Monster& shown = *world.add_monsters();
          shown = ToProtocol(unit.id, tower, units.all_of<Razed>(entity));
          shown.set_faction(side.faction);
        });
  }
  if (full) {
    for (const protocol::GroundItem& item : world_.GroundNear(kYou)) {
      *world.add_ground() = item;
    }
  }
  world.set_sent(NowMicros());
  // Our own part goes last, as in a server's datagram.
  const Player& you = world_.players().at(kYou);
  world.MergeFrom(YouIn(kYou, you, kSeed + Lands()[land_].seed, land_,
                        inputs_.acked(kYou)));
  if (full) {
    world.mutable_designs()->insert(you.designs.begin(), you.designs.end());
  }
  // Offline, the player is the world's game master.
  world.mutable_game_master()->set_invisible(you.unseen);
  world.mutable_game_master()->set_invincible(you.invincible);
  // The sky the servers would give the land now, with what they've pinned.
  *world.mutable_sky() = SkyAt(land_, UnixMs(), sky_);
  parts_.Add(world);
  shown_ = parts_.world();
}

void LocalConnection::Notify(const std::string& text,
                             protocol::Channel channel) {
  Say("", text, channel);
}

void LocalConnection::Notify(const protocol::Message& message,
                             protocol::Channel channel, bool refused) {
  protocol::Chat line;
  *line.mutable_message() = message;
  line.set_channel(channel);
  line.set_refused(refused);
  Add(std::move(line));
}

void LocalConnection::Refuse(const std::string& why) {
  Say("", why);
  chat_.back().set_refused(true);
}

void LocalConnection::Say(const std::string& name, const std::string& text,
                          protocol::Channel channel) {
  protocol::Chat line;
  line.set_name(name);
  line.set_text(text);
  line.set_channel(channel);
  Add(std::move(line));
}

void LocalConnection::Add(protocol::Chat line) {
  line.set_at(static_cast<int64_t>(std::time(nullptr)));
  chat_.push_back(std::move(line));
  while (chat_.size() > kChatLines) {
    chat_.pop_front();
  }
}

}  // namespace nanommo
