// Reads the world file before a test binary's tests, for the code that goes
// by a land's place in Lands(), its gates or its biome in tests that read no
// content of their own. A test binary that has it in its sources defines
// NANOMMO_CONTENT, the content folder.

#include "gtest/gtest.h"

#include "common/content/world.h"

namespace {

class WorldFile : public ::testing::Environment {
 public:
  void SetUp() override {
    const auto world = nanommo::ReadWorld(NANOMMO_CONTENT);
    ASSERT_TRUE(world.ok()) << world.status();
  }
};

[[maybe_unused]] ::testing::Environment* const kWorldFile =
    ::testing::AddGlobalTestEnvironment(new WorldFile);

}  // namespace
