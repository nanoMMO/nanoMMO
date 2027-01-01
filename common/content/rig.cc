#include "common/content/rig.h"

#include <algorithm>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"

#include "common/content/skills.h"
#include "common/content/text.h"

namespace nanommo {

namespace {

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

bool AsItBegan(const skills::Key& key) {
  return key.lift() == 0.0f && key.ahead() == 0.0f && key.aside() == 0.0f &&
         std::ranges::all_of(key.turns(), [](const skills::Turn& turn) {
           return turn.pitch() == 0.0f && turn.yaw() == 0.0f &&
                  turn.roll() == 0.0f && turn.slide().x() == 0.0f &&
                  turn.slide().y() == 0.0f && turn.slide().z() == 0.0f;
         });
}

bool AsItBegan(const skills::Place& place) {
  return place.on().empty() && place.at().x() == 0.0f &&
         place.at().y() == 0.0f && place.at().z() == 0.0f &&
         place.pitch() == 0.0f && place.yaw() == 0.0f;
}

absl::Status CheckTrack(const skills::Track& track, std::string_view name,
                        const std::set<std::string>& joints,
                        const std::set<std::string>& feet) {
  const std::string& joint = track.joint();
  const bool blade = joint == kBlade && joints.contains("RightHand");
  const bool hand = joint == "LeftHand" || joint == "RightHand" || blade;
  if (!feet.contains(joint) && !blade && !(hand && joints.contains(joint))) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", name, " has a track of the joint \"", joint,
                     "\", which is no hand and no ankle of the rig"));
  }
  if (track.places().empty()) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name, " has a track of the ", joint, " without places"));
  }
  uint32_t last = 0;
  for (const skills::Place& place : track.places()) {
    if (place.at_ms() < last) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, "'s ", joint, " goes back in time"));
    }
    last = place.at_ms();
    if (place.target() && !blade) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, "'s ", joint,
                       " goes to the target, which takes a blade"));
    }
    if (!place.on().empty() && !joints.contains(place.on())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, "'s ", joint, " goes to a joint ",
                       place.on(), " the rig doesn't have"));
    }
    if (!hand && place.on().empty() && place.at().y() < 0.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, "'s ", joint, " goes under the ground"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckMove(const skills::Move& move, std::string_view name,
                       const std::set<std::string>& joints,
                       const std::set<std::string>& feet) {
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
  std::set<std::string> tracked;
  for (const skills::Track& track : Tracks(move)) {
    if (const absl::Status checked = CheckTrack(track, name, joints, feet);
        !checked.ok()) {
      return checked;
    }
    if (!tracked.insert(track.joint()).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " has two tracks of the ", track.joint()));
    }
  }
  return absl::OkStatus();
}

std::set<std::string> FeetOf(const rig::Rig& rig) {
  std::set<std::string> feet;
  for (const rig::Leg& leg : Legs(rig)) {
    feet.insert(leg.ankle());
  }
  return feet;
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

absl::Status CheckWings(const rig::Wings& wings,
                        const std::vector<rig::Joint>& skeleton) {
  const auto wrong = [](std::string_view what) {
    return absl::InvalidArgumentError(absl::StrCat("the wings ", what));
  };
  if (wings.arm_size() != 4) {
    return wrong("need a shoulder, an elbow, a wrist and a tip");
  }
  std::set<std::string> arm;
  for (const auto* bones : {&wings.arm(), &wings.feathers()}) {
    for (const rig::Wings::Bone& bone : *bones) {
      const auto joint =
          std::ranges::find(skeleton, bone.joint(), &rig::Joint::name);
      if (joint == skeleton.end()) {
        return wrong(absl::StrCat("have a joint ", bone.joint(),
                                  " the rig doesn't have"));
      }
      if (!arm.empty() && !arm.contains(joint->parent())) {
        return wrong(absl::StrCat("have a joint ", bone.joint(),
                                  " that doesn't hang from the arm"));
      }
      if (bones == &wings.arm()) {
        arm.insert(bone.joint());
      }
    }
  }
  if (!wings.beat().empty() && wings.beat_size() < 3) {
    return wrong("need three poses for a beat");
  }
  float last = -1.0f;
  for (const rig::Wings::Pose& pose : wings.beat()) {
    if (pose.at() <= last || pose.at() < 0.0f || pose.at() >= 1.0f) {
      return wrong("have a beat that isn't in order from 0 to under 1");
    }
    last = pose.at();
  }
  return absl::OkStatus();
}

}  // namespace

std::string ToTheRight(std::string joint) {
  if (joint.starts_with("Left")) {
    joint.replace(0, 4, "Right");
  }
  return joint;
}

absl::StatusOr<rig::Rig> ParseRig(std::string_view text) {
  rig::Rig file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  const absl::Status unrolled = Unroll(*file.mutable_idles());
  if (!unrolled.ok()) {
    return unrolled;
  }
  if (const absl::Status checked = CheckRig(file); !checked.ok()) {
    return checked;
  }
  return file;
}

absl::Status Unroll(google::protobuf::RepeatedPtrField<rig::Idle>& idles) {
  for (rig::Idle& idle : idles) {
    if (!Unroll(*idle.mutable_move())) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the idle \"", idle.name(), "\" repeats more than it has"));
    }
  }
  return absl::OkStatus();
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
  const std::set<std::string> feet = FeetOf(rig);
  for (const rig::Leg& leg : legs) {
    if (const absl::Status checked = CheckLeg(leg, skeleton); !checked.ok()) {
      return checked;
    }
  }
  if (rig.has_wings()) {
    if (const absl::Status checked = CheckWings(rig.wings(), skeleton);
        !checked.ok()) {
      return checked;
    }
  }
  if (rig.height() < 0.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat("the rig is ", rig.height(), " m tall"));
  }
  std::vector<std::pair<const rig::Gait*, std::string_view>> gaits = {
      {&rig.walk(), "walk"}, {&rig.run(), "run"}};
  if (rig.has_back()) {
    gaits.emplace_back(&rig.back(), "walk backwards");
  }
  for (const auto& [gait, name] : gaits) {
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
    if (const absl::Status checked =
            CheckMove(gait->move(), move, joints, feet);
        !checked.ok()) {
      return checked;
    }
    if (const absl::Status checked = CheckMove(
            gait->armed(), absl::StrCat(name, "'s armed move"), joints, feet);
        !checked.ok()) {
      return checked;
    }
  }
  skills::Move standing;
  *standing.add_keys() = rig.stance();
  const skills::Move& stance = standing;
  for (const auto& [move, name] :
       {std::pair{&stance, "stance"}, std::pair{&rig.idle(), "idle"},
        std::pair{&rig.death(), "death"},
        std::pair{&rig.leaps().stand(), "leap from a stand"},
        std::pair{&rig.leaps().run(), "leap from a run"},
        std::pair{&rig.leaps().fall(), "fall"},
        std::pair{&rig.leaps().land(), "landing"},
        std::pair{&rig.flight().glide(), "glide"},
        std::pair{&rig.flight().sink(), "sink"},
        std::pair{&rig.dash(), "dash"}}) {
    if (const absl::Status checked = CheckMove(*move, name, joints, feet);
        !checked.ok()) {
      return checked;
    }
  }
  if (rig.has_dash() && (rig.dash().keys().size() < 2 ||
                         !AsItBegan(*rig.dash().keys().rbegin()))) {
    return absl::InvalidArgumentError(
        "the dash needs two keys or more, with a last one without turns");
  }
  for (const auto& [move, name] :
       {std::pair{&rig.tread(), "tread"}, std::pair{&rig.swim(), "swim"},
        std::pair{&rig.crawl(), "crawl"}, std::pair{&rig.dive(), "dive"},
        std::pair{&rig.flight().beat(), "beat of the wings"}}) {
    if (const absl::Status checked = CheckMove(*move, name, joints, feet);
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
  // The bodies of NPCs say who plays an idle, and the rig is everyone's.
  for (const rig::Idle& idle : rig.idles()) {
    if (idle.first() && idle.npcs().empty()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the idle \"", idle.name(),
                       "\" comes first, which takes the NPCs that play it"));
    }
  }
  return CheckIdles(rig.idles(), rig);
}

absl::Status CheckMove(const skills::Move& move, std::string_view name,
                       const rig::Rig& rig) {
  return CheckMove(move, name, JointNames(rig), FeetOf(rig));
}

absl::Status CheckIdles(
    const google::protobuf::RepeatedPtrField<rig::Idle>& idles,
    const rig::Rig& rig) {
  const std::set<std::string> joints = JointNames(rig);
  const std::set<std::string> feet = FeetOf(rig);
  std::set<std::string> names;
  std::set<std::string> stances;
  for (const rig::Idle& idle : idles) {
    if (idle.name().empty() || !names.insert(idle.name()).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("an idle has the name \"", idle.name(),
                       "\", which is empty or another's"));
    }
    if (idle.kind() == rig::Idle::STANCE) {
      stances.insert(idle.name());
    }
  }
  for (const rig::Idle& idle : idles) {
    const std::string name = absl::StrCat("idle \"", idle.name(), "\"");
    if (idle.weight() == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " has no weight"));
    }
    if (const absl::Status checked = CheckMove(idle.move(), name, joints, feet);
        !checked.ok()) {
      return checked;
    }
    if (idle.kind() != rig::Idle::STANCE && LengthOf(idle.move()) == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " has nothing to play"));
    }
    if (!idle.over().empty() &&
        (idle.kind() != rig::Idle::FIDGET || !stances.contains(idle.over()))) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " plays over \"", idle.over(),
                       "\", which takes a fidget and a stance"));
    }
    if (idle.first() && idle.kind() != rig::Idle::FIDGET) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " comes first, which takes a fidget"));
    }
    if ((idle.kind() == rig::Idle::FIDGET ||
         idle.kind() == rig::Idle::PETTED) &&
        ((!idle.move().keys().empty() &&
          !AsItBegan(*idle.move().keys().rbegin())) ||
         std::ranges::any_of(idle.move().tracks(),
                             [](const skills::Track& track) {
                               return !AsItBegan(*track.places().rbegin());
                             }))) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " doesn't end as it began"));
    }
  }
  return absl::OkStatus();
}

std::vector<skills::Track> Tracks(const skills::Move& move) {
  std::vector<skills::Track> tracks;
  for (const skills::Track& track : move.tracks()) {
    tracks.push_back(track);
    if (!track.mirrored()) {
      continue;
    }
    skills::Track& right = tracks.emplace_back(track);
    right.set_joint(ToTheRight(track.joint()));
    for (skills::Place& place : *right.mutable_places()) {
      place.set_on(ToTheRight(place.on()));
      place.set_yaw(-place.yaw());
      if (place.has_at()) {
        place.mutable_at()->set_x(-place.at().x());
      }
      if (place.has_bend()) {
        place.mutable_bend()->set_x(-place.bend().x());
      }
    }
  }
  return tracks;
}

uint32_t LengthOf(const skills::Move& move) {
  uint32_t length = move.keys().empty() ? 0 : move.keys().rbegin()->at_ms();
  for (const skills::Track& track : move.tracks()) {
    if (!track.places().empty()) {
      length = std::max(length, track.places().rbegin()->at_ms());
    }
  }
  return length;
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
