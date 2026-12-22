#include "client/ui/settings.h"

#include <fstream>
#include <string>

#include <raylib.h>
#include "gtest/gtest.h"

namespace {
std::string TestPath(const std::string& name) {
  return testing::TempDir() + "settings/" + name;
}

}  // namespace

TEST(Settings, KeepsThemBetweenRuns) {
  const std::string path = TestPath("kept.txtpb");
  const nanommo::Settings settings = {
      .sound = {.master = 0.5f, .music = 0.25f, .muted = true},
      .graphics = {.bloom = false,
                   .antialias = false,
                   .day_night = false,
                   .weather = false,
                   .reflections = false,
                   .grass = nanommo::GrassDetail::kLow},
      .ui = {.scale = 1.25f,
             .look = nanommo::UiLook::kWoodcut,
             .minimap_turns = true,
             .chat_width = 420.0f,
             .chat_height = 260.0f,
             .chat_times = true,
             .hotbar = {3, 1, 2},
             .language = "ro"}};
  ASSERT_TRUE(nanommo::SaveSettings(path, settings).ok());
  const absl::Status again = nanommo::SaveSettings(path, settings);
  ASSERT_TRUE(again.ok()) << again;

  const absl::StatusOr<nanommo::Settings> loaded = nanommo::LoadSettings(path);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(*loaded, settings);
}

TEST(Settings, TakesTheDefaultsForWhatTheFileLeavesOut) {
  EXPECT_EQ(*nanommo::LoadSettings(TestPath("missing.txtpb")),
            nanommo::Settings());

  const std::string path = TestPath("music.txtpb");
  MakeDirectory(GetDirectoryPath(path.c_str()));
  std::ofstream(path) << "sound { music: 0.25 }";
  const absl::StatusOr<nanommo::Settings> loaded = nanommo::LoadSettings(path);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(loaded->sound.music, 0.25f);
  EXPECT_EQ(loaded->sound.master, nanommo::SoundSettings().master);
  EXPECT_EQ(loaded->graphics, nanommo::GraphicsSettings());
  EXPECT_EQ(loaded->ui, nanommo::InterfaceSettings());

  std::ofstream(path) << "sound { musik: 0.25 }";
  EXPECT_FALSE(nanommo::LoadSettings(path).ok());
}

TEST(Settings, KeepsTheGrassOff) {
  const std::string path = TestPath("grass.txtpb");
  nanommo::Settings settings;
  settings.graphics.grass = nanommo::GrassDetail::kOff;
  ASSERT_TRUE(nanommo::SaveSettings(path, settings).ok());
  EXPECT_EQ(nanommo::LoadSettings(path)->graphics.grass,
            nanommo::GrassDetail::kOff);
}

TEST(Settings, StartsInTheModernLookAndKeepsItForOneItDoesntKnow) {
  EXPECT_EQ(nanommo::Settings().ui.look, nanommo::UiLook::kModern);
  const std::string path = TestPath("look.txtpb");
  MakeDirectory(GetDirectoryPath(path.c_str()));
  std::ofstream(path) << "ui { look: LOOK_WOODCUT }";
  EXPECT_EQ(nanommo::LoadSettings(path)->ui.look, nanommo::UiLook::kWoodcut);
  std::ofstream(path) << "ui { look: 7 }";
  EXPECT_EQ(nanommo::LoadSettings(path)->ui.look, nanommo::UiLook::kModern);
  std::ofstream(path) << "ui { look: LOOK_WINE_AND_GOLD }";
  EXPECT_EQ(nanommo::LoadSettings(path)->ui.look,
            nanommo::UiLook::kWineAndGold);
}

TEST(Settings, KeepsTheVolumesBetweenNothingAndFull) {
  const std::string path = TestPath("loud.txtpb");
  MakeDirectory(GetDirectoryPath(path.c_str()));
  std::ofstream(path) << "sound { master: 5 music: -1 }";
  const absl::StatusOr<nanommo::Settings> loaded = nanommo::LoadSettings(path);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(loaded->sound.master, 1.0f);
  EXPECT_EQ(loaded->sound.music, 0.0f);

  std::ofstream(path) << "sound { music: nan }";
  const absl::StatusOr<nanommo::Settings> odd = nanommo::LoadSettings(path);
  ASSERT_TRUE(odd.ok()) << odd.status();
  EXPECT_EQ(odd->sound.music, nanommo::SoundSettings().music);
}

TEST(Settings, KeepsTheLastAddressALoginSucceededAt) {
  const std::string path = TestPath("servers.txtpb");
  ASSERT_TRUE(nanommo::SaveSettings(path, nanommo::Settings()).ok());
  EXPECT_EQ(nanommo::LoadSettings(path)->servers.last, "");

  nanommo::Settings settings;
  settings.servers.last = "play.example.com:7800";
  ASSERT_TRUE(nanommo::SaveSettings(path, settings).ok());
  const absl::StatusOr<nanommo::Settings> loaded = nanommo::LoadSettings(path);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(loaded->servers.last, "play.example.com:7800");
}
