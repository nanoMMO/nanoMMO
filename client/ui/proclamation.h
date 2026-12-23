#ifndef NANOMMO_CLIENT_UI_PROCLAMATION_H_
#define NANOMMO_CLIENT_UI_PROCLAMATION_H_

#include <string>

#include <imgui.h>

namespace nanommo {

/// Animated title across the screen, shown on death.
class Proclamation {
 public:
  /// Seconds for the delay per letter, rise, hold and fade.
  static constexpr double kStagger = 0.055;
  static constexpr double kRise = 0.5;
  static constexpr double kHold = 2.6;
  static constexpr double kFade = 0.9;
  /// Seconds.
  static constexpr double kGleamTakes = 1.1;

  /// under may be empty. now as ImGui::GetTime().
  void Proclaim(std::string title, std::string under, double now);

  /// Keeps the title while held is true. The fade starts on release.
  void Hold(bool held, double now);

  bool Showing(double now) const;

  /// height_share is the vertical center of the title as
  /// a fraction of the screen.
  void Draw(double now, float height_share = 0.3f) const;

  /// Progress of a letter in [0, 1], since seconds after the start.
  static float LetterIn(double since, int letter);

  /// Opacity in [0, 1] for a title that isn't held.
  static float Left(double since, int letters);

 private:
  void DrawAt(double since, float left, float height_share) const;

  std::string title_;
  std::string under_;
  double started_ = -1e9;
  bool held_ = false;
  double let_go_ = -1e9;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PROCLAMATION_H_
