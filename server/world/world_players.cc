#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>

#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

// The tick of a player.
namespace nanommo {

void World::Act(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  PassTime(id, player, time);
  if (player.motion != Motion::kDead) {
    Scorch(id, player, time);
    Sicken(id, player, time);
    Recover(id, player, time);
  }
  if (seating_.Hold(id, player, time)) {
    return;
  }
  player.steered =
      player.motion == Motion::kSkill || player.motion == Motion::kDead;
  const bool on_foot = Stands(ground(), player).ok();
  if (player.motion == Motion::kDead) {
    Drift(player, time);
    player.input_skill = 0;
    RunDown(player.respawn, time);
    return;
  }
  if (player.motion == Motion::kSkill && !Cast(id, player, time)) {
    return;
  }
  RunDown(player.chain_left, time);
  PickSkill(id, player, on_foot);
  const Moves moves = TakeKeys(player);
  if (moves.Any() || !player.way.empty() || player.input_skill != 0) {
    scene_.Interrupt(id, player);
  } else {
    professions_.Step(id, player, time);
    EndEmote(player, time);
    if (player.motion == Motion::kSkill) {
      return;
    }
  }
  // Movement keys, skills and wings cancel click-to-move.
  if (moves.walks || player.input_skill != 0 || player.air.wings) {
    player.way.clear();
  }
  // A skill waits for the landing, and for the end of a dash.
  if (player.input_skill != 0 &&
      !nanommo::InTheAir(ground(), At(player), player.air) &&
      UseSkill(id, player, moves, time)) {
    return;
  }
  player.chase.clear();
  player.chase_left = std::chrono::nanoseconds::zero();
  if (player.way.empty()) {
    Move(id, player, time);
  } else if (moves.dashes) {
    DashOnTheWay(id, player, time);
  } else {
    Follow(id, player, player.way, time);
  }
}

void World::PassTime(uint32_t id, Player& player,
                     std::chrono::nanoseconds time) {
  RunDown(player.cooldowns, time);
  RunDown(player.item_cooldowns, time);
  const float seconds = std::chrono::duration<float>(time).count();
  CoolDown(player.air.dash, seconds);
  if (Tire(ground(), At(player), player.air, player.stats.pace.wings,
           seconds)) {
    scene_.Tell(id, Msg("Your mount is tired and has to land."));
  }
  RunDown(player.no_mount, time);
  if (player.motion == Motion::kSkill || player.motion == Motion::kDead ||
      !CanRide(player)) {
    scene_.Dismount(player);
  }
  const std::size_t boosted = player.boosts.size();
  RunDown(player.boosts, time);
  if (player.boosts.size() < boosted) {
    scene_.Dress(player);
  }
}

bool World::Cast(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  const skills::Effect& effect = player.effect;
  const auto before = player.cast;
  player.cast += time;
  Stride(player, effect, before);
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
      Land(id, player, EffectAt(effect, index), blow, index, blows);
    }
    landed = landed && player.cast >= hit;
  }
  // A dash cuts what a normal swing has left after its blow.
  const bool cut = landed && effect.weapon() && WantsDash(player);
  if (player.cast < std::chrono::milliseconds(effect.cast_ms()) && !cut) {
    Drift(player, time);
    return false;
  }
  player.motion = Motion::kIdle;
  TakePick(player);
  const skills::Skill& done = *FindSkill(scene_.content().skills, player.skill);
  player.chain = done.next();
  player.chain_left = std::chrono::milliseconds(done.window_ms());
  return true;
}

void World::PickSkill(uint32_t id, Player& player, bool on_foot) {
  if (!on_foot) {
    scene_.Interrupt(id, player);
    player.input_skill = 0;
    return;
  }
  // The attack key continues the combo while chain_left lasts.
  if (player.input_attack && player.input_skill == 0) {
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
}

World::Moves World::TakeKeys(Player& player) const {
  Moves moves{.walks = player.input_x != 0.0f || player.input_z != 0.0f,
              .jumps = player.input_jumps != player.air.presses};
  moves.stands_up =
      (moves.jumps || player.input_dashes != player.air.dash.presses) &&
      Sits(scene_.content().emotes, player.emote);
  if (moves.stands_up) {
    player.air.presses = player.input_jumps;
  }
  moves.dashes =
      player.air.dash.left > 0.0f || (WantsDash(player) && !moves.stands_up);
  if (!moves.dashes) {
    player.air.dash.presses = player.input_dashes;
  }
  return moves;
}

void World::EndEmote(Player& player, std::chrono::nanoseconds time) {
  if (player.emote_left <= std::chrono::nanoseconds::zero()) {
    return;
  }
  player.emote_left -= time;
  if (player.emote_left <= std::chrono::nanoseconds::zero()) {
    player.emote = 0;
  }
}

bool World::UseSkill(uint32_t id, Player& player, const Moves& moves,
                     std::chrono::nanoseconds time) {
  const skills::Skill* skill = Usable(player, player.input_skill);
  const skills::Effect effect =
      skill != nullptr ? EffectOf(player, *skill) : skills::Effect();
  const bool far = NeedsTarget(effect) &&
                   Target(player, kAnyDistance).has_value() &&
                   !Target(player, effect.reach()).has_value();
  if (moves.dashes && far && !moves.walks) {
    player.chase_left = std::chrono::nanoseconds::zero();
    RunOn(id, player, player.input_dash_yaw, time);
    return true;
  }
  if (moves.dashes) {
    return false;
  }
  if (skill != nullptr && !far) {
    player.input_skill = 0;
    Start(player, *skill);
    return true;
  }
  if (skill != nullptr && !moves.walks) {
    Approach(id, player, effect.reach(), time);
    return true;
  }
  player.input_skill = 0;
  return false;
}

}  // namespace nanommo
