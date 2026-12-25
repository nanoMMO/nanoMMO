#include "client/scenery/automatons.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/figures/moves.h"
#include "client/figures/rig.h"
#include "client/figures/rigged.h"
#include "client/figures/solids.h"
#include "client/scenery/buildings.h"
#include "client/sound/tune.h"
#include "common/content/automatons.h"
#include "common/content/content.h"
#include "common/content/text.h"

namespace {

nanommo::automatons::Automaton Clockwork(const std::string& text) {
  nanommo::automatons::Automaton automaton;
  EXPECT_TRUE(nanommo::ParseText(text, automaton).ok());
  return automaton;
}

const nanommo::Content& Files() {
  static const nanommo::Content& content =
      *new nanommo::Content(*nanommo::ReadContent(NANOMMO_CONTENT));
  return content;
}

class Bard {
 public:
  Bard()
      : bard_(*nanommo::FindAutomaton(Files().automatons, "bard")),
        rig_(nanommo::RigOf(bard_, Files().rig)),
        model_(nanommo::RigModel(nanommo::Skeleton(rig_, -1))),
        rigging_(rig_, std::nullopt, model_) {
    const ModelSkeleton& skeleton = model_.skeleton;
    standing_.assign(skeleton.bindPose, skeleton.bindPose + skeleton.boneCount);
    nanommo::skills::Move stance;
    *stance.add_keys() = rig_.stance();
    nanommo::Turn(nanommo::BendAt(stance, 0.0f), nanommo::FindJoints(model_),
                  1.0f, skeleton, standing_.data());
    for (const std::string& name : bard_.acts(0).moves()) {
      moves_.push_back(rigging_.Of(nanommo::FindMove(bard_, name)->move()));
    }
  }
  ~Bard() { UnloadModel(model_); }
  Bard(const Bard&) = delete;
  Bard& operator=(const Bard&) = delete;

  void Play(float ms) {
    std::ranges::copy(standing_, model_.currentPose);
    std::vector<nanommo::PlayedMove> played;
    for (const nanommo::RiggedMove& move : moves_) {
      played.push_back(
          {.move = &move, .ms = move.ms > 0.0f ? std::fmod(ms, move.ms) : ms});
    }
    rigging_.Pose(played, nanommo::Bend(), model_);
  }

  // In meters along the strings from the rose, across them toward the floor
  // and above them.
  Vector3 OnTheLute(const char* hand, float side) const {
    const Transform& lute = Of("Lute");
    const Transform& wrist = Of(hand);
    const Vector3 fist = Vector3Add(
        wrist.translation, Vector3RotateByQuaternion(
                               {side * 0.06f, -0.01f, 0.0f}, wrist.rotation));
    const Vector3 at =
        Vector3RotateByQuaternion(Vector3Subtract(fist, lute.translation),
                                  QuaternionInvert(lute.rotation));
    const nanommo::automatons::Piece& string = Longest();
    const Vector3 along =
        Vector3Normalize({string.to().x() - string.from().x(),
                          string.to().y() - string.from().y(),
                          string.to().z() - string.from().z()});
    const Vector3 out =
        Vector3Normalize({string.up().x(), string.up().y(), string.up().z()});
    return {Vector3DotProduct(at, along),
            Vector3DotProduct(at, Vector3CrossProduct(along, out)),
            Vector3DotProduct(at, out)};
  }

 private:
  const Transform& Of(const char* bone) const {
    return model_.currentPose[nanommo::BoneNamed(model_, bone)];
  }

  const nanommo::automatons::Piece& Longest() const {
    const auto length = [](const nanommo::automatons::Piece& piece) {
      return piece.shape() == nanommo::automatons::Piece::BOX
                 ? std::hypot(piece.to().x() - piece.from().x(),
                              piece.to().y() - piece.from().y(),
                              piece.to().z() - piece.from().z())
                 : 0.0f;
    };
    return *std::ranges::max_element(bard_.pieces(), {}, length);
  }

  const nanommo::automatons::Automaton& bard_;
  nanommo::rig::Rig rig_;
  Model model_;
  nanommo::Rigging rigging_;
  std::vector<Transform> standing_;
  std::vector<nanommo::RiggedMove> moves_;
};

}  // namespace

TEST(Automatons, GoThroughTheirActsAndStartOver) {
  const auto figure = Clockwork("acts { ms: 2000 } acts { ms: 1000 }");
  EXPECT_EQ(nanommo::CueAt(figure, 1.5).act, 0);
  EXPECT_EQ(nanommo::CueAt(figure, 2.5).act, 1);
  EXPECT_NEAR(nanommo::CueAt(figure, 2.5).since, 0.5, 1e-6);
  EXPECT_EQ(nanommo::CueAt(figure, 3.5).act, 0);
  EXPECT_NEAR(nanommo::CueAt(figure, 1.8e9 + 1.25).since, 1.25, 1e-5);
}

TEST(Automatons, HourlyOnesStopAtTheEnd) {
  const auto figure =
      Clockwork("hourly: true acts { ms: 2000 } acts { ms: 1000 }");
  EXPECT_EQ(nanommo::CueAt(figure, 2.5).act, 1);
  EXPECT_EQ(nanommo::CueAt(figure, 100.0).act, 1);
  EXPECT_NEAR(nanommo::CueAt(figure, 100.0).ran, 1.0, 1e-6);
}

TEST(Automatons, WindDown) {
  const auto figure = Clockwork("acts { ms: 4000 starts: 1 ends: 0 }");
  EXPECT_NEAR(nanommo::CueAt(figure, 2.0).ran, 1.5, 1e-6);
  EXPECT_NEAR(nanommo::CueAt(figure, 3.999).ran, 2.0, 1e-3);
}

TEST(Automatons, MoveInSteps) {
  const auto figure = Clockwork("ticks: 4 snap: 0.5 acts { ms: 4000 }");
  EXPECT_NEAR(nanommo::CueAt(figure, 0.375).ran, 0.5, 1e-6);
  EXPECT_NEAR(nanommo::CueAt(figure, 0.49).ran, 0.5, 1e-6);
  EXPECT_LT(nanommo::CueAt(figure, 0.27).ran, 0.45);
}

TEST(Automatons, BlendFromTheActBefore) {
  const auto figure =
      Clockwork("acts { ms: 2000 } acts { ms: 2000 blend_ms: 1000 }");
  EXPECT_EQ(nanommo::CueAt(figure, 1.0).before, -1);
  const nanommo::Cue halfway = nanommo::CueAt(figure, 2.5);
  EXPECT_EQ(halfway.before, 0);
  EXPECT_NEAR(halfway.before_ran, 2.0, 1e-6);
  EXPECT_NEAR(halfway.share, 0.5f, 1e-5f);
  EXPECT_FLOAT_EQ(nanommo::CueAt(figure, 3.5).share, 1.0f);
}

TEST(Automatons, BardKeepsBothHandsOnTheLute) {
  Bard bard;
  for (float ms = 0.0f; ms < 46080.0f; ms += 90.0f) {
    bard.Play(ms);
    const Vector3 right = bard.OnTheLute("RightHand", -1.0f);
    EXPECT_NEAR(right.x, -0.08f, 0.06f) << ms;
    EXPECT_LT(std::abs(right.y), 0.09f) << ms;
    EXPECT_NEAR(right.z, 0.09f, 0.05f) << ms;
    const Vector3 left = bard.OnTheLute("LeftHand", 1.0f);
    EXPECT_GT(left.x, 0.22f) << ms;
    EXPECT_LT(left.x, 0.54f) << ms;
    EXPECT_NEAR(left.y, 0.06f, 0.03f) << ms;
    EXPECT_NEAR(left.z, -0.01f, 0.04f) << ms;
  }
}

TEST(Automatons, BardCrossesTheStringsAtEachNote) {
  Bard bard;
  const std::span<const nanommo::LuteBar> tune = nanommo::Lullaby();
  for (std::size_t k = 0; k < 6 * tune.size(); ++k) {
    if (tune[k / 6].top[k % 6] == 0 && tune[k / 6].low[k % 6] == 0) {
      continue;
    }
    const auto ms =
        static_cast<float>(1000.0 * nanommo::kEighth) * static_cast<float>(k);
    const auto across = [&](float at) {
      bard.Play(at);
      return bard.OnTheLute("RightHand", -1.0f).y;
    };
    const float before = across(std::max(ms - 60.0f, 0.0f));
    const float after = across(ms + 80.0f);
    EXPECT_GT(k % 2 == 0 ? after - before : before - after, 0.015f) << k;
  }
}

TEST(Automatons, BardMovesUpTheNeckForHighNotes) {
  Bard bard;
  const auto along = [&](std::size_t of) {
    bard.Play(static_cast<float>(6000.0 * nanommo::kEighth) *
                  static_cast<float>(of) +
              300.0f);
    return bard.OnTheLute("LeftHand", 1.0f).x;
  };
  EXPECT_LT(along(8), along(0) - 0.08f);
}

TEST(Automatons, CastleTurnsTheBardTowardTheGate) {
  for (const nanommo::world::Land& land : Files().world.lands()) {
    if (!land.has_castle()) {
      continue;
    }
    const std::vector<nanommo::Placed> placed =
        nanommo::AutomatonsOf(land.castle());
    ASSERT_EQ(placed.size(), 1u);
    EXPECT_EQ(placed[0].building.automaton().name(), "bard");
    EXPECT_FLOAT_EQ(placed[0].frame.ahead.z, 1.0f);
    EXPECT_FLOAT_EQ(placed[0].frame.right.x, -1.0f);
  }
}
