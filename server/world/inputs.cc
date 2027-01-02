#include "server/world/inputs.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>

#include "absl/status/status.h"

#include "common/protocol/clock.h"
#include "common/protocol/positions.h"

namespace nanommo {

namespace {

// Clamped to kMostRewind. 0 for clients that don't send it, such as bots.
std::chrono::nanoseconds Since(int64_t then) {
  if (then == 0) {
    return std::chrono::nanoseconds::zero();
  }
  const int64_t now = NowMicros();
  const int64_t most = std::chrono::microseconds(kMostRewind).count();
  return std::chrono::microseconds(now - std::clamp(then, now - most, now));
}

bool Walks(float x, float z) { return x != 0.0f || z != 0.0f; }

}  // namespace

void Inputs::Take(World& land, uint32_t id, const protocol::Input& input) {
  if (input.sequence() != 0) {
    std::deque<protocol::Input>& queued = queued_[id];
    queued.push_back(input);
    if (queued.size() > kMostQueued) {
      queued.pop_front();
    }
  } else if (!queued_.contains(id)) {
    land.SetInput(id, input.x(), input.z(), input.run(), input.attack(),
                  input.rise(), input.jumps(), input.jump(), input.dashes(),
                  input.dash_yaw(), input.back());
    land.Pick(id, input.target(), input.target_player());
    if (input.talks_to() != 0) {
      land.townsfolk().Attend(id, input.talks_to());
    }
    land.SetSaw(id, std::chrono::nanoseconds::zero());
  }
}

void Inputs::WalkTo(World& land, uint32_t id, Position to) {
  const auto queued = queued_.find(id);
  const auto player = land.players().find(id);
  const bool keyed =
      queued != queued_.end() && player != land.players().end() &&
      (Walks(player->second.input_x, player->second.input_z) ||
       std::ranges::any_of(queued->second, [](const protocol::Input& input) {
         return Walks(input.x(), input.z());
       }));
  if (!keyed) {
    walks_.erase(id);
    land.WalkTo(id, to);
    return;
  }
  walks_[id] = {.to = to,
                .after = queued->second.empty()
                             ? acked_[id]
                             : queued->second.back().sequence()};
}

void Inputs::Apply(const std::function<World*(uint32_t)>& land_of) {
  for (auto& [id, queued] : queued_) {
    Steady& steady = steady_[id];
    steady.fewest = std::min(steady.fewest, queued.size());
    bool drain = false;
    if (++steady.ticks == kSteadyTicks) {
      drain = steady.fewest >= kMostSteady;
      steady = {.dry = steady.dry};
    }
    World* land = land_of(id);
    if (land == nullptr) {
      continue;
    }
    if (queued.empty()) {
      if (++steady.dry <= kMostDry) {
        land->Wait(id);
      }
      continue;
    }
    steady.dry = 0;
    // A skipped input is acked too. Reconciliation corrects the client, which
    // is best seen on the ground, between dashes.
    if ((queued.size() > kMostBehind || drain) &&
        (!(land->InTheAir(id) || land->Dashing(id)) ||
         queued.size() >= kMostQueued)) {
      queued.pop_front();
    }
    const protocol::Input& input = queued.front();
    land->SetInput(id, input.x(), input.z(), input.run(), input.attack(),
                   input.rise(), input.jumps(), input.jump(), input.dashes(),
                   input.dash_yaw(), input.back());
    land->Pick(id, input.target(), input.target_player());
    if (input.talks_to() != 0) {
      land->townsfolk().Attend(id, input.talks_to());
    }
    land->SetBehind(id, Since(input.drawn()));
    land->SetSaw(id, Since(input.seen()));
    acked_[id] = input.sequence();
    if (const auto walk = walks_.find(id);
        walk != walks_.end() && input.sequence() > walk->second.after) {
      land->WalkTo(id, walk->second.to);
      walks_.erase(walk);
    }
    queued.pop_front();
  }
}

std::optional<uint32_t> Inputs::acked(uint32_t id) const {
  const auto found = acked_.find(id);
  if (found == acked_.end()) {
    return std::nullopt;
  }
  return found->second;
}

void Inputs::Leave(uint32_t id) {
  queued_.erase(id);
  steady_.erase(id);
  walks_.erase(id);
  acked_.erase(id);
}

absl::Status DoItem(World& land, uint32_t id,
                    const protocol::ItemAction& action) {
  switch (action.action_case()) {
    case protocol::ItemAction::kMove:
      return land.bags().Move(id, action.move().from(), action.move().to(),
                              action.move().count());
    case protocol::ItemAction::kUse:
      return land.bags().Use(id, action.use());
    case protocol::ItemAction::kDrink:
      return land.bags().Drink(id);
    case protocol::ItemAction::kDestroy:
      return land.bags().Destroy(id, action.destroy());
    case protocol::ItemAction::kDrop:
      return land.bags().Drop(id, action.drop());
    case protocol::ItemAction::kPickUp:
      return land.bags().PickUp(id, action.pick_up());
    case protocol::ItemAction::kPickUpAll:
      return land.bags().PickUpAll(id);
    case protocol::ItemAction::ACTION_NOT_SET:
      break;
  }
  return absl::OkStatus();
}

absl::Status DoCraft(World& land, uint32_t id,
                     const protocol::CraftAction& action) {
  switch (action.action_case()) {
    case protocol::CraftAction::kStart:
      return land.professions().Craft(id, action.start());
    case protocol::CraftAction::kStop:
      land.professions().StopCrafting(id);
      break;
    case protocol::CraftAction::ACTION_NOT_SET:
      break;
  }
  return absl::OkStatus();
}

absl::Status DoFish(World& land, uint32_t id,
                    const protocol::FishAction& action) {
  switch (action.action_case()) {
    case protocol::FishAction::kCast:
      return land.professions().Cast(id, FromProtocol(action.cast()));
    case protocol::FishAction::kReel:
      return land.professions().Reel(id);
    case protocol::FishAction::ACTION_NOT_SET:
      break;
  }
  return absl::OkStatus();
}

absl::Status DoHarvest(World& land, uint32_t id, uint32_t node) {
  return land.professions().Harvest(id, node);
}

absl::Status DoSit(World& land, uint32_t id, uint32_t seat) {
  return land.seating().Sit(id, seat);
}

absl::Status DoUse(World& land, uint32_t id, uint32_t device) {
  return land.delve().Use(id, device);
}

}  // namespace nanommo
