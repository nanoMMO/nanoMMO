#ifndef NANOMMO_CLIENT_UI_PROCLAMATION_H_
#define NANOMMO_CLIENT_UI_PROCLAMATION_H_

#include <string>

#include <imgui.h>

namespace nanommo {

/// A title across the screen, for a land, a level or a death.
class Proclamation {
 public:
  enum class Tone { kPlace, kLevel, kDeath };

  /// In seconds, for each letter, its rise, the hold and the fade.
  static constexpr double kStagger = 0.055;
  static constexpr double kRise = 0.5;
  static constexpr double kHold = 2.6;
  static constexpr double kFade = 0.9;
  /// In seconds.
  static constexpr double kGleamTakes = 1.1;

  /// The line under it can be empty. now is by ImGui's clock.
  void Proclaim(std::string title, std::string under, Tone tone, double now);

  /// Keeps it on the screen while held, and fades it from when it's let go.
  void Hold(bool held, double now);

  bool Showing(double now) const;

  /// The title's middle is height_share of the way down the screen.
  void Draw(double now, float height_share = 0.3f) const;

  /// How far in a letter is, from 0 to 1, since seconds after the start.
  static float LetterIn(double since, int letter);

  /// How much shows, from 1 to 0, when it's not held.
  static float Left(double since, int letters);

 private:
  void DrawAt(double since, float left, float height_share) const;

  std::string title_;
  std::string under_;
  Tone tone_ = Tone::kPlace;
  double started_ = -1e9;
  bool held_ = false;
  double let_go_ = -1e9;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PROCLAMATION_H_
