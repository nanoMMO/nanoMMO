#ifndef NANOMMO_CLIENT_UI_ANNOUNCEMENTS_H_
#define NANOMMO_CLIENT_UI_ANNOUNCEMENTS_H_

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/platform/touch.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Banners at the top left for places, levels and quests, shown one at a time.
class Announcements {
 public:
  enum class Tone { kPlace, kReached };

  /// Seconds. Fade-in, hold and fade-out.
  static constexpr double kComes = 0.9;
  static constexpr double kHold = 3.2;
  static constexpr double kHoldBusy = 1.3;
  static constexpr double kGoes = 1.4;
  /// Points per second the text is written at.
  static constexpr double kHand = 620.0;

  Announcements() = default;
  ~Announcements();
  Announcements(const Announcements&) = delete;
  Announcements& operator=(const Announcements&) = delete;

  /// under may be empty. Ignored if the same banner is already queued.
  void Announce(std::string title, std::string under, Tone tone);

  /// now as ImGui::GetTime().
  void Update(double now);

  const std::string& showing() const;

  /// Both lines of the banner that shows, or empty.
  std::string Words() const;

  void Clear();

  /// The words keep inside place. The smoke behind them reaches past it.
  void Draw(const Box& place);

 private:
  struct Notice {
    std::string title;
    std::string under;
    Tone tone = Tone::kPlace;
    std::optional<double> since;
    std::optional<double> goes;
  };

  void Set(const char* name, const void* value, int type);

  std::deque<Notice> notices_;
  double now_ = 0.0;
  Shader shader_{};
  std::map<std::string, int> places_;
};

/// Detects new levels and completed quests by comparing with the last update.
class Milestones {
 public:
  struct News {
    /// 0 if unchanged.
    int level = 0;
    std::vector<uint32_t> quests;
  };

  /// Another character id resets the baseline without reporting news.
  News Update(uint32_t character, int level, const protocol::Quests& quests);

 private:
  uint32_t character_ = 0;
  int level_ = 0;
  std::optional<std::set<uint32_t>> done_;
};

/// Reports a guild war as it starts, or as the player comes to one, and the
/// result of one that ends while they play.
class WarNews {
 public:
  bool Started(const protocol::GuildWar& war);

  /// Once `guild` has a newer last_war than before.
  bool Decided(const protocol::Guild& guild);

 private:
  std::string enemy_;
  std::string guild_;
  int64_t ended_ = 0;
};

/// Reports entering a town or a crossing, debounced against crossing the border
/// repeatedly.
class TownGate {
 public:
  /// Seconds outside before the next entry counts.
  static constexpr double kAway = 20.0;

  bool Entered(bool in_town, double now);

  /// Sets the state after a teleport, without an announcement.
  void Arrive(bool in_town);

 private:
  bool in_ = false;
  double left_ = -1e9;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_ANNOUNCEMENTS_H_
