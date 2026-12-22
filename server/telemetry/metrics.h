#ifndef NANOMMO_SERVER_TELEMETRY_METRICS_H_
#define NANOMMO_SERVER_TELEMETRY_METRICS_H_

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "prometheus/counter.h"
#include "prometheus/family.h"
#include "prometheus/gauge.h"
#include "prometheus/histogram.h"
#include "prometheus/registry.h"

namespace nanommo {

class Metrics {
 public:
  Metrics();

  void SetPlayers(std::string_view land, std::size_t count);

  void SetCopies(std::string_view land, std::size_t count);

  void ObserveTick(std::chrono::nanoseconds time);

  void ObserveMonsters(std::size_t thinking, std::chrono::nanoseconds time);

  /// Delta is the part spent finding what clients have already.
  void ObserveBroadcast(std::chrono::nanoseconds time,
                        std::chrono::nanoseconds delta);

  void ObserveSave(std::chrono::nanoseconds time);

  void AddBytesSent(std::size_t bytes);

  /// A client's world in a tick, its datagrams or its message over TCP.
  void ObserveWorld(std::size_t bytes);

  /// Sent whole, by id as the client has them, or by id over the budget.
  void AddPieces(std::size_t whole, std::size_t moved, std::size_t still,
                 std::size_t held);

  void AddMessageReceived();

  /// Said, whispered, nearby or refused.
  void AddChatLine(const char* result);

  /// Told, refused or failed.
  void AddStory(const char* result);

  void ObserveStory(std::chrono::nanoseconds time);

  /// "lease" or "trade".
  void AddDropped(const char* why);

  void AddWarKills(std::size_t count);

  /// Counts these factions from zero, for a rate to see the first kill.
  void CountFactions(const std::vector<std::string>& factions);

  void AddBattleKill(const std::string& faction);

  void AddCapture(const std::string& faction);

  void AddTowerTaken(const std::string& faction);

  void ObserveField(std::chrono::nanoseconds time);

  void AddStalled();

  const std::shared_ptr<prometheus::Registry>& registry() const {
    return registry_;
  }

 private:
  std::shared_ptr<prometheus::Registry> registry_;
  prometheus::Family<prometheus::Gauge>& players_;
  prometheus::Family<prometheus::Gauge>& copies_;
  prometheus::Histogram& tick_seconds_;
  prometheus::Gauge& monsters_thinking_;
  prometheus::Histogram& monsters_seconds_;
  prometheus::Histogram& broadcast_seconds_;
  prometheus::Histogram& delta_seconds_;
  prometheus::Histogram& save_seconds_;
  prometheus::Counter& bytes_sent_;
  prometheus::Histogram& world_bytes_;
  prometheus::Family<prometheus::Counter>& pieces_;
  prometheus::Counter& messages_received_;
  prometheus::Family<prometheus::Counter>& chat_lines_;
  prometheus::Family<prometheus::Counter>& stories_;
  prometheus::Histogram& story_seconds_;
  prometheus::Family<prometheus::Counter>& dropped_;
  prometheus::Counter& war_kills_;
  prometheus::Family<prometheus::Counter>& battle_kills_;
  prometheus::Family<prometheus::Counter>& captures_;
  prometheus::Family<prometheus::Counter>& towers_taken_;
  prometheus::Histogram& field_seconds_;
  prometheus::Counter& stalled_;
};

class LoginMetrics {
 public:
  LoginMetrics();

  /// Ok, refused for the player's mistakes, or failed for the servers'.
  void ObserveRequest(const char* result, std::chrono::nanoseconds time);

  void AddLimited(const char* per);

  const std::shared_ptr<prometheus::Registry>& registry() const {
    return registry_;
  }

 private:
  std::shared_ptr<prometheus::Registry> registry_;
  prometheus::Family<prometheus::Histogram>& seconds_;
  prometheus::Family<prometheus::Counter>& limited_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_TELEMETRY_METRICS_H_
