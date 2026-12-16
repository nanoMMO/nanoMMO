#include "client/platform/files.h"

#include <chrono>
#include <filesystem>  // NOLINT(build/c++17)
#include <fstream>
#include <string>
#include <vector>

#include "gtest/gtest.h"

namespace {

TEST(Files, TheAppsFolderIsWhereItsFilesAre) {
  // The build copies the client's files beside the tests too.
  const std::string folder = nanommo::AppFolder();
  ASSERT_FALSE(folder.empty());
  // It ends in a separator, which is a backslash on Windows.
  EXPECT_TRUE(folder.ends_with('/') || folder.ends_with('\\')) << folder;
  EXPECT_TRUE(nanommo::Readable(folder + "fonts/AlegreyaSans-Medium.ttf"));
  EXPECT_TRUE(nanommo::Readable(folder + "content/items.txtpb"));
}

TEST(Files, AFileThatIsntThereCantBeRead) {
  EXPECT_FALSE(nanommo::Readable(nanommo::AppFolder() + "fonts/not-there.ttf"));
  EXPECT_FALSE(nanommo::Readable(""));
}

TEST(Files, AWatchSaysWhichContentFilesWereSavedTwiceASecond) {
  const std::filesystem::path folder =
      std::filesystem::path(testing::TempDir()) / "watched";
  std::filesystem::create_directories(folder);
  const std::filesystem::path items = folder / "items.txtpb";
  std::ofstream(items) << "items {}";
  nanommo::ContentWatch watch(folder.string());
  std::filesystem::last_write_time(
      items, std::filesystem::last_write_time(items) + std::chrono::seconds(1));
  EXPECT_TRUE(watch.Saved(0.2f).empty());
  EXPECT_EQ(watch.Saved(0.4f), std::vector<std::string>{"items.txtpb"});
  EXPECT_TRUE(watch.Saved(0.5f).empty());
}

}  // namespace
