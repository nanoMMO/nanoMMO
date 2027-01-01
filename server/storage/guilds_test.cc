#include "server/storage/guilds.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

#include "server/login/accounts.h"
#include "server/login/characters.h"
#include "server/testing/test_services.h"

TEST(GuildRules, AcceptsGoodNamesOnly) {
  EXPECT_TRUE(nanommo::CheckGuildName("Iron Wolves").ok());
  EXPECT_TRUE(nanommo::CheckGuildName("Ash").ok());
  EXPECT_FALSE(nanommo::CheckGuildName("Io").ok());
  EXPECT_FALSE(nanommo::CheckGuildName("The Wolves of the Iron Hill").ok());
  EXPECT_FALSE(nanommo::CheckGuildName("Iron  Wolves").ok());
  EXPECT_FALSE(nanommo::CheckGuildName(" Iron Wolves").ok());
  EXPECT_FALSE(nanommo::CheckGuildName("Iron Wolves ").ok());
  EXPECT_FALSE(nanommo::CheckGuildName("Wolves!").ok());
  EXPECT_FALSE(nanommo::CheckGuildName("Clan 7").ok());
}

namespace {
class GuildsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    database_ = nanommo::testing::TestDatabase();
    redis_ = nanommo::testing::TestRedis();
    if (!database_ || !redis_) {
      GTEST_SKIP() << "set NANOMMO_MYSQL_HOST and NANOMMO_REDIS_HOST to test "
                      "against MySQL and Redis";
    }
    const absl::StatusOr<uint32_t> account =
        nanommo::Accounts(*database_).Create(name_, "hash");
    ASSERT_TRUE(account.ok()) << account.status();
    account_ = *account;
    nanommo::Characters characters(*database_);
    const absl::StatusOr<uint32_t> alice =
        characters.Create(*account, world_, name_);
    const absl::StatusOr<uint32_t> bob =
        characters.Create(*account, world_, name_ + "b");
    const absl::StatusOr<uint32_t> carol =
        characters.Create(*account, other_world_, name_);
    const absl::StatusOr<uint32_t> dave =
        characters.Create(*account, world_, name_ + "d");
    ASSERT_TRUE(alice.ok() && bob.ok() && carol.ok() && dave.ok());
    alice_ = *alice;
    bob_ = *bob;
    carol_ = *carol;
    dave_ = *dave;
  }

  void TearDown() override {
    if (redis_) {
      for (const uint32_t id : {alice_, bob_, carol_, dave_}) {
        EXPECT_TRUE(
            redis_->Command({"DEL", absl::StrCat("guild_invite:", id)}).ok());
      }
      const absl::StatusOr<std::vector<std::vector<std::string>>> asks =
          redis_->Pipeline({{"KEYS", absl::StrCat("war_ask:", world_, ":*")}});
      ASSERT_TRUE(asks.ok()) << asks.status();
      for (const std::string& ask : asks->front()) {
        EXPECT_TRUE(redis_->Command({"DEL", ask}).ok());
      }
    }
    if (database_) {
      EXPECT_TRUE(database_
                      ->Run("DELETE FROM guilds WHERE world IN (?, ?)",
                            {world_, other_world_})
                      .ok());
      EXPECT_TRUE(
          database_->Run("DELETE FROM accounts WHERE username = ?", {name_})
              .ok());
    }
  }

  absl::StatusOr<nanommo::War> AtWar(nanommo::Guilds& guilds) {
    for (const absl::Status& done :
         {guilds.Create(world_, alice_, "Iron Wolves").status(),
          guilds.Invite(alice_, bob_).status(), guilds.Accept(bob_).status(),
          guilds.Create(world_, dave_, "Stone Bears").status(),
          guilds.AskToWar(world_, alice_, "Stone Bears").status()}) {
      if (!done.ok()) {
        return done;
      }
    }
    return guilds.AskToWar(world_, dave_, "Iron Wolves");
  }

  absl::Status End(const nanommo::War& war) {
    return database_
        ->Run(
            "UPDATE guild_wars SET ends_at = NOW() - INTERVAL 1 SECOND "
            "WHERE id = ?",
            {absl::StrCat(war.id)})
        .status();
  }

  std::unique_ptr<nanommo::Database> database_;
  std::unique_ptr<nanommo::Redis> redis_;
  const std::string name_ = nanommo::testing::TestName();
  const std::string world_ = name_;
  const std::string other_world_ = name_ + "b";
  uint32_t account_ = 0;
  uint32_t alice_ = 0;
  uint32_t bob_ = 0;
  uint32_t carol_ = 0;
  uint32_t dave_ = 0;
};

}  // namespace

TEST_F(GuildsTest, FoundsAGuildItsFounderLeads) {
  nanommo::Guilds guilds(*database_, *redis_);
  EXPECT_TRUE(absl::IsNotFound(guilds.Of(alice_).status()));

  const absl::StatusOr<nanommo::Membership> founded =
      guilds.Create(world_, alice_, "Iron Wolves");
  ASSERT_TRUE(founded.ok()) << founded.status();
  EXPECT_EQ(founded->name, "Iron Wolves");
  EXPECT_EQ(founded->rank, nanommo::protocol::RANK_LEADER);

  const absl::StatusOr<nanommo::Membership> of = guilds.Of(alice_);
  ASSERT_TRUE(of.ok()) << of.status();
  EXPECT_EQ(of->guild, founded->guild);
  EXPECT_EQ(of->name, "Iron Wolves");
  EXPECT_EQ(of->rank, nanommo::protocol::RANK_LEADER);
}

TEST_F(GuildsTest, RefusesANameTakenInItsWorldWhateverItsCase) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());

  EXPECT_TRUE(absl::IsAlreadyExists(
      guilds.Create(world_, bob_, "IRON WOLVES").status()));
  EXPECT_TRUE(guilds.Create(other_world_, carol_, "Iron Wolves").ok());
}

TEST_F(GuildsTest, ACharacterFoundsOneGuildAtMost) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());

  EXPECT_TRUE(absl::IsAlreadyExists(
      guilds.Create(world_, alice_, "Stone Bears").status()));
  EXPECT_TRUE(guilds.Create(world_, bob_, "Stone Bears").ok());
}

TEST_F(GuildsTest, AnInvitationIsOneAtATimeAndTakenOnce) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());

  ASSERT_TRUE(guilds.Invite(alice_, bob_).ok());
  EXPECT_TRUE(absl::IsAlreadyExists(guilds.Invite(alice_, bob_).status()));
  const absl::StatusOr<nanommo::Membership> joined = guilds.Accept(bob_);
  ASSERT_TRUE(joined.ok()) << joined.status();
  EXPECT_EQ(joined->name, "Iron Wolves");
  EXPECT_EQ(joined->rank, nanommo::protocol::RANK_MEMBER);
  EXPECT_TRUE(absl::IsNotFound(guilds.Accept(bob_).status()));

  const absl::StatusOr<nanommo::Membership> of = guilds.Of(bob_);
  ASSERT_TRUE(of.ok());
  EXPECT_EQ(of->guild, joined->guild);
}

TEST_F(GuildsTest, MembersCantAskSomeoneIn) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Invite(alice_, bob_).ok());
  ASSERT_TRUE(guilds.Accept(bob_).ok());

  EXPECT_TRUE(absl::IsPermissionDenied(guilds.Invite(bob_, dave_).status()));
  EXPECT_TRUE(absl::IsNotFound(guilds.Invite(dave_, bob_).status()));
}

TEST_F(GuildsTest, ACharacterInAGuildCantJoinAnother) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Create(world_, bob_, "Stone Bears").ok());
  ASSERT_TRUE(guilds.Invite(alice_, bob_).ok());

  EXPECT_TRUE(absl::IsAlreadyExists(guilds.Accept(bob_).status()));
  EXPECT_EQ(guilds.Of(bob_)->name, "Stone Bears");
}

TEST_F(GuildsTest, SayingNoLetsAnotherGuildAsk) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Create(world_, dave_, "Stone Bears").ok());
  ASSERT_TRUE(guilds.Invite(alice_, bob_).ok());
  EXPECT_TRUE(absl::IsAlreadyExists(guilds.Invite(dave_, bob_).status()));

  ASSERT_TRUE(guilds.Decline(bob_).ok());
  ASSERT_TRUE(guilds.Invite(dave_, bob_).ok());
  const absl::StatusOr<nanommo::Membership> joined = guilds.Accept(bob_);
  ASSERT_TRUE(joined.ok()) << joined.status();
  EXPECT_EQ(joined->name, "Stone Bears");
}

TEST_F(GuildsTest, TheLeaderLeavingHandsTheGuildOn) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  for (const uint32_t joining : {bob_, dave_}) {
    ASSERT_TRUE(guilds.Invite(alice_, joining).ok());
    ASSERT_TRUE(guilds.Accept(joining).ok());
  }

  const absl::StatusOr<nanommo::Left> left = guilds.Leave(alice_);
  ASSERT_TRUE(left.ok()) << left.status();
  EXPECT_EQ(left->successor, bob_);
  EXPECT_FALSE(left->ended);
  EXPECT_TRUE(absl::IsNotFound(guilds.Of(alice_).status()));
  EXPECT_EQ(guilds.Of(bob_)->rank, nanommo::protocol::RANK_LEADER);
  EXPECT_EQ(guilds.Of(dave_)->rank, nanommo::protocol::RANK_MEMBER);
}

TEST_F(GuildsTest, TheLastOutEndsTheGuild) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());

  const absl::StatusOr<nanommo::Left> left = guilds.Leave(alice_);
  ASSERT_TRUE(left.ok()) << left.status();
  EXPECT_TRUE(left->ended);
  EXPECT_TRUE(absl::IsNotFound(guilds.Leave(alice_).status()));
  EXPECT_TRUE(guilds.Create(world_, bob_, "Iron Wolves").ok());
}

TEST_F(GuildsTest, DeletingTheLeaderHandsTheGuildOn) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Invite(alice_, bob_).ok());
  ASSERT_TRUE(guilds.Accept(bob_).ok());

  ASSERT_TRUE(nanommo::Characters(*database_).Delete(account_, alice_).ok());
  EXPECT_EQ(guilds.Of(bob_)->rank, nanommo::protocol::RANK_LEADER);
}

TEST_F(GuildsTest, TheRosterHasTheHighestRankFirstThenByName) {
  nanommo::Guilds guilds(*database_, *redis_);
  const absl::StatusOr<nanommo::Membership> founded =
      guilds.Create(world_, alice_, "Iron Wolves");
  ASSERT_TRUE(founded.ok());
  for (const uint32_t joining : {dave_, bob_}) {
    ASSERT_TRUE(guilds.Invite(alice_, joining).ok());
    ASSERT_TRUE(guilds.Accept(joining).ok());
  }

  const absl::StatusOr<std::vector<nanommo::protocol::GuildMember>> roster =
      guilds.Roster(founded->guild);
  ASSERT_TRUE(roster.ok()) << roster.status();
  ASSERT_EQ(roster->size(), 3u);
  EXPECT_EQ((*roster)[0].id(), alice_);
  EXPECT_EQ((*roster)[0].rank(), nanommo::protocol::RANK_LEADER);
  EXPECT_EQ((*roster)[1].id(), bob_);
  EXPECT_EQ((*roster)[2].id(), dave_);
  EXPECT_EQ((*roster)[2].level(), 1u);
  EXPECT_FALSE((*roster)[2].online());
}

TEST_F(GuildsTest, OnlyTheLeaderChangesRanks) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  for (const uint32_t joining : {bob_, dave_}) {
    ASSERT_TRUE(guilds.Invite(alice_, joining).ok());
    ASSERT_TRUE(guilds.Accept(joining).ok());
  }

  const absl::StatusOr<nanommo::Changed> promoted =
      guilds.SetRank(alice_, bob_, nanommo::protocol::RANK_OFFICER);
  ASSERT_TRUE(promoted.ok()) << promoted.status();
  EXPECT_EQ(promoted->player_name, name_ + "b");
  EXPECT_EQ(guilds.Of(bob_)->rank, nanommo::protocol::RANK_OFFICER);
  EXPECT_TRUE(absl::IsPermissionDenied(
      guilds.SetRank(bob_, dave_, nanommo::protocol::RANK_OFFICER).status()));
  EXPECT_TRUE(absl::IsNotFound(
      guilds.SetRank(alice_, carol_, nanommo::protocol::RANK_OFFICER)
          .status()));
  EXPECT_TRUE(absl::IsInvalidArgument(
      guilds.SetRank(alice_, bob_, nanommo::protocol::RANK_LEADER).status()));

  ASSERT_TRUE(
      guilds.SetRank(alice_, bob_, nanommo::protocol::RANK_MEMBER).ok());
  EXPECT_EQ(guilds.Of(bob_)->rank, nanommo::protocol::RANK_MEMBER);
}

TEST_F(GuildsTest, RanksSayWhoRemovesWhom) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  for (const uint32_t joining : {bob_, dave_}) {
    ASSERT_TRUE(guilds.Invite(alice_, joining).ok());
    ASSERT_TRUE(guilds.Accept(joining).ok());
  }
  ASSERT_TRUE(
      guilds.SetRank(alice_, bob_, nanommo::protocol::RANK_OFFICER).ok());

  EXPECT_TRUE(absl::IsPermissionDenied(guilds.Kick(dave_, bob_).status()));
  EXPECT_TRUE(absl::IsPermissionDenied(guilds.Kick(bob_, alice_).status()));
  const absl::StatusOr<nanommo::Changed> kicked = guilds.Kick(bob_, dave_);
  ASSERT_TRUE(kicked.ok()) << kicked.status();
  EXPECT_EQ(kicked->player_name, name_ + "d");
  EXPECT_TRUE(absl::IsNotFound(guilds.Of(dave_).status()));
  EXPECT_TRUE(guilds.Kick(alice_, bob_).ok());
}

TEST_F(GuildsTest, AKickAndALeaveAtOnceGoOneAfterTheOther) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Invite(alice_, bob_).ok());
  ASSERT_TRUE(guilds.Accept(bob_).ok());
  std::unique_ptr<nanommo::Database> other = nanommo::testing::TestDatabase();
  std::unique_ptr<nanommo::Redis> other_redis = nanommo::testing::TestRedis();
  ASSERT_TRUE(other && other_redis);
  nanommo::Guilds elsewhere(*other, *other_redis);

  absl::Status kicked;
  absl::Status left;
  std::thread kicking([&] { kicked = guilds.Kick(alice_, bob_).status(); });
  std::thread leaving([&] { left = elsewhere.Leave(bob_).status(); });
  kicking.join();
  leaving.join();

  EXPECT_NE(kicked.ok(), left.ok()) << kicked << " " << left;
  EXPECT_TRUE(absl::IsNotFound(kicked.ok() ? left : kicked));
  EXPECT_TRUE(absl::IsNotFound(guilds.Of(bob_).status()));
}

TEST_F(GuildsTest, OnlyTheLeaderDisbands) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Invite(alice_, bob_).ok());
  ASSERT_TRUE(guilds.Accept(bob_).ok());

  EXPECT_TRUE(absl::IsPermissionDenied(guilds.Disband(bob_).status()));
  const absl::StatusOr<nanommo::Left> ended = guilds.Disband(alice_);
  ASSERT_TRUE(ended.ok()) << ended.status();
  EXPECT_EQ(ended->name, "Iron Wolves");
  EXPECT_TRUE(absl::IsNotFound(guilds.Of(bob_).status()));
  EXPECT_TRUE(guilds.Create(world_, dave_, "Iron Wolves").ok());
}

TEST_F(GuildsTest, AGuildAsksAnotherToWarAndAskingBackIsAYes) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Create(world_, dave_, "Stone Bears").ok());

  const absl::StatusOr<nanommo::War> asked =
      guilds.AskToWar(world_, alice_, "stone bears");
  ASSERT_TRUE(asked.ok()) << asked.status();
  EXPECT_EQ(asked->id, 0u);
  EXPECT_EQ(asked->challenger_name, "Iron Wolves");
  EXPECT_EQ(asked->challenged_name, "Stone Bears");
  EXPECT_EQ(guilds.AskToWar(world_, alice_, "Stone Bears").status().message(),
            "You've asked Stone Bears already.");
  EXPECT_TRUE(guilds.Wars(world_)->empty());

  const absl::StatusOr<nanommo::War> war =
      guilds.AskToWar(world_, dave_, "Iron Wolves");
  ASSERT_TRUE(war.ok()) << war.status();
  EXPECT_NE(war->id, 0u);
  EXPECT_EQ(war->challenger_name, "Iron Wolves");
  EXPECT_EQ(war->challenged_name, "Stone Bears");
  const absl::StatusOr<std::vector<nanommo::War>> wars = guilds.Wars(world_);
  ASSERT_TRUE(wars.ok()) << wars.status();
  ASSERT_EQ(wars->size(), 1u);
  EXPECT_EQ(wars->front().id, war->id);
  EXPECT_EQ(wars->front().challenger, asked->challenger);
  EXPECT_EQ(wars->front().challenged, asked->challenged);
  EXPECT_EQ(wars->front().challenger_kills, 0u);
  EXPECT_EQ(wars->front().challenged_kills, 0u);
  EXPECT_GT(wars->front().left,
            nanommo::Guilds::kWarLength - std::chrono::seconds(5));
  EXPECT_LE(wars->front().left, nanommo::Guilds::kWarLength);
}

TEST_F(GuildsTest, OnlyTheLeaderTakesTheGuildToWar) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Create(world_, dave_, "Stone Bears").ok());
  ASSERT_TRUE(guilds.Invite(alice_, bob_).ok());
  ASSERT_TRUE(guilds.Accept(bob_).ok());
  ASSERT_TRUE(
      guilds.SetRank(alice_, bob_, nanommo::protocol::RANK_OFFICER).ok());

  EXPECT_TRUE(absl::IsPermissionDenied(
      guilds.AskToWar(world_, bob_, "Stone Bears").status()));
  EXPECT_TRUE(guilds.AskToWar(world_, alice_, "Stone Bears").ok());
}

TEST_F(GuildsTest, AsksAGuildOfThatNameInItsWorldAndNotItself) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Create(other_world_, carol_, "Stone Bears").ok());

  EXPECT_EQ(
      guilds.AskToWar(world_, alice_, "Stone Bears").status().message(),
      absl::StrCat("There's no guild called Stone Bears in ", world_, "."));
  EXPECT_TRUE(absl::IsInvalidArgument(
      guilds.AskToWar(world_, alice_, "Iron Wolves").status()));
  EXPECT_TRUE(
      absl::IsNotFound(guilds.AskToWar(world_, dave_, "Iron Wolves").status()));
  ASSERT_TRUE(guilds.Create(world_, dave_, "Stone Bears").ok());
  EXPECT_TRUE(guilds.AskToWar(world_, alice_, "Stone Bears").ok());
}

TEST_F(GuildsTest, AGuildIsInOneWarAtATimeUntilItsTimeIsUp) {
  nanommo::Guilds guilds(*database_, *redis_);
  ASSERT_TRUE(guilds.Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds.Create(world_, dave_, "Stone Bears").ok());
  ASSERT_TRUE(guilds.Create(world_, bob_, "Ash Hounds").ok());
  ASSERT_TRUE(guilds.AskToWar(world_, alice_, "Stone Bears").ok());
  const absl::StatusOr<nanommo::War> war =
      guilds.AskToWar(world_, dave_, "Iron Wolves");
  ASSERT_TRUE(war.ok()) << war.status();

  EXPECT_EQ(guilds.AskToWar(world_, bob_, "Iron Wolves").status().message(),
            "Iron Wolves is at war already.");
  EXPECT_EQ(guilds.AskToWar(world_, alice_, "Ash Hounds").status().message(),
            "Your guild is at war already.");

  ASSERT_TRUE(database_
                  ->Run("UPDATE guild_wars SET ends_at = NOW() - INTERVAL 1 "
                        "SECOND WHERE id = ?",
                        {absl::StrCat(war->id)})
                  .ok());
  EXPECT_TRUE(guilds.Wars(world_)->empty());
  EXPECT_TRUE(guilds.AskToWar(world_, bob_, "Iron Wolves").ok());
}

TEST_F(GuildsTest, RemembersTheScoreOfTheLastWar) {
  nanommo::Guilds guilds(*database_, *redis_);
  const absl::StatusOr<nanommo::War> war = AtWar(guilds);
  ASSERT_TRUE(war.ok()) << war.status();
  for (const uint32_t victim : {bob_, carol_}) {
    ASSERT_TRUE(
        database_
            ->Run("INSERT INTO war_kills (id, war, world, killer, victim, "
                  "guild, killed_at) VALUES (?, ?, ?, ?, ?, ?, NOW(3))",
                  {absl::StrCat(name_, victim), absl::StrCat(war->id), world_,
                   absl::StrCat(dave_), absl::StrCat(victim),
                   absl::StrCat(war->challenged)})
            .ok());
  }
  const auto ended = [&](int64_t seconds) {
    return database_
        ->Run(
            "UPDATE guild_wars SET ends_at = NOW() - INTERVAL ? SECOND "
            "WHERE id = ?",
            {absl::StrCat(seconds), absl::StrCat(war->id)})
        .status();
  };
  EXPECT_TRUE(absl::IsNotFound(guilds.LastWar(war->challenger).status()));
  ASSERT_TRUE(ended(1).ok());
  EXPECT_TRUE(absl::IsNotFound(guilds.LastWar(war->challenger).status()));

  ASSERT_TRUE(ended(nanommo::Guilds::kWarSettles.count() + 1).ok());

  for (const uint32_t guild : {war->challenger, war->challenged}) {
    const absl::StatusOr<nanommo::War> last = guilds.LastWar(guild);
    ASSERT_TRUE(last.ok()) << last.status();
    EXPECT_EQ(last->id, war->id);
    EXPECT_EQ(last->challenger_name, "Iron Wolves");
    EXPECT_EQ(last->challenger_kills, 0u);
    EXPECT_EQ(last->challenged_kills, 2u);
    EXPECT_GT(last->ends_at, 0);
  }
}

TEST_F(GuildsTest, TwoYesesAtOnceStartOneWar) {
  nanommo::Guilds guilds(*database_, *redis_);
  const absl::StatusOr<nanommo::Membership> wolves =
      guilds.Create(world_, alice_, "Iron Wolves");
  const absl::StatusOr<nanommo::Membership> bears =
      guilds.Create(world_, dave_, "Stone Bears");
  ASSERT_TRUE(wolves.ok() && bears.ok());
  for (const auto& [asking, asked] : {std::pair{wolves->guild, bears->guild},
                                      std::pair{bears->guild, wolves->guild}}) {
    ASSERT_TRUE(redis_
                    ->Command({"SET",
                               absl::StrCat("war_ask:", world_, ":", asking,
                                            ":", asked),
                               "1", "EX", "60"})
                    .ok());
  }
  std::unique_ptr<nanommo::Database> other = nanommo::testing::TestDatabase();
  std::unique_ptr<nanommo::Redis> other_redis = nanommo::testing::TestRedis();
  ASSERT_TRUE(other && other_redis);
  nanommo::Guilds elsewhere(*other, *other_redis);

  absl::Status wolves_said;
  absl::Status bears_said;
  std::thread wolves_saying([&] {
    wolves_said = guilds.AskToWar(world_, alice_, "Stone Bears").status();
  });
  std::thread bears_saying([&] {
    bears_said = elsewhere.AskToWar(world_, dave_, "Iron Wolves").status();
  });
  wolves_saying.join();
  bears_saying.join();

  EXPECT_NE(wolves_said.ok(), bears_said.ok())
      << wolves_said << " " << bears_said;
  EXPECT_TRUE(
      absl::IsFailedPrecondition(wolves_said.ok() ? bears_said : wolves_said));
  EXPECT_EQ(guilds.Wars(world_)->size(), 1u);
}

TEST_F(GuildsTest, NobodyLeavesAGuildAtWarUntilItsOver) {
  nanommo::Guilds guilds(*database_, *redis_);
  const absl::StatusOr<nanommo::War> war = AtWar(guilds);
  ASSERT_TRUE(war.ok()) << war.status();
  nanommo::Characters characters(*database_);

  const std::string refused =
      "Nobody leaves a guild at war until the war's over.";
  EXPECT_EQ(guilds.Leave(bob_).status().message(), refused);
  EXPECT_EQ(guilds.Leave(dave_).status().message(), refused);
  EXPECT_EQ(characters.Delete(account_, alice_).message(), refused);
  EXPECT_TRUE(guilds.Of(alice_).ok() && guilds.Of(bob_).ok() &&
              guilds.Of(dave_).ok());

  ASSERT_TRUE(End(*war).ok());
  EXPECT_TRUE(guilds.Leave(bob_).ok());
  EXPECT_TRUE(guilds.Leave(dave_).ok());
  EXPECT_TRUE(characters.Delete(account_, alice_).ok());
}

TEST_F(GuildsTest, NobodysRemovedFromAGuildAtWarNorIsItDisbanded) {
  nanommo::Guilds guilds(*database_, *redis_);
  const absl::StatusOr<nanommo::War> war = AtWar(guilds);
  ASSERT_TRUE(war.ok()) << war.status();

  EXPECT_EQ(guilds.Kick(alice_, bob_).status().message(),
            "Nobody's removed from a guild at war until the war's over.");
  const std::string refused =
      "A guild at war can't be disbanded until the war's over.";
  EXPECT_EQ(guilds.Disband(alice_).status().message(), refused);
  EXPECT_EQ(guilds.Disband(dave_).status().message(), refused);
  EXPECT_TRUE(guilds.Of(bob_).ok());
  EXPECT_EQ(guilds.Wars(world_)->size(), 1u);

  ASSERT_TRUE(End(*war).ok());
  EXPECT_TRUE(guilds.Kick(alice_, bob_).ok());
  EXPECT_TRUE(guilds.Disband(alice_).ok());
  EXPECT_TRUE(guilds.Disband(dave_).ok());
  EXPECT_TRUE(absl::IsNotFound(guilds.Of(dave_).status()));
}
