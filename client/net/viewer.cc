#include "client/net/viewer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/substitute.h"

#include "client/figures/held_poses.h"
#include "client/i18n/translations.h"
#include "common/protocol/clock.h"
#include "common/terrain/lands.h"
#include "server/net/shown.h"
#include "server/world/monsters.h"

namespace nanommo {
namespace {

constexpr uint32_t kYou = 1;
constexpr uint32_t kSeed = 1;

// Seconds between two snapshots, as the server's.
constexpr float kTick = 0.05f;
constexpr float kStep = 1.0f / kPosesASecond;

// Meters. Radius of the round that a creature walks, and how much higher or
// lower the ground may be on it.
constexpr float kRing = 8.0f;
constexpr float kBump = 1.2f;

// Seconds that the dead lie, and between two repeats.
constexpr float kLies = 4.0f;
constexpr float kRests = 1.5f;
constexpr float kEndless = std::numeric_limits<float>::infinity();

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

bool Open(const Terrain& terrain, Place at) {
  constexpr int kWays = 16;
  const float level = terrain.Height(at.x, at.z);
  for (const float rings : {0.5f, 1.0f, 1.5f, 2.5f, 3.5f}) {
    const float out = rings * kRing;
    const float bump = kBump * std::max(rings, 1.0f);
    for (int way = 0; way < kWays; ++way) {
      const float angle = kTurn * static_cast<float>(way) / kWays;
      const float x = at.x + out * std::sin(angle);
      const float z = at.z + out * std::cos(angle);
      if (!terrain.Walkable(x, z) || terrain.InTown(x, z) ||
          std::abs(terrain.Height(x, z) - level) > bump) {
        return false;
      }
    }
  }
  return true;
}

}  // namespace

Viewer::Viewer(const Content& content, std::string_view name)
    : content_(content) {
  FindPlace();
  const auto& kinds = content_.monsters.kinds;
  const auto named = std::ranges::find_if(kinds, [name](const auto& kind) {
    return absl::EqualsIgnoreCase(kind.second.name(), name);
  });
  if (named != kinds.end()) {
    Pick(named->first);
    return;
  }
  if (!name.empty()) {
    problem_ = absl::Substitute(Tr("There's no creature called $0."), name);
  }
  if (!kinds.empty()) {
    Pick(kinds.begin()->first);
  }
}

void Viewer::FindPlace() {
  seed_ = kSeed + Lands()[land_].seed;
  const Terrain terrain(seed_, ShapeOf(content_.world, land_));
  place_ = {};
  const int rings = static_cast<int>(terrain.edge() / kRing);
  for (int ring = 0; ring < rings; ++ring) {
    const float out = static_cast<float>(ring) * kRing;
    for (int way = 0; way < 24; ++way) {
      const float angle = kTurn * static_cast<float>(way) / 24.0f;
      const Place at{out * std::sin(angle), out * std::cos(angle)};
      if (Open(terrain, at)) {
        place_ = at;
        return;
      }
    }
  }
}

void Viewer::Pick(uint32_t kind) {
  const auto found = content_.monsters.kinds.find(kind);
  if (found == content_.monsters.kinds.end()) {
    return;
  }
  if (kind != subject_.kind) {
    ++id_;
    Play(motion_ == protocol::MOTION_SKILL ? protocol::MOTION_IDLE : motion_);
  }
  subject_ = MonsterOf(found->second, place_.x, place_.z);
  subject_.health = subject_.max_health;
}

void Viewer::Play(protocol::Motion motion, uint32_t which) {
  motion_ = motion;
  which_ = which;
  since_ = 0.0f;
  fresh_ = true;
}

float Viewer::Advance(float seconds) {
  float played = playing_.paused ? 0.0f : playing_.speed * seconds;
  if (std::exchange(playing_.steps, false)) {
    played = kStep;
  }
  due_ += played;
  next_ -= seconds;
  return played;
}

float Viewer::Length() const {
  if (motion_ == protocol::MOTION_SKILL) {
    const auto skill =
        std::ranges::find(subject_.skills, which_, &monsters::Skill::id);
    return skill == subject_.skills.end()
               ? 0.0f
               : static_cast<float>(skill->telegraph_ms()) / 1000.0f;
  }
  if (motion_ == protocol::MOTION_DEAD && playing_.repeats) {
    return kLies;
  }
  if (motion_ == protocol::MOTION_ATTACK && !playing_.repeats) {
    return std::chrono::duration<float>(subject_.swing_time).count();
  }
  return kEndless;
}

void Viewer::Reload(const absl::StatusOr<Content>& content,
                    const std::vector<std::string>& saved) {
  if (!content.ok()) {
    problem_ = std::string(content.status().message());
    return;
  }
  problem_.clear();
  content_ = *content;
  if (std::ranges::contains(saved, "world.txtpb")) {
    FindPlace();
  }
  const auto& kinds = content_.monsters.kinds;
  if (!kinds.empty()) {
    Pick(kinds.contains(subject_.kind) ? subject_.kind : kinds.begin()->first);
    Play(motion_, which_);
  }
}

void Viewer::Poll() {
  if (next_ > 0.0f) {
    return;
  }
  next_ = std::max(next_ + kTick, 0.0f);
  Step(std::exchange(due_, 0.0f));
  Show();
}

void Viewer::Step(float seconds) {
  since_ += seconds;
  const float speed = motion_ == protocol::MOTION_WALK  ? subject_.walk_speed
                      : motion_ == protocol::MOTION_RUN ? subject_.run_speed
                                                        : 0.0f;
  around_ = std::remainder(around_ + speed * seconds / kRing, kTurn);
  subject_.x = place_.x + kRing * std::sin(around_);
  subject_.z = place_.z + kRing * std::cos(around_);
  subject_.yaw = around_ + 0.25f * kTurn;
}

void Viewer::Show() {
  const float length = Length();
  const float into =
      playing_.repeats ? std::fmod(since_, length + kRests) : since_;
  const bool plays = !std::exchange(fresh_, false) && into < length;
  protocol::Monster subject = ToProtocol(id_, subject_);
  subject.set_motion(plays ? motion_ : protocol::MOTION_IDLE);
  if (plays && motion_ == protocol::MOTION_DEAD) {
    subject.set_health(0);
  }
  if (plays && motion_ == protocol::MOTION_SKILL) {
    subject.set_skill(which_);
    subject.set_lands_in(
        static_cast<uint32_t>(std::lround(1000.0f * (length - into))));
  }
  world_.Clear();
  world_.set_you(kYou);
  world_.set_sent(NowMicros());
  world_.set_seed(seed_);
  world_.set_land(static_cast<uint32_t>(land_));
  *world_.mutable_sky() = SkyAt(land_, UnixMs(), sky_);
  *world_.add_monsters() = std::move(subject);
}

}  // namespace nanommo
