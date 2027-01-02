#include "common/content/monsters.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"

#include "common/content/checks.h"
#include "common/content/figures.h"
#include "common/content/rig.h"
#include "common/content/text.h"

namespace nanommo {

namespace {

// Requires a telegraph that is long enough to avoid.
absl::Status CheckSkill(const monsters::Kind& kind,
                        const monsters::Skill& skill) {
  const std::string name =
      absl::StrCat("the ", kind.name(), "'s ", skill.name());
  if (skill.size() <= 0.0f) {
    return absl::InvalidArgumentError(absl::StrCat(name, " has no size"));
  }
  if (skill.shape() == monsters::CONE && skill.arc() <= 0.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat(name, " is a cone without an arc"));
  }
  if (skill.range() <= 0.0f) {
    return absl::InvalidArgumentError(absl::StrCat(name, " has no range"));
  }
  if (skill.range() > skill.size()) {
    return absl::InvalidArgumentError(
        absl::StrCat(name, " starts from ", skill.range(),
                     " metres, outside its ", skill.size()));
  }
  if (std::chrono::milliseconds(skill.telegraph_ms()) < kShortestTelegraph) {
    return absl::InvalidArgumentError(
        absl::StrCat(name, " shows for ", skill.telegraph_ms(),
                     " ms, too short to step out of: it needs ",
                     kShortestTelegraph.count(), " at least"));
  }
  if (skill.cooldown_ms() < skill.telegraph_ms()) {
    return absl::InvalidArgumentError(
        absl::StrCat(name, " cools down in ", skill.cooldown_ms(),
                     " ms, before it lands, at ", skill.telegraph_ms()));
  }
  return absl::OkStatus();
}

// Phases have descending health thresholds, starting at 100%.
absl::Status CheckPhases(const monsters::Kind& kind,
                         const std::map<uint32_t, monsters::Kind>& kinds) {
  for (int i = 0; i < kind.phases_size(); ++i) {
    const monsters::Phase& phase = kind.phases(i);
    const std::string name =
        absl::StrCat("the ", kind.name(), "'s phase ", i + 1);
    if (i == 0 && phase.health() != 100) {
      return absl::InvalidArgumentError(absl::StrCat(
          name, " starts at ", phase.health(), "% of its health, not at 100%"));
    }
    if (i > 0 && phase.health() == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat(name, " starts at 0%, when it's dead"));
    }
    if (i > 0 && phase.health() >= kind.phases(i - 1).health()) {
      return absl::InvalidArgumentError(absl::StrCat(
          name, " starts at ", phase.health(), "%, which isn't below phase ", i,
          "'s ", kind.phases(i - 1).health(), "%"));
    }
    for (const uint32_t skill : phase.skills()) {
      if (std::ranges::find(kind.skills(), skill, &monsters::Skill::id) ==
          kind.skills().end()) {
        return absl::InvalidArgumentError(
            absl::StrCat(name, " uses a skill ", skill, " it doesn't have"));
      }
    }
    for (const monsters::Add& add : phase.adds()) {
      const auto called = kinds.find(add.kind());
      if (called == kinds.end()) {
        return absl::InvalidArgumentError(absl::StrCat(
            name, " calls up a kind ", add.kind(), " that isn't in the file"));
      }
      if (add.count() == 0) {
        return absl::InvalidArgumentError(
            absl::StrCat(name, " calls up no ", called->second.name(), "s"));
      }
    }
  }
  return absl::OkStatus();
}

}  // namespace

std::vector<std::string> LandsOf(const MonsterTable& table, uint32_t kind) {
  std::vector<std::string> lands;
  const auto add = [&](const auto& group) {
    if (group.kind() == kind && !std::ranges::contains(lands, group.land())) {
      lands.push_back(group.land());
    }
  };
  std::ranges::for_each(table.spawns, add);
  std::ranges::for_each(table.camps, add);
  return lands;
}

monsters::Material MaterialOf(const MonsterTable& monsters,
                              const monsters::Kind& kind) {
  if (kind.look().has_material()) {
    return kind.look().material();
  }
  const auto body = monsters.bodies.find(kind.look().body());
  return body != monsters.bodies.end() ? body->second.material()
                                       : monsters::FLESH;
}

absl::StatusOr<MonsterTable> ParseMonsters(std::string_view text) {
  monsters::Monsters file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  for (rig::Rig& rig : *file.mutable_rigs()) {
    if (const absl::Status unrolled = Unroll(*rig.mutable_idles());
        !unrolled.ok()) {
      return unrolled;
    }
  }
  for (monsters::Body& body : *file.mutable_bodies()) {
    if (const absl::Status unrolled = Unroll(*body.mutable_idles());
        !unrolled.ok()) {
      return unrolled;
    }
  }
  absl::StatusOr<std::map<uint32_t, monsters::Kind>> kinds = ById(file.kinds());
  if (!kinds.ok()) {
    return kinds.status();
  }
  for (const auto& [id, kind] : *kinds) {
    for (const monsters::Drop& drop : kind.loot()) {
      if (drop.chance() <= 0.0f || drop.chance() > 1.0f) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", kind.name(), " drops item ", drop.item(),
                         " with a chance of ", drop.chance(),
                         ", which has to be more than 0 and at most 1"));
      }
      if (drop.max() != 0 && drop.max() < drop.min()) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", kind.name(), " drops from ", drop.min(),
                         " to ", drop.max(), " of item ", drop.item()));
      }
    }
    if (kind.fight().walk_speed() < 0.0f || kind.fight().run_speed() < 0.0f) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", kind.name(), " walks at ", kind.fight().walk_speed(),
          " m/s and runs at ", kind.fight().run_speed(), " m/s"));
    }
    if (kind.fight().turn() < 0.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " turns at ", kind.fight().turn(),
                       " degrees a second"));
    }
    if (kind.peaceful() && (!kind.skills().empty() || !kind.phases().empty() ||
                            !kind.loot().empty() || kind.gold().max() > 0 ||
                            kind.experience() > 0)) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(),
                       " is peaceful, and has skills, phases or a reward"));
    }
    if (kind.gold().max() < kind.gold().min()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " drops from ", kind.gold().min(),
                       " to ", kind.gold().max(), " gold"));
    }
    if (const absl::Status ids = ById(kind.skills()).status(); !ids.ok()) {
      return ids;
    }
    if (!(kind.fight().girth() >= 0.0f) ||
        (kind.fight().girth() > 0.0f &&
         kind.fight().girth() >= kind.fight().reach())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " has a girth of ",
                       kind.fight().girth(), " m, past its reach"));
    }
    for (const monsters::Skill& skill : kind.skills()) {
      if (const absl::Status checked = CheckSkill(kind, skill); !checked.ok()) {
        return checked;
      }
    }
    if (const absl::Status checked = CheckPhases(kind, *kinds); !checked.ok()) {
      return checked;
    }
  }
  MonsterTable table{.kinds = *std::move(kinds),
                     .spawns = {file.spawns().begin(), file.spawns().end()},
                     .camps = {file.camps().begin(), file.camps().end()}};
  for (const monsters::Spawn& spawn : table.spawns) {
    const absl::Status checked = CheckSpawn(table.kinds, spawn);
    if (!checked.ok()) {
      return checked;
    }
  }
  for (const monsters::Camps& camps : table.camps) {
    const absl::Status checked = CheckSpawn(table.kinds, camps);
    if (!checked.ok()) {
      return checked;
    }
  }
  for (const rig::Rig& rig : file.rigs()) {
    if (rig.name().empty() || !table.rigs.emplace(rig.name(), rig).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("a rig has the name \"", rig.name(),
                       "\", which is empty or another's"));
    }
    if (const absl::Status checked = CheckRig(rig); !checked.ok()) {
      return absl::InvalidArgumentError(
          absl::StrCat("in the rig \"", rig.name(), "\", ", checked.message()));
    }
  }
  for (const monsters::Body& body : file.bodies()) {
    if (body.name().empty() ||
        !table.bodies.emplace(body.name(), body).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("a body has the name \"", body.name(),
                       "\", which is empty or another's"));
    }
    if (!body.rig().empty() && !table.rigs.contains(body.rig())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the body \"", body.name(), "\" is on a rig \"",
                       body.rig(), "\" that isn't in the file"));
    }
  }
  for (const auto& [id, kind] : table.kinds) {
    const std::string& body = kind.look().body();
    if (!body.empty() && !table.bodies.contains(body)) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " has a body \"", body,
                       "\" that isn't in the file"));
    }
    if (kind.look().hunch() < 0.0f || kind.look().hunch() > 60.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " has its back bent by ",
                       kind.look().hunch(), " degrees, not from 0 to 60"));
    }
  }
  return table;
}

absl::Status CheckPieces(const monsters::Body& body, const rig::Rig& rig) {
  const std::string name = absl::StrCat("the body \"", body.name(), "\"");
  if (body.pieces().empty()) {
    return body.falls_apart() ? absl::InvalidArgumentError(absl::StrCat(
                                    name, " falls apart without pieces"))
                              : absl::OkStatus();
  }
  // A blended skin has vertices weighted to several bones and can't be split.
  if (body.blend() > 0.0f) {
    return absl::InvalidArgumentError(absl::StrCat(
        name, " has one skin over its parts, which no piece comes off"));
  }
  std::map<std::string, std::string> parents;
  for (const rig::Joint& joint : Skeleton(rig, -1)) {
    parents[joint.name()] = joint.parent();
  }
  std::set<std::string> off;
  for (const monsters::Piece& piece : body.pieces()) {
    off.insert(piece.bone());
  }
  // Closest ancestor joint with a piece, or "" for parts that stay on.
  const auto comes_off_at = [&](std::string joint) {
    while (!joint.empty() && !off.contains(joint)) {
      const auto parent = parents.find(joint);
      joint = parent != parents.end() ? parent->second : "";
    }
    return joint;
  };
  const std::vector<figures::Part> parts = Unfold(body.parts());
  std::map<std::string, uint32_t> healths;
  for (const monsters::Piece& piece : body.pieces()) {
    const std::string which =
        absl::StrCat(name, "'s piece \"", piece.bone(), "\"");
    const auto parent = parents.find(piece.bone());
    if (parent == parents.end()) {
      return absl::InvalidArgumentError(
          absl::StrCat(which, " is on a joint its rig doesn't have"));
    }
    if (parent->second.empty()) {
      return absl::InvalidArgumentError(
          absl::StrCat(which, " is the joint that carries the rest"));
    }
    if (std::ranges::none_of(parts, [&](const figures::Part& part) {
          return comes_off_at(part.bone()) == piece.bone();
        })) {
      return absl::InvalidArgumentError(
          absl::StrCat(which, " takes no part of the body with it"));
    }
    if (piece.health() < 1 || piece.health() > 99) {
      return absl::InvalidArgumentError(
          absl::StrCat(which, " comes off at ", piece.health(),
                       "% of its health, which has to be from 1 to 99"));
    }
    if (!healths.emplace(piece.bone(), piece.health()).second) {
      return absl::InvalidArgumentError(
          absl::StrCat(name, " has two pieces on \"", piece.bone(), "\""));
    }
  }
  // A piece takes its child joints along, which have to come off earlier.
  for (const auto& [bone, health] : healths) {
    for (std::string above = parents.at(bone); !above.empty();
         above = parents.at(above)) {
      const auto carrier = healths.find(above);
      if (carrier != healths.end() && carrier->second >= health) {
        return absl::InvalidArgumentError(
            absl::StrCat(name, "'s piece \"", bone, "\" comes off at ", health,
                         "%, after \"", above, "\" has taken it along at ",
                         carrier->second, "%"));
      }
    }
  }
  return absl::OkStatus();
}

bool InShape(const monsters::Skill& skill, Position from, float yaw,
             Position place) {
  const float dx = place.x - from.x;
  const float dz = place.z - from.z;
  if (std::hypot(dx, dz) > skill.size()) {
    return false;
  }
  if (skill.shape() != monsters::CONE) {
    return true;
  }
  // Angle from the skill's direction, within half the arc on both sides.
  const float off = std::remainder(std::atan2(dx, dz) - yaw,
                                   2.0f * std::numbers::pi_v<float>);
  return std::abs(off) <=
         skill.arc() / 2.0f * std::numbers::pi_v<float> / 180.0f;
}

}  // namespace nanommo
