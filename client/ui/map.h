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

/// The ground and its sea, at kPixelsPerMetre pixels a meter.
Image DrawLand(const Terrain& terrain, int land, const Image& overhead);

enum class MinimapTurn { kNorthUp, kWithCamera };

/// The round minimap, and the map of the whole land on M or held Tab.
class LandMap {
 public:
  /// In meters from you to the minimap's rim.
  static constexpr std::array<float, 3> kZooms = {25.0f, 45.0f, 80.0f};
  static constexpr int kPixelsPerMetre = 4;
  static constexpr float kWidest = 6.0f;

  LandMap() = default;
  ~LandMap();

  LandMap(const LandMap&) = delete;
  LandMap& operator=(const LandMap&) = delete;

  /// Takes and unloads the picture, such as Renderer::Overhead draws.
  void Build(const Terrain& terrain, int land, Image overhead);

  /// The radius is in points at a scale of one. True on a double click.
  bool DrawMinimap(const std::vector<Figure>& figures, uint32_t target,
                   std::optional<Vector3> destination, float heading,
                   MinimapTurn turn, Vector2 top_left, float radius,
                   const std::vector<Banner>& standards = {});

  /// In points, for what goes under it.
  float minimap_bottom() const { return bottom_; }

  int zoom() const { return zoom_; }

  void set_pin(std::optional<Place> pin) { pin_ = pin; }

  bool TakeShare() { return std::exchange(share_, false); }
  void set_zoom(int zoom);

  /// Returns the place clicked, to walk to.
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
