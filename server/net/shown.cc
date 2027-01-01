#include "server/net/shown.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>

#include "common/protocol/positions.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "server/world/levels.h"

namespace nanommo {

protocol::Motion ToProtocol(Motion motion) {
  switch (motion) {
    case Motion::kWalk:
      return protocol::MOTION_WALK;
    case Motion::kRun:
      return protocol::MOTION_RUN;
    case Motion::kAttack:
      return protocol::MOTION_ATTACK;
    case Motion::kDead:
      return protocol::MOTION_DEAD;
    case Motion::kSkill:
      return protocol::MOTION_SKILL;
    case Motion::kBack:
      return protocol::MOTION_BACK;
    case Motion::kIdle:
      break;
  }
  return protocol::MOTION_IDLE;
}

protocol::Player ToProtocol(uint32_t id, const Player& player) {
  protocol::Player sent;
  sent.set_id(id);
  Put(sent, At(player));
  sent.set_name(player.name);
  if (player.looks) {
    *sent.mutable_looks() = *player.looks;
  }
  sent.set_faction(player.faction);
  sent.set_yaw(player.yaw);
  sent.set_motion(ToProtocol(player.motion));
  const int level = LevelFor(player.experience).number;
  sent.set_level(level);
  sent.set_health(player.health);
  sent.set_max_health(MaxHealthOf(player));
  sent.set_weapon(player.harvest.tool != 0 ? player.harvest.tool
                                           : MainHandOf(player));
  for (const uint32_t item : WornOf(player)) {
    sent.add_wearing(item);
  }
  if (player.fishing) {
    *sent.mutable_fishing() = ToProtocol(*player.fishing);
  }
  sent.set_harvesting(player.harvest.node);
  if (player.motion == Motion::kSkill) {
    sent.set_skill(player.skill);
    sent.set_target(player.target);
    sent.set_target_player(player.target_player);
    sent.set_casts(player.casts);
  }
  if (player.emote != 0) {
    sent.set_emote(player.emote);
    sent.set_casts(player.casts);
  }
  if (player.burning > std::chrono::nanoseconds::zero()) {
    sent.add_afflictions(protocol::AFFLICTION_BURNING);
  }
  sent.set_dashes(player.air.dash.count);
  return sent;
}

protocol::Monster ToProtocol(uint32_t id, const Monster& monster) {
  protocol::Monster sent;
  sent.set_id(id);
  sent.set_kind(monster.kind);
  Put(sent, At(monster));
  sent.set_yaw(monster.yaw);
  sent.set_motion(ToProtocol(monster.motion));
  sent.set_level(monster.level);
  sent.set_health(monster.health);
  sent.set_max_health(monster.max_health);
  sent.set_height(monster.height);
  sent.set_corrupted(monster.corrupted);
  if (monster.boss()) {
    sent.set_phase(static_cast<uint32_t>(monster.phase) + 1);
  }
  if (monster.burning > std::chrono::nanoseconds::zero()) {
    sent.add_afflictions(protocol::AFFLICTION_BURNING);
  }
  if (monster.chilled > std::chrono::nanoseconds::zero()) {
    sent.add_afflictions(protocol::AFFLICTION_CHILLED);
  }
  if (monster.motion == Motion::kSkill) {
    sent.set_skill(monster.casting.id());
    sent.set_lands_in(static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::milliseconds(monster.casting.telegraph_ms()) -
            monster.cast)
            .count()));
  }
  return sent;
}

protocol::Blight ToProtocol(const Blighted& patch) {
  protocol::Blight sent;
  sent.set_id(patch.id);
  sent.set_x_cm(Coordinate(patch.x).centimetres());
  sent.set_z_cm(Coordinate(patch.z).centimetres());
  sent.set_radius_cm(static_cast<uint32_t>(std::lround(100.0f * patch.radius)));
  sent.set_grown(static_cast<uint32_t>(std::lround(100.0f * patch.grown)));
  sent.set_fog(patch.fog);
  return sent;
}

protocol::Npc ToProtocol(uint32_t id, const Npc& npc) {
  protocol::Npc sent;
  sent.set_id(id);
  sent.set_kind(npc.kind);
  Put(sent, At(npc));
  sent.set_yaw(npc.yaw);
  sent.set_heeds(npc.heeds);
  if (npc.walks) {
    const Position& to = npc.round[npc.next].at;
    const float distance = std::hypot(to.x - npc.x, to.z - npc.z);
    sent.set_to_x_cm(to.x.centimetres() - npc.x.centimetres());
    sent.set_to_z_cm(to.z.centimetres() - npc.z.centimetres());
    sent.set_arrives_in(
        static_cast<uint32_t>(std::ceil(1000.0f * distance / npc.pace)));
  }
  return sent;
}

protocol::World YouIn(uint32_t id, const Player& player, uint32_t seed,
                      int land, std::optional<uint32_t> acked,
                      Position origin) {
  const Level level = LevelFor(player.experience);
  protocol::World you;
  you.set_you(id);
  you.set_experience(level.experience);
  you.set_next_level(level.next);
  for (const auto& [skill, left] : player.cooldowns) {
    (*you.mutable_cooldowns())[skill] = static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(left).count());
  }
  you.mutable_skills()->Add(player.skills.begin(), player.skills.end());
  if (player.motion == Motion::kDead) {
    you.set_respawn(static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(player.respawn)
            .count()));
  }
  if (player.crafting != 0) {
    you.mutable_crafting()->set_recipe(player.crafting);
    you.mutable_crafting()->set_done(static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(player.crafted)
            .count()));
  }
  if (player.harvest.node != 0) {
    const uint32_t swing = player.effect.cast_ms();
    const auto swung =
        std::chrono::duration_cast<std::chrono::milliseconds>(player.cast);
    protocol::Harvesting& sent = *you.mutable_harvesting();
    sent.set_done(
        static_cast<uint32_t>(player.harvest.takes - player.harvest.swings) *
            swing +
        std::min(static_cast<uint32_t>(swung.count()), swing));
    sent.set_takes(static_cast<uint32_t>(player.harvest.takes) * swing);
  }
  you.set_seed(seed);
  you.set_land(static_cast<uint32_t>(land));
  if (acked) {
    you.set_acked(*acked);
  }
  you.set_steered(player.steered);
  you.set_seat(player.sitting.seat);
  you.set_jumps(player.air.presses);
  you.set_tired(player.air.tired);
  const Air& air = player.air;
  if (Aloft(At(player), air) || air.early > 0.0f ||
      player.x.millimetres() % 10 != 0 || player.z.millimetres() % 10 != 0) {
    protocol::Air& sent = *you.mutable_air();
    sent.set_x_mm(player.x.millimetres());
    sent.set_z_mm(player.z.millimetres());
    sent.set_height_mm(player.height.millimetres());
    sent.set_climb(air.climb);
    sent.set_drift_x(air.drift_x);
    sent.set_drift_z(air.drift_z);
    sent.set_early(air.early);
    sent.set_late(air.late);
    sent.set_held(air.held);
    sent.set_wings(air.wings);
  }
  if (air.dash.presses != 0) {
    protocol::Dash& sent = *you.mutable_dash();
    sent.set_left(air.dash.left);
    sent.set_cooldown(air.dash.cooldown);
    if (air.dash.left > 0.0f) {
      sent.set_yaw(air.dash.yaw);
    }
    sent.set_presses(air.dash.presses);
  }
  // In each datagram, so that the position and the acked input arrive together.
  *you.mutable_origin() = ToProtocol(origin);
  protocol::Player* here = you.add_players();
  *here = ToProtocol(id, player);
  here->set_x_cm(here->x_cm() - you.origin().x_cm());
  here->set_z_cm(here->z_cm() - you.origin().z_cm());
  here->clear_name();
  here->clear_looks();
  here->clear_level();
  here->clear_max_health();
  here->clear_weapon();
  here->clear_faction();
  return you;
}

protocol::Mark MarkOf(const Player& player) {
  const Position at = InLand(player.land, At(player));
  protocol::Mark mark;
  mark.set_land(static_cast<uint32_t>(player.land));
  mark.set_x(at.x.metres());
  mark.set_z(at.z.metres());
  return mark;
}

protocol::World BagOf(const Player& player) {
  protocol::World bag;
  *bag.mutable_inventory() = player.inventory.items();
  bag.mutable_inventory()->clear_bank_moves();
  return bag;
}

protocol::World QuestsOf(const Player& player) {
  protocol::World quests;
  protocol::Quests* on = quests.mutable_quests();
  on->mutable_on()->insert(player.quests.begin(), player.quests.end());
  on->mutable_done()->Add(player.quests_done.begin(), player.quests_done.end());
  on->mutable_flags()->Add(player.flags.begin(), player.flags.end());
  on->mutable_professions()->insert(player.professions.begin(),
                                    player.professions.end());
  on->set_revision(player.quests_revision);
  return quests;
}

std::optional<protocol::Event> ForPlayers(const Event& event) {
  protocol::Event shown;
  shown.set_player(event.player_id);
  shown.set_amount(event.amount);
  switch (event.kind) {
    case Event::Kind::kHit:
      shown.set_kind(protocol::EVENT_HIT);
      shown.set_monster(event.monster_id);
      shown.set_result(event.result);
      if (event.roll) {
        *shown.mutable_roll() = *event.roll;
      }
      return shown;
    case Event::Kind::kHurt:
      shown.set_kind(protocol::EVENT_HURT);
      shown.set_striker(event.striker);
      shown.set_result(event.result);
      return shown;
    case Event::Kind::kHeal:
      shown.set_kind(protocol::EVENT_HEAL);
      return shown;
    case Event::Kind::kLevel:
      shown.set_kind(protocol::EVENT_LEVEL);
      shown.set_amount(event.level);
      return shown;
    case Event::Kind::kDeath:
      shown.set_kind(protocol::EVENT_DEATH);
      *shown.mutable_message() = event.cause.message;
      return shown;
    case Event::Kind::kKill:
    case Event::Kind::kLoot:
    case Event::Kind::kPrize:
    case Event::Kind::kTake:
    case Event::Kind::kTurnIn:
    case Event::Kind::kUse:
    case Event::Kind::kCraft:
    case Event::Kind::kCapture:
    case Event::Kind::kTower:
    case Event::Kind::kCatch:
    case Event::Kind::kHarvest:
      return std::nullopt;
  }
  return std::nullopt;
}

}  // namespace nanommo
