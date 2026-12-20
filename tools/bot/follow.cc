#include "tools/bot/follow.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "server/world/walking.h"

namespace nanommo {

namespace {

// In metres from its place: there, and far enough off to set out again.
constexpr float kThere = 0.5f;
constexpr float kSetOff = 1.5f;

// In metres behind its place, past which it runs, and under which it walks
// again unless they run.
constexpr float kRunFrom = 4.0f;
constexpr float kWalkUnder = 1.5f;

// In seconds: it asks for the speed that would close the gap in this long,
// a couple of its looks at the world, so that it slows as it arrives.
constexpr float kClosing = 0.4f;

// In metres: how near them a monster that hurt them is, and how far from
// them one stops being their fight.
constexpr float kNear = 6.0f;
constexpr float kLeash = 20.0f;

// How long a fight lasts after their last swing, hit or blow.
constexpr auto kCalm = std::chrono::seconds(8);

bool Alive(const std::map<uint32_t, protocol::Monster>& monsters, uint32_t id) {
  const auto found = monsters.find(id);
  return found != monsters.end() &&
         found->second.motion() != protocol::MOTION_DEAD;
}

float Apart(const protocol::Player& them, const protocol::Monster& monster) {
  return std::hypot(monster.drawn_x() - them.drawn_x(),
                    monster.drawn_z() - them.drawn_z());
}

}  // namespace

Place FollowPlace(uint32_t number, float x, float z) {
  const float angle = static_cast<float>(number) * 2.39996f;
  const float ring = 2.5f + static_cast<float>(number % 3) * 1.25f;
  return {.x = x + std::cos(angle) * ring, .z = z + std::sin(angle) * ring};
}

protocol::Input KeepUp(KeepingUp& state, Place place, float x, float z,
                       bool they_run) {
  const float dx = place.x - x;
  const float dz = place.z - z;
  const float distance = std::hypot(dx, dz);
  if (distance > kSetOff) {
    state.moving = true;
  } else if (distance < kThere) {
    state.moving = false;
  }
  if (they_run || distance > kRunFrom) {
    state.running = true;
  } else if (distance < kWalkUnder) {
    state.running = false;
  }
  protocol::Input input;
  if (!state.moving || distance <= 0.0f) {
    return input;
  }
  const float speed = state.running ? kRunSpeed : kWalkSpeed;
  const float share = std::min(distance / (speed * kClosing), 1.0f);
  input.set_x(dx / distance * share);
  input.set_z(dz / distance * share);
  input.set_run(state.running);
  return input;
}

void Assist::Hit(uint32_t monster, Clock::time_point now) {
  monster_ = monster;
  fought_ = now;
}

void Assist::Hurt(Clock::time_point now) { hurt_ = now; }

uint32_t Assist::Foe(const protocol::Player& them,
                     const std::map<uint32_t, protocol::Monster>& monsters,
                     Clock::time_point now) {
  if (them.motion() == protocol::MOTION_SKILL && them.target() != 0 &&
      Alive(monsters, them.target())) {
    monster_ = them.target();
    fought_ = now;
  }
  if (hurt_) {
    if (Alive(monsters, monster_)) {
      fought_ = std::max(fought_, *hurt_);
    } else {
      // Whatever's nearest them is what hurt them, as far as the bot can tell.
      float nearest = kNear;
      for (const auto& [id, monster] : monsters) {
        if (monster.motion() != protocol::MOTION_DEAD &&
            Apart(them, monster) <= nearest) {
          nearest = Apart(them, monster);
          monster_ = id;
          fought_ = *hurt_;
        }
      }
    }
    hurt_.reset();
  }
  if (monster_ != 0 && (!Alive(monsters, monster_) || now - fought_ > kCalm ||
                        Apart(them, monsters.at(monster_)) > kLeash)) {
    monster_ = 0;
  }
  return monster_;
}

}  // namespace nanommo
