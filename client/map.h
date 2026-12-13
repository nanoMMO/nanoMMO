#ifndef NANOMMO_CLIENT_MAP_H_
#define NANOMMO_CLIENT_MAP_H_

#include <raylib.h>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "client/animator.h"
#include "client/standards.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The land from above, north up, a pixel a metre: its ground in the land's
/// colours, shaded by its slopes, and its sea.
Image DrawLand(const Terrain& terrain, int land);

/// How the minimap's view is turned: north up, or with what's ahead of the
/// camera up, as the player chooses.
enum class MinimapTurn { kNorthUp, kWithCamera };

/// A land seen from above, north up: its ground in the land's colours,
/// shaded by its slopes, and its sea, drawn once into a texture as
/// the land is built. The minimap, round, in the top right, shows what's
/// around you, and the map, on M or while Tab is held, the whole land, with
/// whoever's near you on both.
class LandMap {
 public:
  /// In metres from you to the minimap's rim, at each of its zooms.
  static constexpr std::array<float, 3> kZooms = {25.0f, 45.0f, 80.0f};
  static constexpr float kWidest = 6.0f;

  LandMap() = default;
  ~LandMap();

  LandMap(const LandMap&) = delete;
  LandMap& operator=(const LandMap&) = delete;

  /// Draws the land into the texture, in place of the last one.
  void Build(const Terrain& terrain, int land);

  /// The minimap, with the monster you picked, by its id, where you're
  /// walking to, if you are, and Campus Martius's standards, in their
  /// holders' colours, turned to the heading the camera looks along if the
  /// player chose that. Its window's top left corner is at top_left, and its
  /// disc's radius is in points at a scale of one. Scrolling over it zooms in
  /// and out. Returns true when it's double clicked, which opens the map.
  bool DrawMinimap(const std::vector<Figure>& figures, uint32_t target,
                   std::optional<Vector3> destination, float heading,
                   MinimapTurn turn, Vector2 top_left, float radius,
                   const std::vector<Banner>& standards = {});

  /// How far down the screen the minimap reaches, in points, for what goes
  /// under it.
  float minimap_bottom() const { return bottom_; }

  int zoom() const { return zoom_; }
  void set_zoom(int zoom);

  /// The map, in a window of its own, while open is true; its close button
  /// sets it to false. A compass in its corner points along the heading the
  /// camera looks along. Scrolling over it zooms in and out, round the place
  /// under the pointer. Returns the place you clicked on, to walk to.
  std::optional<Place> DrawMap(const std::vector<Figure>& figures,
                               uint32_t target,
                               std::optional<Vector3> destination,
                               float heading, bool* open,
                               const std::vector<Banner>& standards = {});

 private:
  Texture2D texture_{};
  float half_ = 0.0f;
  int land_ = 0;
  int zoom_ = 1;
  float bottom_ = 0.0f;
  float wide_ = 1.0f;
  Place middle_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_MAP_H_
