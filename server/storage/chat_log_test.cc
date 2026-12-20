#include "server/storage/chat_log.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

#include "server/testing/test_services.h"

namespace {

class ChatLogTest : public ::testing::Test {
 protected:
  void SetUp() override {
    redis_ = nanommo::testing::TestRedis();
    if (!redis_) {
      GTEST_SKIP() << "set NANOMMO_REDIS_HOST to test against Redis";
    }
  }

  void TearDown() override {
    if (redis_) {
      EXPECT_TRUE(
          redis_
              ->Command({"DEL", "chat:" + world_, "chat:" + world_ + ":guild:7",
                         "whispers:" + world_ + ":morgan"})
              .ok());
    }
  }

  static nanommo::protocol::Chat Line(const std::string& text) {
    nanommo::protocol::Chat line;
    line.set_name("Arthur");
    line.set_text(text);
    return line;
  }

  std::unique_ptr<nanommo::Redis> redis_;
  const std::string world_ = nanommo::testing::TestName();
};

}  // namespace

TEST_F(ChatLogTest, KeepsTheLastLinesOfTheWorldAndOfEachGuild) {
  nanommo::ChatLog log(*redis_);
  for (std::size_t said = 0; said < nanommo::ChatLog::kKept + 5; ++said) {
    ASSERT_TRUE(log.Keep(world_, Line(absl::StrCat(said))).ok());
  }
  ASSERT_TRUE(log.Keep(world_, Line("guild only"), 7).ok());
  const absl::StatusOr<std::vector<nanommo::protocol::Chat>> world =
      log.Earlier(world_);
  ASSERT_TRUE(world.ok()) << world.status();
  ASSERT_EQ(world->size(), nanommo::ChatLog::kKept);
  // Oldest first, the first five gone.
  EXPECT_EQ(world->front().text(), "5");
  EXPECT_EQ(world->back().text(), absl::StrCat(nanommo::ChatLog::kKept + 4));
  const absl::StatusOr<std::vector<nanommo::protocol::Chat>> guild =
      log.Earlier(world_, 7);
  ASSERT_TRUE(guild.ok());
  ASSERT_EQ(guild->size(), 1u);
  EXPECT_EQ(guild->front().text(), "guild only");
}

TEST_F(ChatLogTest, HandsTheWhispersThatWaitedOverOnce) {
  nanommo::ChatLog log(*redis_);
  ASSERT_TRUE(log.Wait(world_, "Morgan", Line("first")).ok());
  ASSERT_TRUE(log.Wait(world_, "MORGAN", Line("second")).ok());
  const absl::StatusOr<std::vector<nanommo::protocol::Chat>> waiting =
      log.TakeWaiting(world_, "morgan");
  ASSERT_TRUE(waiting.ok()) << waiting.status();
  ASSERT_EQ(waiting->size(), 2u);
  EXPECT_EQ(waiting->front().text(), "first");
  EXPECT_EQ(waiting->back().text(), "second");
  EXPECT_TRUE(log.TakeWaiting(world_, "Morgan").value().empty());
  // A day to wait.
  ASSERT_TRUE(log.Wait(world_, "Morgan", Line("later")).ok());
  const absl::StatusOr<std::string> ttl =
      redis_->Command({"TTL", "whispers:" + world_ + ":morgan"});
  ASSERT_TRUE(ttl.ok());
  EXPECT_GT(std::stoll(*ttl), nanommo::ChatLog::kWhispersWait - 60);
}
