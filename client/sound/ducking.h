#ifndef NANOMMO_CLIENT_SOUND_DUCKING_H_
#define NANOMMO_CLIENT_SOUND_DUCKING_H_

namespace nanommo {

/// Lowers the music near a musician of the world, such as the violinist, whose
/// tune is as loud. Apart from raylib for tests.
class Ducking {
 public:
  /// Volume of the music at the lowest, 20 dB down.
  static constexpr float kLowest = 0.1f;
  /// Volume of a tune that takes the music there.
  static constexpr float kFull = 0.5f;
  /// Seconds from the top to the lowest and back.
  static constexpr float kDown = 2.0f;
  static constexpr float kUp = 5.0f;

  /// `tune` is the volume of the tune, from 0 to 1.
  void Update(float seconds, float tune);

  float music() const;

 private:
  /// From 0 to 1, linear in decibels.
  float down_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_DUCKING_H_
