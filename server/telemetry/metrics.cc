#include "server/telemetry/metrics.h"

#include <string>
#include <vector>

#include "common/protocol/version.h"

namespace nanommo {

namespace {

prometheus::Histogram::BucketBoundaries TimeBuckets() {
  return {0.0001, 0.00025, 0.0005, 0.001, 0.0025, 0.005, 0.01, 0.02,
          0.03,   0.04,    0.05,   0.075, 0.1,    0.25,  0.5,  1};
}

// Seconds, up to a full tick.
prometheus::Histogram::BucketBoundaries MonsterBuckets() {
  return {0.00001, 0.000025, 0.00005, 0.0001, 0.00025, 0.0005,
          0.001,   0.0025,   0.005,   0.01,   0.025,   0.05};
}

// Seconds.
prometheus::Histogram::BucketBoundaries StorageBuckets() {
  return {0.0005, 0.001, 0.0025, 0.005, 0.01, 0.025, 0.05,
          0.1,    0.25,  0.5,    1,     2.5,  5,     10};
}

// Seconds.
prometheus::Histogram::BucketBoundaries RelayBuckets() {
  return {0.001, 0.0025, 0.005, 0.01, 0.025, 0.05, 0.1, 0.25, 0.5, 1, 5, 30};
}

prometheus::Histogram::BucketBoundaries StoryBuckets() {
  return {0.25, 0.5, 1, 1.5, 2, 3, 4, 5, 7.5, 10};
}

// Bytes. A datagram has up to 1,200.
prometheus::Histogram::BucketBoundaries WorldBuckets() {
  return {250,  500,  1000, 1500,  2000,  2500,  3000,  4000,
          5000, 6000, 8000, 10000, 12000, 16000, 24000, 32000};
}

// Seconds, dominated by the password hash.
prometheus::Histogram::BucketBoundaries LoginBuckets() {
  return {0.05, 0.1, 0.25, 0.5, 1, 2.5, 5, 10};
}

}  // namespace

Metrics::Metrics()
    : registry_(std::make_shared<prometheus::Registry>()),
      players_(prometheus::BuildGauge()
                   .Name("nanommo_players_online")
                   .Help("Players connected to the server, by land")
                   .Register(*registry_)),
      copies_(prometheus::BuildGauge()
                  .Name("nanommo_copies")
                  .Help("Copies of each land the server runs, by land")
                  .Register(*registry_)),
      monsters_(prometheus::BuildGauge()
                    .Name("nanommo_monsters")
                    .Help("Living monsters in all copies of a land, by land")
                    .Register(*registry_)),
      tick_seconds_(prometheus::BuildHistogram()
                        .Name("nanommo_tick_duration_seconds")
                        .Help("Time spent in each tick")
                        .Register(*registry_)
                        .Add({}, TimeBuckets())),
      monsters_thinking_(prometheus::BuildGauge()
                             .Name("nanommo_monsters_thinking")
                             .Help("Monsters that thought in the last tick")
                             .Register(*registry_)
                             .Add({})),
      monsters_seconds_(prometheus::BuildHistogram()
                            .Name("nanommo_monsters_duration_seconds")
                            .Help("Time spent on the monsters, in each tick")
                            .Register(*registry_)
                            .Add({}, MonsterBuckets())),
      broadcast_seconds_(prometheus::BuildHistogram()
                             .Name("nanommo_broadcast_duration_seconds")
                             .Help("Time spent putting the worlds together and "
                                   "sending them, in each tick")
                             .Register(*registry_)
                             .Add({}, TimeBuckets())),
      delta_seconds_(prometheus::BuildHistogram()
                         .Name("nanommo_delta_duration_seconds")
                         .Help("Time spent finding what each client has of the "
                               "world already, in each tick")
                         .Register(*registry_)
                         .Add({}, TimeBuckets())),
      save_seconds_(prometheus::BuildHistogram()
                        .Name("nanommo_save_duration_seconds")
                        .Help("Time spent saving players, in each tick")
                        .Register(*registry_)
                        .Add({}, TimeBuckets())),
      bytes_sent_(prometheus::BuildCounter()
                      .Name("nanommo_bytes_sent_total")
                      .Help("Bytes queued to send to clients")
                      .Register(*registry_)
                      .Add({})),
      world_bytes_(prometheus::BuildHistogram()
                       .Name("nanommo_world_bytes")
                       .Help("Bytes in each client's world, each tick")
                       .Register(*registry_)
                       .Add({}, WorldBuckets())),
      pieces_(prometheus::BuildCounter()
                  .Name("nanommo_world_pieces_total")
                  .Help("Players and monsters in the worlds sent, by how "
                        "each went: whole, moved, still or held")
                  .Register(*registry_)),
      messages_received_(prometheus::BuildCounter()
                             .Name("nanommo_messages_received_total")
                             .Help("Messages received from clients")
                             .Register(*registry_)
                             .Add({})),
      chat_lines_(prometheus::BuildCounter()
                      .Name("nanommo_chat_lines_total")
                      .Help("Lines of chat, said, whispered, nearby or refused")
                      .Register(*registry_)),
      chat_relay_seconds_(
          prometheus::BuildHistogram()
              .Name("nanommo_chat_relay_duration_seconds")
              .Help("Time from another instance's chat going into Redis to "
                    "this one having it")
              .Register(*registry_)
              .Add({}, RelayBuckets())),
      stories_(prometheus::BuildCounter()
                   .Name("nanommo_stories_total")
                   .Help("Stories asked for, told, refused or failed")
                   .Register(*registry_)),
      story_seconds_(prometheus::BuildHistogram()
                         .Name("nanommo_story_duration_seconds")
                         .Help("Time from asking for a story until it is told")
                         .Register(*registry_)
                         .Add({}, StoryBuckets())),
      storage_seconds_(prometheus::BuildHistogram()
                           .Name("nanommo_storage_duration_seconds")
                           .Help("Time from asking the storage thread for a "
                                 "login or a MySQL change to the answer")
                           .Register(*registry_)
                           .Add({}, StorageBuckets())),
      dropped_(prometheus::BuildCounter()
                   .Name("nanommo_players_dropped_total")
                   .Help("Players let go of without saving them, by why")
                   .Register(*registry_)),
      war_kills_(prometheus::BuildCounter()
                     .Name("nanommo_war_kills_total")
                     .Help("Kills in guild wars, handed to the saver")
                     .Register(*registry_)
                     .Add({})),
      battle_kills_(
          prometheus::BuildCounter()
              .Name("nanommo_battle_kills_total")
              .Help("Kills in Campus Martius, by the killer's faction")
              .Register(*registry_)),
      captures_(prometheus::BuildCounter()
                    .Name("nanommo_captures_total")
                    .Help("Standards taken in Campus Martius, by the faction "
                          "that took them")
                    .Register(*registry_)),
      towers_taken_(prometheus::BuildCounter()
                        .Name("nanommo_towers_taken_total")
                        .Help("Towers taken in Campus Martius, by the faction "
                              "that took them")
                        .Register(*registry_)),
      field_seconds_(prometheus::BuildHistogram()
                         .Name("nanommo_field_duration_seconds")
                         .Help("Time spent on Campus Martius's field, in each "
                               "tick")
                         .Register(*registry_)
                         .Add({}, MonsterBuckets())),
      stalled_(prometheus::BuildCounter()
                   .Name("nanommo_clients_stalled_total")
                   .Help("Clients let go of with over a megabyte waiting to "
                         "be sent to them")
                   .Register(*registry_)
                   .Add({})) {
  // Shows which worlds a deploy has reached.
  prometheus::BuildGauge()
      .Name("nanommo_build_info")
      .Help("The server's version in the label, always 1")
      .Register(*registry_)
      .Add({{"version", std::string(kVersion)}})
      .Set(1);
  // Export from 0, or rate() would miss the first increment.
  for (const char* why : {"lease", "trade"}) {
    dropped_.Add({{"why", why}});
  }
  for (const char* how : {"whole", "moved", "still", "held"}) {
    pieces_.Add({{"how", how}});
  }
}

void Metrics::SetPlayers(std::string_view land, std::size_t count) {
  players_.Add({{"land", std::string(land)}}).Set(static_cast<double>(count));
}

void Metrics::SetCopies(std::string_view land, std::size_t count) {
  copies_.Add({{"land", std::string(land)}}).Set(static_cast<double>(count));
}

void Metrics::SetMonsters(std::string_view land, std::size_t count) {
  monsters_.Add({{"land", std::string(land)}}).Set(static_cast<double>(count));
}

void Metrics::ObserveTick(std::chrono::nanoseconds time) {
  tick_seconds_.Observe(std::chrono::duration<double>(time).count());
}

void Metrics::ObserveMonsters(std::size_t thinking,
                              std::chrono::nanoseconds time) {
  monsters_thinking_.Set(static_cast<double>(thinking));
  monsters_seconds_.Observe(std::chrono::duration<double>(time).count());
}

void Metrics::ObserveBroadcast(std::chrono::nanoseconds time,
                               std::chrono::nanoseconds delta) {
  broadcast_seconds_.Observe(std::chrono::duration<double>(time).count());
  delta_seconds_.Observe(std::chrono::duration<double>(delta).count());
}

void Metrics::ObserveSave(std::chrono::nanoseconds time) {
  save_seconds_.Observe(std::chrono::duration<double>(time).count());
}

void Metrics::AddBytesSent(std::size_t bytes) {
  bytes_sent_.Increment(static_cast<double>(bytes));
}

void Metrics::ObserveWorld(std::size_t bytes) {
  world_bytes_.Observe(static_cast<double>(bytes));
}

void Metrics::AddPieces(std::size_t whole, std::size_t moved, std::size_t still,
                        std::size_t held) {
  pieces_.Add({{"how", "whole"}}).Increment(static_cast<double>(whole));
  pieces_.Add({{"how", "moved"}}).Increment(static_cast<double>(moved));
  pieces_.Add({{"how", "still"}}).Increment(static_cast<double>(still));
  pieces_.Add({{"how", "held"}}).Increment(static_cast<double>(held));
}

void Metrics::AddMessageReceived() { messages_received_.Increment(); }

void Metrics::AddChatLine(const char* result) {
  chat_lines_.Add({{"result", result}}).Increment();
}

void Metrics::ObserveChatRelay(std::chrono::nanoseconds time) {
  chat_relay_seconds_.Observe(std::chrono::duration<double>(time).count());
}

void Metrics::AddStory(const char* result) {
  stories_.Add({{"result", result}}).Increment();
}

void Metrics::ObserveStory(std::chrono::nanoseconds time) {
  story_seconds_.Observe(std::chrono::duration<double>(time).count());
}

void Metrics::ObserveStorage(std::chrono::nanoseconds time) {
  storage_seconds_.Observe(std::chrono::duration<double>(time).count());
}

void Metrics::AddDropped(const char* why) {
  dropped_.Add({{"why", why}}).Increment();
}

void Metrics::AddWarKills(std::size_t count) {
  war_kills_.Increment(static_cast<double>(count));
}

void Metrics::CountFactions(const std::vector<std::string>& factions) {
  for (const std::string& faction : factions) {
    battle_kills_.Add({{"faction", faction}});
    captures_.Add({{"faction", faction}});
    towers_taken_.Add({{"faction", faction}});
  }
}

void Metrics::AddBattleKill(const std::string& faction) {
  battle_kills_.Add({{"faction", faction}}).Increment();
}

void Metrics::AddCapture(const std::string& faction) {
  captures_.Add({{"faction", faction}}).Increment();
}

void Metrics::AddTowerTaken(const std::string& faction) {
  towers_taken_.Add({{"faction", faction}}).Increment();
}

void Metrics::ObserveField(std::chrono::nanoseconds time) {
  field_seconds_.Observe(std::chrono::duration<double>(time).count());
}

void Metrics::AddStalled() { stalled_.Increment(); }

LoginMetrics::LoginMetrics()
    : registry_(std::make_shared<prometheus::Registry>()),
      seconds_(prometheus::BuildHistogram()
                   .Name("nanommo_login_duration_seconds")
                   .Help("Time to answer each request, by what came of it")
                   .Register(*registry_)),
      limited_(prometheus::BuildCounter()
                   .Name("nanommo_login_limited_total")
                   .Help("Logins and new accounts turned away for too many "
                         "tries, by the limit, per address or per account")
                   .Register(*registry_)) {
  // Export from 0, or rate() would miss the first increment.
  for (const char* result : {"ok", "refused", "failed"}) {
    seconds_.Add({{"result", result}}, LoginBuckets());
  }
  for (const char* per : {"address", "account"}) {
    limited_.Add({{"per", per}});
  }
  prometheus::BuildGauge()
      .Name("nanommo_build_info")
      .Help("The server's version in the label, always 1")
      .Register(*registry_)
      .Add({{"version", std::string(kVersion)}})
      .Set(1);
}

void LoginMetrics::ObserveRequest(const char* result,
                                  std::chrono::nanoseconds time) {
  seconds_.Add({{"result", result}}, LoginBuckets())
      .Observe(std::chrono::duration<double>(time).count());
}

void LoginMetrics::AddLimited(const char* per) {
  limited_.Add({{"per", per}}).Increment();
}

}  // namespace nanommo
