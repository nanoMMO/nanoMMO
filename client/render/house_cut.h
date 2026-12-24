#ifndef NANOMMO_CLIENT_RENDER_HOUSE_CUT_H_
#define NANOMMO_CLIENT_RENDER_HOUSE_CUT_H_

#include <array>

#include <raylib.h>

#include "client/scenery/carpentry.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Opens a house up while the player is in it, for the camera to stay where it
/// is and look in. The storeys above go, with the walls that the camera is
/// behind.
///
/// ```
///   camera  *
///             \   . . . . .   roof and upper storeys, gone
///               \ :       :
///                 :       |
///       near wall :   o   |  far wall
///       gone      :_______|
/// ```
class HouseCut {
 public:
  /// Seconds that a part takes to go or to come back.
  static constexpr float kFades = 0.25f;

  /// `chest` is a meter or so above the player's feet.
  void Update(Vector3 chest, Vector3 eye, const Terrain& terrain,
              float seconds);
  void Clear() { *this = HouseCut(); }

  /// Index into Terrain::rooms() of the one that the player is in, or -1.
  int inside() const { return inside_; }
  /// Index of the house that isn't whole, or -1.
  int room() const { return room_; }
  /// From 0, gone, to 1, whole, for a part of the house at room().
  float Left(HousePart part) const {
    return left_.at(static_cast<std::size_t>(part));
  }

 private:
  int inside_ = -1;
  int room_ = -1;
  std::array<float, kHouseParts> left_ = Whole();

  static constexpr std::array<float, kHouseParts> Whole() {
    std::array<float, kHouseParts> whole{};
    whole.fill(1.0f);
    return whole;
  }
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_HOUSE_CUT_H_
