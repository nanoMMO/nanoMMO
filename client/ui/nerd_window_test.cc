#include "client/ui/nerd_window.h"

#include "gtest/gtest.h"

namespace {

nanommo::NerdFrame FrameOf(float took, int64_t sent, uint64_t bytes_in) {
  nanommo::NerdFrame frame;
  frame.took = took;
  frame.logic = 0.002f;
  frame.world = 0.004f;
  frame.interface = 0.001f;
  frame.sent = sent;
  frame.traffic.bytes_in = bytes_in;
  frame.traffic.bytes_out = bytes_in / 10;
  return frame;
}

}  // namespace

TEST(NerdWindow, ItsNumbersAreAveragesOverHalfASecond) {
  nanommo::NerdWindow window;
  double now = 10.0;
  window.Add(FrameOf(0.03f, 1, 0), now);
  for (int i = 1; i <= 17; ++i) {
    now += 0.03;
    window.Add(FrameOf(i == 7 ? 0.06f : 0.03f, 1 + i / 4, 300 * i), now);
  }

  const nanommo::NerdNumbers& numbers = window.numbers();
  EXPECT_NEAR(numbers.frames, 17 / 0.51f, 0.01f);
  EXPECT_NEAR(numbers.frame, (16 * 30.0f + 60.0f) / 17, 0.01f);
  EXPECT_FLOAT_EQ(numbers.worst, 60.0f);
  EXPECT_NEAR(numbers.logic, 2.0f, 0.001f);
  EXPECT_NEAR(numbers.world, 4.0f, 0.001f);
  EXPECT_NEAR(numbers.interface, 1.0f, 0.001f);
  EXPECT_NEAR(numbers.updates, 4 / 0.51f, 0.01f);
  EXPECT_NEAR(numbers.received, 10000.0f, 1.0f);
  EXPECT_NEAR(numbers.sent, 1000.0f, 1.0f);
  EXPECT_NEAR(numbers.update, 1275.0f, 0.1f);
}

TEST(NerdWindow, ItsNumbersStayUntilTheNextHalfSecond) {
  nanommo::NerdWindow window;
  double now = 0.0;
  for (int i = 0; i <= 30; ++i) {
    window.Add(FrameOf(0.02f, i, 0), now);
    now += 0.02;
  }
  const float before = window.numbers().frames;
  ASSERT_GT(before, 0.0f);

  window.Add(FrameOf(0.2f, 31, 0), now);

  EXPECT_FLOAT_EQ(window.numbers().frames, before);
}

TEST(NerdWindow, ListsTheNetworksNumbers) {
  const nanommo::NerdNumbers numbers{
      .updates = 20.0f, .received = 96250.0f, .sent = 3100.0f};
  EXPECT_EQ(nanommo::Listed(numbers, {.round_trip = 38.24f}),
            "round_trip 38.2\nreceived 96250\nsent 3100\nupdates 20.0\n");
}

TEST(NerdWindow, OpeningItTurnsTheWorldToItsPictureWithTheWires) {
  nanommo::NerdWindow window;
  EXPECT_EQ(window.look(), nanommo::WireLook::kPicture);

  window.Toggle({});

  EXPECT_TRUE(window.open());
  EXPECT_EQ(window.look(), nanommo::WireLook::kOver);
  EXPECT_EQ(window.parts(), nanommo::Renderer::Parts());
}

TEST(NerdWindow, ClosingItPutsThePictureBack) {
  nanommo::NerdWindow window;
  window.Toggle({});

  window.Toggle({});

  EXPECT_FALSE(window.open());
  EXPECT_EQ(window.look(), nanommo::WireLook::kPicture);
  EXPECT_FALSE(window.server_places());
}

TEST(NerdWindow, ThePlayersOwnSettingsApplyWhileItsClosed) {
  nanommo::NerdWindow window;
  nanommo::GraphicsSettings graphics;
  graphics.bloom = false;
  graphics.grass = nanommo::GrassDetail::kLow;

  EXPECT_EQ(window.Applied(graphics), graphics);
  window.Toggle(graphics);
  graphics.grass = nanommo::GrassDetail::kMedium;

  EXPECT_EQ(window.Applied(graphics), graphics);
}
