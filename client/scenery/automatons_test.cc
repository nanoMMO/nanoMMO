#include "client/scenery/automatons.h"

#include <cmath>
#include <string>

#include "gtest/gtest.h"

#include "common/content/automatons.h"
#include "common/content/text.h"

namespace {

nanommo::automatons::Automaton Clockwork(const std::string& text) {
  nanommo::automatons::Automaton automaton;
  EXPECT_TRUE(nanommo::ParseText(text, automaton).ok());
  return automaton;
}

}  // namespace

TEST(Automatons, GoThroughTheirActsAndStartOver) {
  const auto figure = Clockwork("acts { ms: 2000 } acts { ms: 1000 }");
  EXPECT_EQ(nanommo::CueAt(figure, 1.5).act, 0);
  EXPECT_EQ(nanommo::CueAt(figure, 2.5).act, 1);
  EXPECT_NEAR(nanommo::CueAt(figure, 2.5).since, 0.5, 1e-6);
  EXPECT_EQ(nanommo::CueAt(figure, 3.5).act, 0);
  // A Unix time in seconds.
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
  // The step from 0.25 to 0.5 s ends halfway through it.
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
