#include "client/platform/files.h"

#include <string>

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

}  // namespace
