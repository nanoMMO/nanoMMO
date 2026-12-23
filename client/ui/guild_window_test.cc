#include "client/ui/guild_window.h"

#include <deque>

#include "gtest/gtest.h"

#include "common/protocol/nanommo.pb.h"

TEST(GuildWindow, SaysHowLongAWarHasLeftInMinutesAndSeconds) {
  EXPECT_EQ(nanommo::TimeLeft(1800), "30:00");
  EXPECT_EQ(nanommo::TimeLeft(1745), "29:05");
  EXPECT_EQ(nanommo::TimeLeft(59), "0:59");
  EXPECT_EQ(nanommo::TimeLeft(0), "0:00");
}

TEST(GuildWindow, CountsAWarDownBetweenTheServersMessages) {
  nanommo::WarClock clock;
  nanommo::protocol::GuildWar war;
  war.set_left(1800);
  EXPECT_EQ(clock.Left(war, 100.0), 1800);
  EXPECT_EQ(clock.Left(war, 112.5), 1788);
  war.set_left(1779);
  EXPECT_EQ(clock.Left(war, 121.0), 1779);
  EXPECT_EQ(clock.Left(war, 122.0), 1778);
  EXPECT_EQ(clock.Left(war, 9000.0), 0);
}

TEST(GuildWindow, ShowsTheLeaderAnAskForAWarForAMinute) {
  std::deque<nanommo::protocol::Chat> chat(3);
  chat[0].set_at(1000);
  chat[1].set_at(1010);
  chat[1].mutable_message()->set_text(
      "$0 asks $1 to war. Your leader types /war $0 to say yes.");
  chat[1].mutable_message()->add_args()->set_name("Blue");
  chat[2].set_at(1020);
  nanommo::protocol::Guild yours;
  yours.set_rank(nanommo::protocol::RANK_OFFICER);
  EXPECT_EQ(nanommo::WarAsk(chat, yours, 1030), nullptr);
  yours.set_rank(nanommo::protocol::RANK_LEADER);
  EXPECT_EQ(nanommo::WarAsk(chat, yours, 1030), &chat[1]);
  EXPECT_EQ(nanommo::WarAsk(chat, yours, 1070), nullptr);
  yours.mutable_war()->set_enemy("Blue");
  EXPECT_EQ(nanommo::WarAsk(chat, yours, 1030), nullptr);
}
