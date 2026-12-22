#ifndef NANOMMO_CLIENT_UI_ANNOUNCEMENTS_H_
#define NANOMMO_CLIENT_UI_ANNOUNCEMENTS_H_

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Where we've come to and what we've reached, written in pencil on a mist at
/// the top left, one after another.
class Announcements {
 public:
  enum class Tone { kPlace, kReached };

  /// In seconds.
  static constexpr double kComes = 0.9;
  static constexpr double kHold = 3.2;
  /// With another waiting.
  static constexpr double kHoldBusy = 1.3;
  static constexpr double kGoes = 1.4;
  /// In points a second.
  static constexpr double kHand = 620.0;

  Announcements() = default;
  ~Announcements();
  Announcements(const Announcements&) = delete;
  Announcements& operator=(const Announcements&) = delete;

  /// The line under it can be empty. One that waits already isn't added twice.
  void Announce(std::string title, std::string under, Tone tone);

  /// now is by ImGui's clock.
  void Update(double now);

  /// The title that shows, or an empty one.
  const std::string& showing() const;

  void Clear();

  /// From a corner of the screen, in ImGui's units. It's pencil on a pale mist,
  /// or chalk on a dark one for one that comes while the world is dark.
  void Draw(ImVec2 corner, bool dark);

 private:
  struct Notice {
    std::string title;
    std::string under;
    Tone tone = Tone::kPlace;
    /// When it came, and when it starts to go.
    std::optional<double> since;
    std::optional<double> goes;
    std::optional<bool> dark;
  };

  void Set(const char* name, const void* value, int type);

  std::deque<Notice> notices_;
  double now_ = 0.0;
  Shader shader_{};
  std::map<std::string, int> places_;
};

/// Tells what a character has newly reached from what it had before.
class Milestones {
 public:
  struct News {
    /// 0 for the same one as before.
    int level = 0;
    std::vector<uint32_t> quests;
  };

  /// A character we've just become starts from what they have.
  News Update(uint32_t character, int level, const protocol::Quests& quests);

 private:
  uint32_t character_ = 0;
  int level_ = 0;
  std::optional<std::set<uint32_t>> done_;
};

/// Tells when we come into a town, and not each time we cross its gate.
class TownGate {
 public:
  /// In seconds outside, before coming back counts.
  static constexpr double kAway = 20.0;

  bool Entered(bool in_town, double now);

  /// For one who arrives in it from another land.
  void Arrive(bool in_town);

 private:
  bool in_ = false;
  double left_ = -1e9;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_ANNOUNCEMENTS_H_
