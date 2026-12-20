#ifndef NANOMMO_CLIENT_UI_MAP_H_
#define NANOMMO_CLIENT_UI_MAP_H_

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/scenery/standards.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The land from above, north up, LandMap::kPixelsPerMetre pixels a metre,
/// which past the shore is the overhead picture of it that Renderer::Overhead
/// draws, with its sea painted from shallow to deep and foam along the shore.
Image DrawLand(const Terrain& terrain, int land, const Image& overhead);

/// How the minimap's view is turned: north up, or with what's ahead of the
/// camera up, as the player chooses.
enum class MinimapTurn { kNorthUp, kWithCamera };

/// A land from above, north up, drawn into a texture once as the land is built,
/// its ground shaded by slope. The round minimap shows what's around you and
/// the map, on M or held Tab, the whole land, both with who's near.
class LandMap {
 public:
  /// In metres from you to the minimap's rim, at each of its zooms.
  static constexpr std::array<float, 3> kZooms = {25.0f, 45.0f, 80.0f};
  /// How sharp the land's texture is.
  static constexpr int kPixelsPerMetre = 4;
  static constexpr float kWidest = 6.0f;

  LandMap() = default;
  ~LandMap();

  LandMap(const LandMap&) = delete;
  LandMap& operator=(const LandMap&) = delete;

  /// Draws the land's map, in place of the last one, from a picture of it from
  /// above, north up, such as Renderer::Overhead draws, which the map takes and
  /// unloads.
  void Build(const Terrain& terrain, int land, Image overhead);

  /// The minimap, with the picked monster, your destination and standards in
  /// their holders' colours, turned with the camera if chosen. top_left is its
  /// corner, the radius in points at scale one. True on a double click.
  bool DrawMinimap(const std::vector<Figure>& figures, uint32_t target,
                   std::optional<Vector3> destination, float heading,
                   MinimapTurn turn, Vector2 top_left, float radius,
                   const std::vector<Banner>& standards = {});

  /// How far down the screen the minimap reaches, in points, for what goes
  /// under it.
  float minimap_bottom() const { return bottom_; }

  int zoom() const { return zoom_; }

  /// The pin a mark in the chat put on this land, which both maps show, or
  /// none.
  void set_pin(std::optional<Place> pin) { pin_ = pin; }

  /// Whether the player clicked where they stand, under the map, to share it
  /// in the chat, once.
  bool TakeShare() { return std::exchange(share_, false); }
  void set_zoom(int zoom);

  /// The map, in a window while open is true, which its close button clears. A
  /// corner compass points along the camera heading, and scrolling zooms round
  /// the pointer. Returns the place clicked, to walk to.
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
  std::optional<Place> pin_;
  bool share_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MAP_H_
