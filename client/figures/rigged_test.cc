#include "client/figures/rigged.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/strings/str_cat.h"
#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "client/figures/rig.h"
#include "client/figures/solids.h"
#include "common/content/content.h"
#include "common/content/rig.h"

namespace {
constexpr float kFrame = 1000.0f / 60.0f;

using Worst = std::map<std::string, float>;

struct Stage {
  explicit Stage(const nanommo::rig::Rig& rig, int build = 0)
      : model(nanommo::RigModel(nanommo::Skeleton(rig, build))),
        rigging(rig, std::nullopt, model) {
    int count = 0;
    ModelAnimation* clips = nanommo::Bake(rig, model, &count);
    stands.assign(clips[0].keyframePoses[0],
                  clips[0].keyframePoses[0] + model.skeleton.boneCount);
    UnloadModelAnimations(clips, count);
  }
  ~Stage() { UnloadModel(model); }
  Stage(const Stage&) = delete;
  Stage& operator=(const Stage&) = delete;

  std::vector<Transform> Pose(const nanommo::RiggedMove& move, float ms) const {
    std::ranges::copy(stands, model.currentPose);
    Model posed = model;
    rigging.Pose({{{.move = &move, .ms = ms}}}, nanommo::Bend(), posed);
    return {model.currentPose, model.currentPose + model.skeleton.boneCount};
  }

  Vector3 At(const nanommo::RiggedMove& move, float ms,
             const char* bone) const {
    return Pose(move, ms)[nanommo::BoneNamed(model, bone)].translation;
  }

  Vector3 Stands(const char* bone) const {
    return stands[nanommo::BoneNamed(model, bone)].translation;
  }

  Model model;
  nanommo::Rigging rigging;
  std::vector<Transform> stands;
};

const nanommo::Content& Game() {
  static const nanommo::Content content =
      *nanommo::ReadContent(NANOMMO_CONTENT);
  return content;
}

nanommo::skills::Move Parsed(const std::string& text) {
  nanommo::skills::Move move;
  EXPECT_TRUE(google::protobuf::TextFormat::ParseFromString(text, &move));
  return move;
}

struct Attack {
  std::string name;
  const nanommo::rig::Rig* rig = nullptr;
  float scale = 1.0f;
  float hit_ms = 0.0f;
  std::vector<nanommo::skills::Move> moves;
};

std::vector<Attack> Attacks() {
  std::vector<Attack> attacks;
  for (const auto& [id, kind] : Game().monsters.kinds) {
    const auto body = Game().monsters.bodies.find(kind.look().body());
    if (body == Game().monsters.bodies.end() || body->second.rig().empty() ||
        kind.look().swing() == 0) {
      continue;
    }
    const nanommo::skills::Skill& swing =
        Game().skills.by_id.at(kind.look().swing());
    const nanommo::rig::Rig& rig = Game().monsters.rigs.at(body->second.rig());
    Attack& attack = attacks.emplace_back(
        Attack{.name = kind.name(),
               .rig = &rig,
               .scale = kind.look().height() / nanommo::HeightOf(rig),
               .hit_ms = static_cast<float>(swing.effect().hit_ms()),
               .moves = {swing.look().move()}});
    for (const nanommo::skills::Move& variant : swing.look().variants()) {
      attack.moves.push_back(variant);
    }
  }
  return attacks;
}

}  // namespace

TEST(Rigging, PlantsTheFeetWhileTheBodyMoves) {
  const Stage stage(Game().rig);
  const nanommo::RiggedMove leans = stage.rigging.Of(Parsed(R"pb(
    keys { at_ms: 500 aside: 0.15 ahead: 0.1 lift: -0.02 }
    tracks {
      joint: "LeftFoot"
      places {
        at_ms: 500
        at { z: 0.2 }
        arc: 0.1
      }
    }
  )pb"));
  const Vector3 hips = stage.At(leans, 500.0f, "Hips");
  EXPECT_NEAR(hips.x - stage.Stands("Hips").x, 0.15f, 1e-3f);
  EXPECT_LT(Vector3Distance(stage.At(leans, 500.0f, "RightFoot"),
                            stage.Stands("RightFoot")),
            2e-3f);
  const Vector3 left = Vector3Subtract(stage.At(leans, 500.0f, "LeftFoot"),
                                       stage.Stands("LeftFoot"));
  EXPECT_NEAR(left.z, 0.2f, 2e-3f);
  EXPECT_NEAR(left.y, 0.0f, 2e-3f);
  const Vector3 halfway = Vector3Subtract(stage.At(leans, 250.0f, "LeftFoot"),
                                          stage.Stands("LeftFoot"));
  EXPECT_NEAR(halfway.y, 0.1f, 5e-3f);
}

TEST(Rigging, BringsTheBodyDownForALegThatIsTooShort) {
  const Stage stage(Game().rig);
  const nanommo::RiggedMove wide = stage.rigging.Of(Parsed(R"pb(
    keys { at_ms: 500 }
    tracks {
      joint: "LeftFoot"
      places {
        at_ms: 500
        at { x: 0.5 }
      }
    }
  )pb"));
  EXPECT_LT(stage.At(wide, 500.0f, "Hips").y, stage.Stands("Hips").y - 0.05f);
  EXPECT_NEAR(stage.At(wide, 500.0f, "LeftFoot").x,
              stage.Stands("LeftFoot").x + 0.5f, 2e-3f);
  EXPECT_NEAR(stage.At(wide, 500.0f, "LeftFoot").y, stage.Stands("LeftFoot").y,
              2e-3f);
}

TEST(Rigging, ReachesAPlaceThatMovesWithAJoint) {
  const Stage stage(Game().rig);
  const nanommo::skills::Move move = Parsed(R"pb(
    keys {
      at_ms: 500
      turns { joint: HEAD yaw: 40 pitch: 20 }
    }
    tracks {
      joint: "RightHand"
      places {
        at_ms: 500
        on: "Head"
        at { x: -0.14 y: 1.7 z: 0.1 }
      }
    }
  )pb");
  for (const bool mirrored : {false, true}) {
    const nanommo::RiggedMove scratches = stage.rigging.Of(move, mirrored);
    const char* near = mirrored ? "LeftHand" : "RightHand";
    const char* far = mirrored ? "RightHand" : "LeftHand";
    EXPECT_LT(Vector3Distance(stage.At(scratches, 500.0f, near),
                              stage.At(scratches, 500.0f, "Head")),
              0.32f);
    EXPECT_LT(
        Vector3Distance(stage.At(scratches, 500.0f, far), stage.Stands(far)),
        1e-3f);
  }
}

TEST(Rigging, KeepsAHandOnTheBodyOfATallerBuild) {
  constexpr float kEnd = 2000.0f;
  const Stage plain(Game().rig, -1);
  const Stage taller(Game().rig, 0);
  ASSERT_GT(taller.Stands("Hips").y, plain.Stands("Hips").y + 0.1f);
  int held = 0;
  for (const nanommo::rig::Idle& idle : Game().rig.idles()) {
    if (idle.kind() != nanommo::rig::Idle::STANCE) {
      continue;
    }
    for (const nanommo::skills::Track& track : idle.move().tracks()) {
      const std::string& on = track.places().rbegin()->on();
      if (on.empty()) {
        continue;
      }
      ++held;
      const auto from_joint = [&](const Stage& stage) {
        const nanommo::RiggedMove move = stage.rigging.Of(idle.move());
        return Vector3Subtract(stage.At(move, kEnd, track.joint().c_str()),
                               stage.At(move, kEnd, on.c_str()));
      };
      EXPECT_LT(Vector3Distance(from_joint(plain), from_joint(taller)), 0.03f)
          << idle.name() << " " << track.joint();
    }
  }
  EXPECT_GE(held, 4);
}

TEST(Rigging, MirrorsAMove) {
  const Stage stage(Game().rig);
  const nanommo::skills::Move move = Parsed(R"pb(
    keys {
      at_ms: 500
      aside: 0.1
      turns { joint: CHEST yaw: 25 roll: 10 }
    }
  )pb");
  const Vector3 one = stage.At(stage.rigging.Of(move), 500.0f, "Head");
  const Vector3 other = stage.At(stage.rigging.Of(move, true), 500.0f, "Head");
  EXPECT_GT(std::fabs(one.x), 0.05f);
  EXPECT_NEAR(one.x, -other.x, 5e-3f);
  EXPECT_NEAR(one.y, other.y, 5e-3f);
}

TEST(Rigging, KeepsAFootOnTheGroundInPlaceInTheAttacksOfAllMonsters) {
  constexpr float kDown = 0.004f;
  Worst slid;
  Worst sunk;
  int steps = 0;
  for (const Attack& attack : Attacks()) {
    const Stage stage(*attack.rig);
    for (std::size_t i = 0; i < 2 * attack.moves.size(); ++i) {
      const nanommo::RiggedMove move =
          stage.rigging.Stepping(attack.moves[i / 2], i % 2 == 1);
      const std::vector<nanommo::LegBones>& legs = stage.rigging.legs();
      std::vector<std::optional<Vector3>> planted(legs.size());
      for (float ms = 0.0f; ms <= move.ms; ms += kFrame) {
        const std::vector<Transform> pose = stage.Pose(move, ms);
        for (std::size_t leg = 0; leg < legs.size(); ++leg) {
          const int end = legs[leg].tip >= 0 ? legs[leg].tip : legs[leg].ankle;
          const Vector3 at = pose[end].translation;
          const float over = at.y - stage.stands[end].translation.y;
          const std::string name =
              absl::StrCat(attack.name, " ", i / 2, " ",
                           stage.model.skeleton.bones[end].name);
          if (-over * attack.scale > 0.01f) {
            sunk[name] = std::max(sunk[name], -over * attack.scale);
          }
          if (over * attack.scale > kDown) {
            steps += planted[leg].has_value() ? 1 : 0;
            planted[leg].reset();
            continue;
          }
          if (!planted[leg]) {
            planted[leg] = at;
          }
          const float moved = attack.scale * std::hypot(at.x - planted[leg]->x,
                                                        at.z - planted[leg]->z);
          if (moved > 0.01f) {
            slid[name] = std::max(slid[name], moved);
          }
        }
      }
    }
  }
  EXPECT_EQ(slid, Worst());
  EXPECT_EQ(sunk, Worst());
  EXPECT_GT(steps, 60);
}

TEST(Rigging, HoldsTheContactOfAnAttackForTwoFramesOfTwelveASecond) {
  constexpr float kHeld = 1000.0f / 12.0f;
  for (const Attack& attack : Attacks()) {
    const Stage stage(*attack.rig);
    const int hips = 0;
    for (std::size_t i = 0; i < attack.moves.size(); ++i) {
      const nanommo::RiggedMove move = stage.rigging.Stepping(attack.moves[i]);
      const auto strays = [&](float from, float to) {
        const std::vector<Transform> a = stage.Pose(move, from);
        const std::vector<Transform> b = stage.Pose(move, to);
        float most = 0.0f;
        for (std::size_t bone = 0; bone < a.size(); ++bone) {
          most = std::max(
              most, Vector3Distance(a[bone].translation, b[bone].translation));
        }
        return attack.scale * most;
      };
      const float strikes = strays(attack.hit_ms - 1.5f * kHeld, attack.hit_ms);
      const float stays = strays(attack.hit_ms, attack.hit_ms + kHeld);
      EXPECT_GT(strikes, 0.08f) << attack.name << " " << i;
      EXPECT_LT(stays, 0.75f * strikes) << attack.name << " " << i;
      EXPECT_GT(stage.Pose(move, attack.hit_ms)[hips].translation.y, 0.0f);
    }
  }
}
