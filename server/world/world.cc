#include "server/world/world.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "absl/log/check.h"
#include "absl/strings/str_cat.h"
#include "tracy/Tracy.hpp"

#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "server/world/cells.h"
#include "server/world/field.h"
#include "server/world/levels.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

Tiles Alone(Terrain terrain) {
  auto tiles = std::make_shared<std::vector<Terrain>>();
  tiles->push_back(std::move(terrain));
  return tiles;
}

}  // namespace

World::World(uint32_t seed, Terrain terrain,
             std::shared_ptr<const Content> content,
             std::shared_ptr<Paths> paths)
    : World(seed, Alone(std::move(terrain)), std::move(content),
            std::move(paths)) {}

World::World(uint32_t seed, Tiles tiles, std::shared_ptr<const Content> content,
             std::shared_ptr<Paths> paths)
    : scene_(seed, std::move(tiles), std::move(content)),
      blights_(scene_.ground().tiles().size()),
      paths_(paths != nullptr ? std::move(paths)
                              : std::make_shared<Paths>(scene_.ground())) {}

const Terrain& World::terrain() const {
  CHECK(!ground().joined()) << "Joined lands have a terrain each";
  return ground().tiles().front();
}

void World::Join(uint32_t id, Player player) {
  player.picked = 0;
  player.picked_player = 0;
  TakePick(player);
  player.way.clear();
  player.crafting = 0;
  player.fishing.reset();
  player.harvest = {};
  // Afloat in the water. The saved position can be blocked if the terrain seed
  // has changed.
  const Terrain& tile = ground().At(At(player));
  SetDown(player,
          Beside(tile.Placed(At(player)).value_or(PositionOf(tile.middle()))));
  Remember(player);
  // Revision 0 is a new character, which gets the starting items.
  const ItemTable& items = scene_.content().items;
  if (player.inventory.revision() == 0) {
    for (const items::Stack& stack : items.starting) {
      if (!player.inventory.Wear(items, stack)) {
        player.inventory.Add(items, stack);
      }
    }
  }
  player.inventory.FreeOffHand(items);
  player.inventory.Number(items);
  scene_.Dress(player);
  const bool battle = Lands()[player.land].battle;
  player.fights_at =
      battle ? static_cast<int>(scene_.content().campus.level()) : 0;
  // 0 if never saved.
  if (player.health <= 0 || player.fights_at != 0) {
    player.health = MaxHealthOf(player);
  }
  for (const auto& [old, now] : scene_.content().skills.replaced) {
    if (player.skills.erase(old) > 0) {
      player.skills.insert(now);
    }
  }
  player.skills.insert(scene_.content().skills.starting.begin(),
                       scene_.content().skills.starting.end());
  quests_.GiveStarting(id, player);
  scene_.players().insert_or_assign(id, std::move(player));
}

void World::Settle(uint32_t id, Player& player) {
  if (!ground().joined()) {
    return;
  }
  const int land = ground().At(At(player)).shape().join.land;
  if (land == player.land) {
    return;
  }
  player.land = land;
  if (player.flags.insert(ReachedFlag(Lands()[land])).second) {
    ++player.quests_revision;
    scene_.Tell(id, Msg("You've reached a new land, and the gates to it are "
                        "open to you from now on."));
  }
}

void World::Remember(Player& player) const {
  if (!ground().joined()) {
    return;
  }
  player.land = ground().At(At(player)).shape().join.land;
  const auto reached = [&player](const auto& land) {
    return land.joined && player.flags.contains(ReachedFlag(land));
  };
  // Characters from before the lands were joined went through the gates.
  const bool all =
      player.experience > 0 && !std::ranges::any_of(Lands(), reached);
  for (int land = 0; land < std::ssize(Lands()); ++land) {
    if (Lands()[land].joined && (all || land == player.land) &&
        player.flags.insert(ReachedFlag(Lands()[land])).second) {
      ++player.quests_revision;
    }
  }
}

void World::Leave(uint32_t id) {
  trading_.Leave(id);
  dueling_.Leave(id);
  scene_.players().erase(id);
  history_.Leave(id);
}

void World::SetGuild(uint32_t id, uint32_t guild) {
  const auto found = scene_.players().find(id);
  if (found != scene_.players().end()) {
    found->second.guild = guild;
  }
}

void World::Respawn(uint32_t id) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return;
  }
  Player& player = found->second;
  if (player.motion != Motion::kDead ||
      player.respawn > std::chrono::nanoseconds::zero()) {
    return;
  }
  const Position middle = PositionOf(ground().At(At(player)).middle());
  const std::optional<Place> stage = delve_.back();
  const Position back =
      Lands()[player.land].battle && scene_.built().walls.empty()
          ? BaseOf(scene_.content().campus, player.faction).value_or(middle)
          : (stage ? PositionOf(*stage) : middle);
  SetDown(player, back);
  player.motion = Motion::kIdle;
  player.health = MaxHealthOf(player);
}

absl::Status World::Watch(uint32_t id, uint32_t cinematic) {
  const auto found = scene_.players().find(id);
  const bool struck = found != scene_.players().end() &&
                      found->second.no_mount > std::chrono::nanoseconds::zero();
  const bool hunted = std::ranges::any_of(
      monsters_, [id](const auto& unit) { return unit.second.prey == id; });
  return audience_.Start(id, cinematic,
                         struck || hunted || dueling_.Opponent(id) != 0);
}

void World::Step(std::chrono::nanoseconds time) {
  ZoneScoped;
  scene_.Advance(time);
  bags_.Step();
  professions_.Regrow();
  for (std::size_t tile = 0; tile < blights_.size(); ++tile) {
    blights_[tile].Step(time, ground().tiles()[tile], scene_.rng());
  }
  Gather();
  StepPlayers(time);
  Judge();
  // After the attacks, or the one that triggered the phase would hit the adds.
  for (const auto& [boss, phase] : std::exchange(calls_, {})) {
    CallAdds(boss, phase);
  }
  Explore();
  // After the attacks, or the last kill's blow would also hit the new boss.
  if (battlefield_.field() != nullptr) {
    battlefield_.Settle(time);
  }
  StepMonsters(time);
  townsfolk_.Step(time);
  if (battlefield_.field() != nullptr) {
    StepField(time);
  }
  ++steps_;
  DismissAdds();
  dueling_.Step(time);
  for (const auto& [id, player] : scene_.players()) {
    history_.Record(id, scene_.clock(), At(player));
  }
}

void World::StepPlayers(std::chrono::nanoseconds time) {
  for (auto& [id, player] : scene_.players()) {
    Act(id, player, time);
    MakeRoom(id, player, time);
    Settle(id, player);
    if (player.motion != Motion::kDead) {
      quests_.Arrive(id, player);
    }
    Audience::Step(player, time);
    player.waits = false;
  }
}

void World::StepMonsters(std::chrono::nanoseconds time) {
  ZoneScopedN("monsters");
  const auto start = std::chrono::steady_clock::now();
  // Monsters outside the interest area of all players update less often.
  players_in_.Fill(scene_.players());
  watched_.Fill(players_in_);
  thinking_ = {};
  for (auto& [id, monster] : monsters_) {
    monster.missed += time;
    Burn(id, monster, time);
    const Cell cell = CellOf(monster.x, monster.z);
    if (watched_.contains(cell) || monster.boss() ||
        (steps_ + id) % kFarTicks == 0) {
      // Aggro range fits in the 3x3 cells around the monster.
      Act(monster, Around(players_in_, cell),
          std::exchange(monster.missed, {}));
      ++thinking_.monsters;
    }
  }
  Spread();
  thinking_.took = std::chrono::steady_clock::now() - start;
}

void World::StepField(std::chrono::nanoseconds time) {
  ZoneScopedN("field");
  const auto start = std::chrono::steady_clock::now();
  Field& field = *battlefield_.field();
  field.units().view<Monster, const Holds, const Side, Contest>().each(
      [&](Monster& boss, const Holds& holds, const Side& side,
          Contest& contest) {
        if (boss.motion == Motion::kDead ||
            field.Barrier(holds.point) != entt::null) {
          return;
        }
        Act(boss, RivalsBy(boss, side.faction), time, side.faction);
        if (boss.threat.empty()) {
          contest.by_faction.clear();
        }
      });
  battlefield_.Breed(time, *paths_);
  field.units().view<Monster, const Spawned, const Side>().each(
      [&](Monster& small, const Spawned&, const Side& side) {
        if (small.motion != Motion::kDead) {
          Act(small, RivalsBy(small, side.faction), time, side.faction);
        }
      });
  for (const TowerHit& hit : battlefield_.Defend(time)) {
    Hit(hit.player, scene_.players().at(hit.player), hit.kind, hit.damage);
  }
  battlefield_.Mend(time);
  thinking_.field = std::chrono::steady_clock::now() - start;
}

void World::DismissAdds() {
  monsters_.EraseIf([this](const auto& entry) {
    if (entry.second.once) {
      return entry.second.motion == Motion::kDead &&
             entry.second.respawn == std::chrono::nanoseconds::zero();
    }
    const uint32_t boss = entry.second.called_by;
    if (boss == 0) {
      return false;
    }
    const auto found = monsters_.find(boss);
    return found == monsters_.end() ||
           (found->second.motion != Motion::kDead && found->second.phase == 0);
  });
}

std::vector<uint32_t> World::RivalsBy(const Monster& monster,
                                      uint32_t faction) const {
  std::vector<uint32_t> around =
      Around(players_in_, CellOf(monster.x, monster.z));
  std::erase_if(around, [&](uint32_t id) {
    return !Fights(faction, scene_.players().at(id).faction);
  });
  return around;
}

absl::StatusOr<Sentence> World::Emote(uint32_t id, uint32_t emote) {
  const auto found = scene_.players().find(id);
  const auto struck = scene_.content().emotes.find(emote);
  if (found == scene_.players().end() ||
      struck == scene_.content().emotes.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's no such emote."));
  }
  Player& player = found->second;
  if (player.motion == Motion::kDead) {
    return Dead();
  }
  if (player.motion == Motion::kSkill) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're using a skill."));
  }
  if (absl::Status stands = Stands(ground(), player); !stands.ok()) {
    return stands;
  }
  const items::Stack* pet = nullptr;
  uint32_t animal = 0;
  if (struck->second.seated() != skills::Emote::NOWHERE) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's no such emote."));
  }
  if (struck->second.needs_pet()) {
    animal = townsfolk_.AnimalBeside(player);
    pet = player.inventory.At(Worn(items::SLOT_PET));
    if (pet == nullptr && animal == 0) {
      return Refusal(absl::StatusCode::kFailedPrecondition,
                     Msg("You need a pet in your pet slot for that."));
    }
    if (player.riding) {
      return Refusal(absl::StatusCode::kFailedPrecondition,
                     Msg("You can't, while you're riding."));
    }
  }
  scene_.Interrupt(id, player);
  player.way.clear();
  player.emote = emote;
  const std::chrono::milliseconds length(
      struck->second.move().keys().rbegin()->at_ms());
  player.emote_left = struck->second.ending() == skills::Emote::ONCE
                          ? length
                          : std::chrono::milliseconds::zero();
  // Restarts the animation on the clients when the same emote repeats.
  ++player.casts;
  if (animal != 0) {
    const Npc& stroked = townsfolk_.all().at(animal);
    townsfolk_.Attend(id, animal);
    player.yaw = std::atan2(stroked.x - player.x, stroked.z - player.z);
    // Translators: $0 is a player and $1 an animal of a town, as "Marmalade".
    return Msg("$0 pets $1.", Name(player.name),
               Of(scene_.content().npcs.kinds.at(stroked.kind)));
  }
  if (pet != nullptr) {
    return Msg(struck->second.says(), Name(player.name),
               Of(scene_.content().items.by_id.at(pet->item())));
  }
  return Msg(struck->second.says(), Name(player.name));
}

absl::StatusOr<Sentence> World::Roll(uint32_t id, uint32_t most) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You aren't playing."));
  }
  if (most < 2 || most > kMostRolled) {
    return Refusal(
        absl::StatusCode::kInvalidArgument,
        Msg("A roll goes from 1 up to a number from 2 to $0.", kMostRolled));
  }
  const uint32_t rolled =
      std::uniform_int_distribution<uint32_t>(1, most)(scene_.rng());
  return Msg("$0 rolls $1 (1 to $2).", Name(found->second.name), rolled, most);
}

}  // namespace nanommo
