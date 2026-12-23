#include "client/ui/settings.h"

#include <fstream>
#include <iterator>
#include <string>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/render/style.h"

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
                   .grass = nanommo::GrassDetail::kLow,
                   .poses = nanommo::Poses::kOnTwos},
      .ui = {.scale = 1.25f,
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

TEST(Settings, KeepsAnOlderHotbarApartUntilItIsConverted) {
  const std::string path = TestPath("nine.txtpb");
  MakeDirectory(GetDirectoryPath(path.c_str()));
  std::ofstream(path) << "ui { hotbar: [4, 0, 5] }";
  absl::StatusOr<nanommo::Settings> loaded = nanommo::LoadSettings(path);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_TRUE(loaded->ui.hotbar.empty());
  EXPECT_EQ(loaded->ui.hotbar_of_nine, (std::vector<uint32_t>{4, 0, 5}));

  loaded->ui.hotbar = {1, 4, 0, 5};
  loaded->ui.hotbar_of_nine.clear();
  ASSERT_TRUE(nanommo::SaveSettings(path, *loaded).ok());
  EXPECT_EQ(*nanommo::LoadSettings(path), *loaded);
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

TEST(Settings, KeepsTheWorldsLookByItsKey) {
  const std::string path = TestPath("style.txtpb");
  nanommo::Settings settings;
  settings.graphics.style = nanommo::StyleOf("inked");
  ASSERT_GT(settings.graphics.style, 0);
  ASSERT_TRUE(nanommo::SaveSettings(path, settings).ok());

  EXPECT_EQ(nanommo::LoadSettings(path)->graphics.style,
            settings.graphics.style);
  std::ifstream file(path);
  const std::string text((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
  EXPECT_NE(text.find("style: \"inked\""), std::string::npos) << text;
}

TEST(Settings, TakesTheGamesOwnLookForAKeyItDoesntKnow) {
  const std::string path = TestPath("unknown_style.txtpb");
  MakeDirectory(GetDirectoryPath(path.c_str()));
  std::ofstream(path) << "graphics { style: \"watercolor\" }";

  const absl::StatusOr<nanommo::Settings> loaded = nanommo::LoadSettings(path);

  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(loaded->graphics.style, 0);
}

TEST(Settings, SkipsALookThatAnOldFileKept) {
  const std::string path = TestPath("look.txtpb");
  MakeDirectory(GetDirectoryPath(path.c_str()));
  for (const char* look : {"LOOK_WOODCUT", "LOOK_WINE_AND_GOLD", "7"}) {
    std::ofstream(path) << "ui { scale: 1.25 look: " << look
                        << " minimap: false }";
    const absl::StatusOr<nanommo::Settings> loaded =
        nanommo::LoadSettings(path);
    ASSERT_TRUE(loaded.ok()) << loaded.status();
    EXPECT_EQ(loaded->ui.scale, 1.25f);
    EXPECT_FALSE(loaded->ui.minimap);
  }
  std::ofstream(path) << "ui { loook: LOOK_WOODCUT }";
  EXPECT_FALSE(nanommo::LoadSettings(path).ok());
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

TEST(Settings, KeepsWhoPlayedLastAndWhere) {
  const std::string path = TestPath("played.txtpb");
  nanommo::Settings settings;
  settings.servers.username = "adrian";
  settings.servers.world = "Ember";
  settings.servers.character = 11;
  ASSERT_TRUE(nanommo::SaveSettings(path, settings).ok());
  const absl::StatusOr<nanommo::Settings> loaded = nanommo::LoadSettings(path);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(loaded->servers, settings.servers);
}
