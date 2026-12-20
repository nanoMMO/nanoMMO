#ifndef NANOMMO_COMMON_TERRAIN_COORDINATE_H_
#define NANOMMO_COMMON_TERRAIN_COORDINATE_H_

#include <algorithm>
#include <compare>
#include <cstdint>
#include <limits>
#include <ostream>

namespace nanommo {

/// How far a place is east (x) or south (z) of the middle of its land, in
/// whole millimetres, as the server keeps where everything is. A 32-bit count
/// of them goes about 2,100 km each way in exact steps, which come out the
/// same on x86, on ARM and in the browser, where a float in metres has steps
/// of 2 mm past 16 km and of 2 cm past 131 km.
///
/// The maths stays in floats. One coordinate less another is how far apart
/// they are, in metres, worked out from the whole millimetres, which keeps it
/// to the millimetre for places within 16 km of each other however far out
/// both are, and a coordinate moved by metres goes to the nearest millimetre. A
/// coordinate reads as a float alone through metres(), which the compiler asks
/// for wherever a place was a float before.
class Coordinate {
 public:
  constexpr Coordinate() = default;

  /// The nearest whole millimetre to the metres, which lets a place be written
  /// in metres, as {.x = 2.5f}.
  // NOLINTNEXTLINE(runtime/explicit,google-explicit-constructor)
  constexpr Coordinate(float metres)
      : millimetres_(Round(static_cast<double>(metres) * 1000.0)) {}

  static constexpr Coordinate FromMillimetres(int32_t millimetres) {
    Coordinate coordinate;
    coordinate.millimetres_ = millimetres;
    return coordinate;
  }

  static constexpr Coordinate FromCentimetres(int32_t centimetres) {
    return FromMillimetres(static_cast<int32_t>(std::clamp<int64_t>(
        int64_t{centimetres} * 10, std::numeric_limits<int32_t>::min(),
        std::numeric_limits<int32_t>::max())));
  }

  constexpr int32_t millimetres() const { return millimetres_; }

  /// To the nearest whole centimetre, as the protocol sends it, with halves
  /// away from zero.
  constexpr int32_t centimetres() const {
    return static_cast<int32_t>(
        (int64_t{millimetres_} + (millimetres_ < 0 ? -5 : 5)) / 10);
  }

  /// In metres, for maths on the place, such as the height of the
  /// ground there, which past 16 km is no longer to the millimetre. How far
  /// two places are apart is their difference, which stays exact.
  constexpr float metres() const {
    return static_cast<float>(static_cast<double>(millimetres_) / 1000.0);
  }

  /// How far b is behind a, in metres.
  friend constexpr float operator-(Coordinate a, Coordinate b) {
    return static_cast<float>(
        static_cast<double>(int64_t{a.millimetres_} - b.millimetres_) / 1000.0);
  }

  /// Moved by the metres, to the nearest millimetre.
  friend constexpr Coordinate operator+(Coordinate a, float metres) {
    a += metres;
    return a;
  }
  friend constexpr Coordinate operator+(float metres, Coordinate a) {
    a += metres;
    return a;
  }
  constexpr Coordinate& operator+=(float metres) {
    millimetres_ = Round(static_cast<double>(millimetres_) +
                         static_cast<double>(metres) * 1000.0);
    return *this;
  }
  constexpr Coordinate& operator-=(float metres) { return *this += -metres; }

  friend constexpr bool operator==(Coordinate a, Coordinate b) = default;
  friend constexpr auto operator<=>(Coordinate a, Coordinate b) = default;

  /// As metres with their millimetres, such as 12.345 m, which tests print.
  friend std::ostream& operator<<(std::ostream& out, Coordinate coordinate) {
    const int64_t millimetres = coordinate.millimetres_;
    const int64_t whole = (millimetres < 0 ? -millimetres : millimetres);
    out << (millimetres < 0 ? "-" : "") << whole / 1000 << '.';
    const int64_t part = whole % 1000;
    out << (part < 100 ? "0" : "") << (part < 10 ? "0" : "") << part << " m";
    return out;
  }

 private:
  /// The nearest whole number, with halves away from zero, as std::lround
  /// would, which isn't constexpr, held within 32 bits. Not a number comes out
  /// as zero.
  static constexpr int32_t Round(double millimetres) {
    if (!(millimetres == millimetres)) {
      return 0;
    }
    const double rounded =
        millimetres < 0.0 ? millimetres - 0.5 : millimetres + 0.5;
    return static_cast<int32_t>(std::clamp(
        rounded, static_cast<double>(std::numeric_limits<int32_t>::min()),
        static_cast<double>(std::numeric_limits<int32_t>::max())));
  }

  int32_t millimetres_ = 0;
};

/// A place in a land, as the server keeps it.
struct Position {
  Coordinate x;
  Coordinate z;

  friend constexpr bool operator==(Position a, Position b) = default;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_COORDINATE_H_
