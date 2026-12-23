#include "client/figures/lying_drops.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>

#include "common/protocol/positions.h"
#include "common/terrain/storeys.h"

namespace nanommo {

namespace {

// Seconds. The monster has begun to fall, and its drops leave one by one.
constexpr float kFirst = 0.12f;
constexpr float kEach = 0.07f;
constexpr float kBetweenFlights = 0.06f;

// Meters.
constexpr float kArc = 0.6f;
constexpr float kRebound = 0.09f;
constexpr float kFromHand = 1.0f;
constexpr float kFlightArc = 0.35f;
constexpr float kPicked = 0.4f;

// Seconds.
constexpr float kGlint = 0.7f;
constexpr float kShortestPause = 3.5f;
constexpr float kPauses = 3.0f;

float Share(uint32_t id, uint32_t salt) {
  uint32_t x = id * 0x9E3779B1u + salt * 0x85EBCA77u;
  x ^= x >> 15;
  x *= 0x2C1B3C6Du;
  x ^= x >> 12;
  return static_cast<float>(x & 0xffff) / 65536.0f;
}

Quaternion Slope(const Terrain& terrain, const protocol::GroundItem& item) {
  constexpr float kAround = 0.2f;
  constexpr float kSteepest = 0.8f;
  const Position at = PositionOf(item);
  const auto rise = [&](float x, float z) {
    const auto height = [&](float side) {
      return terrain.Height({.x = at.x + side * x * kAround,
                             .z = at.z + side * z * kAround,
                             .storey = at.storey});
    };
    const float slope = (height(1.0f) - height(-1.0f)) / (2.0f * kAround);
    // The edge of a floor or a stair.
    return std::abs(slope) > kSteepest ? 0.0f : slope;
  };
  const Vector3 up =
      Vector3Normalize({-rise(1.0f, 0.0f), 1.0f, -rise(0.0f, 1.0f)});
  return QuaternionFromVector3ToVector3({0.0f, 1.0f, 0.0f}, up);
}

bool SoftAt(const Terrain& terrain, Position at) {
  const float x = at.x.metres();
  const float z = at.z.metres();
  return terrain.OnSkyIsland(at) ||
         (at.storey == 0 && !terrain.InTown(x, z) &&
          (terrain.storeys() == nullptr ||
           !terrain.storeys()->Top(x, z, terrain.Height(at)).has_value()));
}

Quaternion About(uint32_t id, float radians) {
  const float way = 2.0f * PI * Share(id, 3);
  return QuaternionFromAxisAngle({std::cos(way), 0.0f, std::sin(way)}, radians);
}

float GlintAt(uint32_t id, float lain) {
  const float every = kShortestPause + kPauses * Share(id, 4);
  const float since = std::fmod(lain, every);
  return since < kGlint ? since / kGlint : -1.0f;
}

const Figure* Find(const std::vector<Figure>& figures, uint32_t id,
                   bool monster) {
  const auto found = std::ranges::find_if(figures, [&](const Figure& figure) {
    return figure.id == id && figure.monster == monster && !figure.npc;
  });
  return found != figures.end() ? &*found : nullptr;
}

}  // namespace

void LyingDrops::Update(const SeenDrops& drops,
                        const std::vector<SeenDrops::Taken>& taken,
                        const std::vector<Figure>& figures,
                        const Terrain& terrain, uint32_t you,
                        SeenDrops::Clock::time_point now, float seconds) {
  int flights = 0;
  for (const SeenDrops::Taken& took : taken) {
    const auto rested = resting_.find(took.drop.item.id());
    if (rested == resting_.end()) {
      continue;
    }
    const LyingDrop& drop = rested->second.drop;
    flying_.push_back({.drop = drop,
                       .from = drop.at,
                       .turned = drop.turn,
                       .taker = took.taker,
                       .time = -kBetweenFlights * static_cast<float>(flights)});
    ++flights;
    if (took.taker == you) {
      gathered_.push_back(drop.item == 0);
    }
  }
  std::erase_if(resting_, [&](const auto& rested) {
    return !drops.all().contains(rested.first);
  });
  int leaving = 0;
  for (const auto& [id, seen] : drops.all()) {
    auto [rested, made] = resting_.try_emplace(id);
    Resting& state = rested->second;
    LyingDrop& drop = state.drop;
    drop.item = seen.item.stack().item();
    drop.count = drop.item == 0 ? seen.item.gold()
                                : std::max(seen.item.stack().count(), 1u);
    drop.yours = MayTake(seen, you, now);
    if (made) {
      const Position at = PositionOf(seen.item);
      drop.id = id;
      drop.storey = at.storey;
      const bool floats = terrain.Depth(at) > 0.0f;
      drop.rest = {at.x.metres(),
                   floats ? Terrain::kSeaLevel : terrain.Height(at),
                   at.z.metres()};
      drop.soft = !floats && SoftAt(terrain, at);
      state.lies = QuaternionMultiply(
          floats ? QuaternionIdentity() : Slope(terrain, seen.item),
          QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f},
                                  2.0f * PI * Share(id, 1)));
      state.from = {drop.rest.x, drop.rest.y + kFromHand, drop.rest.z};
      const Figure* monster = seen.item.monster() != 0
                                  ? Find(figures, seen.item.monster(), true)
                                  : nullptr;
      const float age = std::chrono::duration<float>(now - seen.fell).count();
      if (age > kHopWithin) {
        state.time = kHop + kBounce + kShortestPause * Share(id, 5);
      } else if (monster != nullptr) {
        state.from = monster->position;
        state.from.y += monster->lift + 0.45f * std::max(monster->height, 1.0f);
        state.time = -kFirst - kEach * static_cast<float>(leaving++);
      }
    } else {
      state.time += seconds;
    }
    drop.lies = state.time >= kHop + kBounce;
    drop.glint = -1.0f;
    drop.at = drop.rest;
    drop.turn = state.lies;
    if (drop.lies) {
      drop.glint = GlintAt(id, state.time - kHop - kBounce);
    } else if (state.time < kHop) {
      const float share = std::max(state.time, 0.0f) / kHop;
      const float arc = kArc * (0.8f + 0.4f * Share(id, 2));
      drop.at = Vector3Lerp(state.from, drop.rest, share);
      drop.at.y += 4.0f * arc * share * (1.0f - share);
      drop.turn = QuaternionMultiply(
          About(id, (1.0f - share) * (2.0f + Share(id, 6)) * PI), state.lies);
    } else {
      const float share = (state.time - kHop) / kBounce;
      const float up = 4.0f * share * (1.0f - share);
      drop.at.y += kRebound * up;
      drop.turn = QuaternionMultiply(About(id, 0.25f * up), state.lies);
    }
  }
  shown_.clear();
  for (const auto& [id, state] : resting_) {
    if (state.time >= 0.0f) {
      shown_.push_back(state.drop);
    }
  }
  for (Flying& flight : flying_) {
    flight.time += seconds;
    const Figure* taker = Find(figures, flight.taker, false);
    if (taker == nullptr) {
      flight.time = kFlight;
      continue;
    }
    const float share = std::clamp(flight.time / kFlight, 0.0f, 1.0f);
    const float sped = share * share;
    Vector3 chest = taker->position;
    chest.y += 1.1f;
    LyingDrop& drop = flight.drop;
    drop.lies = false;
    drop.glint = -1.0f;
    drop.at = Vector3Lerp(flight.from, chest, sped);
    drop.at.y += 4.0f * kFlightArc * share * (1.0f - share);
    drop.size = std::lerp(1.0f, 0.3f, sped);
    drop.turn =
        QuaternionMultiply(About(drop.id, 1.5f * PI * sped), flight.turned);
    if (share < 1.0f) {
      shown_.push_back(drop);
    }
  }
  std::erase_if(flying_,
                [](const Flying& flight) { return flight.time >= kFlight; });
}

std::vector<LyingDrop> LyingDrops::Near(Vector3 here, int storey) const {
  std::vector<LyingDrop> near;
  for (const auto& [id, state] : resting_) {
    const LyingDrop& drop = state.drop;
    if (drop.lies && drop.yours && drop.storey == storey &&
        std::hypot(drop.rest.x - here.x, drop.rest.z - here.z) <=
            kPromptReach) {
      near.push_back(drop);
    }
  }
  return near;
}

std::optional<LyingDrop> LyingDrops::Pick(const Ray& ray, Vector3 here,
                                          float reach) const {
  std::optional<LyingDrop> picked;
  float nearest = std::numeric_limits<float>::infinity();
  for (const auto& [id, state] : resting_) {
    const Vector3 middle{state.drop.rest.x, state.drop.rest.y + 0.15f,
                         state.drop.rest.z};
    if (!state.drop.lies ||
        std::hypot(middle.x - here.x, middle.z - here.z) > reach) {
      continue;
    }
    // The nearest to the ray, since drops lie close together.
    const Vector3 to = Vector3Subtract(middle, ray.position);
    const float along = Vector3DotProduct(to, ray.direction);
    const float off =
        Vector3Length(Vector3Subtract(to, Vector3Scale(ray.direction, along)));
    if (along > 0.0f && off < kPicked && off < nearest) {
      nearest = off;
      picked = state.drop;
    }
  }
  return picked;
}

std::vector<bool> LyingDrops::TakeGathered() {
  return std::exchange(gathered_, {});
}

}  // namespace nanommo
