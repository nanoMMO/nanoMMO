#include "client/figures/limbs.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// In m/s, the way it goes, up and across.
constexpr float kPush = 1.8f;
constexpr float kToss = 1.6f;
constexpr float kAside = 0.7f;
// In radians a second.
constexpr float kSpin = 5.0f;
// In m/s, the most of a monster's own motion that a piece takes along.
constexpr float kFastest = 8.0f;
// Of its monster's height. A piece this far from the middle of its monster
// goes outward as much as it goes away from the blow.
constexpr float kOutward = 0.15f;

// From -1 to 1.
float Roll(uint32_t seed, int die) {
  return static_cast<float>(Hash(seed, die, 0) & 0xffffU) / 32767.5f - 1.0f;
}

}  // namespace

void Limbs::set_land(const Terrain& terrain) {
  monsters_.clear();
  physics_.set_land(terrain);
}

void Limbs::Learn(uint32_t kind, const std::vector<Part>& parts,
                  bool falls_apart) {
  Kind learned{.falls_apart = falls_apart};
  for (const Part& part : parts) {
    const std::optional<int> shape = physics_.Shape(part.corners);
    if (!shape) {
      continue;
    }
    float reach = 0.0f;
    for (const Vector3& corner : part.corners) {
      reach = std::max(reach, Vector3Length(corner));
    }
    learned.parts.push_back({.bone = part.bone,
                             .health = part.health,
                             .color = part.color,
                             .shape = *shape,
                             .reach = reach});
  }
  if (!learned.parts.empty()) {
    kinds_[kind] = std::move(learned);
  }
}

void Limbs::Forget() {
  monsters_.clear();
  kinds_.clear();
  physics_.Forget();
}

void Limbs::Release(Monster& monster) {
  for (const Lost& lost : monster.lost) {
    if (lost.body) {
      physics_.Remove(*lost.body);
    }
  }
  monster.lost.clear();
}

void Limbs::Drop(const Figure& figure, const Shaped& part, Vector3 velocity,
                 const Placer& placed, Lost& lost) {
  if (physics_.bodies() >= kMany) {
    Lost* oldest = nullptr;
    for (auto& [id, monster] : monsters_) {
      for (Lost& other : monster.lost) {
        if (other.body && other.age < kLies &&
            (oldest == nullptr || other.dropped < oldest->dropped)) {
          oldest = &other;
        }
      }
    }
    if (oldest != nullptr) {
      oldest->age = kLies;
    }
  }
  // A blow leans the monster the way it went, and one from somebody out of
  // sight is taken to come from where the monster faces.
  const float away = figure.lean > 0.0f ? figure.lean_yaw : figure.yaw + PI;
  const Vector3 back{std::sin(away), 0.0f, std::cos(away)};
  const uint32_t seed =
      Hash(figure.id, part.bone, static_cast<int32_t>(drops_ & 0xffffU));
  lost.where = placed(figure, part.bone);
  lost.dropped = ++drops_;
  // One in front of its monster would go through it, and goes to its own side.
  Vector3 out{lost.where.at.x - figure.position.x, 0.0f,
              lost.where.at.z - figure.position.z};
  const float off = Vector3Length(out);
  if (off > 0.0f) {
    const float clear = kOutward * std::max(figure.height, 0.1f);
    out = out * (std::min(off / clear, 1.0f) / off);
  }
  Vector3 way = back + out;
  if (Vector3Length(way) < 0.5f) {
    const Vector3 aside{back.z, 0.0f, -back.x};
    const float side = Vector3DotProduct(out, aside);
    way = aside *
          std::copysign(1.0f, std::abs(side) > 0.05f ? side : Roll(seed, 7));
  }
  way = Vector3Normalize(way);
  const Vector3 across{way.z, 0.0f, -way.x};
  lost.body = physics_.Drop(
      {.shape = part.shape,
       .from = lost.where,
       .velocity = velocity + way * (kPush * (1.0f + 0.3f * Roll(seed, 1))) +
                   across * (kAside * Roll(seed, 2)) +
                   Vector3{0.0f, kToss * (1.0f + 0.3f * Roll(seed, 3)), 0.0f},
       .spin = {kSpin * Roll(seed, 4), kSpin * Roll(seed, 5),
                kSpin * Roll(seed, 6)}});
}

void Limbs::Update(std::vector<Figure>& figures, const Placer& placed,
                   float seconds) {
  crumbled_.clear();
  if (kinds_.empty()) {
    return;
  }
  ++updates_;
  physics_.Update(seconds);
  for (Figure& figure : figures) {
    const auto kind = figure.monster ? kinds_.find(figure.kind) : kinds_.end();
    if (kind == kinds_.end()) {
      continue;
    }
    figure.loose.clear();
    const auto [found, came] = monsters_.try_emplace(
        figure.id, Monster{.kind = figure.kind, .at = figure.position});
    Monster& monster = found->second;
    bool fresh = came;
    if (monster.kind != figure.kind) {
      Release(monster);
      monster.kind = figure.kind;
      fresh = true;
    }
    monster.seen = updates_;
    Vector3 velocity{0.0f, 0.0f, 0.0f};
    if (!fresh && seconds > 0.0f) {
      velocity = {(figure.position.x - monster.at.x) / seconds, 0.0f,
                  (figure.position.z - monster.at.z) / seconds};
      velocity = Vector3ClampValue(velocity, 0.0f, kFastest);
    }
    monster.at = figure.position;
    const std::vector<Shaped>& parts = kind->second.parts;
    const int64_t health = figure.health;
    const int64_t most = figure.max_health;
    // One back at full health is a fresh one, with all its pieces.
    const bool whole = most <= 0 || health >= most;
    const bool dead = figure.to == protocol::MOTION_DEAD || health <= 0;
    if (whole) {
      std::erase_if(monster.lost, [](const Lost& lost) { return !lost.body; });
    }
    for (int i = 0; i < std::ssize(parts); ++i) {
      const Shaped& part = parts[i];
      if (whole || health * 100 > part.health * most ||
          (dead && !kind->second.falls_apart) ||
          std::ranges::find(monster.lost, i, &Lost::part) !=
              monster.lost.end()) {
        continue;
      }
      Lost lost{.part = i};
      // One hurt before it came into sight lost its pieces there.
      if (!fresh && figure.dissolve < 1.0f) {
        Drop(figure, part, velocity, placed, lost);
      }
      monster.lost.push_back(lost);
    }
    for (Lost& lost : monster.lost) {
      const Shaped& part = parts[lost.part];
      if (lost.body) {
        if (const std::optional<Placing> where = physics_.At(*lost.body)) {
          lost.where = *where;
        } else {
          lost.body.reset();
        }
      }
      float dissolve = 1.0f;
      if (lost.body) {
        lost.age =
            whole ? std::max(lost.age + seconds, kLies) : lost.age + seconds;
        dissolve = std::max(
            std::clamp((lost.age - kLies) / Animator::kCrumble, 0.0f, 1.0f),
            figure.dissolve);
        if (dissolve > 0.0f && !lost.crumbling) {
          lost.crumbling = true;
          crumbled_.push_back({.at = lost.where.at,
                               .reach = part.reach,
                               .color = ColorTint(part.color, figure.color)});
        }
        if (dissolve >= 1.0f) {
          physics_.Remove(*lost.body);
          lost.body.reset();
        }
      }
      figure.loose.push_back({.bone = part.bone,
                              .where = lost.where,
                              .dissolve = dissolve,
                              .regrown = whole});
    }
  }
  std::erase_if(monsters_, [this](auto& entry) {
    if (entry.second.seen == updates_) {
      return false;
    }
    Release(entry.second);
    return true;
  });
}

std::vector<Limbs::Part> LimbsOf(const monsters::Body& body,
                                 const Characters& looks) {
  std::vector<Limbs::Part> parts;
  for (const monsters::Piece& piece : body.pieces()) {
    const int bone = looks.BoneOf(piece.bone());
    if (bone >= 0) {
      parts.push_back({.bone = bone,
                       .health = piece.health(),
                       .corners = looks.CornersOf(bone),
                       .color = looks.ShadeOf(bone)});
    }
  }
  return parts;
}

}  // namespace nanommo
