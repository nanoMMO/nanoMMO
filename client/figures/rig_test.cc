#include "client/figures/rig.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/figures.h"
#include "client/platform/window.h"
#include "common/content/content.h"
#include "common/content/rig.h"

namespace {

nanommo::Content GamesContent() {
  return *nanommo::ReadContent(NANOMMO_CONTENT);
}

int BoneNamed(const Model& model, std::string_view name) {
  for (int i = 0; i < static_cast<int>(model.skeleton.boneCount); ++i) {
    if (name == model.skeleton.bones[i].name) {
      return i;
    }
  }
  return -1;
}

// The rig's model, with its clips, freed when it goes.
struct Baked {
  explicit Baked(const nanommo::rig::Rig& rig)
      : model(nanommo::RigModel(nanommo::Skeleton(rig, 0))),
        clips(nanommo::Bake(rig, model, &count)) {}
  ~Baked() {
    UnloadModelAnimations(clips, count);
    UnloadModel(model);
  }
  Baked(const Baked&) = delete;
  Baked& operator=(const Baked&) = delete;

  Model model;
  int count = 0;
  ModelAnimation* clips;
};

}  // namespace

TEST(Rig, MakesABoneForEachJointWhereItRests) {
  const nanommo::rig::Rig rig = GamesContent().rig;
  const Model model = nanommo::RigModel(nanommo::Skeleton(rig, 0));

  const int hips = BoneNamed(model, "Hips");
  const int arm = BoneNamed(model, "RightArm");
  const int forearm = BoneNamed(model, "RightForeArm");
  ASSERT_EQ(hips, 0);
  ASSERT_GE(forearm, 0);
  EXPECT_EQ(model.skeleton.bones[hips].parent, -1);
  EXPECT_EQ(model.skeleton.bones[forearm].parent, arm);
  // On the right, so x is below zero, and in metres.
  EXPECT_LT(model.skeleton.bindPose[forearm].translation.x, -0.3f);
  EXPECT_GT(model.skeleton.bindPose[forearm].translation.y, 1.3f);
  UnloadModel(model);
}

TEST(Rig, BakesTheIdleTheWalkTheRunAndTheDeath) {
  const Baked baked(GamesContent().rig);

  ASSERT_EQ(baked.count, 4);
  EXPECT_STREQ(baked.clips[0].name, "idle");
  EXPECT_STREQ(baked.clips[3].name, "death");
  // A loop ends where it starts.
  for (const int loop : {0, 1, 2}) {
    const ModelAnimation& clip = baked.clips[loop];
    for (unsigned bone = 0; bone < clip.boneCount; ++bone) {
      EXPECT_TRUE(Vector3Equals(
          clip.keyframePoses[0][bone].translation,
          clip.keyframePoses[clip.keyframeCount - 1][bone].translation));
    }
  }
}

TEST(Rig, KeepsAFootThatsDownWhereItWasPutDown) {
  const nanommo::rig::Rig rig = GamesContent().rig;
  const Baked baked(rig);
  const int tip = BoneNamed(baked.model, "LeftToe_End");
  const int ankle = BoneNamed(baked.model, "LeftFoot");
  for (const auto& [clip, speed] :
       {std::pair{1, rig.walk().speed()}, std::pair{2, rig.run().speed()}}) {
    const ModelAnimation& gait = baked.clips[clip];
    int down = 0;
    for (int frame = 1; frame < gait.keyframeCount; ++frame) {
      const Transform* before = gait.keyframePoses[frame - 1];
      const Transform* now = gait.keyframePoses[frame];
      // The tip of the toes on the ground in both frames goes back as fast
      // as the body goes forward, which is no speed at all on the ground.
      if (before[tip].translation.y < 0.001f &&
          now[tip].translation.y < 0.001f) {
        const float back =
            (before[tip].translation.z - now[tip].translation.z) * 60.0f;
        EXPECT_NEAR(back, speed, 0.02f) << gait.name << " frame " << frame;
        ++down;
      }
      // The ankle never goes under the ground.
      EXPECT_GT(now[ankle].translation.y, 0.05f);
    }
    // Down for a good part of the cycle.
    EXPECT_GT(down, gait.keyframeCount / 5) << gait.name;
  }
}

TEST(Rig, BendsTheLegsWithoutStretchingThem) {
  const Baked baked(GamesContent().rig);
  const int hip = BoneNamed(baked.model, "RightUpLeg");
  const int knee = BoneNamed(baked.model, "RightLeg");
  const int ankle = BoneNamed(baked.model, "RightFoot");
  const Transform* rest = baked.model.skeleton.bindPose;
  const float thigh =
      Vector3Distance(rest[hip].translation, rest[knee].translation);
  const float shin =
      Vector3Distance(rest[knee].translation, rest[ankle].translation);
  for (int clip = 0; clip < baked.count; ++clip) {
    const ModelAnimation& motion = baked.clips[clip];
    for (int frame = 0; frame < motion.keyframeCount; ++frame) {
      const Transform* pose = motion.keyframePoses[frame];
      EXPECT_NEAR(
          Vector3Distance(pose[hip].translation, pose[knee].translation), thigh,
          1e-4f);
      EXPECT_NEAR(
          Vector3Distance(pose[knee].translation, pose[ankle].translation),
          shin, 1e-4f);
      // The shin goes where the knee's turn takes it, as the GPU draws it.
      const Vector3 drawn = Vector3Add(
          pose[knee].translation,
          Vector3RotateByQuaternion(
              Vector3Subtract(rest[ankle].translation, rest[knee].translation),
              pose[knee].rotation));
      EXPECT_LT(Vector3Distance(drawn, pose[ankle].translation), 1e-3f)
          << motion.name << " frame " << frame;
    }
  }
}

TEST(Rig, DiesLyingOnTheGroundNotUnderIt) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::Content content = GamesContent();
  Model model = nanommo::RigModel(nanommo::Skeleton(content.rig, 0));
  nanommo::Dress(model, nanommo::Unfold(content.figures.body()), 1.0f);
  int count = 0;
  ModelAnimation* clips = nanommo::Bake(content.rig, model, &count);
  ASSERT_EQ(count, 4);

  const ModelAnimation& death = clips[3];
  const Mesh& body = model.meshes[0];
  for (int frame = 0; frame < death.keyframeCount; ++frame) {
    float lowest = 1.0f;
    for (int v = 0; v < body.vertexCount; ++v) {
      const int bone = body.boneIndices[4 * v];
      const Transform& posed = death.keyframePoses[frame][bone];
      const Vector3 corner{body.vertices[3 * v], body.vertices[3 * v + 1],
                           body.vertices[3 * v + 2]};
      lowest = std::min(
          lowest,
          Vector3Add(Vector3RotateByQuaternion(
                         Vector3Subtract(
                             corner, model.skeleton.bindPose[bone].translation),
                         posed.rotation),
                     posed.translation)
              .y);
    }
    EXPECT_GT(lowest, -0.001f) << "frame " << frame;
  }
  // At the end, the hips are down by the ground.
  const Transform* lying = death.keyframePoses[death.keyframeCount - 1];
  EXPECT_LT(lying[BoneNamed(model, "Hips")].translation.y, 0.25f);
  UnloadModelAnimations(clips, count);
  UnloadModel(model);
}

TEST(Rig, WalksEachMonsterOnItsFeetEachDownWhereItWasPutDown) {
  // The cat on four feet, the scorpion on eight, and the others.
  for (const auto& [name, rig] : GamesContent().monsters.rigs) {
    const Baked baked(rig);
    ASSERT_EQ(baked.count, 4) << name;
    const std::vector<nanommo::rig::Leg> legs = nanommo::Legs(rig);
    for (const auto& [clip, gait] :
         {std::pair{1, &rig.walk()}, std::pair{2, &rig.run()}}) {
      const ModelAnimation& motion = baked.clips[clip];
      const int frames = motion.keyframeCount - 1;
      for (std::size_t leg = 0; leg < legs.size(); ++leg) {
        // The foot's lowest joint, the tip of its toes, its ball or its
        // ankle, and how high it is standing.
        const nanommo::rig::Leg& foot = legs[leg];
        const int tip =
            BoneNamed(baked.model, !foot.tip().empty()    ? foot.tip()
                                   : !foot.ball().empty() ? foot.ball()
                                                          : foot.ankle());
        const float ground =
            baked.model.skeleton.bindPose[tip].translation.y + 0.001f;
        ASSERT_GE(tip, 0);
        // How far round its own cycle the foot is, from when it lands, as its
        // gait says, the left hind first, then the left front, the right hind
        // and the right front as it walks.
        const float lands = gait->lands(static_cast<int>(leg));
        const auto own = [&](int frame) {
          const float phase = static_cast<float>(frame) / frames - lands;
          return phase < 0.0f ? phase + 1.0f : phase;
        };
        int down = 0;
        for (int frame = 1; frame <= frames; ++frame) {
          if (own(frame - 1) >= own(frame) || own(frame) >= gait->stance()) {
            continue;
          }
          // Down in both frames, the toes go back as fast as the body goes
          // forward.
          const Transform* before = motion.keyframePoses[frame - 1];
          const Transform* now = motion.keyframePoses[frame];
          EXPECT_LT(now[tip].translation.y, ground)
              << name << " " << motion.name << " leg " << leg << " frame "
              << frame;
          const float back =
              (before[tip].translation.z - now[tip].translation.z) * 60.0f;
          EXPECT_NEAR(back, gait->speed(), 0.02f)
              << name << " " << motion.name << " leg " << leg << " frame "
              << frame;
          ++down;
        }
        EXPECT_GT(down, frames / 5)
            << name << " " << motion.name << " leg " << leg;
        // And it's off the ground halfway through the rest of the cycle.
        const int swinging =
            static_cast<int>(std::lround(
                (lands + (1.0f + gait->stance()) / 2.0f) * frames)) %
            frames;
        EXPECT_GT(motion.keyframePoses[swinging][tip].translation.y,
                  ground + 0.01f)
            << name << " " << motion.name << " leg " << leg;
      }
    }
  }
}

TEST(Rig, BendsEachKneeTheWayItsLegSays) {
  // A cat's knees forward and its elbows back, a scorpion's knees up and out.
  for (const auto& [name, rig] : GamesContent().monsters.rigs) {
    const Baked baked(rig);
    const Transform* rest = baked.model.skeleton.bindPose;
    const ModelAnimation& walk = baked.clips[1];
    for (const nanommo::rig::Leg& leg : nanommo::Legs(rig)) {
      const int hip = BoneNamed(baked.model, leg.hip());
      const int knee = BoneNamed(baked.model, leg.knee());
      const int ankle = BoneNamed(baked.model, leg.ankle());
      const float side = rest[hip].translation.x < 0.0f ? -1.0f : 1.0f;
      const Vector3 bend =
          leg.has_bend()
              ? Vector3{side * leg.bend().x(), leg.bend().y(), leg.bend().z()}
              : Vector3{0.0f, 0.0f, leg.backward() ? -1.0f : 1.0f};
      const float upper =
          Vector3Distance(rest[hip].translation, rest[knee].translation);
      const float lower =
          Vector3Distance(rest[knee].translation, rest[ankle].translation);
      for (int frame = 0; frame < walk.keyframeCount; ++frame) {
        const Transform* pose = walk.keyframePoses[frame];
        // The bones keep their lengths.
        EXPECT_NEAR(
            Vector3Distance(pose[hip].translation, pose[knee].translation),
            upper, 1e-4f);
        EXPECT_NEAR(
            Vector3Distance(pose[knee].translation, pose[ankle].translation),
            lower, 1e-4f);
        // The knee is off the line from the hip to the ankle the way the leg
        // bends.
        const Vector3 middle =
            Vector3Lerp(pose[hip].translation, pose[ankle].translation, 0.5f);
        EXPECT_GT(Vector3DotProduct(
                      Vector3Subtract(pose[knee].translation, middle), bend),
                  0.0f)
            << name << " " << leg.hip() << " frame " << frame;
      }
    }
  }
}
