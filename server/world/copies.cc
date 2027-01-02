#include "server/world/copies.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/strings/match.h"
#include "tracy/Tracy.hpp"

#include "common/content/campus.h"
#include "common/content/continent.h"
#include "common/content/world.h"
#include "common/protocol/messages.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/world/field.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"

namespace nanommo {

namespace {

constexpr float kSummonOffset = 1.5f;

// 0 without a limit, and for the empty content of a test.
uint32_t OpenSeconds(const world::World& world, int land) {
  return land < world.lands_size() ? world.lands(land).open_s() : 0;
}

// The lands in one copy with this one.
std::vector<int> LandsWith(int land) {
  if (!Lands()[land].joined) {
    return {land};
  }
  std::vector<int> joined;
  for (int other = 0; other < std::ssize(Lands()); ++other) {
    if (Lands()[other].joined) {
      joined.push_back(other);
    }
  }
  return joined;
}

}  // namespace

Copy::Copy(int index, const CopyGround& ground,
           std::shared_ptr<const Content> content)
    : land(index),
      world(std::random_device()(), ground.tiles, std::move(content),
            ground.paths) {}

bool Copy::Has(int index) const {
  return index == land || (Lands()[index].joined && world.ground().joined());
}

int Copy::LandAt(Position at) const {
  const WorldGround& ground = world.ground();
  return ground.joined() ? ground.At(at).shape().join.land : land;
}

Copies::Copies(uint32_t seed, Content content, bool battle)
    : content_(std::make_shared<const Content>(std::move(content))),
      battle_(battle) {
  std::shared_ptr<const StageGrounds> joined;
  for (int land = 0; land < std::ssize(Lands()); ++land) {
    if (Lands()[land].joined) {
      if (joined == nullptr) {
        joined = std::make_shared<const StageGrounds>(
            1, MakeGround(JoinedTerrainsOf(content_->world, seed)));
      }
      grounds_.push_back(joined);
      continue;
    }
    grounds_.push_back(std::make_shared<const StageGrounds>(GroundsOf(
        LandOf(content_->world, land),
        Terrain(seed + Lands()[land].seed, ShapeOf(content_->world, land)))));
  }
  for (int land = 0; land < std::ssize(Lands()); ++land) {
    if (!Lands()[land].dungeon && Lands()[land].battle == battle_) {
      For(land, 0);
    }
  }
}

void Copies::Join(uint32_t id, Player player) {
  if (Lands()[player.land].battle != battle_) {
    player.land = battle_ ? BattleLand() : 0;
    MoveTo(player, InWorld(player.land, {}));
  }
  const Field* phases = field();
  const bool waits = Lands()[player.land].battle && phases != nullptr &&
                     phases->phase() == Phase::kLobby;
  if (waits) {
    MoveTo(player, {});
  }
  const uint32_t copy = waits ? Lobby(player.faction) : For(player.land, id);
  copies_.at(copy).world.Join(id, std::move(player));
  where_[id] = copy;
}

void Copies::Leave(uint32_t id) {
  const auto where = where_.find(id);
  if (where == where_.end()) {
    return;
  }
  copies_.at(where->second).world.Leave(id);
  where_.erase(where);
}

Copy* Copies::Of(uint32_t id) {
  const auto where = where_.find(id);
  return where != where_.end() ? &copies_.at(where->second) : nullptr;
}

const Copy* Copies::Of(uint32_t id) const {
  const auto where = where_.find(id);
  return where != where_.end() ? &copies_.at(where->second) : nullptr;
}

uint32_t Copies::IdOf(uint32_t id) const {
  const auto where = where_.find(id);
  return where != where_.end() ? where->second : 0;
}

World* Copies::WorldOf(uint32_t id) {
  Copy* copy = Of(id);
  return copy != nullptr ? &copy->world : nullptr;
}

const Player& Copies::PlayerOf(uint32_t id) const {
  return copies_.at(where_.at(id)).world.players().at(id);
}

uint32_t Copies::PlayerNamed(std::string_view name) const {
  for (const auto& [copy_id, copy] : copies_) {
    for (const auto& [id, player] : copy.world.players()) {
      if (absl::EqualsIgnoreCase(player.name, name)) {
        return id;
      }
    }
  }
  return 0;
}

absl::Status Copies::Summon(uint32_t id, uint32_t to) {
  const Player& player = copies_.at(where_.at(id)).world.players().at(id);
  if (player.motion == Motion::kDead) {
    return Refusal(
        absl::StatusCode::kFailedPrecondition,
        Msg("$0 can't go anywhere while they're dead.", Name(player.name)));
  }
  const uint32_t there = where_.at(to);
  const Player& them = copies_.at(there).world.players().at(to);
  const Position at = At(them);
  if (where_.at(id) != there) {
    Carry(id, there, at);
  }
  World& land = copies_.at(there).world;
  if (land.Teleport(id,
                    {.x = at.x + kSummonOffset, .z = at.z, .storey = at.storey})
          .ok()) {
    return absl::OkStatus();
  }
  return land.Teleport(id, at);
}

absl::Status Copies::GoThrough(uint32_t id, uint32_t to,
                               std::span<const uint32_t> party) {
  const Copy& copy = copies_.at(where_.at(id));
  const Player& player = copy.world.players().at(id);
  const Gate* gate = GateBetween(player.land, static_cast<int>(to));
  if (gate == nullptr) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("No gate here leads there."));
  }
  if (!copy.world.Reaches(At(player), {.x = gate->place.x, .z = gate->place.z},
                          kPassageReach + kPassageLead)) {
    return Refusal(absl::StatusCode::kOutOfRange,
                   Msg("You're too far away from the gate."));
  }
  if (player.motion == Motion::kDead) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're dead."));
  }
  if (!Opens(*gate, player.flags)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("This gate opens once you've reached the land behind it "
                       "on foot or by air."));
  }
  LOG(INFO) << player.name << " went to the " << Lands()[gate->to].name;
  const Place arrival = Arrival(*gate, player.yaw);
  Carry(id, For(gate->to, id, party), {.x = arrival.x, .z = arrival.z},
        ArrivalYaw(*gate, player.yaw));
  return absl::OkStatus();
}

std::vector<Notice> Copies::TakeNotices() {
  std::vector<Notice> notices = std::exchange(notices_, {});
  for (auto& [id, copy] : copies_) {
    std::ranges::move(copy.world.TakeNotices(), std::back_inserter(notices));
  }
  return notices;
}

std::vector<Event> Copies::TakeEvents() {
  std::vector<Event> events;
  for (auto& [id, copy] : copies_) {
    for (Event& event : copy.world.TakeEvents()) {
      event.copy = id;
      events.push_back(std::move(event));
    }
  }
  return events;
}

std::map<uint32_t, std::vector<DropChange>> Copies::TakeDropChanges() {
  std::map<uint32_t, std::vector<DropChange>> changes;
  for (auto& [id, copy] : copies_) {
    changes[id] = copy.world.bags().drops().TakeChanges();
  }
  return changes;
}

std::map<uint32_t, std::vector<HarvestChange>> Copies::TakeHarvestChanges() {
  std::map<uint32_t, std::vector<HarvestChange>> changes;
  for (auto& [id, copy] : copies_) {
    changes[id] = copy.world.professions().harvested().TakeChanges();
  }
  return changes;
}

// The player may have left the land where they threw something away.
void Copies::BagSaved(uint32_t id) {
  for (auto& [copy_id, copy] : copies_) {
    copy.world.bags().drops().Saved(id);
  }
}

void Copies::BagLost(uint32_t id) {
  for (auto& [copy_id, copy] : copies_) {
    copy.world.bags().drops().Lost(id);
  }
}

std::set<uint32_t> Copies::TakeTradeNews() {
  std::set<uint32_t> news;
  for (auto& [id, copy] : copies_) {
    news.merge(copy.world.trading().TakeNews());
  }
  return news;
}

std::set<uint32_t> Copies::TakeDuelNews() {
  std::set<uint32_t> news;
  for (auto& [id, copy] : copies_) {
    news.merge(copy.world.dueling().TakeNews());
  }
  return news;
}

void Copies::SetWars(const std::vector<War>& wars) {
  wars_ = wars;
  for (auto& [id, copy] : copies_) {
    copy.world.wars().Set(wars_);
  }
}

std::vector<WarKill> Copies::TakeWarKills() {
  std::vector<WarKill> kills;
  for (auto& [id, copy] : copies_) {
    std::ranges::move(copy.world.wars().TakeKills(), std::back_inserter(kills));
  }
  return kills;
}

std::vector<BattleKill> Copies::TakeBattleKills() {
  std::vector<BattleKill> kills;
  for (auto& [id, copy] : copies_) {
    std::ranges::move(copy.world.battlefield().TakeKills(),
                      std::back_inserter(kills));
  }
  return kills;
}

std::vector<Capture> Copies::TakeCaptures() {
  std::vector<Capture> captures;
  for (auto& [id, copy] : copies_) {
    std::ranges::move(copy.world.battlefield().TakeCaptures(),
                      std::back_inserter(captures));
  }
  return captures;
}

std::vector<Razing> Copies::TakeRazings() {
  std::vector<Razing> razings;
  for (auto& [id, copy] : copies_) {
    std::ranges::move(copy.world.battlefield().TakeRazings(),
                      std::back_inserter(razings));
  }
  return razings;
}

void Copies::ResetField(bool lobby) {
  for (auto& [id, copy] : copies_) {
    if (Lands()[copy.land].battle && copy.lobby == 0) {
      copy.world.battlefield().Reset();
      copy.world.battlefield().field()->set_phase(lobby ? Phase::kLobby
                                                        : Phase::kFight);
    }
  }
}

std::vector<uint32_t> Copies::Muster() {
  std::vector<uint32_t> mustered;
  const uint32_t to = For(BattleLand(), 0);
  World& battle = copies_.at(to).world;
  for (auto& [from, copy] : copies_) {
    if (copy.lobby == 0) {
      continue;
    }
    std::vector<uint32_t> waiting;
    for (const auto& [id, player] : copy.world.players()) {
      waiting.push_back(id);
    }
    for (const uint32_t id : waiting) {
      Player player = copy.world.players().at(id);
      copy.world.Leave(id);
      MoveTo(player,
             BaseOf(content_->campus, player.faction).value_or(Position{}));
      battle.Join(id, std::move(player));
      where_[id] = to;
      mustered.push_back(id);
    }
  }
  battle.battlefield().field()->set_phase(Phase::kFight);
  return mustered;
}

std::map<uint32_t, uint32_t> Copies::Waiting() const {
  std::map<uint32_t, uint32_t> waiting;
  for (const auto& [id, copy] : copies_) {
    if (copy.lobby != 0) {
      waiting[copy.lobby] = static_cast<uint32_t>(copy.world.players().size());
    }
  }
  return waiting;
}

const Field* Copies::field() const {
  for (const auto& [id, copy] : copies_) {
    if (const Field* field = copy.world.battlefield().field();
        field != nullptr) {
      return field;
    }
  }
  return nullptr;
}

int Copies::players() const {
  int count = 0;
  for (const auto& [id, copy] : copies_) {
    count += static_cast<int>(copy.world.players().size());
  }
  return count;
}

void Copies::Step(std::chrono::nanoseconds time) {
  ZoneScoped;
  thinking_ = {};
  for (auto it = copies_.begin(); it != copies_.end();) {
    Copy& copy = it->second;
    if (copy.left) {
      if (*copy.left == std::chrono::nanoseconds::zero()) {
        it = copies_.erase(it);
        continue;
      }
      *copy.left =
          std::max(*copy.left - time, std::chrono::nanoseconds::zero());
      if (*copy.left == std::chrono::nanoseconds::zero()) {
        Close(copy);
        ++it;
        continue;
      }
    }
    if (!Lands()[copy.land].dungeon || !copy.world.players().empty()) {
      copy.empty = std::chrono::nanoseconds::zero();
      copy.world.Step(time);
      if (copy.world.townsfolk().crossed()) {
        copy.npc_cells = CellsOf(copy.world.townsfolk().all());
      }
      thinking_.monsters += copy.world.thinking().monsters;
      thinking_.took += copy.world.thinking().took;
      thinking_.field += copy.world.thinking().field;
      ++it;
      continue;
    }
    copy.empty += time;
    if (copy.empty < kEmptyLife) {
      ++it;
      continue;
    }
    LOG(INFO) << "dropped player " << copy.owner << "'s copy of the "
              << Lands()[copy.land].name;
    it = copies_.erase(it);
  }
}

void Copies::Close(const Copy& copy) {
  const Gate& out = WayOut(copy.land);
  std::vector<uint32_t> inside;
  for (const auto& [id, player] : copy.world.players()) {
    inside.push_back(id);
  }
  const uint32_t outside = For(out.to, 0);
  for (const uint32_t id : inside) {
    const float yaw = copy.world.players().at(id).yaw;
    const Place at = Arrival(out, yaw);
    Carry(id, outside, {.x = at.x, .z = at.z}, ArrivalYaw(out, yaw));
    Sentence said =
        Msg("The time in here is over, and you're outside the gate again.");
    notices_.push_back({.player = id,
                        .text = std::move(said.english),
                        .message = std::move(said.message)});
  }
  LOG(INFO) << "closed player " << copy.owner << "'s copy of the "
            << Lands()[copy.land].name << " on " << inside.size() << " players";
}

uint32_t Copies::For(int land, uint32_t id, std::span<const uint32_t> party) {
  const bool dungeon = Lands()[land].dungeon;
  const uint32_t owner = dungeon ? id : 0;
  if (dungeon) {
    for (const uint32_t member : party) {
      const auto where = where_.find(member);
      if (where != where_.end() && copies_.at(where->second).land == land) {
        return where->second;
      }
    }
  }
  const auto made_by = [&](uint32_t player) {
    return std::ranges::find_if(copies_, [&](const auto& entry) {
      const Copy& copy = entry.second;
      return copy.Has(land) && copy.owner == player && copy.lobby == 0 &&
             copy.left != std::chrono::nanoseconds::zero();
    });
  };
  if (const auto own = made_by(owner); own != copies_.end()) {
    return own->first;
  }
  if (dungeon) {
    for (const uint32_t member : party) {
      if (const auto theirs = made_by(member); theirs != copies_.end()) {
        return theirs->first;
      }
    }
  }
  const std::vector<int> lands = LandsWith(land);
  const uint32_t made = next_++;
  Copy& copy =
      copies_
          .try_emplace(made, lands.front(), grounds_[land]->front(), content_)
          .first->second;
  copy.owner = owner;
  if (const uint32_t open = OpenSeconds(content_->world, land); open > 0) {
    copy.left = std::chrono::seconds(open);
  }
  copy.world.wars().Set(wars_);
  for (const int here : lands) {
    SpawnMonsters(copy.world, here, *content_);
    SpawnNpcs(copy.world, here, content_->npcs);
    LightFires(copy.world, here, content_->world);
  }
  // After the monsters and the NPCs, which they keep off.
  for (const int here : lands) {
    SetBlights(copy.world, here, *content_);
  }
  if (Lands()[land].battle) {
    copy.world.battlefield().Reset();
  }
  if (dungeon) {
    copy.world.SetStages(LandOf(content_->world, land), grounds_[land]);
  }
  copy.npc_cells = CellsOf(copy.world.townsfolk().all());
  if (owner != 0) {
    LOG(INFO) << "made player " << owner << " a copy of the "
              << Lands()[land].name;
  }
  return made;
}

uint32_t Copies::Lobby(uint32_t faction) {
  for (const auto& [copy_id, copy] : copies_) {
    if (copy.lobby == faction) {
      return copy_id;
    }
  }
  const int land = BattleLand();
  const uint32_t made = next_++;
  Copy& copy =
      copies_.try_emplace(made, land, grounds_[land]->front(), content_)
          .first->second;
  copy.lobby = faction;
  copy.world.wars().Set(wars_);
  copy.world.Build(RoomOf(content_->campus.lobby()));
  LOG(INFO) << "made faction " << faction << " a lobby";
  return made;
}

void Copies::Carry(uint32_t id, uint32_t to, Position at,
                   std::optional<float> yaw) {
  World& from = copies_.at(where_.at(id)).world;
  Player player = from.players().at(id);
  from.Leave(id);
  MoveTo(player, at);
  player.yaw = yaw.value_or(player.yaw);
  player.land = copies_.at(to).land;
  copies_.at(to).world.Join(id, std::move(player));
  where_[id] = to;
}

}  // namespace nanommo
