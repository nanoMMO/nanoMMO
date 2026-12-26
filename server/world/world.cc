#include "server/world/world.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "tracy/Tracy.hpp"

#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "server/net/interest.h"
#include "server/world/field.h"
#include "server/world/levels.h"
#include "server/world/world_helpers.h"

namespace nanommo {

World::World(uint32_t seed, Terrain terrain,
             std::shared_ptr<const Content> content,
             std::shared_ptr<Paths> paths)
    : scene_(seed, std::move(terrain), std::move(content)),
      paths_(paths != nullptr ? std::move(paths)
                              : std::make_shared<Paths>(scene_.terrain())) {}

void World::Join(uint32_t id, Player player) {
  player.target = 0;
  player.target_player = 0;
  player.way.clear();
  player.crafting = 0;
  player.fishing.reset();
  // Afloat in the water. The saved position can be blocked if the terrain seed
  // has changed.
  const Terrain& terrain = scene_.terrain();
  SetDown(
      player,
      Beside(
          terrain.Placed(At(player)).value_or(PositionOf(terrain.middle()))));
  // Revision 0 is a new character, which gets the starting items.
  const ItemTable& items = scene_.content().items;
  if (player.inventory.revision() == 0) {
    for (const items::Stack& stack : items.starting) {
      if (!player.inventory.Wear(items, stack)) {
        player.inventory.Add(items, stack);
      }
    }
  }
  player.inventory.Number(items);
  scene_.Dress(player);
  const bool battle = Lands()[player.land].battle;
  player.fights_at =
      battle ? static_cast<int>(scene_.content().campus.level()) : 0;
  // 0 if never saved.
  if (player.health <= 0 || player.fights_at != 0) {
    player.health = MaxHealthOf(player);
  }
  player.skills.insert(scene_.content().skills.starting.begin(),
                       scene_.content().skills.starting.end());
  quests_.GiveStarting(id, player);
  scene_.players().insert_or_assign(id, std::move(player));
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
  const Place middle = scene_.terrain().middle();
  const Place back =
      Lands()[player.land].battle && scene_.built().walls.empty()
          ? BaseOf(scene_.content().campus, player.faction).value_or(middle)
          : middle;
  SetDown(player, PositionOf(back));
  player.motion = Motion::kIdle;
  player.health = MaxHealthOf(player);
}

void World::Step(std::chrono::nanoseconds time) {
  ZoneScoped;
  scene_.Advance(time);
  bags_.Step();
  blights_.Step(time, scene_.terrain(), scene_.rng());
  for (auto& [id, player] : scene_.players()) {
    Act(id, player, time);
    player.waits = false;
  }
  Judge();
  // After the attacks, or the one that triggered the phase would hit the adds.
  for (const auto& [boss, phase] : std::exchange(calls_, {})) {
    CallAdds(boss, phase);
  }
  // After the attacks, or the last kill's blow would also hit the new boss.
  if (battlefield_.field() != nullptr) {
    battlefield_.Settle(time);
  }
  {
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
  townsfolk_.Step(time);
  if (battlefield_.field() != nullptr) {
    ZoneScopedN("field");
    const auto start = std::chrono::steady_clock::now();
    battlefield_.field()->units().view<Monster, const Side, Contest>().each(
        [&](Monster& boss, const Side& side, Contest& contest) {
          if (boss.motion == Motion::kDead) {
            return;
          }
          std::vector<uint32_t> around =
              Around(players_in_, CellOf(boss.x, boss.z));
          std::erase_if(around, [&](uint32_t id) {
            return !Fights(side.faction, scene_.players().at(id).faction);
          });
          Act(boss, around, time, side.faction);
          if (boss.threat.empty()) {
            contest.by_faction.clear();
          }
        });
    for (const TowerHit& hit : battlefield_.Defend(time)) {
      Hit(hit.player, scene_.players().at(hit.player), hit.kind, hit.damage);
    }
    battlefield_.Mend(time);
    thinking_.field = std::chrono::steady_clock::now() - start;
  }
  ++steps_;
  // Despawn adds once their boss resets or respawns.
  monsters_.EraseIf([this](const auto& entry) {
    const uint32_t boss = entry.second.called_by;
    if (boss == 0) {
      return false;
    }
    const auto found = monsters_.find(boss);
    return found == monsters_.end() ||
           (found->second.motion != Motion::kDead && found->second.phase == 0);
  });
  dueling_.Step(time);
  for (const auto& [id, player] : scene_.players()) {
    history_.Record(id, scene_.clock(), At(player));
  }
}

void World::Act(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  RunDown(player.cooldowns, time);
  RunDown(player.item_cooldowns, time);
  CoolDown(player.air.dash, std::chrono::duration<float>(time).count());
  player.no_mount =
      std::max(player.no_mount - time, std::chrono::nanoseconds::zero());
  if (player.motion == Motion::kSkill || player.motion == Motion::kDead ||
      !CanRide(player)) {
    scene_.Dismount(player);
  }
  const std::size_t boosted = player.boosts.size();
  RunDown(player.boosts, time);
  if (player.boosts.size() < boosted) {
    scene_.Dress(player);
  }
  if (player.motion != Motion::kDead) {
    Scorch(id, player, time);
    Sicken(id, player, time);
  }
  player.steered =
      player.motion == Motion::kSkill || player.motion == Motion::kDead;
  const bool on_foot = Stands(scene_.terrain(), player).ok();
  if (player.motion == Motion::kDead) {
    Drift(player, time);
    player.input_skill = 0;
    player.respawn =
        std::max(player.respawn - time, std::chrono::nanoseconds::zero());
    return;
  }
  if (player.motion == Motion::kSkill) {
    const skills::Effect& effect = player.effect;
    const auto before = player.cast;
    player.cast += time;
    Stride(player, effect);
    // A skill without a blow list hits once, at hit_ms.
    skills::Blow once;
    once.set_at_ms(effect.hit_ms());
    once.set_push(effect.push());
    const int blows = std::max(effect.blows_size(), 1);
    bool landed = true;
    for (int index = 0; index < blows; ++index) {
      const skills::Blow& blow =
          effect.blows_size() > 0 ? effect.blows(index) : once;
      const std::chrono::milliseconds hit(blow.at_ms());
      const bool armed =
          !effect.weapon() || player.stats.weapon == player.cast_weapon;
      if (before < hit && player.cast >= hit && armed) {
        Land(id, player, effect, blow, index, blows);
      }
      landed = landed && player.cast >= hit;
    }
    // A dash cuts what a normal swing has left after its blow.
    const bool cut = landed && effect.weapon() && WantsDash(player);
    if (player.cast < std::chrono::milliseconds(effect.cast_ms()) && !cut) {
      Drift(player, time);
      return;
    }
    player.motion = Motion::kIdle;
    const skills::Skill& done =
        *FindSkill(scene_.content().skills, player.skill);
    player.chain = done.next();
    player.chain_left = std::chrono::milliseconds(done.window_ms());
  }
  player.chain_left =
      std::max(player.chain_left - time, std::chrono::nanoseconds::zero());
  if (!on_foot) {
    scene_.Interrupt(id, player);
    player.input_skill = 0;
  }
  // The attack key continues the combo while chain_left lasts.
  if (player.input_attack && player.input_skill == 0 && on_foot) {
    player.input_skill =
        player.chain != 0 &&
                player.chain_left > std::chrono::nanoseconds::zero()
            ? player.chain
            : scene_.content().skills.attack;
  }
  // Drop an unusable skill first, or it would interrupt the current action.
  if (player.input_skill != 0 &&
      Usable(player, player.input_skill) == nullptr) {
    player.input_skill = 0;
  }
  const bool walking = player.input_x != 0.0f || player.input_z != 0.0f;
  const bool jumps = player.input_jumps != player.air.presses;
  const bool stands =
      (jumps || player.input_dashes != player.air.dash.presses) &&
      Sits(scene_.content().emotes, player.emote);
  if (stands) {
    player.air.presses = player.input_jumps;
  }
  const bool dashing =
      player.air.dash.left > 0.0f || (WantsDash(player) && !stands);
  if (!dashing) {
    player.air.dash.presses = player.input_dashes;
  }
  if (walking || jumps || stands || dashing || !player.way.empty() ||
      player.input_skill != 0) {
    scene_.Interrupt(id, player);
  } else {
    professions_.Step(id, player, time);
    if (player.emote_left > std::chrono::nanoseconds::zero()) {
      player.emote_left -= time;
      if (player.emote_left <= std::chrono::nanoseconds::zero()) {
        player.emote = 0;
      }
    }
    if (player.motion == Motion::kSkill) {
      return;
    }
  }
  // Movement keys, dashes, skills and wings cancel click-to-move.
  if (walking || dashing || player.input_skill != 0 || player.air.wings) {
    player.way.clear();
  }
  // A skill waits for the landing, and for the end of a dash.
  if (player.input_skill != 0 && !dashing &&
      !nanommo::InTheAir(scene_.terrain(), At(player), player.air)) {
    const skills::Skill* skill = Usable(player, player.input_skill);
    const skills::Effect effect =
        skill != nullptr ? EffectOf(player, *skill) : skills::Effect();
    const bool far = NeedsTarget(effect) &&
                     Target(player, kAnyDistance).has_value() &&
                     !Target(player, effect.reach()).has_value();
    if (skill != nullptr && !far) {
      player.input_skill = 0;
      Start(player, *skill);
      return;
    }
    if (skill != nullptr && !walking) {
      Approach(player, effect.reach(), time);
      return;
    }
    player.input_skill = 0;
  }
  player.chase.clear();
  player.chase_left = std::chrono::nanoseconds::zero();
  if (!player.way.empty()) {
    Follow(player, player.way, time);
    return;
  }
  Move(player, time);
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
  if (absl::Status stands = Stands(scene_.terrain(), player); !stands.ok()) {
    return stands;
  }
  const items::Stack* pet = nullptr;
  if (struck->second.needs_pet()) {
    pet = player.inventory.At(Worn(items::SLOT_PET));
    if (pet == nullptr) {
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
