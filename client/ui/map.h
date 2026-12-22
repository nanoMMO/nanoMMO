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
#include "client/ui/looks/chart.h"
#include "client/ui/looks/look.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The ground and its sea, at kPixelsPerMetre pixels a meter.
Image DrawLand(const Terrain& terrain, int land, const Image& overhead);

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

  /// Takes and unloads the picture, such as Renderer::Overhead draws. The
  /// terrain is read again for another look, and has to outlast the map.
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

  /// By their ids, which the woodcut's map marks.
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

  /// Returns the place clicked, to walk to.
  std::optional<Place> DrawMap(const std::vector<Figure>& figures,
                               uint32_t target,
                               std::optional<Vector3> destination,
                               float heading, bool* open,
                               const std::vector<Banner>& standards = {});

 private:
  /// Closer by a factor, round a place on the screen that stays where it is.
  void Zoom(float by, ImVec2 at, ImVec2 origin, float across);
  void KeepOnLand();
  void DrawRound(ImDrawList* draw, const MapView& view, float radius,
                 float heading, const std::vector<Figure>& figures,
                 uint32_t target, std::optional<Vector3> destination,
                 const std::vector<Banner>& standards) const;
  /// Cut the first time it's asked for.
  const Texture2D& Sheet();
  looks::ChartMarks MarksOf(uint32_t target, std::optional<Vector3> destination,
                            const std::vector<Banner>& standards,
                            bool all) const;

  Texture2D texture_{};
  RenderTexture2D sheet_{};
  const Terrain* terrain_ = nullptr;
  std::vector<uint32_t> party_;
  float half_ = 0.0f;
  int land_ = 0;
  int zoom_ = 1;
  float bottom_ = 0.0f;
  float wide_ = 1.0f;
  Place middle_{};
  std::optional<Place> pin_;
  bool share_ = false;
  UiLook sheet_look_ = UiLook::kWoodcut;
  Marked marked_;
  std::optional<Place> walk_;
  bool dragged_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MAP_H_
