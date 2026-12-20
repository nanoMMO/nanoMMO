#include "server/telemetry/events.h"

#include <optional>
#include <string>

#include "absl/time/time.h"
#include "gtest/gtest.h"
#include "nlohmann/json.hpp"

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "server/world/world.h"

TEST(Events, MakesARowForClickHouse) {
  const nanommo::Event event{.kind = nanommo::Event::Kind::kLoot,
                             .player = "alice",
                             .land = 1,
                             .x = 1.5f,
                             .z = -2.0f,
                             .monster = 2,
                             .item = 7,
                             .count = 1};
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const std::string row = nanommo::Row(event, content, "Ember",
                                       absl::FromUnixMillis(1'793'318'400'123));

  // A line of its own, as JSONEachRow reads a row a line.
  EXPECT_EQ(row.find('\n'), std::string::npos);
  const nlohmann::json json = nlohmann::json::parse(row);
  EXPECT_EQ(json["time"], "2026-10-30 00:00:00.123");
  EXPECT_EQ(json["world"], "Ember");
  EXPECT_EQ(json["land"], "Ashlands");
  EXPECT_EQ(json["kind"], "loot");
  // By name, from the content, so that queries read it.
  EXPECT_EQ(json["what"], "Ash Buckler");
  EXPECT_EQ(json["player"], "alice");
  EXPECT_EQ(json["x"], 1.5);
  EXPECT_EQ(json["monster"], 2);
  EXPECT_EQ(json["item"], 7);
  EXPECT_EQ(json["count"], 1);
  EXPECT_EQ(json["quest"], 0);

  // What a player made, by its name too.
  const nanommo::Event crafted{
      .kind = nanommo::Event::Kind::kCraft, .item = 13, .count = 1};
  const nlohmann::json made = nlohmann::json::parse(nanommo::Row(
      crafted, content, "Ember", absl::FromUnixMillis(1'793'318'400'123)));
  EXPECT_EQ(made["kind"], "craft");
  EXPECT_EQ(made["what"], "Bone Sword");

  // A standard taken in Campus Martius, by the faction that took it.
  const nanommo::Event captured{.kind = nanommo::Event::Kind::kCapture,
                                .player = "alice",
                                .monster = 5,
                                .faction = 2};
  const nlohmann::json taken = nlohmann::json::parse(nanommo::Row(
      captured, content, "Ember", absl::FromUnixMillis(1'793'318'400'123)));
  EXPECT_EQ(taken["kind"], "capture");
  EXPECT_EQ(taken["what"], "Fortuna");
  EXPECT_EQ(taken["monster"], 5);

  // And a tower, the same way.
  const nanommo::Event razed{.kind = nanommo::Event::Kind::kTower,
                             .player = "alice",
                             .monster = 7,
                             .faction = 3};
  const nlohmann::json tower = nlohmann::json::parse(nanommo::Row(
      razed, content, "Ember", absl::FromUnixMillis(1'793'318'400'123)));
  EXPECT_EQ(tower["kind"], "tower");
  EXPECT_EQ(tower["what"], "Victoria");
  EXPECT_EQ(tower["monster"], 7);
}

TEST(Events, KeepsTheKillsForTheAnalyticsAndNotTheBlows) {
  EXPECT_TRUE(nanommo::ForAnalytics(nanommo::Event::Kind::kKill));
  EXPECT_TRUE(nanommo::ForAnalytics(nanommo::Event::Kind::kUse));
  EXPECT_TRUE(nanommo::ForAnalytics(nanommo::Event::Kind::kCraft));
  EXPECT_TRUE(nanommo::ForAnalytics(nanommo::Event::Kind::kCapture));
  EXPECT_TRUE(nanommo::ForAnalytics(nanommo::Event::Kind::kTower));
  EXPECT_FALSE(nanommo::ForAnalytics(nanommo::Event::Kind::kHit));
  EXPECT_FALSE(nanommo::ForAnalytics(nanommo::Event::Kind::kHeal));
}
