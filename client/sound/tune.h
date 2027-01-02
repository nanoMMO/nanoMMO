#ifndef NANOMMO_CLIENT_SOUND_TUNE_H_
#define NANOMMO_CLIENT_SOUND_TUNE_H_

#include <array>
#include <cstddef>
#include <span>

namespace nanommo {

/// Seconds, at 66 beats a minute.
constexpr double kBeat = 60.0 / 66.0;

/// A note for a violin.
struct TuneNote {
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

double SecondsOf(const TuneNote& note);
double SecondsOf(std::span<const TuneNote> tune);

/// 32 bars of 3/4 in D minor, 88.69 s long. The violinist's moves in
/// data/automatons.txtpb follow the notes.
std::span<const TuneNote> Waltz();

/// Seconds, at 62.5 dotted quarters a minute.
constexpr double kEighth = 0.32;

/// A bar of 6/8 for a lute in two voices, as MIDI note numbers by the eighth
/// that they are plucked at. 0 for none.
struct LuteBar {
  std::array<int, 6> top;
  std::array<int, 6> low;
};

/// 24 bars in D Dorian, 46.08 s long. The bard's moves in data/automatons.txtpb
/// follow the notes.
std::span<const LuteBar> Lullaby();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_TUNE_H_
