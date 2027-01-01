#ifndef NANOMMO_SERVER_WORLD_WARS_H_
#define NANOMMO_SERVER_WORLD_WARS_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <utility>

namespace nanommo {

struct War {
  uint32_t id = 0;
  uint32_t challenger = 0;
  std::string challenger_name;
  uint32_t challenged = 0;
  std::string challenged_name;
  uint32_t challenger_kills = 0;
  uint32_t challenged_kills = 0;
  std::chrono::seconds left{0};
  /// Seconds since the epoch, also of a war that lasts.
  int64_t ends_at = 0;

  uint32_t Against(uint32_t guild) const {
    return guild == challenger ? challenged : challenger;
  }
};

/// id deduplicates the kill in the saver.
struct WarKill {
  std::string id;
  uint32_t war = 0;
  uint32_t killer = 0;
  uint32_t victim = 0;
  uint32_t guild = 0;
};

/// A victim scores at most once per five minutes, against kill farming.
class Scoring {
 public:
  static constexpr std::chrono::minutes kOnceEvery{5};

  bool Scores(const WarKill& kill, std::chrono::steady_clock::time_point now) {
    std::erase_if(scored_, [now](const auto& victim) {
      return now - victim.second >= kOnceEvery;
    });
    return scored_.try_emplace({kill.war, kill.victim}, now).second;
  }

 private:
  std::map<std::pair<uint32_t, uint32_t>, std::chrono::steady_clock::time_point>
      scored_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WARS_H_
