#ifndef NANOMMO_COMMON_TERRAIN_COORDINATE_H_
#define NANOMMO_COMMON_TERRAIN_COORDINATE_H_

#include <algorithm>
#include <compare>
#include <cstdint>
#include <limits>
#include <ostream>

namespace nanommo {

/// Whole millimeters, exact on all machines, which floats aren't past 16 km.
class Coordinate {
 public:
  constexpr Coordinate() = default;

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

  /// Halves round away from zero.
  constexpr int32_t centimetres() const {
    return static_cast<int32_t>(
        (int64_t{millimetres_} + (millimetres_ < 0 ? -5 : 5)) / 10);
  }

  /// For maths on the place, which past 16 km is no longer to the millimeter.
  constexpr float metres() const {
    return static_cast<float>(static_cast<double>(millimetres_) / 1000.0);
  }

  /// Exact, in meters.
  friend constexpr float operator-(Coordinate a, Coordinate b) {
    return static_cast<float>(
        static_cast<double>(int64_t{a.millimetres_} - b.millimetres_) / 1000.0);
  }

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

  friend std::ostream& operator<<(std::ostream& out, Coordinate coordinate) {
    const int64_t millimetres = coordinate.millimetres_;
    const int64_t whole = (millimetres < 0 ? -millimetres : millimetres);
    out << (millimetres < 0 ? "-" : "") << whole / 1000 << '.';
    const int64_t part = whole % 1000;
    out << (part < 100 ? "0" : "") << (part < 10 ? "0" : "") << part << " m";
    return out;
  }

 private:
  /// As std::lround, which isn't constexpr, within 32 bits and 0 for a NaN.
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

struct Position {
  Coordinate x;
  Coordinate z;
  /// 0 on the ground, over it from 1 up, and -1 in a cellar.
  int storey = 0;

  friend constexpr bool operator==(Position a, Position b) = default;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_COORDINATE_H_
