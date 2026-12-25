#include "client/figures/rig.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/legs.h"
#include "client/figures/moves.h"
#include "client/figures/wings.h"
#include "common/content/rig.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kFramesPerSecond = 60.0f;

// The share of the body's lean the head takes back, to look ahead.
constexpr float kLookUp = 0.6f;

// As a share of the elbow's bend.
constexpr float kWrist = 0.8f;

// As shares of a foot's time on the ground.
constexpr float kFlat = 0.15f;
constexpr float kRoll = 0.6f;

using Pose = std::vector<Transform>;

float Smooth(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// Landings as shares of the cycle.
struct Leg : LegBones {
  float walk_lands = 0.0f;
  float run_lands = 0.0f;
};

// As the gait has it, or half a cycle after the leg before it.
float Lands(const rig::Gait& gait, std::size_t leg) {
  if (std::cmp_less(leg, gait.lands_size())) {
    return gait.lands(static_cast<int>(leg));
  }
  return leg % 2 == 0 ? 0.0f : 0.5f;
}

class Poser {
 public:
  Poser(const rig::Rig& rig, const Model& model)
      : skeleton_(model.skeleton),
        rest_(model.skeleton.bindPose,
              model.skeleton.bindPose + model.skeleton.boneCount),
        joints_(FindJoints(model)),
        hinges_(FindHinges(rig, model)),
        wings_(rig.wings(), model) {
    const std::vector<LegBones> legs = FindLegs(rig, model);
    for (std::size_t i = 0; i < legs.size(); ++i) {
      legs_.push_back({legs[i], Lands(rig.walk(), i), Lands(rig.run(), i)});
    }
    skills::Move stance;
    *stance.add_keys() = rig.stance();
    standing_ = rest_;
    Turn(BendAt(stance, 0.0f), joints_, 1.0f, skeleton_, standing_.data());
    skills::Move posture;
    *posture.add_keys() = rig.posture();
    Turn(BendAt(posture, 0.0f), joints_, 1.0f, skeleton_, standing_.data(),
         hinges_);
  }

  bool HasLegs() const {
    return !legs_.empty() && std::ranges::all_of(legs_, [](const Leg& leg) {
      return leg.hip >= 0 && leg.knee >= 0 && leg.ankle >= 0;
    });
  }

  const std::vector<Leg>& legs() const { return legs_; }

  Pose Bent(const Bend& bend) const {
    Pose pose = standing_;
    Turn(bend, joints_, 1.0f, skeleton_, pose.data(), hinges_);
    wings_.Pose(wings_.folded(), skeleton_, pose.data());
    return pose;
  }

  Vector3 Under(const Leg& leg) const {
    const Vector3 ankle = rest_[leg.ankle].translation;
    return {ankle.x, 0.0f, ankle.z};
  }

  Step Place(const Leg& leg, Vector3 ground, float pitch) const {
    return PlaceFoot(leg, rest_.data(), ground, pitch);
  }

  void Reach(Pose& pose, const Leg& leg, const Step& step) const {
    ReachFoot(leg, rest_.data(), step, pose.data());
  }

 private:
  ModelSkeleton skeleton_;
  Pose rest_;
  Pose standing_;
  Joints joints_;
  Hinges hinges_;
  FeatheredWings wings_;
  std::vector<Leg> legs_;
};

// From when the left foot lands, as a share of the cycle.
Bend Swing(const rig::Gait& gait, float phase) {
  const float wave = std::cos(2.0f * kPi * phase);
  skills::Key key;
  auto turn = [&key](skills::Joint joint, float pitch, float yaw) {
    skills::Turn& turn = *key.add_turns();
    turn.set_joint(joint);
    turn.set_pitch(pitch);
    turn.set_yaw(yaw);
  };
  const float hips = -gait.hips_turn() * wave;
  const float chest = gait.chest_turn() * wave;
  turn(skills::HIPS, gait.lean() / 2.0f, hips);
  turn(skills::SPINE, gait.lean() / 2.0f, chest / 2.0f - hips);
  turn(skills::CHEST, 0.0f, chest / 2.0f);
  turn(skills::HEAD, -gait.lean() * kLookUp, -chest);
  const float left_forward = (1.0f - wave) / 2.0f;
  const float left_elbow = gait.elbow() * (0.7f + 0.6f * left_forward);
  const float right_elbow =
      gait.elbow() * (0.7f + 0.6f * (1.0f - left_forward));
  turn(skills::LEFT_ARM, gait.arms_back() + gait.arm_swing() * wave, 0.0f);
  turn(skills::RIGHT_ARM, gait.arms_back() - gait.arm_swing() * wave, 0.0f);
  turn(skills::LEFT_FOREARM, -left_elbow, 0.0f);
  turn(skills::RIGHT_FOREARM, -right_elbow, 0.0f);
  turn(skills::RIGHT_HAND, right_elbow * kWrist, 0.0f);
  skills::Move move;
  *move.add_keys() = key;
  Bend bend = BendAt(move, 0.0f);
  const float middle = phase - gait.stance() / 2.0f;
  bend.shift = {gait.sway() * std::cos(2.0f * kPi * middle),
                -gait.crouch() +
                    gait.bob() * (1.0f + std::cos(4.0f * kPi * middle)) / 2.0f,
                0.0f};
  return bend;
}

Step Footing(const Poser& poser, const Leg& leg, const rig::Gait& gait,
             float seconds, float phase, float centre) {
  const float stance = gait.stance();
  const float down = gait.speed() * stance * seconds;
  const Vector3 under = poser.Under(leg);
  const float x = leg.side * gait.width() / 2.0f;
  const float heel = gait.heel_strike() * DEG2RAD;
  const float toes = gait.toe_off() * DEG2RAD;
  auto on_ground = [&](float share) {
    float pitch = 0.0f;
    if (share < kFlat) {
      pitch = -heel * (1.0f - Smooth(share / kFlat));
    } else if (share > kRoll) {
      pitch = toes * Smooth((share - kRoll) / (1.0f - kRoll));
    }
    return poser.Place(leg, {x, 0.0f, under.z + centre + down * (0.5f - share)},
                       pitch);
  };
  if (phase < stance) {
    return on_ground(phase / stance);
  }
  const float t = (phase - stance) / (1.0f - stance);
  const Step from = on_ground(1.0f);
  const Step to = on_ground(0.0f);
  const float moving = -gait.speed() * (1.0f - stance) * seconds / 2.0f;
  const float t2 = t * t;
  const float t3 = t2 * t;
  const float z = (2 * t3 - 3 * t2 + 1) * from.ankle.z +
                  (t3 - 2 * t2 + t) * moving + (-2 * t3 + 3 * t2) * to.ankle.z +
                  (t3 - t2) * moving;
  const float lift =
      gait.lift() *
      std::sin(kPi * std::pow(t, std::log(0.5f) / std::log(0.4f)));
  return {.ankle = {Lerp(from.ankle.x, to.ankle.x, Smooth(t)),
                    Lerp(from.ankle.y, to.ankle.y, Smooth(t)) + lift, z},
          .pitch = Lerp(from.pitch, to.pitch, Smooth(t)) +
                   gait.fold() * DEG2RAD * std::sin(kPi * t)};
}

ModelAnimation Clip(const char* name, const std::vector<Pose>& frames) {
  ModelAnimation clip{};
  std::strncpy(clip.name, name, sizeof(clip.name) - 1);
  clip.boneCount = frames.empty() ? 0 : frames[0].size();
  clip.keyframeCount = static_cast<int>(frames.size());
  clip.keyframePoses =
      static_cast<Transform**>(MemAlloc(frames.size() * sizeof(Transform*)));
  for (std::size_t i = 0; i < frames.size(); ++i) {
    clip.keyframePoses[i] =
        static_cast<Transform*>(MemAlloc(frames[i].size() * sizeof(Transform)));
    std::ranges::copy(frames[i], clip.keyframePoses[i]);
  }
  return clip;
}

int Frames(float ms) {
  return std::max(
      1, static_cast<int>(std::lround(ms * kFramesPerSecond / 1000.0f)));
}

Bend Stride(const rig::Gait& gait, float phase) {
  Bend swing = Swing(gait, phase);
  if (gait.move().keys().empty()) {
    return swing;
  }
  return Both(swing,
              BendAt(gait.move(), phase * static_cast<float>(gait.cycle_ms())));
}

float Around(float phase) {
  phase = std::fmod(phase, 1.0f);
  return phase < 0.0f ? phase + 1.0f : phase;
}

// Ahead of where it stands, for an even reach to both ends of the step.
float Centre(const Poser& poser, const Leg& leg, float lands,
             const rig::Gait& gait, float seconds) {
  const Vector3 landing = poser.Bent(Stride(gait, lands))[leg.hip].translation;
  const Vector3 leaving =
      poser.Bent(Stride(gait, Around(lands + gait.stance())))[leg.hip]
          .translation;
  float low = -0.5f;
  float high = 0.5f;
  for (int i = 0; i < 30; ++i) {
    const float centre = (low + high) / 2.0f;
    const float ahead = Vector3Distance(
        landing, Footing(poser, leg, gait, seconds, 0.0f, centre).ankle);
    const float behind = Vector3Distance(
        leaving,
        Footing(poser, leg, gait, seconds, gait.stance() * 0.9999f, centre)
            .ankle);
    (ahead > behind ? high : low) = centre;
  }
  return (low + high) / 2.0f;
}

std::vector<Pose> Loop(const Poser& poser, const rig::Gait& gait,
                       float Leg::*lands) {
  const int frames = Frames(static_cast<float>(gait.cycle_ms()));
  const float seconds = static_cast<float>(frames) / kFramesPerSecond;
  std::vector<float> centres;
  for (const Leg& leg : poser.legs()) {
    centres.push_back(Centre(poser, leg, leg.*lands, gait, seconds));
  }
  std::vector<Pose> poses;
  for (int frame = 0; frame <= frames; ++frame) {
    const float phase = static_cast<float>(frame % frames) / frames;
    Pose pose = poser.Bent(Stride(gait, phase));
    for (std::size_t i = 0; i < poser.legs().size(); ++i) {
      const Leg& leg = poser.legs()[i];
      float own = phase - leg.*lands;
      if (own < 0.0f) {
        own += 1.0f;
      }
      poser.Reach(pose, leg,
                  Footing(poser, leg, gait, seconds, own, centres[i]));
    }
    poses.push_back(std::move(pose));
  }
  return poses;
}

std::vector<Pose> Idle(const Poser& poser, const skills::Move& idle) {
  const float ms = idle.keys().empty()
                       ? 1000.0f
                       : static_cast<float>(idle.keys().rbegin()->at_ms());
  const int frames = Frames(ms);
  std::vector<Pose> poses;
  for (int frame = 0; frame <= frames; ++frame) {
    const float at = ms * static_cast<float>(frame % frames) / frames;
    Pose pose = poser.Bent(BendAt(idle, at));
    for (const Leg& leg : poser.legs()) {
      poser.Reach(pose, leg, poser.Place(leg, poser.Under(leg), 0.0f));
    }
    poses.push_back(std::move(pose));
  }
  return poses;
}

// In meters below the ground, or below zero when it's above it.
float Sunk(const Model& model, const Pose& pose) {
  float lowest = 0.0f;
  bool any = false;
  for (int m = 0; m < model.meshCount; ++m) {
    const Mesh& mesh = model.meshes[m];
    if (mesh.vertices == nullptr || mesh.boneIndices == nullptr) {
      continue;
    }
    for (int v = 0; v < mesh.vertexCount; ++v) {
      const int bone = mesh.boneIndices[4 * v];
      const Vector3 corner{mesh.vertices[3 * v], mesh.vertices[3 * v + 1],
                           mesh.vertices[3 * v + 2]};
      const float y =
          Vector3Add(Vector3RotateByQuaternion(
                         Vector3Subtract(
                             corner, model.skeleton.bindPose[bone].translation),
                         pose[bone].rotation),
                     pose[bone].translation)
              .y;
      lowest = any ? std::min(lowest, y) : y;
      any = true;
    }
  }
  return any ? -lowest : 0.0f;
}

std::vector<Pose> Fall(const Poser& poser, const Model& model,
                       const skills::Move& death) {
  const float ms = death.keys().empty()
                       ? 0.0f
                       : static_cast<float>(death.keys().rbegin()->at_ms());
  const int frames = Frames(ms);
  std::vector<Pose> poses;
  // One more than the last key's, which the clip stops on.
  for (int frame = 0; frame <= frames + 1; ++frame) {
    const float at = std::min(ms, frame * 1000.0f / kFramesPerSecond);
    Pose pose = poser.Bent(BendAt(death, at));
    const float sunk = Sunk(model, pose);
    if (sunk > 0.0f) {
      for (Transform& bone : pose) {
        bone.translation.y += sunk;
      }
    }
    poses.push_back(std::move(pose));
  }
  return poses;
}

}  // namespace

Model RigModel(const std::vector<rig::Joint>& joints) {
  Model model{};
  model.transform = MatrixIdentity();
  model.materialCount = 1;
  model.materials = static_cast<Material*>(MemAlloc(sizeof(Material)));
  model.materials[0] = LoadMaterialDefault();
  const int count = static_cast<int>(joints.size());
  model.skeleton.boneCount = count;
  model.skeleton.bones =
      static_cast<BoneInfo*>(MemAlloc(count * sizeof(BoneInfo)));
  model.skeleton.bindPose =
      static_cast<Transform*>(MemAlloc(count * sizeof(Transform)));
  model.currentPose =
      static_cast<Transform*>(MemAlloc(count * sizeof(Transform)));
  model.boneMatrices = static_cast<Matrix*>(MemAlloc(count * sizeof(Matrix)));
  for (int i = 0; i < count; ++i) {
    const rig::Joint& joint = joints[i];
    BoneInfo& bone = model.skeleton.bones[i];
    std::strncpy(bone.name, joint.name().c_str(), sizeof(bone.name) - 1);
    bone.parent = -1;
    for (int j = 0; j < i; ++j) {
      if (joints[j].name() == joint.parent()) {
        bone.parent = j;
      }
    }
    model.skeleton.bindPose[i] = {
        .translation = {joint.at().x(), joint.at().y(), joint.at().z()},
        .rotation = QuaternionIdentity(),
        .scale = {1.0f, 1.0f, 1.0f}};
    model.currentPose[i] = model.skeleton.bindPose[i];
    model.boneMatrices[i] = MatrixIdentity();
  }
  return model;
}

rig::Rig Hunched(rig::Rig rig, float degrees) {
  skills::Key& key = *rig.mutable_posture();
  const auto pitch = [&key](skills::Joint joint, float by) {
    skills::Turn& turn = *key.add_turns();
    turn.set_joint(joint);
    turn.set_pitch(by);
  };
  pitch(skills::SPINE, 0.45f * degrees);
  pitch(skills::CHEST, 0.55f * degrees);
  // The gaze stays level, and the arms hang down.
  pitch(skills::HEAD, -0.85f * degrees);
  for (const skills::Joint arm : {skills::LEFT_ARM, skills::RIGHT_ARM}) {
    pitch(arm, -1.1f * degrees);
  }
  for (const skills::Joint arm :
       {skills::LEFT_FOREARM, skills::RIGHT_FOREARM}) {
    pitch(arm, -0.4f * degrees);
  }
  key.set_lift(-0.0015f * degrees);
  return rig;
}

ModelAnimation* Bake(const rig::Rig& rig, const Model& model, int* count) {
  const Poser poser(rig, model);
  std::vector<ModelAnimation> clips;
  if (poser.HasLegs()) {
    clips = {Clip("idle", Idle(poser, rig.idle())),
             Clip("walk", Loop(poser, rig.walk(), &Leg::walk_lands)),
             Clip("run", Loop(poser, rig.run(), &Leg::run_lands)),
             Clip("death", Fall(poser, model, rig.death()))};
  }
  *count = static_cast<int>(clips.size());
  auto* baked = static_cast<ModelAnimation*>(MemAlloc(
      std::max<std::size_t>(clips.size(), 1) * sizeof(ModelAnimation)));
  std::ranges::copy(clips, baked);
  return baked;
}

}  // namespace nanommo
