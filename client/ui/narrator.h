#ifndef NANOMMO_CLIENT_UI_NARRATOR_H_
#define NANOMMO_CLIENT_UI_NARRATOR_H_

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>

#include "client/platform/voice.h"

namespace nanommo {

/// Lines for the player's voice, one after the other.
///
/// ```
///   window, focus         --Follow()--> cuts off the line being read
///   target, health, hint  --Follow()--> replaces the one that waits
///   news, chat            --Say()-----> waits in line, 4 at most
///                                                |
///                                Update(): Voice::Speak() when it's quiet
/// ```
class Narrator {
 public:
  enum class About : uint8_t {
    kWindow,
    kFocus,
    kTalk,
    kTarget,
    kWound,
    kHealth,
    kHint,
    kBanner,
    kNews,
    kChat,
  };

  static constexpr std::size_t kMostWaiting = 4;

  explicit Narrator(std::unique_ptr<Voice> voice);

  /// Without on, lines are dropped.
  void Set(bool on, const Voice::Manner& manner);

  /// The state of something, once per frame. A change is read, where `of`
  /// tells apart two things with the same words.
  void Follow(About about, const std::string& text, uint32_t of = 0);

  void Say(About about, std::string text);

  /// Once per frame, after the lines.
  void Update();

  /// Until the next line.
  void Hush();

 private:
  struct Line {
    About about;
    std::string text;
  };
  struct State {
    std::string text;
    uint32_t of = 0;
  };

  void Drop(About about);

  std::unique_ptr<Voice> voice_;
  Voice::Manner manner_;
  bool on_ = false;
  std::deque<Line> waiting_;
  std::map<About, State> last_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_NARRATOR_H_
