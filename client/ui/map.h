#ifndef NANOMMO_CLIENT_UI_MAP_H_
#define NANOMMO_CLIENT_UI_MAP_H_

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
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
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"

namespace nanommo {

enum class MinimapTurn { kNorthUp, kWithCamera };

/// Projection from the world to the screen. turn is the bearing that points up.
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

  /// The place drawn at a point on the screen.
  Place Under(ImVec2 point) const {
    const float c = std::cos(turn);
    const float s = std::sin(turn);
    const float x = (point.x - origin.x) / scale;
    const float y = (point.y - origin.y) / scale;
    return {.x = centre.x + x * c - y * s, .z = centre.z + x * s + y * c};
  }
};

/// The square of a land on the map, with half the width in meters.
struct MapTile {
  int land = 0;
  Place middle;
  float half = 0.0f;
};

struct MapSpot {
  int land = 0;
  LocalPlace at;
};

/// The land that a place in the world is in. Unset past the edges of all tiles.
std::optional<MapSpot> SpotAt(Place place, std::span<const MapTile> tiles);

/// As Terrain::Standing() in the land that the place is in, but on the deck of
/// a bridge for a place on storey 0 that the map covers with one, in
/// water deep enough to swim in, short of the current at the outer edges, and
/// beside what stands there, up to 8 m away.
std::optional<Position> StandingOnMap(const WorldGround& ground, Position at);

class LandMap {
 public:
  /// Zoom levels, as meters from the player to the edge of the minimap.
  static constexpr std::array<float, 3> kZooms = {25.0f, 45.0f, 80.0f};
  static constexpr float kWidest = 6.0f;

  LandMap() = default;
  ~LandMap();

  LandMap(const LandMap&) = delete;
  LandMap& operator=(const LandMap&) = delete;

  /// Cuts the sheet of a land, beside those of the lands joined to it.
  void Add(const Terrain& terrain, int land, const world::Land& entry);
  bool Has(int land) const;
  void Clear();
  /// Puts the land that the player is in, whose sheet is cut, in the middle.
  void Show(const Terrain& terrain, int land);

  /// Switches between the roofs of a castle and the player's storey.
  void Follow(const Terrain& terrain, const std::vector<Figure>& figures);

  /// radius in points at scale 1. Returns true on a double click.
  bool DrawMinimap(const std::vector<Figure>& figures, uint32_t target,
                   std::optional<Vector3> destination, float heading,
                   MinimapTurn turn, Vector2 top_left, float radius,
                   const std::vector<Banner>& standards = {});

  float minimap_bottom() const { return bottom_; }

  int zoom() const { return zoom_; }

  void set_pin(std::optional<Place> pin) { pin_ = pin; }

  /// Places that the quests in progress ask to visit.
  void set_quests(std::vector<Place> quests) { quests_ = std::move(quests); }

  /// Where the monsters live that the quests in progress want killed.
  void set_haunts(std::vector<looks::Haunt> haunts) {
    haunts_ = std::move(haunts);
  }

  void set_party(std::vector<looks::Comrade> party) {
    party_ = std::move(party);
  }

  void set_zoom(int zoom);

  struct Marked {
    uint32_t target = 0;
    std::optional<Vector3> destination;
    float heading = 0.0f;
    std::vector<Banner> standards;
  };
  void Mark(Marked marked) { marked_ = std::move(marked); }

  /// Full-size map. Click to walk, drag to pan, wheel to zoom.
  /// wheel in notches, which zoom.
  void BuildPage(const MenuPage& page, const std::vector<Figure>& figures,
                 float wheel);
  std::optional<Place> TakeWalk() { return std::exchange(walk_, std::nullopt); }
  /// The NPC whose mark was clicked in place of the ground, or 0.
  uint32_t TakeNpc() { return std::exchange(npc_, 0); }

  /// Under the pointer on the full map. Unset on a touch screen, off the map
  /// and past the edges of the lands.
  std::optional<MapSpot> pointed() const { return pointed_; }

  /// True if the map shows a storey, which clicks then refer to.
  bool indoors() const { return level_.has_value(); }

 private:
  struct Sheet {
    /// With the names as the world file has them.
    looks::ChartSite site;
    float half = 0.0f;
    /// Unset for a land under the ground, which shows the rooms alone.
    looks::LandPrint print;
  };

  /// The full map on the screen.
  struct PageFrame {
    ImVec2 min;
    ImVec2 max;
    ImVec2 origin;
    /// From the origin to where the edge of the land may come.
    ImVec2 reach;

    /// Of a land at zoom 1, which fits between the fades.
    float across() const { return 0.85f * (max.y - min.y); }
  };
  static PageFrame FrameOf(const MenuPage& page);

  /// The text at the top left of the full map.
  struct Written {
    /// The bottom right corner.
    ImVec2 max;
    /// Where the line of the coordinates goes on.
    ImVec2 next;
  };

  float ScaleOn(const PageFrame& frame) const {
    return frame.across() * wide_ / (2.0f * half_);
  }
  MapView ViewOn(const PageFrame& frame) const {
    return {.centre = middle_, .origin = frame.origin, .scale = ScaleOn(frame)};
  }
  std::optional<MapSpot> SpotOnSheets(Place place) const;
  /// Multiplies the zoom by a factor and keeps the position under at fixed.
  void Zoom(float by, ImVec2 at, const PageFrame& frame);
  void KeepOnLand(const PageFrame& frame);
  /// Takes the drags, the wheel and the clicks on the map.
  void Steer(const PageFrame& frame, const std::vector<Figure>& figures,
             float wheel);
  /// Names the NPC under the pointer, whom a click on their mark asks for.
  void PointAtNpc(const looks::ChartView& chart,
                  const std::vector<Figure>& figures,
                  const looks::ChartMarks& marks);
  Written WritePage(const MenuPage& page, const std::vector<Figure>& figures);
  /// Writes the coordinates under the pointer beside those of the player.
  /// Returns the bottom right corner of all the text.
  ImVec2 WritePointed(const Written& written) const;
  looks::ChartMarks MarksOf(uint32_t target, std::optional<Vector3> destination,
                            const std::vector<Banner>& standards,
                            bool all) const;

  void ShowCastle(const Terrain& terrain, std::optional<float> level);
  void DropCastles(std::size_t kept);
  /// The color of the water, which goes under DrawSheets().
  void DrawWaters(ImDrawList* draw, const MapView& view, ImVec2 min,
                  ImVec2 max) const;
  void DrawSheets(ImDrawList* draw, const MapView& view, ImVec2 min,
                  ImVec2 max) const;
  /// Fades out at the sides that no other sheet continues.
  void DrawSheet(ImDrawList* draw, const Sheet& sheet, const Texture2D& layer,
                 const MapView& view) const;

  std::vector<Sheet> sheets_;
  // LRU cache of castle maps by storey, most recent first.
  std::vector<looks::CastlePrint> castles_;
  std::optional<float> level_;
  std::vector<looks::Comrade> party_;
  Place land_middle_;
  /// Under the ground the full map is of the rooms, and else of the land.
  bool buried_ = false;
  Place charted_;
  float half_ = 0.0f;
  int land_ = 0;
  int zoom_ = 1;
  float bottom_ = 0.0f;
  float wide_ = 1.0f;
  /// Of the view on the full map.
  Place middle_;
  /// Whether the player dragged or zoomed the map, which has them in the middle
  /// until then.
  bool moved_ = false;
  std::optional<Place> pin_;
  std::vector<Place> quests_;
  std::vector<looks::Haunt> haunts_;
  Marked marked_;
  std::optional<Place> walk_;
  uint32_t npc_ = 0;
  std::optional<MapSpot> pointed_;
  bool dragged_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MAP_H_
