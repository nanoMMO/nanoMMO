#ifndef NANOMMO_CLIENT_UI_PROCLAMATION_H_
#define NANOMMO_CLIENT_UI_PROCLAMATION_H_

#include <imgui.h>

#include <string>

namespace nanommo {

/// A title across the middle of the screen in the flourished capitals of
/// Cinzel Decorative, for a moment that matters: the land a player arrives
/// in, a level reached, or the words of a death. Its letters rise in one after
/// another over a dark band, a rule with curled ends draws itself out from a
/// diamond under them, a gleam sweeps across them, and the line under the rule
/// comes last. It holds, then drifts up and fades, unless it's held, as a
/// death's is while the player stays dead.
class Proclamation {
 public:
  /// The look of what's proclaimed.
  enum class Tone { kPlace, kLevel, kDeath };

  /// In seconds, how long apart its letters start, how long one takes to
  /// rise, how long the whole stays after its last letter, and how long it
  /// takes to fade.
  static constexpr double kStagger = 0.055;
  static constexpr double kRise = 0.5;
  static constexpr double kHold = 2.6;
  static constexpr double kFade = 0.9;
  /// In seconds, how long the gleam takes to cross the title.
  static constexpr double kGleamTakes = 1.1;

  /// In seconds from its start, when a title this many letters long has all
  /// come in and its gleam has crossed it once.
  static constexpr double InFull(int letters) {
    return kStagger * letters + kRise * 0.6 + kGleamTakes;
  }

  /// Starts a proclamation of a title, with a line under it, which can be
  /// empty, at a moment by ImGui's clock.
  void Proclaim(std::string title, std::string under, Tone tone, double now);

  /// Keeps it on the screen while held, and lets it fade from when it's let
  /// go.
  void Hold(bool held, double now);

  /// Whether anything shows at a moment.
  bool Showing(double now) const;

  /// Draws it at a moment, its title's middle a share of the screen's height
  /// down.
  void Draw(double now, float height_share = 0.3f) const;

  /// Draws a title with a line under it as a proclamation does, a number of
  /// seconds after it started and with a share of it showing, from 1 to 0. A
  /// gleam_every above zero brings the gleam round again that many seconds
  /// apart, for a title that stays up, such as the loading screen's.
  static void DrawAt(const std::string& title, const std::string& under,
                     Tone tone, double since, float left, float height_share,
                     double gleam_every);

  /// How far in a letter is, from 0 to 1, a number of seconds after the
  /// proclamation started, by its place in the title.
  static float LetterIn(double since, int letter);

  /// How much of the whole shows, from 1 to 0, a number of seconds after it
  /// started, with its title this many letters long, when it's not held.
  static float Left(double since, int letters);

 private:
  std::string title_;
  std::string under_;
  Tone tone_ = Tone::kPlace;
  double started_ = -1e9;
  bool held_ = false;
  /// When a held one was let go, which its fading counts from.
  double let_go_ = -1e9;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PROCLAMATION_H_
