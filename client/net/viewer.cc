#include "client/net/viewer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/substitute.h"

#include "client/figures/held_poses.h"
#include "client/i18n/messages.h"
#include "client/i18n/translations.h"
#include "common/content/skills.h"
#include "common/protocol/clock.h"
#include "common/protocol/messages.h"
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
// Rings to the first place tried, since a portal may stand in the middle.
constexpr int kFirst = 5;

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
  if (!content_.monsters.kinds.empty()) {
    Pick(content_.monsters.kinds.begin()->first);
  }
  if (!name.empty() && !Find(name)) {
    problem_ = absl::Substitute(Tr("There's nothing called $0."), name);
  }
}

bool Viewer::Find(std::string_view name) {
  const auto named = [name](const auto& entry) {
    return absl::EqualsIgnoreCase(entry.second.name(), name);
  };
  const auto& kinds = content_.monsters.kinds;
  if (const auto kind = std::ranges::find_if(kinds, named);
      kind != kinds.end()) {
    Pick(kind->first);
    return true;
  }
  const auto& skills = content_.skills.by_id;
  if (const auto skill = std::ranges::find_if(skills, named);
      skill != skills.end()) {
    Enter();
    Play(protocol::MOTION_SKILL, skill->first);
    return true;
  }
  const auto& items = content_.items.by_id;
  if (const auto item = std::ranges::find_if(items, named);
      item != items.end() && item->second.has_equip()) {
    Wear(item->second.equip().slot(), item->first);
    return true;
  }
  if (IsLand(name)) {
    Go(LandNamed(name));
    return true;
  }
  return false;
}

void Viewer::FindPlace() {
  terrain_ =
      Terrain(kSeed + Lands()[land_].seed, ShapeOf(content_.world, land_));
  place_ = terrain_.middle();
  const int rings = static_cast<int>(terrain_.edge() / kRing);
  for (int ring = kFirst; ring < rings; ++ring) {
    const float out = static_cast<float>(ring) * kRing;
    for (int way = 0; way < 24; ++way) {
      const float angle = kTurn * static_cast<float>(way) / 24.0f;
      const Place at = terrain_.InWorld(
          {.x = out * std::sin(angle), .z = out * std::cos(angle)});
      if (Open(terrain_, at)) {
        place_ = at;
        return;
      }
    }
  }
}

void Viewer::Go(int land) {
  playing_.paused = false;
  land_ = land;
  FindPlace();
  if (rehearsal_) {
    Cast();
  }
  Play(motion_, which_);
  next_ = 0.0f;
}

void Viewer::Cast() {
  auto next = std::make_unique<Rehearsal>(content_, terrain_, land_);
  if (rehearsal_) {
    next->Follow(*rehearsal_);
  }
  rehearsal_ = std::move(next);
  strayed_ = false;
}

void Viewer::Enter() {
  if (std::exchange(acts_, true)) {
    return;
  }
  playing_.paused = false;
  if (!rehearsal_) {
    Cast();
  }
  Play(protocol::MOTION_IDLE);
}

void Viewer::Stay() {
  if (std::exchange(strayed_, false)) {
    place_ = PlaceOf(rehearsal_->at());
  }
}

void Viewer::Begin() {
  Stay();
  rested_ = 0.0f;
  problem_.clear();
  if (const absl::Status begun =
          rehearsal_->Begin(place_, subject_.kind, motion_, which_);
      !begun.ok()) {
    problem_ = Translated(SentenceOf(begun).message);
  }
}

void Viewer::Wear(items::Slot slot, uint32_t item) {
  Enter();
  const absl::Status worn = rehearsal_->Wear(slot, item);
  Begin();
  if (!worn.ok()) {
    problem_ = Translated(SentenceOf(worn).message);
  }
}

void Viewer::Become(uint32_t kind) {
  const auto found = content_.monsters.kinds.find(kind);
  if (found != content_.monsters.kinds.end()) {
    subject_ = MonsterOf(found->second, place_.x, place_.z);
    subject_.health = subject_.max_health;
  }
}

void Viewer::Pick(uint32_t kind) {
  if (!content_.monsters.kinds.contains(kind) ||
      (!acts_ && kind == subject_.kind)) {
    return;
  }
  // Or the figure before it would stay, since it fades in the scene's time.
  playing_.paused = false;
  acts_ = false;
  problem_.clear();
  ++id_;
  Become(kind);
  Play(motion_ == protocol::MOTION_SKILL ? protocol::MOTION_IDLE : motion_);
}

void Viewer::Play(protocol::Motion motion, uint32_t which) {
  motion_ = motion;
  which_ = which;
  since_ = 0.0f;
  fresh_ = true;
  if (acts_) {
    Begin();
  }
}

void Viewer::Send(const protocol::Input& input) {
  keys_ = input;
  if (!acts_) {
    return;
  }
  rehearsal_->Steer(input);
  if (input.ride()) {
    rehearsal_->Ride();
  }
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
  Stay();
  content_ = *content;
  if (std::ranges::contains(saved, "world.txtpb")) {
    FindPlace();
  }
  const auto& kinds = content_.monsters.kinds;
  if (!kinds.empty()) {
    Become(kinds.contains(subject_.kind) ? subject_.kind
                                         : kinds.begin()->first);
  }
  if (rehearsal_) {
    Cast();
  }
  Play(motion_, which_);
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
  if (acts_) {
    Act(seconds);
    return;
  }
  since_ += seconds;
  Walk(seconds);
}

void Viewer::Act(float seconds) {
  if (seconds > 0.0f) {
    rehearsal_->Step(seconds, playing_.repeats);
  }
  strayed_ = strayed_ || steered() || motion_ == protocol::MOTION_WALK ||
             motion_ == protocol::MOTION_RUN;
  if (!rehearsal_->done()) {
    return;
  }
  rested_ += seconds;
  if (playing_.repeats && rested_ > kRests) {
    Begin();
  }
}

void Viewer::Walk(float seconds) {
  const bool runs = steered() ? keys_.run() : motion_ == protocol::MOTION_RUN;
  const bool walks = steered() || runs || motion_ == protocol::MOTION_WALK;
  const float way =
      !walks ? 0.0f
             : seconds * (runs ? subject_.run_speed : subject_.walk_speed);
  if (steered()) {
    const float yaw = std::atan2(keys_.x(), keys_.z());
    Place at{subject_.x.metres() + way * std::sin(yaw),
             subject_.z.metres() + way * std::cos(yaw)};
    if (!terrain_.Walkable(at.x, at.z)) {
      at = {subject_.x.metres(), subject_.z.metres()};
    }
    // The round goes on from here.
    around_ = yaw - 0.25f * kTurn;
    place_ = {at.x - kRing * std::sin(around_),
              at.z - kRing * std::cos(around_)};
  } else {
    around_ = std::remainder(around_ + way / kRing, kTurn);
  }
  subject_.x = place_.x + kRing * std::sin(around_);
  subject_.z = place_.z + kRing * std::cos(around_);
  subject_.yaw = around_ + 0.25f * kTurn;
}

void Viewer::Show() {
  world_.Clear();
  world_.set_you(kYou);
  world_.set_sent(NowMicros());
  world_.set_seed(terrain_.seed());
  world_.set_land(static_cast<uint32_t>(land_));
  *world_.mutable_sky() = SkyAt(land_, UnixMs(), sky_);
  if (acts_) {
    rehearsal_->Show(world_);
  } else {
    ShowCreature();
  }
}

void Viewer::ShowCreature() {
  const float length = Length();
  const float into =
      playing_.repeats ? std::fmod(since_, length + kRests) : since_;
  const bool plays = !std::exchange(fresh_, false) && into < length;
  protocol::Monster& subject = *world_.add_monsters();
  subject = ToProtocol(id_, subject_);
  if (steered()) {
    subject.set_motion(keys_.run() ? protocol::MOTION_RUN
                                   : protocol::MOTION_WALK);
    return;
  }
  subject.set_motion(plays ? motion_ : protocol::MOTION_IDLE);
  if (plays && motion_ == protocol::MOTION_DEAD) {
    subject.set_health(0);
  }
  if (plays && motion_ == protocol::MOTION_SKILL) {
    subject.set_skill(which_);
    subject.set_lands_in(
        static_cast<uint32_t>(std::lround(1000.0f * (length - into))));
  }
}

}  // namespace nanommo
