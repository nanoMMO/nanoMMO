#include "server/telemetry/metrics.h"

#include <chrono>
#include <string>

#include "gtest/gtest.h"
#include "prometheus/text_serializer.h"

namespace {
std::string Scrape(const nanommo::Metrics& metrics) {
  return prometheus::TextSerializer().Serialize(metrics.registry()->Collect());
}

bool Has(const std::string& text, const std::string& line) {
  return text.find(line + "\n") != std::string::npos;
}

}  // namespace

TEST(Metrics, PutsEachTickInItsBucket) {
  nanommo::Metrics metrics;
  metrics.ObserveTick(std::chrono::microseconds(300));
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(Has(text, "nanommo_tick_duration_seconds_count 1"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_tick_duration_seconds_bucket{le="0.00025"} 0)"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_tick_duration_seconds_bucket{le="0.0005"} 1)"));
}

TEST(Metrics, KeepsTicksOverTheBudgetApart) {
  nanommo::Metrics metrics;
  metrics.ObserveTick(std::chrono::milliseconds(60));
  metrics.ObserveTick(std::chrono::milliseconds(300));
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(
      Has(text, R"(nanommo_tick_duration_seconds_bucket{le="0.05"} 0)"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_tick_duration_seconds_bucket{le="0.075"} 1)"));
  EXPECT_TRUE(Has(text, R"(nanommo_tick_duration_seconds_bucket{le="0.5"} 2)"));
}

TEST(Metrics, KeepsTheMonstersOfEachLand) {
  nanommo::Metrics metrics;
  metrics.SetMonsters("Meadows", 310);
  metrics.SetMonsters("Crypt", 42);
  metrics.SetMonsters("Meadows", 309);
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(Has(text, R"(nanommo_monsters{land="Meadows"} 309)"));
  EXPECT_TRUE(Has(text, R"(nanommo_monsters{land="Crypt"} 42)"));
}

TEST(Metrics, KeepsHowManyMonstersThoughtAndHowLongTheyTook) {
  nanommo::Metrics metrics;
  metrics.ObserveMonsters(247, std::chrono::microseconds(300));
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(Has(text, "nanommo_monsters_thinking 247"));
  EXPECT_TRUE(Has(text, "nanommo_monsters_duration_seconds_count 1"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_monsters_duration_seconds_bucket{le="0.00025"} 0)"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_monsters_duration_seconds_bucket{le="0.0005"} 1)"));
}

TEST(Metrics, KeepsTheBroadcastsTimeAndTheDeltasPartOfIt) {
  nanommo::Metrics metrics;
  metrics.ObserveBroadcast(std::chrono::milliseconds(25),
                           std::chrono::milliseconds(15));
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(Has(text, "nanommo_broadcast_duration_seconds_count 1"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_broadcast_duration_seconds_bucket{le="0.02"} 0)"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_broadcast_duration_seconds_bucket{le="0.03"} 1)"));
  EXPECT_TRUE(Has(text, "nanommo_delta_duration_seconds_count 1"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_delta_duration_seconds_bucket{le="0.01"} 0)"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_delta_duration_seconds_bucket{le="0.02"} 1)"));
}

TEST(Metrics, CountsThePlayersDroppedByWhy) {
  nanommo::Metrics metrics;
  const std::string before = Scrape(metrics);
  EXPECT_TRUE(Has(before, R"(nanommo_players_dropped_total{why="lease"} 0)"));
  EXPECT_TRUE(Has(before, R"(nanommo_players_dropped_total{why="trade"} 0)"));
  metrics.AddDropped("lease");
  metrics.AddDropped("lease");
  metrics.AddDropped("trade");
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(Has(text, R"(nanommo_players_dropped_total{why="lease"} 2)"));
  EXPECT_TRUE(Has(text, R"(nanommo_players_dropped_total{why="trade"} 1)"));
}

TEST(Metrics, PutsEachClientsWorldInItsBucket) {
  nanommo::Metrics metrics;
  metrics.ObserveWorld(2300);
  metrics.ObserveWorld(9000);
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(Has(text, "nanommo_world_bytes_count 2"));
  EXPECT_TRUE(Has(text, "nanommo_world_bytes_sum 11300"));
  EXPECT_TRUE(Has(text, R"(nanommo_world_bytes_bucket{le="2000"} 0)"));
  EXPECT_TRUE(Has(text, R"(nanommo_world_bytes_bucket{le="2500"} 1)"));
  EXPECT_TRUE(Has(text, R"(nanommo_world_bytes_bucket{le="8000"} 1)"));
  EXPECT_TRUE(Has(text, R"(nanommo_world_bytes_bucket{le="10000"} 2)"));
}

TEST(Metrics, CountsThePiecesByHowTheyWent) {
  nanommo::Metrics metrics;
  const std::string before = Scrape(metrics);
  EXPECT_TRUE(Has(before, R"(nanommo_world_pieces_total{how="held"} 0)"));
  metrics.AddPieces(250, 5, 17, 0);
  metrics.AddPieces(80, 6, 20, 150);
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(Has(text, R"(nanommo_world_pieces_total{how="whole"} 330)"));
  EXPECT_TRUE(Has(text, R"(nanommo_world_pieces_total{how="moved"} 11)"));
  EXPECT_TRUE(Has(text, R"(nanommo_world_pieces_total{how="still"} 37)"));
  EXPECT_TRUE(Has(text, R"(nanommo_world_pieces_total{how="held"} 150)"));
}

TEST(Metrics, CountsCampusMartiussKillsAndCapturesByFaction) {
  nanommo::Metrics metrics;
  metrics.CountFactions({"Concordia", "Fortuna"});
  const std::string before = Scrape(metrics);
  EXPECT_TRUE(
      Has(before, R"(nanommo_battle_kills_total{faction="Fortuna"} 0)"));
  EXPECT_TRUE(Has(before, R"(nanommo_captures_total{faction="Fortuna"} 0)"));
  metrics.AddBattleKill("Concordia");
  metrics.AddBattleKill("Concordia");
  metrics.AddCapture("Fortuna");
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(
      Has(text, R"(nanommo_battle_kills_total{faction="Concordia"} 2)"));
  EXPECT_TRUE(Has(text, R"(nanommo_battle_kills_total{faction="Fortuna"} 0)"));
  EXPECT_TRUE(Has(text, R"(nanommo_captures_total{faction="Concordia"} 0)"));
  EXPECT_TRUE(Has(text, R"(nanommo_captures_total{faction="Fortuna"} 1)"));
}

TEST(Metrics, CountsTheTowersTakenByFaction) {
  nanommo::Metrics metrics;
  metrics.CountFactions({"Concordia", "Fortuna"});
  EXPECT_TRUE(Has(Scrape(metrics),
                  R"(nanommo_towers_taken_total{faction="Concordia"} 0)"));
  metrics.AddTowerTaken("Fortuna");
  metrics.AddTowerTaken("Fortuna");
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(
      Has(text, R"(nanommo_towers_taken_total{faction="Concordia"} 0)"));
  EXPECT_TRUE(Has(text, R"(nanommo_towers_taken_total{faction="Fortuna"} 2)"));
}

TEST(Metrics, KeepsHowLongTheFieldTook) {
  nanommo::Metrics metrics;
  metrics.ObserveField(std::chrono::microseconds(40));
  const std::string text = Scrape(metrics);

  EXPECT_TRUE(Has(text, "nanommo_field_duration_seconds_count 1"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_field_duration_seconds_bucket{le="2.5e-05"} 0)"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_field_duration_seconds_bucket{le="5e-05"} 1)"));
}

TEST(LoginMetrics, PutsEachRequestInItsBucketByWhatCameOfIt) {
  nanommo::LoginMetrics metrics;
  metrics.ObserveRequest("ok", std::chrono::milliseconds(60));
  metrics.ObserveRequest("failed", std::chrono::seconds(7));
  const std::string text =
      prometheus::TextSerializer().Serialize(metrics.registry()->Collect());

  EXPECT_TRUE(
      Has(text,
          R"(nanommo_login_duration_seconds_bucket{result="ok",le="0.05"} 0)"));
  EXPECT_TRUE(
      Has(text,
          R"(nanommo_login_duration_seconds_bucket{result="ok",le="0.1"} 1)"));
  EXPECT_TRUE(Has(
      text,
      R"(nanommo_login_duration_seconds_bucket{result="failed",le="5"} 0)"));
  EXPECT_TRUE(Has(
      text,
      R"(nanommo_login_duration_seconds_bucket{result="failed",le="10"} 1)"));
  EXPECT_TRUE(
      Has(text, R"(nanommo_login_duration_seconds_count{result="refused"} 0)"));
}
