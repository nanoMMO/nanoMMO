#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <random>
#include <utility>
#include <vector>

#include "common/protocol/messages.h"
#include "server/world/field.h"
#include "server/world/monsters.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

// Meters per tick.
constexpr float kMostSpread = 0.25f;

}  // namespace

uint32_t World::Spawn(Monster monster) {
  monster.home_x = monster.x;
  monster.home_z = monster.z;
  monster.home_storey = monster.storey;
  Corrupt(monster);
  // Random rest, to desynchronize the monsters of a camp.
  monster.rest = RandomRest(scene_.rng());
  const uint32_t id = scene_.NextUnit();
  monsters_.insert_or_assign(id, std::move(monster));
  return id;
}

void World::Corrupt(Monster& monster) {
  if (monster.corrupted) {
    monster.corrupted = false;
    monster.max_health = monster.sound_health;
  }
  const corruption::Creatures& creatures =
      scene_.content().corruption.creatures();
  if (creatures.chance() > 0.0f && !monster.boss() && monster.called_by == 0 &&
      std::bernoulli_distribution(creatures.chance())(scene_.rng())) {
    monster.corrupted = true;
    monster.sound_health = monster.max_health;
    monster.max_health = Times(monster.max_health, creatures.health());
  }
  monster.health = monster.max_health;
}

void World::Act(Monster& monster, const std::vector<uint32_t>& around,
                std::chrono::nanoseconds time, uint32_t side) {
  RunDown(monster.cooldowns, time);
  const bool chilled = monster.chilled > std::chrono::nanoseconds::zero();
  monster.chilled =
      std::max(monster.chilled - time, std::chrono::nanoseconds::zero());
  if (monster.motion == Motion::kDead) {
    // Finish the fall of an airborne body.
    monster.pushed = kPushTime;
    Fly(monster, time);
    if (monster.called_by != 0) {
      return;
    }
    const std::chrono::nanoseconds before = monster.respawn;
    Revive(monster, time, scene_.rng());
    if (monster.motion != Motion::kDead) {
      Corrupt(monster);
    }
    if (monster.boss() && monster.motion != Motion::kDead) {
      Announce(monster, [](Part boss) {
        return Msg("The $0 has risen.", std::move(boss));
      });
    } else if (monster.boss() && before > kRisesSoon &&
               monster.respawn <= kRisesSoon) {
      Announce(monster, [](Part boss) {
        return Msg("The $0 rises again in $1.", std::move(boss),
                   InWords(kRisesSoon));
      });
    }
    return;
  }
  const bool pushed = Slide(monster, time);
  if (Fly(monster, time)) {
    return;
  }
  if (chilled) {
    time /= 2;
  }
  if (monster.motion == Motion::kAttack) {
    const auto before = monster.swing;
    monster.swing += time;
    if (before < monster.hit_time && monster.swing >= monster.hit_time) {
      Hit(monster);
    }
    if (monster.swing < monster.swing_time) {
      return;
    }
    monster.motion = Motion::kIdle;
  }
  // The target area was fixed at cast start, so a push doesn't move it.
  if (monster.motion == Motion::kSkill) {
    monster.cast += time;
    if (monster.cast <
        std::chrono::milliseconds(monster.casting.telegraph_ms())) {
      return;
    }
    LandSkill(monster, side);
    monster.motion = Motion::kIdle;
  }
  if (pushed) {
    monster.motion = Motion::kIdle;
    return;
  }
  Hunt(monster, scene_.players(), around, scene_.terrain(), time, scene_.rng(),
       paths_.get());
}

void World::CallAdds(uint32_t id, std::size_t phase) {
  // A copy, since spawning adds invalidates references into monsters_.
  const Monster boss = monsters_.at(id);
  if (boss.motion == Motion::kDead) {
    return;
  }
  for (const monsters::Add& add : boss.phases[phase].adds()) {
    const auto kind = scene_.content().monsters.kinds.find(add.kind());
    if (kind == scene_.content().monsters.kinds.end()) {
      continue;
    }
    for (uint32_t i = 0; i < add.count(); ++i) {
      const float angle = 2.0f * std::numbers::pi_v<float> *
                          static_cast<float>(i) /
                          static_cast<float>(add.count());
      Position at{.x = boss.x + kAddsAround * std::sin(angle),
                  .z = boss.z + kAddsAround * std::cos(angle),
                  .storey = boss.storey};
      if (!scene_.terrain().Walkable(at)) {
        at = At(boss);
      }
      Monster called = MonsterOf(kind->second, at.x, at.z, at.storey);
      called.called_by = id;
      called.sight = boss.sight;
      called.leash = boss.leash;
      Spawn(std::move(called));
    }
  }
}

void World::Announce(const Monster& boss,
                     const std::function<Sentence(Part boss)>& news) {
  const auto kind = scene_.content().monsters.kinds.find(boss.kind);
  if (kind == scene_.content().monsters.kinds.end()) {
    return;
  }
  const Sentence line = news(Of(kind->second));
  for (const auto& [id, player] : scene_.players()) {
    scene_.Tell(id, line, protocol::CHANNEL_LAND);
  }
}

void World::Spread() {
  std::vector<Monster*> hunting;
  for (auto& [id, monster] : monsters_) {
    if (monster.prey != 0 && !monster.boss() &&
        (monster.motion == Motion::kRun || monster.motion == Motion::kAttack)) {
      hunting.push_back(&monster);
    }
  }
  for (std::size_t i = 0; i < hunting.size(); ++i) {
    for (std::size_t j = i + 1; j < hunting.size(); ++j) {
      Monster& a = *hunting[i];
      Monster& b = *hunting[j];
      const float dx = b.x - a.x;
      const float dz = b.z - a.z;
      const float apart = std::hypot(dx, dz);
      const float room = (RoomOf(a) + RoomOf(b)) * 0.5f;
      if (apart >= room || a.storey != b.storey) {
        continue;
      }
      // Coincident monsters separate at an angle derived from their indices.
      const float way =
          apart > 0.001f ? std::atan2(dx, dz) : static_cast<float>(i * 7 + j);
      const float push = std::min((room - apart) * 0.5f, kMostSpread);
      Shift(a, -push * std::sin(way), -push * std::cos(way));
      Shift(b, push * std::sin(way), push * std::cos(way));
    }
  }
}

Position World::Beside(Position at) const {
  static constexpr int kRings = 12;
  static constexpr float kBetweenRings = 0.5f;
  static constexpr int kWays = 16;
  std::vector<const Monster*> near_by;
  for (const auto& [id, monster] : monsters_) {
    if (monster.motion != Motion::kDead && monster.storey == at.storey &&
        DistanceBetween(At(monster), at) <
            kRings * kBetweenRings + RoomOf(monster)) {
      near_by.push_back(&monster);
    }
  }
  const auto clear = [&](Position to) {
    return std::ranges::none_of(near_by, [to](const Monster* monster) {
      return DistanceBetween(At(*monster), to) < RoomOf(*monster);
    });
  };
  if (Terrain::Aloft(at) || clear(at)) {
    return at;
  }
  const Terrain& terrain = scene_.terrain();
  for (int ring = 1; ring <= kRings; ++ring) {
    for (int way = 0; way < kWays; ++way) {
      const float angle = 2.0f * std::numbers::pi_v<float> *
                          static_cast<float>(way) / static_cast<float>(kWays);
      const float out = static_cast<float>(ring) * kBetweenRings;
      const Position to = terrain.Clamped({.x = at.x + out * std::sin(angle),
                                           .z = at.z + out * std::cos(angle),
                                           .storey = at.storey});
      if (clear(to) && terrain.Placed(to) == to && terrain.Meets(at, to)) {
        return to;
      }
    }
  }
  return at;
}

void World::Shift(Monster& monster, float dx, float dz) {
  const auto found = scene_.players().find(monster.prey);
  if (found == scene_.players().end()) {
    return;
  }
  const Player& player = found->second;
  float x = (monster.x - player.x) + dx;
  float z = (monster.z - player.z) + dz;
  // Keep an attacking monster within its reach.
  const float away = std::hypot(x, z);
  const float most = monster.reach * kCloseIn;
  if (monster.motion == Motion::kAttack && away > most) {
    x *= most / away;
    z *= most / away;
  }
  Position at = At(monster);
  Prowl(scene_.terrain(), at, player.x + x, player.z + z,
        DeepestFor(monster, scene_.terrain()));
  MoveTo(monster, at);
  monster.yaw = std::atan2(player.x - monster.x, player.z - monster.z);
}

void World::Hit(Monster& monster) {
  const auto found = scene_.players().find(monster.prey);
  if (found == scene_.players().end()) {
    return;
  }
  Player& player = found->second;
  if (player.motion == Motion::kDead ||
      !scene_.Reaches(At(monster), At(player),
                      monster.reach + scene_.terrain().Inset(At(player)))) {
    return;
  }
  Strike(found->first, player, monster, monster.damage, monster.low);
}

void World::Strike(uint32_t id, Player& player, const Monster& monster,
                   int blow, float low) {
  if (monster.corrupted) {
    blow = Times(blow, scene_.content().corruption.creatures().damage());
  }
  if (low <= 0.0f) {
    Hit(id, player, monster.kind, blow);
    return;
  }
  blows_.push_back({.player = id,
                    .kind = monster.kind,
                    .damage = blow,
                    .low = low,
                    .at = scene_.clock()});
}

void World::Judge() {
  // The age of a snapshot is measured with a jitter below half a tick.
  static constexpr std::chrono::milliseconds kJitter{25};
  std::erase_if(blows_, [this](const Blow& blow) {
    const auto found = scene_.players().find(blow.player);
    if (found == scene_.players().end() ||
        found->second.motion == Motion::kDead) {
      return true;
    }
    Player& player = found->second;
    // Bots answer at once.
    const bool saw = player.saw + kJitter >= blow.at;
    if (!saw && scene_.clock() - blow.at < kMostRewind) {
      return false;
    }
    const Position at = At(player);
    const bool over = (saw || player.heard > blow.at) &&
                      at.height.metres() > blow.low &&
                      nanommo::InTheAir(scene_.terrain(), at, player.air);
    if (!over) {
      Hit(blow.player, player, blow.kind, blow.damage);
    }
    return true;
  });
}

void World::LandSkill(const Monster& monster, uint32_t side) {
  const Position aimed{
      .x = monster.cast_x, .z = monster.cast_z, .storey = monster.cast_storey};
  for (auto& [id, player] : scene_.players()) {
    const Position at = At(player);
    if (player.motion != Motion::kDead && Fights(side, player.faction) &&
        InShape(monster.casting, aimed, monster.yaw, at) &&
        (scene_.terrain().Meets(aimed, at) ||
         Shoots(monster.casting, monster.casting.size(), aimed, at,
                scene_.terrain()))) {
      Strike(id, player, monster, static_cast<int>(monster.casting.damage()),
             monster.casting.low());
    }
  }
}

}  // namespace nanommo
