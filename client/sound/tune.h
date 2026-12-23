#ifndef NANOMMO_CLIENT_SOUND_TUNE_H_
#define NANOMMO_CLIENT_SOUND_TUNE_H_

#include <cstddef>
#include <span>

namespace nanommo {

/// Seconds, at 66 beats a minute.
constexpr double kBeat = 60.0 / 66.0;

/// A note for a violin.
struct Note {
  double beats;
  /// MIDI note number, 0 for a rest.
  int midi;
  /// 0 to 3 for G, D, A and E.
  std::size_t on_string;
  /// Starts a new stroke of the bow. The notes after it are slurred.
  bool stroke;
  /// Dynamics, in [0, 1].
  double loud;
  /// Seconds on top of the beats, for a fermata.
  double hold = 0.0;
  /// Slides in from the note before.
  bool slide = false;
  /// Factor on the depth of the vibrato.
  double vibrato = 1.0;
};

double SecondsOf(const Note& note);
double SecondsOf(std::span<const Note> tune);

/// 32 bars of 3/4 in D minor, 88.69 s long. The violinist's moves in
/// data/automatons.txtpb follow its notes.
std::span<const Note> Waltz();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_TUNE_H_
