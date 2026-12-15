#ifndef NANOMMO_SERVER_WORLD_WARS_H_
#define NANOMMO_SERVER_WORLD_WARS_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <utility>

namespace nanommo {

/// A war between two guilds of a world in MySQL, with the guild that asked and
/// the one that agreed, by ids and names, each side's kills of the other and
/// its time left. A guild is in one war at a time.
struct War {
  uint32_t id = 0;
  uint32_t challenger = 0;
  std::string challenger_name;
  uint32_t challenged = 0;
  std::string challenged_name;
  uint32_t challenger_kills = 0;
  uint32_t challenged_kills = 0;
  std::chrono::seconds left{0};

  /// The other side from the guild's, by its id.
  uint32_t Against(uint32_t guild) const {
    return guild == challenger ? challenged : challenger;
  }
};

/// A player killed by an enemy at war, for the score, with the war, killer,
/// victim and killer's guild by id. The server gives it an id, which lets the
/// saver record it once however often it's handed it.
struct WarKill {
  std::string id;
  uint32_t war = 0;
  uint32_t killer = 0;
  uint32_t victim = 0;
  uint32_t guild = 0;
};

/// Which war kills score, a victim at most once per five minutes, which stops a
/// guild farming a friend in the other guild. The kill happens either way, and
/// an instance starts without this, which is the server's to remember.
class Scoring {
 public:
  static constexpr std::chrono::minutes kOnceEvery{5};

  /// Whether the kill, now, scores. One that does is remembered for
  /// kOnceEvery.
  bool Scores(const WarKill& kill, std::chrono::steady_clock::time_point now) {
    // Those who scored long enough ago can score again.
    std::erase_if(scored_, [now](const auto& victim) {
      return now - victim.second >= kOnceEvery;
    });
    return scored_.try_emplace({kill.war, kill.victim}, now).second;
  }

 private:
  /// When each victim last scored, by the war and their id.
  std::map<std::pair<uint32_t, uint32_t>, std::chrono::steady_clock::time_point>
      scored_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WARS_H_
