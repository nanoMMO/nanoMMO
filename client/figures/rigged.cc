#include "client/figures/rigged.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/solids.h"
#include "common/content/rig.h"
#include "common/content/skills.h"

namespace nanommo {

namespace {

// Meters from the wrist to the middle of the left fist.
constexpr Vector3 kFist = {0.052f, -0.009f, 0.0f};

// Share of the way ahead at which the body has arrived.
constexpr float kArrives = 0.9f;

// Share of the length of a leg that the body moves over planted feet.
constexpr float kRocks = 0.25f;

// Share of the way of the body that the feet step.
constexpr float kSteps = 0.85f;

// Delay of the second group of feet, as a share of the way of the body.
constexpr float kFollows = 0.25f;

// Height of a step as a share of the length of the leg.
constexpr float kStepArc = 0.16f;

// Height of a step as a multiple of the length, for a foot that a blend moves.
constexpr float kBlendArc = 1.2f;

// Meters over the ground up to which a foot carries weight.
constexpr float kCarries = 0.05f;

// Share of the way to a target that the body and the feet make up, before the
// arm does the rest.
constexpr float kLunges = 0.85f;

// Meters that a body goes further to a target, back, ahead and aside.
constexpr float kLeastLunge = -0.35f;
constexpr float kMostLunge = 0.5f;
constexpr float kLungesAside = 0.25f;

// Meters ahead of the start that a foot gets in a turn on the spot.
constexpr float kPivots = 0.1f;

// Shares of the length of an arm between which it strikes.
constexpr float kFolded = 0.4f;
constexpr float kStretched = 0.98f;

// Radius of an arm in meters, for how far thicker arms stay from the body.
constexpr float kArm = 0.055f;

std::string OtherSide(std::string name) {
  if (name.starts_with("Left")) {
    name.replace(0, 4, "Right");
  } else if (name.starts_with("Right")) {
    name.replace(0, 5, "Left");
  }
  return name;
}

struct Sample {
  Vector3 at{0.0f, 0.0f, 0.0f};
  float pitch = 0.0f;
  float yaw = 0.0f;
  float loose = 0.0f;
  /// Share of it that a bone carries.
  float carried = 0.0f;
  /// Radians that the elbow turns about the arm.
  float turned = 0.0f;
};

// Radians about `axis` from `from` to the part of `to` beside the axis.
float Between(Vector3 from, Vector3 to, Vector3 axis) {
  return std::atan2(Vector3DotProduct(Vector3CrossProduct(from, to), axis),
                    Vector3DotProduct(from, to));
}

// The two of `keys` around `ms`, and how far the second one is reached. The
// first is nullptr before the first key.
template <typename Key>
struct Span {
  const Key* from = nullptr;
  const Key* to = nullptr;
  float t = 1.0f;
};

template <typename Key>
Span<Key> Around(const std::vector<Key>& keys, float ms) {
  Span<Key> span;
  for (const Key& key : keys) {
    span.to = &key;
    if (ms < key.ms) {
      const float start = span.from != nullptr ? span.from->ms : 0.0f;
      span.t = key.ms > start ? Eased(key.ease, (ms - start) / (key.ms - start))
                              : 1.0f;
      return span;
    }
    span.from = &key;
  }
  span.from = span.to;
  return span;
}

}  // namespace

Rigging::Rigging(const rig::Rig& rig, const std::optional<rig::Build>& build,
                 const Model& model)
    : joints_(FindJoints(model)),
      hinges_(FindHinges(rig, model)),
      legs_(FindLegs(rig, model)) {
  const int count = static_cast<int>(model.skeleton.boneCount);
  for (int bone = 0; bone < count; ++bone) {
    names_.emplace_back(model.skeleton.bones[bone].name);
    bind_.push_back(model.skeleton.bindPose[bone].translation);
  }
  unshifted_ = bind_;
  for (const rig::Joint& joint : Skeleton(rig, -1)) {
    if (const auto name = std::ranges::find(names_, joint.name());
        name != names_.end()) {
      unshifted_[name - names_.begin()] = {joint.at().x(), joint.at().y(),
                                           joint.at().z()};
    }
  }
  const rig::Build shape = build.value_or(rig::Build());
  const auto given = [](float value, float otherwise) {
    return value > 0.0f ? value : otherwise;
  };
  const float girth = given(shape.girth(), 1.0f);
  const float belly = given(shape.belly(), girth);
  padding_ = kArm * (given(shape.limbs(), 1.0f) - 1.0f);
  for (const std::string& name : names_) {
    const auto other = std::ranges::find(names_, OtherSide(name));
    mirror_.push_back(static_cast<int>(
        (other != names_.end() ? other : std::ranges::find(names_, name)) -
        names_.begin()));
    const bool round = name == "Hips" || name == "Spine";
    const float by = round ? belly : name.starts_with("Spine") ? girth : 1.0f;
    girths_.push_back({by, by > 1.0f && round ? by * std::sqrt(by) : by});
  }
  arms_[0] = {joints_[skills::RIGHT_ARM], joints_[skills::RIGHT_FOREARM],
              joints_[skills::RIGHT_HAND]};
  arms_[1] = {joints_[skills::LEFT_ARM], joints_[skills::LEFT_FOREARM],
              BoneNamed(model, "LeftHand")};
  if (arms_[0].upper >= 0 && arms_[0].lower >= 0 && arms_[0].hand >= 0) {
    arm_ = Vector3Distance(bind_[arms_[0].upper], bind_[arms_[0].lower]) +
           Vector3Distance(bind_[arms_[0].lower], bind_[arms_[0].hand]);
  }
}

RiggedMove Rigging::Of(const skills::Move& move, bool mirrored) const {
  const auto bone_of = [&](const std::string& name) {
    const auto found = std::ranges::find(names_, name);
    if (found == names_.end()) {
      return -1;
    }
    const int bone = static_cast<int>(found - names_.begin());
    return mirrored ? mirror_[bone] : bone;
  };
  const auto turned = [&](const skills::Turn& turn) {
    return bone_of(turn.bone().empty() ? kJointBones[turn.joint()]
                                       : turn.bone());
  };
  const float side = mirrored ? -1.0f : 1.0f;
  RiggedMove rigged;
  rigged.ms = static_cast<float>(LengthOf(move));
  std::set<int> bones;
  for (const skills::Key& key : move.keys()) {
    for (const skills::Turn& turn : key.turns()) {
      if (const int bone = turned(turn); bone >= 0) {
        bones.insert(bone);
      }
    }
  }
  rigged.bones.assign(bones.begin(), bones.end());
  for (const skills::Key& key : move.keys()) {
    RiggedMove::Key& to = rigged.keys.emplace_back(RiggedMove::Key{
        .ms = static_cast<float>(key.at_ms()),
        .ease = key.ease(),
        .angles = std::vector<Vector3>(rigged.bones.size()),
        .slides = std::vector<Vector3>(rigged.bones.size()),
        .shift = {side * key.aside(), key.lift(), key.ahead()}});
    rigged.ahead = std::max(rigged.ahead, key.ahead());
    for (const skills::Turn& turn : key.turns()) {
      const auto at = std::ranges::find(rigged.bones, turned(turn));
      if (at != rigged.bones.end()) {
        const auto bone = at - rigged.bones.begin();
        to.angles[bone] = Vector3Scale(
            {turn.pitch(), side * turn.yaw(), side * turn.roll()}, DEG2RAD);
        to.slides[bone] = {side * turn.slide().x(), turn.slide().y(),
                           turn.slide().z()};
      }
    }
  }
  for (const skills::Track& track : Tracks(move)) {
    if (track.joint() == kBlade) {
      for (const skills::Place& place : track.places()) {
        rigged.blade.push_back(
            {.ms = static_cast<float>(place.at_ms()),
             .ease = place.ease(),
             .at = {side * place.at().x(), place.at().y(), place.at().z()},
             .target = place.target()});
      }
      continue;
    }
    const int end = bone_of(track.joint());
    RiggedMove::Path path;
    const auto leg = std::ranges::find(legs_, end, &LegBones::ankle);
    const auto arm = std::ranges::find(arms_, end, &ArmBones::hand);
    if (end >= 0 && leg != legs_.end()) {
      path.limb = static_cast<int>(leg - legs_.begin());
      path.foot = true;
      rigged.plants = true;
    } else if (end >= 0 && arm != arms_.end()) {
      path.limb = static_cast<int>(arm - arms_.begin());
    } else {
      continue;
    }
    for (const skills::Place& place : track.places()) {
      RiggedMove::Spot& spot = path.spots.emplace_back(RiggedMove::Spot{
          .ms = static_cast<float>(place.at_ms()),
          .ease = place.ease(),
          .on = place.on().empty() ? -1 : bone_of(place.on()),
          .at = {side * place.at().x(), place.at().y(), place.at().z()},
          .pitch = place.pitch() * DEG2RAD,
          .yaw = side * place.yaw() * DEG2RAD,
          .arc = place.arc(),
          .loose = place.loose() ? 1.0f : 0.0f});
      if (place.has_bend()) {
        spot.bend = Vector3Normalize(
            {side * place.bend().x(), place.bend().y(), place.bend().z()});
      }
      if (spot.on < 0) {
        continue;
      }
      // From the joint.
      const Vector3 joint = unshifted_[spot.on];
      const Girth& girth = girths_[spot.on];
      const Vector3 out{(spot.at.x - joint.x) * girth.across, 0.0f,
                        (spot.at.z - joint.z) * girth.deep};
      const float far = std::hypot(out.x, out.z);
      const float further =
          path.foot || far <= 0.0f ? 1.0f : (far + padding_) / far;
      spot.at = {out.x * further, spot.at.y - joint.y, out.z * further};
    }
    rigged.paths.push_back(std::move(path));
  }
  return rigged;
}

RiggedMove Rigging::Stepping(const skills::Move& move, bool mirrored) const {
  RiggedMove rigged = Of(move, mirrored);
  const float ahead = rigged.ahead;
  // Milliseconds. The body leaves, arrives, leaves again and is back.
  std::array<float, 4> at{};
  for (std::size_t i = 0; i < rigged.keys.size(); ++i) {
    const RiggedMove::Key& key = rigged.keys[i];
    if (key.shift.z < kArrives * ahead) {
      continue;
    }
    if (at[1] == 0.0f) {
      at[0] = i > 0 ? rigged.keys[i - 1].ms : 0.0f;
      at[1] = key.ms;
    }
    at[2] = key.ms;
    at[3] = i + 1 < rigged.keys.size() ? rigged.keys[i + 1].ms : key.ms;
  }
  for (std::size_t i = 0; i < legs_.size(); ++i) {
    const LegBones& leg = legs_[i];
    const bool tracked =
        std::ranges::any_of(rigged.paths, [&](const RiggedMove::Path& path) {
          return path.foot && path.limb == static_cast<int>(i);
        });
    if (tracked || leg.hip < 0 || leg.ankle < 0) {
      continue;
    }
    rigged.plants = true;
    RiggedMove::Path path{.limb = static_cast<int>(i), .foot = true};
    const bool turned = std::ranges::any_of(rigged.bones, [&](int bone) {
      return bone == leg.hip || bone == leg.knee || bone == leg.ankle;
    });
    if (turned) {
      path.spots = {{.loose = 1.0f}};
      rigged.paths.push_back(std::move(path));
      continue;
    }
    // Shorter surges rock the body over the feet.
    const float length = bind_[leg.hip].y;
    if (ahead <= kRocks * length) {
      continue;
    }
    // Pairs of legs alternate, as in a trot.
    const float late = static_cast<float>((i / 2 + i) % 2);
    const float back = at[3] - at[2];
    const float lands = at[1] + kFollows * late * back;
    const float leaves = std::max(lands, at[2]) + kFollows * back;
    const float lift = kStepArc * length;
    path.spots = {
        {.ms = at[0] + kFollows * late * (at[1] - at[0])},
        {.ms = lands, .at = {0.0f, 0.0f, kSteps * ahead}, .arc = lift},
        {.ms = leaves, .at = {0.0f, 0.0f, kSteps * ahead}},
        {.ms = std::max(at[3] - kFollows * (1.0f - late) * back,
                        leaves + kFollows * back),
         .arc = lift}};
    rigged.paths.push_back(std::move(path));
  }
  return rigged;
}

void Rigging::Measure(RiggedMove& move, Vector3 tip, Model& model) const {
  const auto lands =
      std::ranges::find_if(move.blade, &RiggedMove::Spot::target);
  if (lands == move.blade.end()) {
    return;
  }
  const std::vector<RiggedMove::Spot> blade = std::exchange(move.blade, {});
  Pose({{{.move = &move, .ms = lands->ms}}}, Bend(), model);
  const Transform& hand = model.currentPose[arms_[0].hand];
  move.strikes = Vector3Add(hand.translation,
                            Vector3RotateByQuaternion(tip, hand.rotation));
  move.blade = blade;
}

// One call of Rigging::Pose(), step by step. The order is as in the diagram
// in the header, as the later steps read the pose of the earlier ones.
class Rigging::Posing {
 public:
  Posing(const Rigging& rig, std::span<const PlayedMove> moves,
         const Mark* mark, Model& model)
      : rig_(rig),
        moves_(moves),
        mark_(mark),
        model_(model),
        pose_(model.currentPose),
        bind_(model.skeleton.bindPose) {}

  void TurnBones(const Bend& sway);
  void PlantFeet();
  void SwingBlade();
  void ReachWithHands();

 private:
  // The arm as it is, for a hand on the way.
  struct Hanging {
    Vector3 shoulder{};
    // Direction from the shoulder to the fist.
    Vector3 straight{};
    // Direction of the elbow from the line between them.
    Vector3 elbow{};
  };

  static const RiggedMove::Spot* TargetOf(const RiggedMove& move);
  Vector3 Further(const RiggedMove& move, float ahead) const;
  std::optional<Vector3> ElbowOf(const RiggedMove::Spot* spot) const;
  Sample At(const RiggedMove::Path& path, const RiggedMove& move,
            const Sample& base, const RiggedMove::Spot* spot) const;
  Sample Sampled(const RiggedMove::Path& path, const PlayedMove& played,
                 const Sample& base, const Hanging* arm = nullptr) const;
  Sample FootOf(std::size_t leg) const;
  float SinkFor(const LegBones& leg, const Sample& foot, Vector3 ankle) const;
  void PlaceLeg(std::size_t i, const Sample& foot, const Step& step);
  void ReachFor(const PlayedMove& played, const RiggedMove::Path& path);

  const Rigging& rig_;
  std::span<const PlayedMove> moves_;
  const Mark* mark_;
  Model& model_;
  Transform* pose_;
  const Transform* bind_;
  // Largest share of a move that plants the feet.
  float planted_ = 0.0f;
  // Ankles before the moves turned the bones, or empty if none plants the feet.
  std::vector<Transform> feet_;
};

// Where the blade lands, or nullptr for a move without a target.
const RiggedMove::Spot* Rigging::Posing::TargetOf(const RiggedMove& move) {
  const auto lands =
      std::ranges::find_if(move.blade, &RiggedMove::Spot::target);
  return lands != move.blade.end() ? &*lands : nullptr;
}

// Meters further than the move goes, for a point of it `ahead` of the start.
Vector3 Rigging::Posing::Further(const RiggedMove& move, float ahead) const {
  const RiggedMove::Spot* lands = TargetOf(move);
  if (mark_ == nullptr || !mark_->at || ahead <= 0.0f || lands == nullptr) {
    return {0.0f, 0.0f, 0.0f};
  }
  const Vector3 way = Vector3Scale(
      Vector3Subtract(
          Vector3Add(*mark_->at, Vector3Scale(lands->at, mark_->metre)),
          move.strikes),
      kLunges * std::min(ahead / std::max(move.ahead, 0.01f), 1.0f));
  return {std::clamp(way.x, -kLungesAside, kLungesAside), 0.0f,
          std::clamp(way.z, kLeastLunge, kMostLunge)};
}

void Rigging::Posing::TurnBones(const Bend& sway) {
  constexpr Vector3 kNone{0.0f, 0.0f, 0.0f};
  std::array<Quaternion, kMostBones> turns;
  std::fill_n(turns.begin(), rig_.names_.size(), QuaternionIdentity());
  for (std::size_t joint = 0; joint < rig_.joints_.size(); ++joint) {
    if (rig_.joints_[joint] >= 0) {
      turns[rig_.joints_[joint]] = sway.turns[joint];
    }
  }
  std::array<Vector3, kMostBones> slides{};
  Vector3 shift = sway.shift;
  for (const PlayedMove& played : moves_) {
    const RiggedMove& move = *played.move;
    planted_ = std::max(planted_, move.plants ? played.share : 0.0f);
    if (move.keys.empty()) {
      continue;
    }
    const auto [from, to, t] = Around(move.keys, played.ms);
    for (std::size_t i = 0; i < move.bones.size(); ++i) {
      const Vector3 angle =
          Vector3Scale(Vector3Lerp(from != nullptr ? from->angles[i] : kNone,
                                   to->angles[i], t),
                       played.share);
      Vector3& slide = slides[move.bones[i]];
      slide = Vector3Add(
          slide,
          Vector3Scale(Vector3Lerp(from != nullptr ? from->slides[i] : kNone,
                                   to->slides[i], t),
                       played.share));
      Quaternion& turn = turns[move.bones[i]];
      turn = QuaternionMultiply(turn,
                                QuaternionFromEuler(angle.x, angle.y, angle.z));
    }
    const auto shifted = [&](const RiggedMove::Key* key) {
      return key != nullptr
                 ? Vector3Add(key->shift, Further(move, key->shift.z))
                 : kNone;
    };
    shift = Vector3Add(
        shift,
        Vector3Scale(Vector3Lerp(shifted(from), shifted(to), t), played.share));
  }
  if (planted_ > 0.0f) {
    for (const LegBones& leg : rig_.legs_) {
      feet_.push_back(pose_[leg.ankle]);
    }
  }
  slides[0] = Vector3Add(slides[0], shift);
  Turn(turns, slides, model_.skeleton, pose_, rig_.hinges_);
}

std::optional<Vector3> Rigging::Posing::ElbowOf(
    const RiggedMove::Spot* spot) const {
  if (spot == nullptr || !spot->bend) {
    return std::nullopt;
  }
  const int chest = rig_.joints_[skills::CHEST];
  return chest >= 0
             ? Vector3RotateByQuaternion(*spot->bend, pose_[chest].rotation)
             : *spot->bend;
}

// `base` is where the hand or the foot is without the move.
Sample Rigging::Posing::At(const RiggedMove::Path& path, const RiggedMove& move,
                           const Sample& base,
                           const RiggedMove::Spot* spot) const {
  if (spot == nullptr) {
    return base;
  }
  Sample sample{.at = base.at,
                .pitch = base.pitch + spot->pitch,
                .yaw = base.yaw + spot->yaw,
                .loose = spot->loose,
                .carried = spot->on >= 0 ? 1.0f : 0.0f};
  if (spot->on >= 0) {
    const Transform& bone = pose_[spot->on];
    sample.at = Vector3Add(bone.translation,
                           Vector3RotateByQuaternion(spot->at, bone.rotation));
    return sample;
  }
  sample.at = Vector3Add(base.at, spot->at);
  if (path.foot && spot->at.z > kPivots) {
    sample.at = Vector3Add(sample.at, Further(move, spot->at.z));
  }
  return sample;
}

// Without an arm for a foot.
Sample Rigging::Posing::Sampled(const RiggedMove::Path& path,
                                const PlayedMove& played, const Sample& base,
                                const Hanging* arm) const {
  const auto [from, to, t] = Around(path.spots, played.ms);
  const Sample a = At(path, *played.move, base, from);
  const Sample b = At(path, *played.move, base, to);
  const float share = played.share;
  Vector3 way = Vector3Lerp(a.at, b.at, t);
  way.y += 4.0f * to->arc * t * (1.0f - t);
  if (path.foot && share < 1.0f) {
    // Steps to where the feet stand without the move.
    way.y += kBlendArc * std::hypot(way.x - base.at.x, way.z - base.at.z) *
             (1.0f - share);
  }
  way = Vector3Lerp(base.at, way, share);
  float turned = 0.0f;
  if (arm != nullptr) {
    const Vector3 axis = Vector3Normalize(Vector3Subtract(way, arm->shoulder));
    const Vector3 hangs = Vector3RotateByQuaternion(
        arm->elbow, QuaternionFromVector3ToVector3(arm->straight, axis));
    const std::optional<Vector3> first = ElbowOf(from);
    const std::optional<Vector3> second = ElbowOf(to);
    const float starts = first ? Between(hangs, *first, axis) : 0.0f;
    const float ends = second ? Between(hangs, *second, axis) : 0.0f;
    turned =
        share * (starts + t * (first && second ? Wrap(ends - starts, -PI, PI)
                                               : ends - starts));
  }
  return {.at = way,
          .pitch = Lerp(base.pitch, Lerp(a.pitch, b.pitch, t), share),
          .yaw = Lerp(base.yaw, Lerp(a.yaw, b.yaw, t), share),
          .loose = Lerp(base.loose, Lerp(a.loose, b.loose, t), share),
          .carried = Lerp(base.carried, Lerp(a.carried, b.carried, t), share),
          .turned = turned};
}

void Rigging::Posing::PlantFeet() {
  std::vector<Sample> stands(feet_.size());
  std::vector<Step> steps(feet_.size());
  float sinks = 0.0f;
  for (std::size_t i = 0; i < feet_.size(); ++i) {
    const LegBones& leg = rig_.legs_[i];
    stands[i] = FootOf(i);
    steps[i] =
        PlaceFoot(leg, bind_, stands[i].at, stands[i].pitch, stands[i].yaw);
    // Relative to the standing foot, since the clip may have it elsewhere.
    steps[i].ankle = Vector3Add(
        feet_[i].translation,
        Vector3Subtract(steps[i].ankle, bind_[leg.ankle].translation));
    sinks = std::max(sinks, SinkFor(leg, stands[i], steps[i].ankle));
  }
  if (sinks > 0.0f) {
    for (std::size_t bone = 0; bone < rig_.names_.size(); ++bone) {
      pose_[bone].translation.y -= sinks;
    }
  }
  for (std::size_t i = 0; i < feet_.size(); ++i) {
    steps[i].ankle.y -= stands[i].carried * sinks;
    PlaceLeg(i, stands[i], steps[i]);
  }
}

// The point under the ankle, for a pitched foot to turn on the ground.
Sample Rigging::Posing::FootOf(std::size_t leg) const {
  const Vector3 rests = bind_[rig_.legs_[leg].ankle].translation;
  Sample foot{.at = {rests.x, 0.0f, rests.z}};
  for (const PlayedMove& played : moves_) {
    for (const RiggedMove::Path& path : played.move->paths) {
      if (path.foot && path.limb == static_cast<int>(leg)) {
        foot = Sampled(path, played, foot);
      }
    }
  }
  return foot;
}

// Meters that the body comes down for a leg that carries it to reach the
// ground.
float Rigging::Posing::SinkFor(const LegBones& leg, const Sample& foot,
                               Vector3 ankle) const {
  const Vector3 hip = pose_[leg.hip].translation;
  const float reach = ReachOf(leg, bind_);
  const float across = std::hypot(ankle.x - hip.x, ankle.z - hip.z);
  const float down = std::sqrt(std::max(reach * reach - across * across, 0.0f));
  const float carries = planted_ * (1.0f - foot.loose) * (1.0f - foot.carried) *
                        std::clamp(1.0f - foot.at.y / kCarries, 0.0f, 1.0f);
  return carries * (hip.y - ankle.y - down);
}

// A loose foot follows the leg, by how loose it is.
void Rigging::Posing::PlaceLeg(std::size_t i, const Sample& foot,
                               const Step& step) {
  const LegBones& leg = rig_.legs_[i];
  const float held = planted_ * (1.0f - foot.loose);
  if (held <= 0.0f) {
    return;
  }
  const Quaternion turned =
      QuaternionMultiply(FootTurn(leg, foot.pitch, foot.yaw),
                         QuaternionInvert(FootTurn(leg, 0.0f, 0.0f)));
  const std::array<int, 5> bones = {leg.hip, leg.knee, leg.ankle, leg.ball,
                                    leg.tip};
  std::array<Transform, 5> hangs;
  for (std::size_t bone = 0; bone < bones.size(); ++bone) {
    hangs[bone] = bones[bone] >= 0 ? pose_[bones[bone]] : Transform{};
  }
  ReachFoot(leg, bind_, step, QuaternionMultiply(turned, feet_[i].rotation),
            pose_);
  for (std::size_t bone = 0; held < 1.0f && bone < bones.size(); ++bone) {
    if (bones[bone] < 0) {
      continue;
    }
    Transform& reached = pose_[bones[bone]];
    reached.translation =
        Vector3Lerp(hangs[bone].translation, reached.translation, held);
    reached.rotation =
        QuaternionSlerp(hangs[bone].rotation, reached.rotation, held);
  }
}

void Rigging::Posing::SwingBlade() {
  for (const PlayedMove& played : moves_) {
    if (mark_ != nullptr && !played.move->blade.empty()) {
      rig_.Strike(played, *mark_, model_);
    }
  }
}

void Rigging::Posing::ReachWithHands() {
  for (std::size_t i = 0; i < rig_.arms_.size(); ++i) {
    for (const PlayedMove& played : moves_) {
      for (const RiggedMove::Path& path : played.move->paths) {
        if (!path.foot && path.limb == static_cast<int>(i)) {
          ReachFor(played, path);
        }
      }
    }
  }
}

void Rigging::Posing::ReachFor(const PlayedMove& played,
                               const RiggedMove::Path& path) {
  const ArmBones& arm = rig_.arms_.at(path.limb);
  const float side = path.limb == 0 ? -1.0f : 1.0f;
  const Vector3 fist =
      Vector3Add(pose_[arm.hand].translation,
                 Vector3RotateByQuaternion({side * kFist.x, kFist.y, kFist.z},
                                           pose_[arm.hand].rotation));
  const Vector3 shoulder = pose_[arm.upper].translation;
  const Vector3 axis = Vector3Normalize(Vector3Subtract(fist, shoulder));
  const Vector3 upper = Vector3Subtract(pose_[arm.lower].translation, shoulder);
  const Vector3 elbow = Vector3Normalize(Vector3Subtract(
      upper, Vector3Scale(axis, Vector3DotProduct(upper, axis))));
  const Hanging hangs{.shoulder = shoulder, .straight = axis, .elbow = elbow};
  const Sample hand = Sampled(path, played, {.at = fist}, &hangs);
  const Vector3 reaches = Vector3Normalize(Vector3Subtract(hand.at, shoulder));
  const Vector3 points = Vector3RotateByQuaternion(
      Vector3RotateByQuaternion(elbow,
                                QuaternionFromVector3ToVector3(axis, reaches)),
      QuaternionFromAxisAngle(reaches, hand.turned));
  Reach(arm, fist, hand.at, {points, points}, 1.0f, model_);
}

void Rigging::Pose(std::span<const PlayedMove> moves, const Bend& sway,
                   Model& model, const Mark* mark) const {
  Posing posing(*this, moves, mark, model);
  posing.TurnBones(sway);
  posing.PlantFeet();
  posing.SwingBlade();
  posing.ReachWithHands();
}

void Rigging::Grip(std::span<const PlayedMove> moves, Model& model) const {
  Posing(*this, moves, nullptr, model).ReachWithHands();
}

// The shoulder, the wrist and the tip of the blade form a triangle, with the
// wrist on the side that the move has it.
//
//   shoulder ---- wrist
//          \         \  blade, from
//           \         \  the wrist
//            +-------- tip, on the way to the target
void Rigging::Strike(const PlayedMove& played, const Mark& mark,
                     Model& model) const {
  const ArmBones& arm = arms_[0];
  Transform* pose = model.currentPose;
  const Vector3 shoulder = pose[arm.upper].translation;
  const Vector3 wrist = pose[arm.hand].translation;
  const Vector3 tip = Vector3Add(
      wrist, Vector3RotateByQuaternion(mark.tip, pose[arm.hand].rotation));
  const Vector3 strikes = played.move->strikes;
  const Vector3 target = mark.at.value_or(Vector3{strikes.x, 0.0f, strikes.z});
  const auto at = [&](const RiggedMove::Spot* spot) {
    return spot == nullptr ? tip
           : spot->target
               ? Vector3Add(target, Vector3Scale(spot->at, mark.metre))
               : Vector3Add(tip, spot->at);
  };
  const auto [from, to, t] = Around(played.move->blade, played.ms);
  const Vector3 goes =
      Vector3Lerp(tip, Vector3Lerp(at(from), at(to), t), played.share);
  if (Vector3Distance(goes, tip) < 1e-4f) {
    return;
  }
  const float blade = Vector3Length(mark.tip);
  const Vector3 toward = Vector3Subtract(goes, shoulder);
  const Vector3 axis = Vector3Normalize(toward);
  const float far = Vector3Length(toward);
  // Folds or stretches the arm as far as the distance takes.
  const float least = std::max(kFolded * arm_, std::abs(blade - far));
  const float reach =
      std::min(std::max({Vector3Distance(shoulder, wrist), least, far - blade}),
               kStretched * arm_);
  const float gap =
      std::clamp(far, std::abs(blade - reach) + 1e-3f, blade + reach - 1e-3f);
  const float along =
      (reach * reach - blade * blade + gap * gap) / (2.0f * gap);
  const float out = std::sqrt(std::max(reach * reach - along * along, 0.0f));
  const Vector3 was = Vector3Normalize(Vector3Subtract(tip, shoulder));
  const Vector3 held = Vector3Subtract(wrist, shoulder);
  const Vector3 beside = Vector3RotateByQuaternion(
      Vector3Subtract(held, Vector3Scale(was, Vector3DotProduct(held, was))),
      QuaternionFromVector3ToVector3(was, axis));
  const Vector3 to_wrist = Vector3Add(
      shoulder, Vector3Add(Vector3Scale(axis, along),
                           Vector3Scale(Vector3Normalize(beside), out)));
  const Vector3 reaches = Vector3Normalize(Vector3Subtract(to_wrist, shoulder));
  const Vector3 upper = Vector3Subtract(pose[arm.lower].translation, shoulder);
  const Vector3 straight = Vector3Normalize(held);
  const Vector3 elbow = Vector3RotateByQuaternion(
      Vector3Normalize(Vector3Subtract(
          upper, Vector3Scale(straight, Vector3DotProduct(upper, straight)))),
      QuaternionFromVector3ToVector3(straight, reaches));
  Reach(arm, wrist, to_wrist, {elbow, elbow}, 1.0f, model);
  Transform& hand = pose[arm.hand];
  hand.rotation = QuaternionMultiply(
      QuaternionFromVector3ToVector3(
          Vector3Normalize(Vector3RotateByQuaternion(mark.tip, hand.rotation)),
          Vector3Normalize(Vector3Subtract(goes, hand.translation))),
      hand.rotation);
}

}  // namespace nanommo
