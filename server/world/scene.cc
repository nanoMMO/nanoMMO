#include "server/world/scene.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "server/world/levels.h"

namespace nanommo {

namespace {

void Add(Stats& stats, const items::Modifier& modifier) {
  switch (modifier.stat()) {
    case items::STAT_DAMAGE:
      stats.damage += modifier.amount();
      break;
    case items::STAT_HEALTH:
      stats.health += modifier.amount();
      break;
    case items::STAT_ARMOUR:
      stats.armour += modifier.amount();
      break;
    default:
      break;
  }
}

}  // namespace

Scene::Scene(uint32_t seed, Terrain terrain,
             std::shared_ptr<const Content> content)
    : terrain_(std::move(terrain)),
      content_(std::move(content)),
      random_(seed) {}

bool Scene::Reaches(Position from, Position to, float reach) const {
  return DistanceBetween(terrain_.Within(from), terrain_.Within(to)) <= reach &&
         (reach == kAnyDistance || terrain_.Meets(from, to));
}

void Scene::Tell(uint32_t player, Sentence said, protocol::Channel channel) {
  notices_.push_back({.player = player,
                      .text = std::move(said.english),
                      .message = std::move(said.message),
                      .channel = channel});
}

void Scene::Refuse(uint32_t player, Sentence why) {
  Tell(player, std::move(why));
  notices_.back().refused = true;
}

Event& Scene::Record(Event::Kind kind, uint32_t id, const Player& player) {
  return events_.emplace_back(Event{.kind = kind,
                                    .player = player.name,
                                    .player_id = id,
                                    .land = player.land,
                                    .x = player.x,
                                    .z = player.z});
}

std::vector<Notice> Scene::TakeNotices() { return std::exchange(notices_, {}); }

std::vector<Event> Scene::TakeEvents() { return std::exchange(events_, {}); }

void Scene::Dress(Player& player) const {
  const items::Weapon* before = player.stats.weapon;
  bool landed = false;
  if (player.motion == Motion::kSkill) {
    const skills::Effect& effect = player.effect;
    const uint32_t first =
        effect.blows_size() > 0 ? effect.blows(0).at_ms() : effect.hit_ms();
    landed = player.cast >= std::chrono::milliseconds(first);
  }
  player.stats = {};
  for (const auto& [slot, stack] : player.inventory.items().worn()) {
    const auto item = content_->items.by_id.find(stack.item());
    if (item == content_->items.by_id.end()) {
      continue;
    }
    for (const items::Modifier& modifier : item->second.equip().modifiers()) {
      Add(player.stats, modifier);
    }
    for (const items::Modifier& roll : stack.rolls()) {
      Add(player.stats, roll);
    }
    if (slot == items::SLOT_MAIN_HAND && item->second.has_weapon()) {
      player.stats.weapon = &item->second.weapon();
    }
    if (player.riding && item->second.has_mount()) {
      player.stats.pace = PaceOf(item->second.mount());
    }
    if (slot == items::SLOT_OFF_HAND && item->second.has_weapon()) {
      player.stats.damage +=
          static_cast<int>(item->second.weapon().damage()) / 2;
    }
  }
  for (const auto& boost : player.boosts) {
    const auto item = content_->items.by_id.find(boost.first);
    if (item == content_->items.by_id.end()) {
      continue;
    }
    for (const items::Modifier& modifier : item->second.use().modifiers()) {
      Add(player.stats, modifier);
    }
  }
  // A weapon change cancels an attack that hasn't hit yet.
  player.health = std::min(player.health, MaxHealthOf(player));
  if (player.motion == Motion::kSkill && player.stats.weapon != before &&
      !landed && player.effect.weapon()) {
    player.motion = Motion::kIdle;
  }
}

void Scene::Dismount(Player& player) const {
  if (!player.riding) {
    return;
  }
  player.riding = false;
  player.air.wings = false;
  Dress(player);
}

void Scene::Interrupt(uint32_t id, Player& player) {
  player.emote = 0;
  if (player.fishing) {
    player.fishing.reset();
    Tell(id, Msg("You stopped fishing."));
  }
  const auto found = content_->recipes.find(player.crafting);
  if (found == content_->recipes.end()) {
    return;
  }
  const recipes::ItemCount& output = found->second.output();
  Tell(id, Msg("You stopped making $0.",
               Of(content_->items, output.item(), output.count())));
  player.crafting = 0;
}

void Scene::Heal(uint32_t id, Player& player, int health) {
  const int healed = std::min(health, MaxHealthOf(player) - player.health);
  if (healed <= 0) {
    return;
  }
  player.health += healed;
  Record(Event::Kind::kHeal, id, player).amount = static_cast<uint32_t>(healed);
}

void Scene::Pose(Player& player, uint32_t skill) const {
  if (const skills::Skill* found = FindSkill(content_->skills, skill)) {
    Begin(player, *found);
  }
}

items::Stack Scene::Fresh(const items::Item& item, uint32_t count) {
  items::Stack stack;
  stack.set_item(item.id());
  stack.set_count(count);
  if (StackSize(item) == 1) {
    stack.set_serial(NewSerial());
  }
  for (const items::Roll& roll : item.rolls()) {
    items::Modifier* rolled = stack.add_rolls();
    rolled->set_stat(roll.stat());
    rolled->set_amount(
        std::uniform_int_distribution(roll.min(), roll.max())(random_));
  }
  return stack;
}

uint32_t Scene::Give(Inventory& bag, uint32_t item, uint32_t count) {
  const auto found = content_->items.by_id.find(item);
  if (found == content_->items.by_id.end()) {
    return 0;
  }
  const uint32_t each = StackSize(found->second) > 1 ? count : 1;
  uint32_t fitted = 0;
  for (uint32_t made = 0; made < count; made += each) {
    fitted += each - bag.Add(content_->items, Fresh(found->second, each));
  }
  return fitted;
}

skills::Effect EffectOf(const Player& player, const skills::Skill& skill) {
  skills::Effect effect = skill.effect();
  const items::Weapon* weapon = player.stats.weapon;
  if (effect.weapon() && weapon != nullptr) {
    const float pace = effect.pace() > 0.0f ? effect.pace() : 1.0f;
    auto paced = [pace](uint32_t whole) {
      return static_cast<uint32_t>(
          std::lround(pace * static_cast<float>(whole)));
    };
    effect.set_reach(weapon->reach());
    effect.set_damage(std::max(paced(weapon->damage()), 1u));
    effect.set_cast_ms(paced(weapon->swing_ms()));
    effect.set_hit_ms(paced(weapon->hit_ms()));
  }
  return effect;
}

void Begin(Player& player, const skills::Skill& skill) {
  player.motion = Motion::kSkill;
  player.chase.clear();
  player.chase_left = std::chrono::nanoseconds::zero();
  player.skill = skill.id();
  player.cast = std::chrono::nanoseconds::zero();
  player.chain = 0;
  ++player.casts;
  player.effect = EffectOf(player, skill);
  player.cast_weapon = player.stats.weapon;
  if (skill.cooldown_ms() > 0) {
    player.cooldowns[skill.id()] =
        std::chrono::milliseconds(skill.cooldown_ms());
  }
  player.cast_x = player.x;
  player.cast_z = player.z;
  player.blast.reset();
}

}  // namespace nanommo
