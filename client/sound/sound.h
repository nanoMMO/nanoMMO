#ifndef NANOMMO_CLIENT_SOUND_SOUND_H_
#define NANOMMO_CLIENT_SOUND_SOUND_H_

namespace nanommo {

/// How loud the game is, as the player sets it in the settings window.
struct SoundSettings {
  /// From 0 to 1.
  float master = 1.0f;
  float music = 0.7f;
  float effects = 0.8f;
  bool muted = false;

  bool operator==(const SoundSettings&) const = default;
};

/// The slider covers 40 decibels, as we hear on a logarithmic scale.
float Gain(float slider);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_SOUND_H_
