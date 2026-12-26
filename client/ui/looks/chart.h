#ifndef NANOMMO_CLIENT_UI_LOOKS_CHART_H_
#define NANOMMO_CLIENT_UI_LOOKS_CHART_H_

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"
#include "client/scenery/standards.h"
#include "common/content/world.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

/// Renders the map of a land, north at the first texture row. The border is
/// plain paper, which clamping repeats beyond the land.
RenderTexture2D CutLand(const Terrain& land, const world::Land& entry,
                        bool lava);

/// Turns what is drawn while it lives from ink on paper into chalk on a dark
/// ground. `bare` leaves the paper out, for CutLand().
class Chalked {
 public:
  Chalked(ImDrawList* draw, bool bare);
  ~Chalked();
  Chalked(const Chalked&) = delete;
  Chalked& operator=(const Chalked&) = delete;

 private:
  ImDrawList* draw_;
};

/// A member of the player's party, where the server last said they were.
struct Comrade {
  uint32_t id = 0;
  std::string name;
  int land = 0;
  Place at;
};

struct ChartMarks {
  int land = 0;
  uint32_t target = 0;
  std::optional<Vector3> destination;
  std::optional<Place> pin;
  const std::vector<Banner>* standards = nullptr;
  std::vector<Comrade> party;
  /// Storey shown on a castle map. Figures on other storeys are left out.
  std::optional<float> level;
  /// Translated town name, empty for none, its middle and its radius in meters.
  std::string town;
  Place town_at;
  float town_radius = 0.0f;
  /// Translated name of the crossing, empty for none, and its place.
  std::string crossing;
  Crossing crossing_at;
  /// Adds monsters and names, for the full map.
  bool all = false;
};

/// World to screen. on converts a position in meters, way a direction.
struct ChartView {
  std::function<ImVec2(float x, float z)> on;
  std::function<ImVec2(float x, float z)> way;
  ImVec2 min;
  ImVec2 max;
};

/// The party without the player, in the land of the map. Those in sight stand
/// where `figures` have them. Other players in sight aren't on the map.
std::vector<Comrade> ComradesOn(const std::vector<Figure>& figures,
                                const ChartMarks& marks);

void DrawChartMarks(ImDrawList* draw, const ChartView& view,
                    const std::vector<Figure>& figures,
                    const ChartMarks& marks);

/// bearing in radians, clockwise from up. `over` is how far past the edge of
/// the map its middle is, in pixels.
void DrawNorth(ImDrawList* draw, ImVec2 min, ImVec2 max, float bearing,
               float over);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CHART_H_
