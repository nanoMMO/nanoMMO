#ifndef NANOMMO_CLIENT_UI_MAP_H_
#define NANOMMO_CLIENT_UI_MAP_H_

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"
#include "client/scenery/standards.h"
#include "client/ui/game_menu.h"
#include "client/ui/looks/castle_print.h"
#include "client/ui/looks/chart.h"
#include "client/ui/looks/grounds.h"
#include "common/content/world.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The ground and its sea, at kPixelsPerMetre pixels a meter.

enum class MinimapTurn { kNorthUp, kWithCamera };

/// From the land to the screen, with the bearing turn up.
struct MapView {
  Place centre;
  ImVec2 origin;
  float scale = 1.0f;
  float turn = 0.0f;

  ImVec2 Way(float x, float z) const {
    const float c = std::cos(turn);
    const float s = std::sin(turn);
    return {x * c + z * s, -x * s + z * c};
  }

  ImVec2 operator()(float x, float z) const {
    const ImVec2 way = Way((x - centre.x) * scale, (z - centre.z) * scale);
    return {origin.x + way.x, origin.y + way.y};
  }
};

/// The minimap, and the map of the whole land in the game menu.
class LandMap {
 public:
  /// In meters from you to the minimap's rim.
  static constexpr std::array<float, 3> kZooms = {25.0f, 45.0f, 80.0f};
  static constexpr float kWidest = 6.0f;

  LandMap() = default;
  ~LandMap();

  LandMap(const LandMap&) = delete;
  LandMap& operator=(const LandMap&) = delete;

  void Build(const Terrain& terrain, int land, const world::Land& entry);

  /// Shows a castle's roofs, or the storey that you're on under them.
  void Follow(const Terrain& terrain, const std::vector<Figure>& figures);

  /// The radius is in points at a scale of one. True on a double click.
  bool DrawMinimap(const std::vector<Figure>& figures, uint32_t target,
                   std::optional<Vector3> destination, float heading,
                   MinimapTurn turn, Vector2 top_left, float radius,
                   const std::vector<Banner>& standards = {});

  /// In points, for what goes under it.
  float minimap_bottom() const { return bottom_; }

  int zoom() const { return zoom_; }

  void set_pin(std::optional<Place> pin) { pin_ = pin; }

  /// By their ids, which the map marks.
  void set_party(std::vector<uint32_t> party) { party_ = std::move(party); }

  bool TakeShare() { return std::exchange(share_, false); }
  void set_zoom(int zoom);

  /// What the tab of the game menu shows beside the figures.
  struct Marked {
    uint32_t target = 0;
    std::optional<Vector3> destination;
    float heading = 0.0f;
    std::vector<Banner> standards;
  };
  void Mark(Marked marked) { marked_ = std::move(marked); }

  /// As a tab of the game menu, over the whole screen. A click walks there, a
  /// drag moves the map and the wheel brings it closer.
  void BuildPage(const MenuPage& page, const std::vector<Figure>& figures);
  std::optional<Place> TakeWalk() { return std::exchange(walk_, std::nullopt); }

  /// Whether it shows the storey you're on, which a click is then on too.
  bool indoors() const { return level_.has_value(); }

 private:
  /// Closer by a factor, round a place on the screen that stays where it is.
  void Zoom(float by, ImVec2 at, ImVec2 origin, float across);
  void KeepOnLand();
  looks::ChartMarks MarksOf(uint32_t target, std::optional<Vector3> destination,
                            const std::vector<Banner>& standards,
                            bool all) const;

  void ShowCastle(const Terrain& terrain, std::optional<float> level);
  void DropCastles(std::size_t kept);
  void DrawSheets(ImDrawList* draw, const MapView& view, ImVec2 min,
                  ImVec2 max) const;

  RenderTexture2D sheet_{};
  // The latest one first, for going up and down a stair to cut each one once.
  std::vector<looks::CastlePrint> castles_;
  std::optional<float> level_;
  std::string town_;
  float town_radius_ = 0.0f;
  std::vector<uint32_t> party_;
  float half_ = 0.0f;
  int land_ = 0;
  int zoom_ = 1;
  float bottom_ = 0.0f;
  float wide_ = 1.0f;
  Place middle_{};
  std::optional<Place> pin_;
  bool share_ = false;
  Marked marked_;
  std::optional<Place> walk_;
  bool dragged_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MAP_H_
