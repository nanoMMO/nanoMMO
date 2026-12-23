#include "tools/bot/follow.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "server/world/walking.h"

namespace nanommo {

namespace {

// Radius of the first place in meters, and m^2 / pi per further place.
constexpr float kFirst = 2.4f;
constexpr float kEach = 2.2f;

// Meters from the place.
constexpr float kThere = 0.5f;
constexpr float kSetOff = 1.5f;

// Meters behind the place.
constexpr float kRunFrom = 4.0f;
constexpr float kWalkUnder = 1.5f;

// Seconds to close the gap.
constexpr float kClosing = 0.6f;
// Fraction of the velocity change applied per tick, and the m/s that count as
// standing.
constexpr float kEase = 0.2f;
constexpr float kStanding = 0.15f;

// Meters from the followed player.
constexpr float kNear = 6.0f;
constexpr float kLeash = 20.0f;

// Time without a hit after which a fight counts as over.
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
  const float ring = std::sqrt(kFirst * kFirst + kEach * number);
  return {.x = x + std::cos(angle) * ring, .z = z + std::sin(angle) * ring};
}

const Gate* GateTaken(int land, float x, float z) {
  const Gate* gate = GateInReach(land, x, z, kPassageReach + kPassageLead);
  return gate != nullptr && !Lands()[gate->to].dungeon ? gate : nullptr;
}

KeepingUp AtARun(Place place, float x, float z) {
  const float distance = std::max(std::hypot(place.x - x, place.z - z), 0.01f);
  return {.moving = true,
          .running = true,
          .x = (place.x - x) / distance * kRunSpeed,
          .z = (place.z - z) / distance * kRunSpeed};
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
  const float most = state.running ? kRunSpeed : kWalkSpeed;
  const float wanted = state.moving ? std::min(distance / kClosing, most) : 0;
  const float share = distance > 0.0f ? wanted / distance : 0.0f;
  state.x += kEase * (dx * share - state.x);
  state.z += kEase * (dz * share - state.z);
  const float speed = std::hypot(state.x, state.z);
  protocol::Input input;
  if (!state.moving && speed < kStanding) {
    state.x = state.z = 0.0f;
    return input;
  }
  const bool run = speed > kWalkSpeed;
  const float full = run ? kRunSpeed : kWalkSpeed;
  input.set_x(state.x / full);
  input.set_z(state.z / full);
  input.set_run(run);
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
      // The event has no attacker, so assume the nearest.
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
