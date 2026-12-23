#include "common/content/rig.h"

#include <algorithm>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"

#include "common/content/text.h"

namespace nanommo {

namespace {

std::string ToTheRight(std::string name) {
  if (name.starts_with("Left")) {
    name.replace(0, 4, "Right");
  }
  return name;
}

absl::Status CheckGait(const rig::Gait& gait, std::string_view name) {
  if (gait.speed() <= 0.0f || gait.cycle_ms() == 0) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", name, " needs a speed and a cycle"));
  }
  if (gait.stance() <= 0.0f || gait.stance() >= 1.0f) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name, "'s feet are down for none of its cycle, or all of it"));
  }
  return absl::OkStatus();
}

absl::Status CheckMove(const skills::Move& move, std::string_view name,
                       const std::set<std::string>& joints) {
  uint32_t last = 0;
  for (const skills::Key& key : move.keys()) {
    if (key.at_ms() < last) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " goes back in time"));
    }
    last = key.at_ms();
  }
  for (const std::string& bone : BonesOf(move)) {
    if (!joints.contains(bone)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", name, " turns a bone ", bone, " the rig doesn't have"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckLeg(const rig::Leg& leg,
                      const std::vector<rig::Joint>& skeleton) {
  const auto parent_of = [&skeleton](const std::string& name) {
    const auto joint = std::ranges::find(skeleton, name, &rig::Joint::name);
    return joint == skeleton.end() ? std::optional<std::string>()
                                   : std::optional(joint->parent());
  };
  if (leg.hip().empty() || leg.knee().empty() || leg.ankle().empty()) {
    return absl::InvalidArgumentError(
        absl::StrCat("the leg from ", leg.hip().empty() ? "nowhere" : leg.hip(),
                     " needs a hip, a knee and an ankle"));
  }
  if (!parent_of(leg.hip())) {
    return absl::InvalidArgumentError(absl::StrCat(
        "a leg is on a joint ", leg.hip(), " the rig doesn't have"));
  }
  std::string above = leg.hip();
  for (const std::string* joint :
       {&leg.knee(), &leg.ankle(), &leg.ball(), &leg.tip()}) {
    if (joint->empty()) {
      break;
    }
    const std::optional<std::string> parent = parent_of(*joint);
    if (!parent) {
      return absl::InvalidArgumentError(absl::StrCat("the leg from ", leg.hip(),
                                                     " has a joint ", *joint,
                                                     " the rig doesn't have"));
    }
    if (*parent != above) {
      return absl::InvalidArgumentError(
          absl::StrCat("the leg from ", leg.hip(), " has the ", *joint,
                       ", which doesn't hang from the ", above));
    }
    above = *joint;
  }
  if (leg.ball().empty() && !leg.tip().empty()) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the leg from ", leg.hip(), " has the tip of its toes without a ball"));
  }
  if (leg.has_bend() && leg.bend().x() == 0.0f && leg.bend().y() == 0.0f &&
      leg.bend().z() == 0.0f) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the leg from ", leg.hip(), " bends its knee no way at all"));
  }
  return absl::OkStatus();
}

}  // namespace

absl::StatusOr<rig::Rig> ParseRig(std::string_view text) {
  rig::Rig file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  if (const absl::Status checked = CheckRig(file); !checked.ok()) {
    return checked;
  }
  return file;
}

absl::Status CheckRig(const rig::Rig& rig) {
  std::set<std::string> joints;
  for (const rig::Joint& joint : rig.joints()) {
    if (joint.name().empty()) {
      return absl::InvalidArgumentError("a joint has no name");
    }
    if (joint.parent().empty() ? !joints.empty()
                               : !joints.contains(joint.parent())) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", joint.name(), " hangs from a joint that isn't before it"));
    }
    std::vector<std::string> names = {joint.name()};
    if (joint.mirrored()) {
      names.push_back(ToTheRight(joint.name()));
    }
    for (const std::string& name : names) {
      if (!joints.insert(name).second) {
        return absl::InvalidArgumentError(
            absl::StrCat("there are two joints called ", name));
      }
    }
  }
  for (const rig::Build& build : rig.builds()) {
    for (const rig::Shift& shift : build.shifts()) {
      if (!joints.contains(shift.joint())) {
        return absl::InvalidArgumentError(absl::StrCat(
            "a build moves a joint ", shift.joint(), " the rig doesn't have"));
      }
    }
  }
  const std::vector<rig::Leg> legs = Legs(rig);
  if (legs.empty()) {
    return absl::InvalidArgumentError("the rig has no legs to walk on");
  }
  const std::vector<rig::Joint> skeleton = Skeleton(rig, -1);
  for (const rig::Leg& leg : legs) {
    if (const absl::Status checked = CheckLeg(leg, skeleton); !checked.ok()) {
      return checked;
    }
  }
  if (rig.height() < 0.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat("the rig is ", rig.height(), " m tall"));
  }
  for (const auto& [gait, name] :
       {std::pair{&rig.walk(), "walk"}, std::pair{&rig.run(), "run"}}) {
    if (const absl::Status checked = CheckGait(*gait, name); !checked.ok()) {
      return checked;
    }
    if (!gait->lands().empty() &&
        gait->lands_size() != static_cast<int>(legs.size())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " lands ", gait->lands_size(),
                       " legs, and the rig has ", legs.size()));
    }
    for (const float lands : gait->lands()) {
      if (lands < 0.0f || lands >= 1.0f) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", name, " lands a leg at ", lands,
                         " of its cycle, which is from 0 to under 1"));
      }
    }
    const std::string move = absl::StrCat(name, "'s move");
    if (const absl::Status checked = CheckMove(gait->move(), move, joints);
        !checked.ok()) {
      return checked;
    }
  }
  skills::Move standing;
  *standing.add_keys() = rig.stance();
  const skills::Move& stance = standing;
  for (const auto& [move, name] :
       {std::pair{&stance, "stance"}, std::pair{&rig.idle(), "idle"},
        std::pair{&rig.death(), "death"}}) {
    if (const absl::Status checked = CheckMove(*move, name, joints);
        !checked.ok()) {
      return checked;
    }
  }
  for (const auto& [move, name] :
       {std::pair{&rig.tread(), "tread"}, std::pair{&rig.swim(), "swim"}}) {
    if (const absl::Status checked = CheckMove(*move, name, joints);
        !checked.ok()) {
      return checked;
    }
    if (move->keys().empty()) {
      continue;
    }
    skills::Key first = *move->keys().begin();
    const skills::Key& last = *move->keys().rbegin();
    first.set_at_ms(last.at_ms());
    if (last.at_ms() == 0 ||
        first.SerializeAsString() != last.SerializeAsString()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " doesn't end as it begins"));
    }
  }
  return absl::OkStatus();
}

std::vector<rig::Joint> Skeleton(const rig::Rig& rig, int build) {
  std::vector<rig::Joint> joints;
  for (const rig::Joint& joint : rig.joints()) {
    joints.push_back(joint);
    if (!joint.mirrored()) {
      continue;
    }
    rig::Joint right = joint;
    right.set_name(ToTheRight(joint.name()));
    right.set_parent(ToTheRight(joint.parent()));
    right.mutable_at()->set_x(-joint.at().x());
    joints.push_back(right);
  }
  if (build < 0 || build >= rig.builds_size()) {
    return joints;
  }
  for (const rig::Shift& shift : rig.builds(build).shifts()) {
    // Parents come before their children, which moves the subtree in one pass.
    const std::string twin = ToTheRight(shift.joint());
    for (const bool right : {false, true}) {
      if (right && twin == shift.joint()) {
        continue;
      }
      std::set<std::string> moved = {right ? twin : shift.joint()};
      for (rig::Joint& joint : joints) {
        if (!moved.contains(joint.name()) && !moved.contains(joint.parent())) {
          continue;
        }
        moved.insert(joint.name());
        figures::Offset& at = *joint.mutable_at();
        at.set_x(at.x() + (right ? -shift.by().x() : shift.by().x()));
        at.set_y(at.y() + shift.by().y());
        at.set_z(at.z() + shift.by().z());
      }
    }
  }
  return joints;
}

std::set<std::string> JointNames(const rig::Rig& rig) {
  std::set<std::string> names;
  for (const rig::Joint& joint : Skeleton(rig, -1)) {
    names.insert(joint.name());
  }
  return names;
}

std::vector<rig::Leg> Legs(const rig::Rig& rig) {
  std::vector<rig::Leg> legs;
  for (const rig::Leg& leg : rig.legs()) {
    legs.push_back(leg);
    legs.back().set_mirrored(false);
    if (!leg.mirrored()) {
      continue;
    }
    rig::Leg right = legs.back();
    right.set_hip(ToTheRight(leg.hip()));
    right.set_knee(ToTheRight(leg.knee()));
    right.set_ankle(ToTheRight(leg.ankle()));
    if (!leg.ball().empty()) {
      right.set_ball(ToTheRight(leg.ball()));
    }
    if (!leg.tip().empty()) {
      right.set_tip(ToTheRight(leg.tip()));
    }
    legs.push_back(right);
  }
  return legs;
}

float HeightOf(const rig::Rig& rig) {
  return rig.height() > 0.0f ? rig.height() : kPersonHeight;
}

std::set<std::string> BonesOf(const skills::Move& move) {
  std::set<std::string> bones;
  for (const skills::Key& key : move.keys()) {
    for (const skills::Turn& turn : key.turns()) {
      if (!turn.bone().empty()) {
        bones.insert(turn.bone());
      }
    }
  }
  return bones;
}

}  // namespace nanommo
