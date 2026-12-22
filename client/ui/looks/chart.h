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

/// The land's map, cut in wood, with its north at the picture's first row. Its
/// edge is bare paper, for what's past the land.
RenderTexture2D CutLand(const Terrain& land, const world::Land& entry,
                        bool lava);

/// The sheet the map is printed on, under it.
void DrawMapSheet(ImDrawList* draw, ImVec2 min, ImVec2 max);

struct ChartMarks {
  int land = 0;
  uint32_t target = 0;
  std::optional<Vector3> destination;
  std::optional<Place> pin;
  const std::vector<Banner>* standards = nullptr;
  /// By their ids.
  std::vector<uint32_t> party;
  /// Of the castle's storey it shows, which leaves out who's on another one.
  std::optional<float> level;
  /// As it's shown, or empty, with its radius in meters.
  std::string town;
  float town_radius = 0.0f;
  /// The big map has the monsters, the other players and names too.
  bool all = false;
};

/// From the land's meters to the screen, and the way a direction goes there.
struct ChartView {
  std::function<ImVec2(float x, float z)> on;
  std::function<ImVec2(float x, float z)> way;
  ImVec2 min;
  ImVec2 max;
};

void DrawChartMarks(ImDrawList* draw, const ChartView& view,
                    const std::vector<Figure>& figures,
                    const ChartMarks& marks);

/// N on the edge of the sheet that's north, by its bearing from the top.
void DrawNorth(ImDrawList* draw, ImVec2 min, ImVec2 max, float bearing);

/// The land's name over the sheet's corner. Returns where the next line goes.
float DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const std::string& name);

/// A line at the right edge, whose top is at y. Returns its bottom.
float RightRibbon(ImDrawList* draw, ImFont* font, float size, float right,
                  float y, const std::string& text, ImU32 color);

/// The biggest guild near you, such as "31 of PleaseSubscribe here", or empty.
std::string CrowdLine(const std::vector<Figure>& figures);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CHART_H_
