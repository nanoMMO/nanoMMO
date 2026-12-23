#include "client/sound/tune.h"

#include <array>
#include <numeric>
#include <span>

namespace nanommo {

namespace {

enum Pitch {
  kRest = 0,
  kCSharp4 = 61,
  kD4 = 62,
  kE4 = 64,
  kF4 = 65,
  kG4 = 67,
  kA4 = 69,
  kBFlat4 = 70,
  kC5 = 72,
  kCSharp5 = 73,
  kD5 = 74,
  kEFlat5 = 75,
  kE5 = 76,
  kF5 = 77,
  kG5 = 79,
  kA5 = 81,
  kBFlat5 = 82,
  kC6 = 84,
  kD6 = 86,
};

enum OnString { kOnG, kOnD, kOnA, kOnE };

constexpr bool kBow = true;
constexpr bool kSlur = false;

}  // namespace

double SecondsOf(const Note& note) { return note.beats * kBeat + note.hold; }

double SecondsOf(std::span<const Note> tune) {
  return std::accumulate(
      tune.begin(), tune.end(), 0.0,
      [](double sum, const Note& note) { return sum + SecondsOf(note); });
}

std::span<const Note> Waltz() {
  // By bar and chord.
  static constexpr auto kWaltz = std::to_array<Note>({
      // 1, Dm.
      {1.5, kD5, kOnA, kBow, 0.5},
      {0.5, kCSharp5, kOnA, kSlur, 0.42},
      {1.0, kD5, kOnA, kSlur, 0.5},
      // 2, Dm.
      {2.0, kA4, kOnD, kBow, 0.55},
      {1.0, kF4, kOnD, kSlur, 0.45},
      // 3, Gm.
      {1.5, kBFlat4, kOnA, kBow, 0.5},
      {0.5, kA4, kOnD, kSlur, 0.42},
      {1.0, kBFlat4, kOnA, kSlur, 0.5},
      // 4, C7.
      {2.0, kG4, kOnD, kBow, 0.52},
      {1.0, kE4, kOnD, kSlur, 0.42},
      // 5, F.
      {1.0, kF4, kOnD, kBow, 0.48},
      {1.0, kA4, kOnD, kSlur, 0.54},
      {1.0, kC5, kOnA, kBow, 0.6},
      // 6, Bb.
      {1.5, kD5, kOnA, kSlur, 0.64},
      {0.5, kE5, kOnA, kSlur, 0.62},
      {1.0, kF5, kOnE, kBow, 0.7},
      // 7, Gm6.
      {1.5, kE5, kOnA, kBow, 0.66},
      {0.5, kD5, kOnA, kSlur, 0.54},
      {1.0, kBFlat4, kOnA, kSlur, 0.5},
      // 8, A.
      {2.75, kA4, kOnD, kBow, 0.52},
      {0.25, kRest, kOnD, kBow, 0.0},
      // 9, Dm.
      {1.5, kD5, kOnA, kBow, 0.54},
      {0.5, kCSharp5, kOnA, kSlur, 0.46},
      {1.0, kD5, kOnA, kSlur, 0.54},
      // 10, Dm.
      {2.0, kA5, kOnE, kBow, 0.68, 0.0, true},
      {1.0, kF5, kOnE, kSlur, 0.58},
      // 11, Gm.
      {1.5, kG5, kOnE, kBow, 0.64},
      {0.5, kF5, kOnE, kSlur, 0.54},
      {1.0, kG5, kOnE, kSlur, 0.6},
      // 12, C7.
      {2.0, kE5, kOnA, kBow, 0.6},
      {1.0, kC5, kOnA, kSlur, 0.5},
      // 13, F.
      {1.0, kA4, kOnD, kBow, 0.52},
      {0.5, kC5, kOnA, kSlur, 0.54},
      {0.5, kF5, kOnE, kSlur, 0.6},
      {1.0, kE5, kOnA, kBow, 0.62},
      // 14, Bb.
      {1.5, kD5, kOnA, kSlur, 0.6},
      {0.5, kC5, kOnA, kSlur, 0.5},
      {1.0, kBFlat4, kOnA, kBow, 0.54},
      // 15, A7.
      {1.0, kA4, kOnD, kBow, 0.54},
      {1.0, kCSharp5, kOnA, kSlur, 0.58},
      {1.0, kE5, kOnA, kSlur, 0.6, 0.62},
      // 16, Dm.
      {2.6, kD5, kOnA, kBow, 0.54, 0.0, true},
      {0.4, kRest, kOnD, kBow, 0.0},
      // 17, F.
      {0.5, kC5, kOnA, kBow, 0.58},
      {0.5, kD5, kOnA, kSlur, 0.6},
      {1.0, kF5, kOnE, kSlur, 0.68},
      {1.0, kA5, kOnE, kBow, 0.74},
      // 18, C.
      {2.0, kG5, kOnE, kBow, 0.74},
      {1.0, kE5, kOnA, kSlur, 0.62},
      // 19, Dm.
      {0.5, kF5, kOnE, kBow, 0.66},
      {0.5, kG5, kOnE, kSlur, 0.7},
      {1.0, kA5, kOnE, kSlur, 0.76},
      {1.0, kC6, kOnE, kBow, 0.82, 0.0, true},
      // 20, Bb.
      {2.0, kD6, kOnE, kBow, 0.86},
      {1.0, kBFlat5, kOnE, kSlur, 0.74},
      // 21, F.
      {1.5, kA5, kOnE, kBow, 0.74},
      {0.5, kG5, kOnE, kSlur, 0.64},
      {1.0, kF5, kOnE, kSlur, 0.64},
      // 22, Gm.
      {1.0, kBFlat5, kOnE, kBow, 0.72},
      {1.0, kG5, kOnE, kSlur, 0.64},
      {1.0, kD5, kOnA, kBow, 0.56},
      // 23, C7.
      {1.0, kC5, kOnA, kBow, 0.54},
      {1.0, kE5, kOnA, kSlur, 0.58},
      {1.0, kG5, kOnE, kBow, 0.62},
      // 24, F, A+.
      {2.0, kF5, kOnE, kBow, 0.6},
      {1.0, kCSharp5, kOnA, kSlur, 0.5},
      // 25, Dm.
      {1.5, kD5, kOnA, kBow, 0.5},
      {0.5, kCSharp5, kOnA, kSlur, 0.42},
      {1.0, kD5, kOnA, kSlur, 0.48},
      // 26, Dm.
      {2.0, kA4, kOnD, kBow, 0.52},
      {1.0, kF4, kOnD, kSlur, 0.44},
      // 27, Gm.
      {1.5, kBFlat4, kOnA, kBow, 0.48},
      {0.5, kA4, kOnD, kSlur, 0.42},
      {1.0, kBFlat4, kOnA, kSlur, 0.48},
      // 28, Gm.
      {2.0, kG4, kOnD, kBow, 0.5},
      {1.0, kD4, kOnG, kSlur, 0.44, 0.0, false, 0.7},
      // 29, Eb.
      {1.5, kEFlat5, kOnA, kBow, 0.58, 0.0, true},
      {0.5, kD5, kOnA, kSlur, 0.5},
      {1.0, kBFlat4, kOnA, kSlur, 0.48},
      // 30, A7.
      {1.0, kA4, kOnD, kBow, 0.48},
      {0.5, kG4, kOnD, kSlur, 0.44},
      {0.5, kF4, kOnD, kSlur, 0.42},
      {1.0, kE4, kOnD, kSlur, 0.44},
      // 31, A7.
      {1.0, kF4, kOnD, kBow, 0.44},
      {1.0, kE4, kOnD, kSlur, 0.42},
      {1.0, kCSharp4, kOnG, kSlur, 0.44, 0.8},
      // 32, Dm.
      {2.6, kD4, kOnG, kBow, 0.46},
      {0.4, kRest, kOnD, kBow, 0.0},
  });
  return kWaltz;
}

}  // namespace nanommo
