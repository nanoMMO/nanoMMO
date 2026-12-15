#include "server/login/consul.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "server/testing/test_services.h"

using nanommo::protocol::WorldListing;

TEST(ConsulTest, ListsEachWorldsNewestInstanceUntilItDeregisters) {
  const char* host = std::getenv("NANOMMO_CONSUL_HOST");
  if (host == nullptr) {
    GTEST_SKIP() << "set NANOMMO_CONSUL_HOST to test against Consul";
  }
  nanommo::Consul consul(host);
  const std::string name = nanommo::testing::TestName();
  const nanommo::WorldRegistration older = {.name = name,
                                            .public_host = "example.test",
                                            .port = 7000,
                                            .metrics_port = 9000,
                                            .players = 12,
                                            .content = 0xfedcba9876543210,
                                            .started = 100};
  nanommo::WorldRegistration newer = older;
  newer.port = 7010;
  newer.players = 0;
  newer.started = 200;
  ASSERT_TRUE(consul.Register(older).ok());
  ASSERT_TRUE(consul.Register(newer).ok());

  // Both instances are up, and the world is listed once, at the newer one.
  const absl::StatusOr<std::vector<WorldListing>> listed = consul.Worlds();
  ASSERT_TRUE(listed.ok()) << listed.status();
  EXPECT_EQ(std::ranges::count(*listed, name, &WorldListing::name), 1);
  const auto world = std::ranges::find(*listed, name, &WorldListing::name);
  ASSERT_NE(world, listed->end());
  EXPECT_EQ(world->host(), "example.test");
  EXPECT_EQ(world->port(), 7010u);
  EXPECT_EQ(world->players(), 0u);
  EXPECT_EQ(world->content(), 0xfedcba9876543210u);

  ASSERT_TRUE(consul.Deregister(nanommo::InstanceId(newer)).ok());
  const absl::StatusOr<std::vector<WorldListing>> older_left = consul.Worlds();
  ASSERT_TRUE(older_left.ok()) << older_left.status();
  const auto back = std::ranges::find(*older_left, name, &WorldListing::name);
  ASSERT_NE(back, older_left->end());
  EXPECT_EQ(back->port(), 7000u);

  ASSERT_TRUE(consul.Deregister(nanommo::InstanceId(older)).ok());
  const absl::StatusOr<std::vector<WorldListing>> left = consul.Worlds();
  ASSERT_TRUE(left.ok()) << left.status();
  EXPECT_EQ(std::ranges::find(*left, name, &WorldListing::name), left->end());
}

TEST(ConsulTest, ListsEachInstanceWithItsOwnAddress) {
  const char* host = std::getenv("NANOMMO_CONSUL_HOST");
  if (host == nullptr) {
    GTEST_SKIP() << "set NANOMMO_CONSUL_HOST to test against Consul";
  }
  nanommo::Consul consul(host);
  const nanommo::WorldRegistration world = {
      .name = nanommo::testing::TestName(),
      .public_host = "example.test",
      .port = 7020,
      .metrics_port = 9020,
      .players = 0,
      .content = 0,
      .started = 100};
  ASSERT_TRUE(consul.Register(world).ok());
  const auto listed = [&consul] {
    const absl::StatusOr<std::vector<nanommo::WorldInstance>> instances =
        consul.Instances();
    EXPECT_TRUE(instances.ok()) << instances.status();
    if (!instances.ok()) {
      return std::optional<std::string>();
    }
    for (const nanommo::WorldInstance& instance : *instances) {
      if (instance.public_host == "example.test" && instance.port == 7020) {
        return std::optional<std::string>(instance.address);
      }
    }
    return std::optional<std::string>();
  };

  // Its own address is the one Consul sees it at, not the public one.
  const std::optional<std::string> address = listed();
  ASSERT_TRUE(address.has_value());
  EXPECT_FALSE(address->empty());
  EXPECT_NE(*address, "example.test");

  ASSERT_TRUE(consul.Deregister(nanommo::InstanceId(world)).ok());
  EXPECT_FALSE(listed().has_value());
}

TEST(ConsulTest, FindsEachWorldsCampusMartiusApartFromTheWorld) {
  const char* host = std::getenv("NANOMMO_CONSUL_HOST");
  if (host == nullptr) {
    GTEST_SKIP() << "set NANOMMO_CONSUL_HOST to test against Consul";
  }
  nanommo::Consul consul(host);
  const std::string name = nanommo::testing::TestName();
  const nanommo::WorldRegistration world = {.name = name,
                                            .public_host = "example.test",
                                            .port = 7030,
                                            .metrics_port = 9030,
                                            .started = 100};
  // Its Campus Martius started after it, open until 19:30 on 23 November 2026.
  nanommo::WorldRegistration campus = world;
  campus.port = 7032;
  campus.metrics_port = 9032;
  campus.started = 200;
  campus.campus = true;
  campus.closes = 1795462200;
  ASSERT_TRUE(consul.Register(world).ok());
  ASSERT_TRUE(consul.Register(campus).ok());

  // The world is listed at its own instance, though the campus is newer.
  const absl::StatusOr<std::vector<WorldListing>> listed = consul.Worlds();
  ASSERT_TRUE(listed.ok()) << listed.status();
  EXPECT_EQ(std::ranges::count(*listed, name, &WorldListing::name), 1);
  const auto found = std::ranges::find(*listed, name, &WorldListing::name);
  ASSERT_NE(found, listed->end());
  EXPECT_EQ(found->port(), 7030u);

  // Its world's servers find it by the world's name, with when it closes.
  const absl::StatusOr<std::optional<nanommo::CampusListing>> field =
      consul.Campus(name);
  ASSERT_TRUE(field.ok()) << field.status();
  ASSERT_TRUE(field->has_value());
  EXPECT_EQ((*field)->host, "example.test");
  EXPECT_EQ((*field)->port, 7032);
  EXPECT_EQ((*field)->closes, 1795462200);
  EXPECT_EQ(consul.Campus("Elsewhere").value_or(std::nullopt), std::nullopt);

  // The gateway lets a page reach it, as players go there from their world.
  const absl::StatusOr<std::vector<nanommo::WorldInstance>> instances =
      consul.Instances();
  ASSERT_TRUE(instances.ok()) << instances.status();
  EXPECT_TRUE(std::ranges::any_of(
      *instances, [](const nanommo::WorldInstance& instance) {
        return instance.public_host == "example.test" && instance.port == 7032;
      }));

  ASSERT_TRUE(consul.Deregister(nanommo::InstanceId(campus)).ok());
  ASSERT_TRUE(consul.Deregister(nanommo::InstanceId(world)).ok());
  EXPECT_EQ(consul.Campus(name).value_or(std::nullopt), std::nullopt);
}
