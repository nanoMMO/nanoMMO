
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

[[maybe_unused]] const ::testing::Environment* const kWorldFile =
    ::testing::AddGlobalTestEnvironment(new WorldFile);

}  // namespace
