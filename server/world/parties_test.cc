#include "server/world/parties.h"

#include <chrono>
#include <cstdint>

#include <gtest/gtest.h>
#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace {

constexpr uint32_t kAnna = 1;
constexpr uint32_t kBen = 2;
constexpr uint32_t kCleo = 3;

const nanommo::Parties::Time kNow{std::chrono::hours{1}};

TEST(Parties, AcceptingJoinsTheInviter) {
  nanommo::Parties parties;
  ASSERT_TRUE(parties.Invite(kAnna, kBen, kNow).ok());
  const absl::StatusOr<uint32_t> party = parties.Accept(kBen, kNow);
  ASSERT_TRUE(party.ok());
  EXPECT_EQ(parties.Of(kAnna), *party);
  EXPECT_EQ(parties.Of(kBen), *party);
}

TEST(Parties, AnInvitationEndsWhenTheInviterJoinsAnotherParty) {
  nanommo::Parties parties;
  ASSERT_TRUE(parties.Invite(kAnna, kBen, kNow).ok());
  ASSERT_TRUE(parties.Invite(kCleo, kAnna, kNow).ok());
  ASSERT_TRUE(parties.Accept(kAnna, kNow).ok());
  EXPECT_TRUE(absl::IsNotFound(parties.Accept(kBen, kNow).status()));
  EXPECT_EQ(parties.Of(kBen), 0u);
}

TEST(Parties, AnInvitationWaitsForThePlayerToLeaveTheirParty) {
  nanommo::Parties parties;
  parties.Start(kBen);
  ASSERT_TRUE(parties.Invite(kAnna, kBen, kNow).ok());
  EXPECT_TRUE(absl::IsFailedPrecondition(parties.Accept(kBen, kNow).status()));
  parties.Leave(kBen);
  EXPECT_TRUE(parties.Accept(kBen, kNow).ok());
}

}  // namespace
