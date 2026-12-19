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

  /// How many copies of the land the server runs.
  void SetCopies(std::string_view land, std::size_t count);

  void ObserveTick(std::chrono::nanoseconds time);

  /// How many monsters thought in a tick, in all the copies, and how long
  /// they took.
  void ObserveMonsters(std::size_t thinking, std::chrono::nanoseconds time);

  /// How long putting the worlds together and sending them took in a tick,
  /// and the part of that spent finding what each client has already.
  void ObserveBroadcast(std::chrono::nanoseconds time,
                        std::chrono::nanoseconds delta);

  void ObserveSave(std::chrono::nanoseconds time);

  void AddBytesSent(std::size_t bytes);

  /// The bytes of a client's world in a tick: its datagrams, each with the
  /// client's own part, or its message over TCP.
  void ObserveWorld(std::size_t bytes);

  /// The players and monsters in the worlds of a tick, by how each went:
  /// whole, by its id as the client has it, or by its id as the budget held
  /// it back.
  void AddPieces(std::size_t whole, std::size_t still, std::size_t held);

  void AddMessageReceived();

  /// A line of chat, by what became of it: said, whispered, nearby, or refused.
  void AddChatLine(const char* result);

  /// A story a player asked for, by what became of it: told, refused, or
  /// failed, when the storyteller couldn't tell it.
  void AddStory(const char* result);

  /// From when the player asked to when the story was told.
  void ObserveStory(std::chrono::nanoseconds time);

  /// A player the server let go of without saving them, by why: their lease
  /// isn't this instance's any more, or their trade couldn't be saved.
  void AddDropped(const char* why);

  /// Kills in a guild war, which go to the saver, for their wars' scores.
  void AddWarKills(std::size_t count);

  /// The factions that fight in Campus Martius, by their names, whose kills,
  /// captures and towers taken are counted from zero from now.
  void CountFactions(const std::vector<std::string>& factions);

  /// A kill in Campus Martius, for the killer's faction.
  void AddBattleKill(const std::string& faction);

  /// A standard in Campus Martius taken, by the faction that took it.
  void AddCapture(const std::string& faction);

  /// A tower in Campus Martius taken, by the faction that took it.
  void AddTowerTaken(const std::string& faction);

  /// How long Campus Martius's field took in a tick: its wardens, its
  /// guardians, its towers, and who holds each standard.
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

/// The login server's: how long it took to answer each request, by what came
/// of it.
class LoginMetrics {
 public:
  LoginMetrics();

  /// A request answered: ok, refused, when the reply says why not, as for a
  /// wrong password, which is the player's mistake, or failed, when the
  /// servers it needs couldn't answer.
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
