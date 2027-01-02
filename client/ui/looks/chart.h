#ifndef NANOMMO_CLIENT_UI_LOOKS_CHART_H_
#define NANOMMO_CLIENT_UI_LOOKS_CHART_H_

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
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

/// The map of a land in two layers, north at the first texture row.
struct LandPrint {
  /// On paper. The border is plain paper, which clamping repeats beyond the
  /// land.
  RenderTexture2D ink{};
  /// The color of the water, which goes under the ink.
  Texture2D wash{};
};

/// Renders both. The caller unloads them.
LandPrint CutLand(const Terrain& land, const world::Land& entry, bool lava);
void Unload(const LandPrint& print);

/// Where a map fades out, in ImGui's units. Without a box it fades nowhere.
///
/// ```
///   min +----------------------+
///       |  fade.y              |
///       |  +--------+          |
///       |  | text   | around   |
///       |  +--------+          |
///       | fade.x        fade.z |
///       |  fade.w              |
///       +----------------------+ max
/// ```
struct ChartFade {
  ImVec2 min{-kFar, -kFar};
  ImVec2 max{kFar, kFar};
  /// Widths at the left, top, right and bottom.
  ImVec4 fade;
  /// Text in the top left corner, with the width of the fade around it.
  ImVec2 text_min{-kFar, -kFar};
  ImVec2 text_max{-kFar, -kFar};
  float around = 0.0f;

  static constexpr float kFar = 1e5f;
};

/// Turns what is drawn while it lives from ink on paper into chalk on a dark
/// ground. `bare` leaves the paper out, for CutLand().
class Chalked {
 public:
  Chalked(ImDrawList* draw, bool bare, const ChartFade& fade = {});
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

/// A land on the map.
struct ChartSite {
  int land = 0;
  Place middle;
  /// Translated name of its town, empty for none, and the radius in meters.
  std::string town;
  float town_radius = 0.0f;
  /// Translated name of its crossing, empty for none, and its place.
  std::string crossing;
  Crossing crossing_at;
};

/// A round area with the monsters of a quest, in meters.
struct Haunt {
  Place middle;
  float radius = 0.0f;
};

/// The one whose edge is the closest to `at`, or nullptr without one or from
/// inside of one.
const Haunt* ClosestHaunt(std::span<const Haunt> haunts, Place at);

struct ChartMarks {
  std::vector<ChartSite> sites;
  uint32_t target = 0;
  std::optional<Vector3> destination;
  std::optional<Place> pin;
  /// Places to visit for a quest.
  std::vector<Place> quests;
  std::vector<Haunt> haunts;
  const std::vector<Banner>* standards = nullptr;
  std::vector<Comrade> party;
  /// Storey shown on a castle map. Figures on other storeys are left out.
  std::optional<float> level;
  /// Adds names, for the full map.
  bool all = false;
  /// Names the lands in place of what is in them.
  bool far = false;
};

/// World to screen. on converts a position in meters, way a direction.
struct ChartView {
  std::function<ImVec2(float x, float z)> on;
  std::function<ImVec2(float x, float z)> way;
  ImVec2 min;
  ImVec2 max;
  ChartFade fade = {};
};

/// The place of a mark that waits on the rim of the map, inside the fade and
/// beside the text.
ImVec2 OnRim(const ChartView& view, ImVec2 at, float inset);

/// The party without the player, in the lands of the map. Those in sight stand
/// where `figures` have them. Other players in sight aren't on the map.
std::vector<Comrade> ComradesOn(const std::vector<Figure>& figures,
                                const ChartMarks& marks);

void DrawChartMarks(ImDrawList* draw, const ChartView& view,
                    const std::vector<Figure>& figures,
                    const ChartMarks& marks);

/// The NPC to talk to whose mark, name or dot is at a point of the screen, or
/// nullptr. Takes points beside them too, more so for a finger. Leaves out the
/// dots that `level` leaves out as in ChartMarks.
const Figure* NpcOnChart(const ChartView& view,
                         const std::vector<Figure>& figures,
                         std::optional<float> level, ImVec2 point);

/// bearing in radians, clockwise from up. `over` is how far past the edge of
/// the map its middle is, in pixels.
void DrawNorth(ImDrawList* draw, ImVec2 min, ImVec2 max, float bearing,
               float over);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CHART_H_
