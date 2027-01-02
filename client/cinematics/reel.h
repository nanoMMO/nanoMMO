#ifndef NANOMMO_CLIENT_CINEMATICS_REEL_H_
#define NANOMMO_CLIENT_CINEMATICS_REEL_H_

#include "common/content/cinematics.h"
#include "common/content/film.pb.h"

namespace nanommo {

/// Times of a cinematic, from the game to the first shot and back. Knows
/// neither the renderer nor the screen.
///
/// ```
///   Start() --> kLeaving --> kShowing, shot by shot --> kClosing -->
///   kReturning
///               to black         |                      to black     from
///               black
///                                +------- Skip() ----------^             |
///   idle <---------------------------------------------------------------+
/// ```
class Reel {
 public:
  enum class Phase { kIdle, kLeaving, kShowing, kClosing, kReturning };

  /// Seconds.
  static constexpr float kLeaves = 0.6f;
  static constexpr float kCloses = 0.4f;
  static constexpr float kReturns = 0.9f;

  /// Times faster on the way to the next line, after Next().
  static constexpr float kHurry = 8.0f;

  /// Letters per second.
  static constexpr float kTyping = 42.0f;

  /// Seconds in which a line fades out.
  static constexpr float kGoes = 0.25f;

  void Start(cinematics::Cinematic cinematic);

  /// Shows a shot from the start, without the fades before the first one. For
  /// --view.
  void JumpTo(int shot);

  /// Shows the rest of the line, or goes on to the next one.
  void Next();

  /// Closes the cinematic from wherever it is.
  void Skip();

  /// To idle at once, without the way back. For a player who leaves the world.
  void Stop() { phase_ = Phase::kIdle; }

  /// Returns the film time that passed in the shot. A shot starts at 0 s in the
  /// frame after the last one of the shot before.
  float Advance(float seconds);

  Phase phase() const { return phase_; }
  bool idle() const { return phase_ == Phase::kIdle; }
  /// Whether the shots are in place of the game.
  bool showing() const {
    return phase_ == Phase::kShowing || phase_ == Phase::kClosing;
  }

  const cinematics::Cinematic& cinematic() const { return cinematic_; }
  /// Index in cinematic().shots().
  int shot() const { return shot_; }
  /// Film time in the shot.
  float seconds() const { return seconds_; }
  /// Whether Next() makes it hurry.
  bool hurries() const { return seconds_ < hurried_to_; }

  /// Share of black over the picture, [0, 1].
  float black() const;

  /// Share in which the bars and the lines are there, [0, 1].
  float framed() const;

  /// On the screen now, or nullptr.
  const cinema::Line* line() const;
  /// Letters of line() that are typed. The text may have fewer.
  int typed() const;
  /// Opacity of line(), [0, 1].
  float line_shown() const;

 private:
  const cinema::Shot& Current() const { return cinematic_.shots(shot_); }
  void Enter(Phase phase);
  void Open(int shot);

  cinematics::Cinematic cinematic_;
  Phase phase_ = Phase::kIdle;
  /// Seconds in the phase, for those that fade.
  float since_ = 0.0f;
  int shot_ = 0;
  float seconds_ = 0.0f;
  /// Film time up to which it runs at kHurry.
  float hurried_to_ = 0.0f;
  /// Index of the line that Next() has shown in full, or -1.
  int read_ = -1;
  /// Black that Skip() found, to go on from.
  float black_from_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_CINEMATICS_REEL_H_
