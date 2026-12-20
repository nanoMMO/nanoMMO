#include "server/world/battles.h"

#include <cstdint>
#include <memory>
#include <string>

#include "absl/status/statusor.h"
#include "absl/strings/numbers.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "gtest/gtest.h"

#include "server/testing/test_services.h"

namespace {

class BattlesTest : public ::testing::Test {
 protected:
  void SetUp() override {
    redis_ = nanommo::testing::TestRedis();
    if (!redis_) {
      GTEST_SKIP() << "set NANOMMO_REDIS_HOST to test against Redis";
    }
  }

  void TearDown() override {
    if (redis_) {
      EXPECT_TRUE(redis_->Command({"DEL", "campus:" + world_}).ok());
    }
  }

  std::unique_ptr<nanommo::Redis> redis_;
  const std::string world_ = nanommo::testing::TestName();
};

}  // namespace

TEST_F(BattlesTest, AnAdminsCallLastsUntilItsOver) {
  nanommo::Battles battles(*redis_);
  EXPECT_EQ(battles.Called(world_).value_or(-1), 0);

  // Called for ten minutes, until then, which Redis keeps it for.
  const int64_t now = absl::ToUnixSeconds(absl::Now());
  ASSERT_TRUE(battles.Call(world_, now + 600).ok());
  EXPECT_EQ(battles.Called(world_).value_or(-1), now + 600);
  int64_t left = 0;
  ASSERT_TRUE(absl::SimpleAtoi(
      redis_->Command({"TTL", "campus:" + world_}).value_or(""), &left));
  EXPECT_GT(left, 590);
  EXPECT_LE(left, 600);

  // A call that's over is gone, as Redis drops it.
  ASSERT_TRUE(battles.Call(world_, now - 1).ok());
  EXPECT_EQ(battles.Called(world_).value_or(-1), 0);
}

TEST_F(BattlesTest, SaysWhatsWrongWithACallThatIsntATime) {
  ASSERT_TRUE(redis_->Command({"SET", "campus:" + world_, "soon"}).ok());
  nanommo::Battles battles(*redis_);
  EXPECT_EQ(battles.Called(world_).status().message(),
            "campus:" + world_ + " is soon, which isn't a time");
}
