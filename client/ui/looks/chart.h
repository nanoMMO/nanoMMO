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

/// Paper under the map.
void DrawMapSheet(ImDrawList* draw, ImVec2 min, ImVec2 max);

struct ChartMarks {
  int land = 0;
  uint32_t target = 0;
  std::optional<Vector3> destination;
  std::optional<Place> pin;
  const std::vector<Banner>* standards = nullptr;
  /// Player ids.
  std::vector<uint32_t> party;
  /// Storey shown on a castle map. Figures on other storeys are left out.
  std::optional<float> level;
  /// Translated town name, empty for none, and the town radius in meters.
  std::string town;
  float town_radius = 0.0f;
  /// Adds monsters, other players and names, for the full map.
  bool all = false;
};

/// World to screen. on converts a position in meters, way a direction.
struct ChartView {
  std::function<ImVec2(float x, float z)> on;
  std::function<ImVec2(float x, float z)> way;
  ImVec2 min;
  ImVec2 max;
};

void DrawChartMarks(ImDrawList* draw, const ChartView& view,
                    const std::vector<Figure>& figures,
                    const ChartMarks& marks);

/// N at the edge of the map. bearing in radians, clockwise from up.
void DrawNorth(ImDrawList* draw, ImVec2 min, ImVec2 max, float bearing);

/// Land name across the bottom right corner. Returns y for the next line.
float DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const std::string& name);

/// Right-aligned line of text with its top at y. Returns its bottom.
float RightRibbon(ImDrawList* draw, ImFont* font, float size, float right,
                  float y, const std::string& text, ImU32 color);

/// Largest guild nearby, "31 of PleaseSubscribe here".
/// Empty below five members.
std::string CrowdLine(const std::vector<Figure>& figures);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CHART_H_
