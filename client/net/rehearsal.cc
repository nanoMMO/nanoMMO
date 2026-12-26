#include "client/net/rehearsal.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "client/i18n/translations.h"
#include "common/content/skills.h"
#include "common/protocol/places.h"
#include "server/net/shown.h"
#include "server/world/monsters.h"

namespace nanommo {
namespace {

// Meters. Radius of the round on foot, and the least distance of a target.
constexpr float kRing = 8.0f;
constexpr float kClose = 1.5f;

// Seconds that the dead lie.
constexpr float kLies = 4.0f;

// Radians. The camera starts out looking north, with the panel on the right.
constexpr float kAhead = 1.25f * std::numbers::pi_v<float>;
constexpr float kToCamera = -0.15f * std::numbers::pi_v<float>;

// Outlasts all that a character does to it.
constexpr int kHealth = 1'000'000;

/// The content without the corruption, which would change the target by chance.
std::shared_ptr<const Content> Sound(const Content& content) {
  auto sound = std::make_shared<Content>(content);
  sound->corruption.mutable_creatures()->set_chance(0.0f);
  return sound;
}

Monster TargetOf(const monsters::Kind& kind, Position at) {
  Monster target = MonsterOf(kind, at.x, at.z);
  target.health = target.max_health = kHealth;
  target.sight = target.wander = 0.0f;
  target.walk_speed = target.run_speed = 0.0f;
  target.skills.clear();
  target.phases.clear();
  return target;
}

}  // namespace

Rehearsal::Rehearsal(const Content& content, const Terrain& terrain, int land)
    : content_(Sound(content)),
      terrain_(terrain),
      paths_(std::make_shared<Paths>(terrain_)) {
  player_.land = land;
  player_.invincible = true;
  for (const auto& [id, skill] : content_->skills.by_id) {
    player_.skills.insert(id);
  }
  for (const auto& [id, skill] : content_->skills.designs) {
    player_.skills.insert(id);
  }
  for (const items::Stack& stack : content_->items.starting) {
    player_.inventory.Wear(content_->items, stack);
  }
}

void Rehearsal::Follow(const Rehearsal& earlier) {
  player_.inventory = earlier.player_.inventory;
  Count(earlier.world_ ? earlier.character() : earlier.player_);
}

void Rehearsal::Count(const Player& before) {
  player_.casts = before.casts;
  player_.air.dash.count = before.air.dash.count;
  player_.riding = before.riding;
}

bool Rehearsal::Wears(items::Slot slot, uint32_t item) const {
  const items::Stack* worn = player_.inventory.At(Worn(slot));
  return worn != nullptr && worn->item() == item;
}

absl::Status Rehearsal::Wear(items::Slot slot, uint32_t item) {
  const bool off = Wears(slot, item);
  if (player_.inventory.At(Worn(slot)) != nullptr) {
    if (absl::Status bare = player_.inventory.Destroy(Worn(slot));
        !bare.ok() || off) {
      return bare;
    }
  }
  items::Stack stack;
  stack.set_item(item);
  stack.set_count(1);
  player_.inventory.Add(content_->items, stack);
  protocol::Place bag;
  bag.set_bag(0);
  return player_.inventory.Move(content_->items, bag, Worn(slot));
}

const items::Weapon* Rehearsal::weapon() const {
  const items::Stack* held = player_.inventory.At(Worn(items::SLOT_MAIN_HAND));
  if (held == nullptr) {
    return nullptr;
  }
  const auto item = content_->items.by_id.find(held->item());
  return item != content_->items.by_id.end() && item->second.has_weapon()
             ? &item->second.weapon()
             : nullptr;
}

absl::Status Rehearsal::Begin(Place at, uint32_t target,
                              protocol::Motion motion, uint32_t which,
                              float farthest) {
  if (world_) {
    Count(character());
  }
  motion_ = motion;
  which_ = which;
  casts_ = player_.casts;
  done_ = false;
  lain_ = 0.0f;
  const uint32_t emote = motion == protocol::MOTION_SKILL ? EmoteOf(which) : 0;
  const bool casts = motion == protocol::MOTION_SKILL && emote == 0;
  const bool fights = casts || motion == protocol::MOTION_ATTACK;
  yaw_ = fights ? kAhead : kToCamera;
  const skills::Skill* skill =
      FindSkill(content_->skills, casts ? which : content_->skills.attack);
  const bool strikes = skill != nullptr && skill->effect().weapon();
  const items::Weapon* held = weapon();
  float reach = 0.0f;
  if (strikes && held != nullptr) {
    reach = held->reach();
  } else if (skill != nullptr) {
    reach = skill->effect().reach();
  }
  player_.x = at.x;
  player_.z = at.z;
  player_.yaw = yaw_;
  world_ = std::make_unique<World>(terrain_.seed(), terrain_, content_, paths_);
  uint32_t struck = 0;
  if (const auto kind = content_->monsters.kinds.find(target);
      fights && kind != content_->monsters.kinds.end()) {
    const float away = std::clamp(World::kCloseIn * reach, kClose, farthest);
    struck = world_->Spawn(TargetOf(
        kind->second, PositionOf({.x = at.x + away * std::sin(kAhead),
                                  .z = at.z + away * std::cos(kAhead)})));
  }
  world_->Join(kId, player_);
  world_->Pick(kId, struck);
  if (emote != 0) {
    return world_->Emote(kId, emote).status();
  }
  if (fights && strikes && held == nullptr) {
    return absl::FailedPreconditionError(
        Tr("That takes a weapon in the main hand."));
  }
  if (casts) {
    world_->UseSkill(kId, which);
  }
  return absl::OkStatus();
}

void Rehearsal::Ride() {
  if (world_) {
    // Refused on foot in the water and without a mount, as in the game.
    world_->Ride(kId).IgnoreError();
  }
}

void Rehearsal::Step(float seconds, bool repeats) {
  if (dead()) {
    lain_ += seconds;
    done_ = repeats && lain_ > kLies;
    return;
  }
  float x = keys_.x();
  float z = keys_.z();
  bool run = keys_.run();
  const Pace& pace = character().stats.pace;
  if (x == 0.0f && z == 0.0f &&
      (motion_ == protocol::MOTION_WALK || motion_ == protocol::MOTION_RUN)) {
    run = motion_ == protocol::MOTION_RUN;
    yaw_ += (run ? pace.run : pace.walk) * seconds / kRing;
    x = std::sin(yaw_);
    z = std::cos(yaw_);
  }
  const bool struck = character().casts != casts_;
  world_->SetInput(kId, x, z, run,
                   motion_ == protocol::MOTION_ATTACK && (repeats || !struck),
                   keys_.rise(), keys_.jumps(), keys_.jump(), keys_.dashes(),
                   keys_.dash_yaw());
  world_->Step(std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::duration<float>(seconds)));
  const Player& now = character();
  const bool still = now.motion != Motion::kSkill && now.input_skill == 0;
  done_ = (motion_ == protocol::MOTION_ATTACK && !repeats && struck && still) ||
          (motion_ == protocol::MOTION_SKILL && now.emote == 0 && still);
}

void Rehearsal::Show(protocol::World& world) const {
  protocol::Player& player = *world.add_players();
  player = ToProtocol(kId, character());
  if (dead()) {
    player.set_motion(protocol::MOTION_DEAD);
    player.set_health(0);
  }
  for (const auto& [id, target] : world_->monsters()) {
    protocol::Monster& shown = *world.add_monsters();
    shown = ToProtocol(id, target);
    // It turns to the character, but doesn't strike back.
    shown.set_motion(protocol::MOTION_IDLE);
  }
}

std::vector<protocol::Event> Rehearsal::TakeEvents() {
  std::vector<protocol::Event> events;
  for (const Event& event : world_->TakeEvents()) {
    if (std::optional<protocol::Event> seen = ForPlayers(event)) {
      events.push_back(*std::move(seen));
    }
  }
  return events;
}

}  // namespace nanommo
