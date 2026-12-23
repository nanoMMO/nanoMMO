#ifndef NANOMMO_COMMON_TERRAIN_COORDINATE_H_
#define NANOMMO_COMMON_TERRAIN_COORDINATE_H_

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstdint>
#include <limits>
#include <ostream>

namespace nanommo {

/// Fixed-point coordinate in whole millimeters. Exact and identical on all
/// machines, unlike a float, which loses millimeters beyond 16 km.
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

  /// Rounds half away from zero.
  constexpr int32_t centimetres() const {
    return static_cast<int32_t>(
        (int64_t{millimetres_} + (millimetres_ < 0 ? -5 : 5)) / 10);
  }

  /// Loses millimeter precision beyond 16 km.
  constexpr float metres() const {
    return static_cast<float>(static_cast<double>(millimetres_) / 1000.0);
  }

  /// Meters, from the exact difference.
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
  /// constexpr std::lround that saturates at int32. NaN gives 0.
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
  /// 0 is the ground, 1 and up the floors above, -1 a cellar.
  int storey = 0;
  /// Above the resting height, Terrain::Rest(). 0 on foot and afloat, negative
  /// for a diver.
  Coordinate height;

  friend constexpr bool operator==(Position a, Position b) = default;
};

/// Meters. The height counts, the slope of the ground doesn't.
inline float DistanceBetween(Position a, Position b) {
  return std::hypot(b.x - a.x, b.z - a.z, b.height - a.height);
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_COORDINATE_H_
