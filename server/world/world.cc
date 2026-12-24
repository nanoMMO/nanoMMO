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

int FightingLevel(const Player& player) {
  return player.fights_at != 0 ? player.fights_at
                               : LevelFor(player.experience).number;
}

int MaxHealthOf(const Player& player) {
  return MaxHealth(FightingLevel(player)) + player.stats.health;
}

int HealthOffTheField(const Player& player, int health) {
  const int most =
      MaxHealth(LevelFor(player.experience).number) + player.stats.health;
  return std::max(health * most / MaxHealthOf(player), 1);
}

Part Of(const Npc& npc) {
  protocol::Arg arg;
  arg.set_npc(npc.kind);
  return {.arg = std::move(arg), .english = npc.name};
}

uint32_t MainHandOf(const Player& player) {
  const items::Stack* held = player.inventory.At(Worn(items::SLOT_MAIN_HAND));
  return held != nullptr ? held->item() : 0;
}

std::vector<uint32_t> WornOf(const Player& player) {
  std::vector<uint32_t> worn;
  for (const items::Slot slot :
       {items::SLOT_OFF_HAND, items::SLOT_HEAD, items::SLOT_BODY,
        items::SLOT_LEGS, items::SLOT_FEET, items::SLOT_PET, items::SLOT_BACK,
        items::SLOT_MOUNT}) {
    if (slot == items::SLOT_MOUNT && !player.riding) {
      continue;
    }
    if (const items::Stack* item = player.inventory.At(Worn(slot))) {
      worn.push_back(item->item());
    }
  }
  return worn;
}

World::World(uint32_t seed, Terrain terrain,
             std::shared_ptr<const Content> content,
             std::shared_ptr<Paths> paths)
    : terrain_(std::move(terrain)),
      content_(std::move(content)),
      paths_(paths != nullptr ? std::move(paths)
                              : std::make_shared<Paths>(terrain_)),
      random_(seed) {}

World::~World() = default;

World::World(World&&) noexcept = default;

World& World::operator=(World&&) noexcept = default;

void World::Join(uint32_t id, Player player) {
  player.target = 0;
  player.target_player = 0;
  player.way.clear();
  player.crafting = 0;
  player.fishing.reset();
  // Afloat in the water. The saved position can be blocked if the terrain seed
  // has changed.
  SetDown(player, terrain_.Placed(At(player)).value_or(Position{}));
  // Revision 0 is a new character, which gets the starting items.
  const ItemTable& items = content_->items;
  if (player.inventory.revision() == 0) {
    for (const items::Stack& stack : items.starting) {
      if (!player.inventory.Wear(items, stack)) {
        player.inventory.Add(items, stack);
      }
    }
  }
  player.inventory.Number(items);
  Dress(player);
  const bool battle = Lands()[player.land].battle;
  player.fights_at = battle ? static_cast<int>(content_->campus.level()) : 0;
  // 0 if never saved.
  if (player.health <= 0 || player.fights_at != 0) {
    player.health = MaxHealthOf(player);
  }
  player.skills.insert(content_->skills.starting.begin(),
                       content_->skills.starting.end());
  GiveStarting(id, player);
  players_.insert_or_assign(id, std::move(player));
}

void World::GiveStarting(uint32_t id, Player& player) {
  for (const auto& [quest, starting] : content_->quests) {
    if (!starting.starts() || player.quests.contains(quest) ||
        player.quests_done.contains(quest) ||
        !Meets(player.flags, starting.needs(), starting.unless())) {
      continue;
    }
    // Kept after the quest is given up. A flag, since older servers save flags
    // they don't know.
    if (!player.flags.insert(absl::StrCat("offered_", quest)).second) {
      continue;
    }
    player.quests[quest] = 0;
    ++player.quests_revision;
    Record(Event::Kind::kTake, id, player).quest = quest;
  }
}

void World::Leave(uint32_t id) {
  const Part gone = Name(players_.at(id).name);
  if (const uint32_t other = trades_.End(id); other != 0) {
    Tell(other, Msg("$0 has gone, so the trade's off.", gone));
  }
  if (const uint32_t other = duels_.End(id); other != 0) {
    Tell(other, Msg("$0 has gone, so the duel's off.", gone));
  }
  players_.erase(id);
  history_.Leave(id);
}

void World::SetGuild(uint32_t id, uint32_t guild) {
  const auto found = players_.find(id);
  if (found != players_.end()) {
    found->second.guild = guild;
  }
}

void World::Dress(Player& player) const {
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

uint32_t World::Spawn(Npc npc) {
  const uint32_t id = next_npc_++;
  npcs_[id] = std::move(npc);
  return id;
}

void World::Respawn(uint32_t id) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return;
  }
  Player& player = found->second;
  if (player.motion != Motion::kDead ||
      player.respawn > std::chrono::nanoseconds::zero()) {
    return;
  }
  const Place back =
      Lands()[player.land].battle && built_.walls.empty()
          ? BaseOf(content_->campus, player.faction).value_or(Place{})
          : Place{};
  SetDown(player, PositionOf(back));
  player.motion = Motion::kIdle;
  player.health = MaxHealthOf(player);
}

void World::Step(std::chrono::nanoseconds time) {
  ZoneScoped;
  clock_ += time;
  drops_.Step(clock_);
  blights_.Step(time, terrain_, random_);
  for (auto& [id, player] : players_) {
    Act(id, player, time);
    player.waits = false;
  }
  Judge();
  // After the attacks, or the one that triggered the phase would hit the adds.
  for (const auto& [boss, phase] : std::exchange(calls_, {})) {
    CallAdds(boss, phase);
  }
  // After the attacks, or the last kill's blow would also hit the new boss.
  if (field_ != nullptr) {
    Settle(time);
    Raze();
  }
  {
    ZoneScopedN("monsters");
    const auto start = std::chrono::steady_clock::now();
    // Monsters outside the interest area of all players update less often.
    players_in_.Fill(players_);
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
  StepNpcs(time);
  if (field_ != nullptr) {
    ZoneScopedN("field");
    const auto start = std::chrono::steady_clock::now();
    field_->units().view<Monster, const Side, Contest>().each(
        [&](Monster& boss, const Side& side, Contest& contest) {
          if (boss.motion == Motion::kDead) {
            return;
          }
          std::vector<uint32_t> around =
              Around(players_in_, CellOf(boss.x, boss.z));
          std::erase_if(around, [&](uint32_t id) {
            return !Fights(side.faction, players_.at(id).faction);
          });
          Act(boss, around, time, side.faction);
          if (boss.threat.empty()) {
            contest.by_faction.clear();
          }
        });
    Mend(time);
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
  Referee(time);
  for (const auto& [id, player] : players_) {
    history_.Record(id, clock_, At(player));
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
    Dismount(player);
  }
  const std::size_t boosted = player.boosts.size();
  RunDown(player.boosts, time);
  if (player.boosts.size() < boosted) {
    Dress(player);
  }
  if (player.motion != Motion::kDead) {
    Scorch(id, player, time);
    Sicken(id, player, time);
  }
  player.steered =
      player.motion == Motion::kSkill || player.motion == Motion::kDead;
  const bool on_foot = Stands(terrain_, player).ok();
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
    const skills::Skill& done = *FindSkill(content_->skills, player.skill);
    player.chain = done.next();
    player.chain_left = std::chrono::milliseconds(done.window_ms());
  }
  player.chain_left =
      std::max(player.chain_left - time, std::chrono::nanoseconds::zero());
  if (!on_foot) {
    Interrupt(id, player);
    player.input_skill = 0;
  }
  // The attack key continues the combo while chain_left lasts.
  if (player.input_attack && player.input_skill == 0 && on_foot) {
    player.input_skill =
        player.chain != 0 &&
                player.chain_left > std::chrono::nanoseconds::zero()
            ? player.chain
            : content_->skills.attack;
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
      Sits(content_->emotes, player.emote);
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
    Interrupt(id, player);
  } else {
    Make(id, player, time);
    Fish(id, player, time);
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
      !nanommo::InTheAir(terrain_, At(player), player.air)) {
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
  const auto found = players_.find(id);
  const auto struck = content_->emotes.find(emote);
  if (found == players_.end() || struck == content_->emotes.end()) {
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
  if (absl::Status stands = Stands(terrain_, player); !stands.ok()) {
    return stands;
  }
  Interrupt(id, player);
  player.way.clear();
  player.emote = emote;
  const std::chrono::milliseconds length(
      struck->second.move().keys().rbegin()->at_ms());
  player.emote_left = struck->second.ending() == skills::Emote::ONCE
                          ? length
                          : std::chrono::milliseconds::zero();
  // Restarts the animation on the clients when the same emote repeats.
  ++player.casts;
  return Msg(struck->second.says(), Name(player.name));
}

absl::StatusOr<Sentence> World::Roll(uint32_t id, uint32_t most) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You aren't playing."));
  }
  if (most < 2 || most > kMostRolled) {
    return Refusal(
        absl::StatusCode::kInvalidArgument,
        Msg("A roll goes from 1 up to a number from 2 to $0.", kMostRolled));
  }
  const uint32_t rolled =
      std::uniform_int_distribution<uint32_t>(1, most)(random_);
  return Msg("$0 rolls $1 (1 to $2).", Name(found->second.name), rolled, most);
}

void World::Pose(Player& player, uint32_t skill) {
  if (const skills::Skill* found = FindSkill(content_->skills, skill)) {
    Start(player, *found);
  }
}

void World::Interrupt(uint32_t id, Player& player) {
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

std::vector<Notice> World::TakeNotices() { return std::exchange(notices_, {}); }

void World::Tell(uint32_t player, Sentence said, protocol::Channel channel) {
  notices_.push_back({.player = player,
                      .text = std::move(said.english),
                      .message = std::move(said.message),
                      .channel = channel});
}

void World::Refuse(uint32_t player, Sentence why) {
  Tell(player, std::move(why));
  notices_.back().refused = true;
}

std::vector<Event> World::TakeEvents() { return std::exchange(events_, {}); }

Event& World::Record(Event::Kind kind, uint32_t id, const Player& player) {
  return events_.emplace_back(Event{.kind = kind,
                                    .player = player.name,
                                    .player_id = id,
                                    .land = player.land,
                                    .x = player.x,
                                    .z = player.z});
}

}  // namespace nanommo
