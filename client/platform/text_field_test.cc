#include "client/platform/text_field.h"

#include <imgui.h>

#include <array>
#include <functional>
#include <string>

#include "gtest/gtest.h"

namespace {

// ImGui, without a window to draw on, each frame laying out a window with
// the field in it, as the game's frames do.
class Frames {
 public:
  Frames() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {852.0f, 393.0f};
    io.IniFilename = nullptr;
    // The fonts' atlas makes its textures as it goes, which stay in memory.
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  }
  ~Frames() { ImGui::DestroyContext(); }

  Frames(const Frames&) = delete;
  Frames& operator=(const Frames&) = delete;

  // The field's answer this frame.
  bool Frame(const std::function<bool()>& field) {
    ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({100.0f, 50.0f});
    ImGui::Begin("Login");
    const bool answer = field();
    ImGui::End();
    ImGui::Render();
    return answer;
  }
};

}  // namespace

TEST(TextField, OnATouchScreenTellsThePageItsPlacePasswordAndHint) {
  Frames frames;
  nanommo::TextFields fields;
  std::array<char, 129> password{};
  frames.Frame([&] {
    return nanommo::TextField(fields, true, "##password", "Secret", password,
                              ImGuiInputTextFlags_Password);
  });
  ASSERT_EQ(fields.shown().size(), 1u);
  const nanommo::ShownField& shown = fields.shown().front();
  EXPECT_TRUE(shown.password);
  EXPECT_EQ(shown.hint, "Secret");
  EXPECT_EQ(shown.text, "");
  // Inside its window, and as big as ImGui drew it.
  EXPECT_GE(shown.box.min.x, 100.0f);
  EXPECT_GE(shown.box.min.y, 50.0f);
  EXPECT_GT(shown.box.max.x - shown.box.min.x, 0.0f);
  EXPECT_GT(shown.box.max.y - shown.box.min.y, 0.0f);

  // And a field that isn't a password says so.
  fields.Clear();
  std::array<char, 17> name{};
  frames.Frame(
      [&] { return nanommo::TextField(fields, true, "##name", "", name, 0); });
  ASSERT_EQ(fields.shown().size(), 1u);
  EXPECT_FALSE(fields.shown().front().password);
}

TEST(TextField, ShowsWhatThePageTypedCutToItsLength) {
  Frames frames;
  nanommo::TextFields fields;
  std::array<char, 17> name{};
  const auto field = [&] {
    return nanommo::TextField(fields, true, "##name", "", name, 0);
  };
  frames.Frame(field);
  const ImGuiID id = fields.shown().front().id;
  fields.Typed(id, "arthur");
  fields.Clear();
  frames.Frame(field);
  EXPECT_EQ(std::string(name.data()), "arthur");
  EXPECT_EQ(fields.shown().front().text, "arthur");
  // 20 letters into a field of 16 and its zero.
  fields.Typed(id, "abcdefghijklmnopqrst");
  frames.Frame(field);
  EXPECT_EQ(std::string(name.data()), "abcdefghijklmnop");
}

TEST(TextField, AnEnterFromThePageEndsItOnce) {
  Frames frames;
  nanommo::TextFields fields;
  std::array<char, 129> say{};
  const auto field = [&] {
    return nanommo::TextField(fields, true, "##say", "", say,
                              ImGuiInputTextFlags_EnterReturnsTrue);
  };
  EXPECT_FALSE(frames.Frame(field));
  const ImGuiID id = fields.shown().front().id;
  // Another field's Enter isn't this one's.
  fields.Entered(id + 1);
  EXPECT_FALSE(frames.Frame(field));
  fields.Entered(id);
  EXPECT_TRUE(frames.Frame(field));
  EXPECT_FALSE(frames.Frame(field));
}

TEST(TextField, OnAComputerItsImGuisOwnAndThePageHearsNothing) {
  Frames frames;
  nanommo::TextFields fields;
  std::array<char, 17> name{};
  EXPECT_FALSE(frames.Frame([&] {
    return nanommo::TextField(fields, false, "##name", "", name, 0);
  }));
  EXPECT_TRUE(fields.shown().empty());
}
