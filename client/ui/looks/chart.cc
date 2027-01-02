#include "client/ui/looks/chart.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/render/picking.h"
#include "client/render/program.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/parts.h"
#include "client/ui/looks/shaded.h"
#include "client/ui/looks/town_print.h"
#include "client/ui/looks/woodblock.h"
#include "client/ui/theme.h"
#include "common/content/world.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

namespace {

constexpr int kMostPixels = 3072;
// On phones and in the browser.
constexpr int kMostOnSmall = 2048;
constexpr float kPixelsAMeter = 8.0f;

/// The ground of a land at the corners of squares a meter wide, by rows from
/// the northwestern corner.
struct Relief {
  explicit Relief(const Terrain& land)
      : cells(static_cast<int>(2.0f * land.half_size())), from(land.corner()) {
    heights.reserve(static_cast<std::size_t>(cells + 1) * (cells + 1));
    for (int j = 0; j <= cells; ++j) {
      for (int i = 0; i <= cells; ++i) {
        heights.push_back(land.Height(from.x + static_cast<float>(i),
                                      from.z + static_cast<float>(j)));
      }
    }
  }

  float At(int i, int j) const {
    return heights[static_cast<std::size_t>(j) * (cells + 1) + i];
  }
  /// Of the four corners of a square, clockwise from the northwestern one.
  std::array<float, 4> Around(int i, int j) const {
    return {At(i, j), At(i + 1, j), At(i + 1, j + 1), At(i, j + 1)};
  }

  int cells;
  Place from;
  std::vector<float> heights;
};

void CutShore(Woodblock& block, const Relief& relief) {
  constexpr std::array<ImVec2, 4> kCorners{{{0, 0}, {1, 0}, {1, 1}, {0, 1}}};
  for (int j = 0; j < relief.cells; ++j) {
    for (int i = 0; i < relief.cells; ++i) {
      const std::array<float, 4> h = relief.Around(i, j);
      std::vector<ImVec2> crossed;
      for (std::size_t e = 0; e < 4; ++e) {
        const std::size_t f = (e + 1) % 4;
        if ((h[e] < 0.0f) == (h[f] < 0.0f)) {
          continue;
        }
        const ImVec2 at =
            ImLerp(kCorners[e], kCorners[f], h[e] / (h[e] - h[f]));
        crossed.push_back(
            block.At(relief.from.x + static_cast<float>(i) + at.x,
                     relief.from.z + static_cast<float>(j) + at.y));
      }
      for (std::size_t p = 0; p + 1 < crossed.size(); p += 2) {
        const ImVec2 a = crossed[p];
        const ImVec2 b = crossed[p + 1];
        const float long_ = std::max(std::hypot(b.x - a.x, b.y - a.y), 0.1f);
        const ImVec2 over{(b.x - a.x) / long_, (b.y - a.y) / long_};
        Stroke(block.list(),
               {{a.x - over.x, a.y - over.y}, {b.x + over.x, b.y + over.y}},
               Even(block.Wide(0.85f)), kInk);
      }
    }
  }
}

/// A texel to a square meter, in the color of the water, which is clear on
/// land and thins out toward the deep.
Texture2D WashOf(const Relief& relief, Color water) {
  constexpr float kShore = 0.3f;
  constexpr float kDeep = 6.0f;
  constexpr float kLeftInTheDeep = 0.55f;
  std::vector<Color> texels;
  texels.reserve(static_cast<std::size_t>(relief.cells) * relief.cells);
  for (int j = 0; j < relief.cells; ++j) {
    for (int i = 0; i < relief.cells; ++i) {
      const std::array<float, 4> h = relief.Around(i, j);
      const float height = (h[0] + h[1] + h[2] + h[3]) / 4.0f;
      const float wet = std::clamp(0.5f - height / kShore, 0.0f, 1.0f);
      const float deep = std::clamp(-height / kDeep, 0.0f, 1.0f);
      texels.push_back(
          Fade(water, wet * std::lerp(1.0f, kLeftInTheDeep, deep)));
    }
  }
  const Texture2D wash =
      LoadTextureFromImage({.data = texels.data(),
                            .width = relief.cells,
                            .height = relief.cells,
                            .mipmaps = 1,
                            .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
  SetTextureFilter(wash, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(wash, TEXTURE_WRAP_CLAMP);
  return wash;
}

void CutWater(Woodblock& block, const Terrain& land, ImU32 color) {
  constexpr float kRow = 1.9f;
  constexpr float kStep = 0.75f;
  constexpr float kDeep = 1.6f;
  const float half = land.half_size() - 1.0f;
  const Place low = land.InWorld({.x = -half, .z = -half});
  const Place high = land.InWorld({.x = half, .z = half});
  // A moat is deep right at the bank, so measure the distance to the shore.
  const Storeys::Site* castle = land.castle();
  const auto by_a_cliff = [&](float x, float z, float reach) {
    constexpr float kMoat = 40.0f;
    if (castle == nullptr || x < castle->bounds().x0 - kMoat ||
        x > castle->bounds().x1 + kMoat || z < castle->bounds().z0 - kMoat ||
        z > castle->bounds().z1 + kMoat) {
      return false;
    }
    return land.Height(x - reach, z) > 0.0f ||
           land.Height(x + reach, z) > 0.0f ||
           land.Height(x, z - reach) > 0.0f || land.Height(x, z + reach) > 0.0f;
  };
  uint32_t seed = 70;
  float z = low.z;
  for (int j = 0; z < high.z; ++j) {
    float from = high.x;
    bool wet = false;
    float reach = 0.0f;
    for (int i = 0;; ++i) {
      const float x = low.x + static_cast<float>(i) * kStep;
      if (x > high.x) {
        break;
      }
      const float height = land.Height(x, z);
      if (reach <= 0.0f) {
        reach =
            kDeep * (j % 2 == 0 ? 1.7f : 0.7f) * (0.6f + 0.8f * Chance(++seed));
      }
      const bool here = height < 0.0f && x + kStep < high.x &&
                        (height > -reach || by_a_cliff(x, z, 2.5f * reach));
      if (here && !wet) {
        from = x;
      } else if (!here && wet && x - from > 1.4f) {
        Stroke(block.list(),
               Between(block.At(from, z), block.At(x - 0.7f, z), 5),
               Swelling(block.Wide(0.8f)), color);
      }
      if (!here) {
        reach = 0.0f;
      }
      wet = here;
    }
    z += kRow;
  }
}

void CutSlopes(Woodblock& block, const Terrain& land) {
  constexpr float kApart = 2.6f;
  constexpr float kSteep = 0.42f;
  const float half = land.half_size() - 3.0f;
  std::vector<float> places;
  float place = -half;
  while (place < half) {
    places.push_back(place);
    place += kApart;
  }
  uint32_t seed = 4000;
  for (const float z : places) {
    for (const float x : places) {
      const auto [at_x, at_z] =
          land.InWorld({.x = x + kApart * 0.6f * Chance(++seed),
                        .z = z + kApart * 0.6f * Chance(++seed)});
      if (land.Height(at_x, at_z) < 0.4f || land.InTown(at_x, at_z)) {
        continue;
      }
      const float dx =
          (land.Height(at_x + 1.0f, at_z) - land.Height(at_x - 1.0f, at_z)) /
          2.0f;
      const float dz =
          (land.Height(at_x, at_z + 1.0f) - land.Height(at_x, at_z - 1.0f)) /
          2.0f;
      const float steep = std::hypot(dx, dz);
      if (steep < kSteep) {
        continue;
      }
      const float reach = 1.3f + 1.4f * std::min(steep - kSteep, 1.0f);
      const ImVec2 from = block.At(at_x, at_z);
      const ImVec2 to =
          block.At(at_x - dx / steep * reach, at_z - dz / steep * reach);
      Stroke(block.list(), Between(from, to, 4), Tapering(block.Wide(0.62f)),
             kInk);
    }
  }
}

void CutTrees(Woodblock& block, const Terrain& land) {
  constexpr float kApart = 4.6f;
  std::vector<Tree> planted;
  std::vector<Tree> trees = land.trees();
  std::ranges::sort(trees, std::ranges::greater{}, &Tree::scale);
  for (const Tree& tree : trees) {
    const float room = kApart * std::max(tree.scale * 0.6f, 1.0f);
    if (std::ranges::none_of(planted, [&](const Tree& other) {
          return std::hypot(other.x - tree.x, other.z - tree.z) < room;
        })) {
      planted.push_back(tree);
    }
  }
  std::ranges::sort(planted, {}, &Tree::z);
  for (const Tree& tree : planted) {
    CutTree(block, block.At(tree.x, tree.z),
            block.Wide(1.75f * std::clamp(std::sqrt(tree.scale), 0.85f, 2.0f)));
  }
}

void DrawIconOn(ImDrawList* draw, std::string_view icon, ImVec2 at, float size,
                ImU32 color = kInk) {
  Stamped(draw, {std::round(at.x), std::round(at.y)},
          StampKey(icon, 340, color, size), [&](ImVec2 to) {
            DrawSilhouette(draw, IconNamed(icon), to, size, kSheet, Ui(2.4f));
            DrawIcon(draw, IconNamed(icon), to, size,
                     {.body = color, .other = kRed, .cut = kSheet});
          });
}

void Dot(ImDrawList* draw, ImVec2 at, float radius, ImU32 color, ImU32 rim) {
  draw->AddCircleFilled(at, radius + Ui(1.6f), rim, 10);
  draw->AddCircleFilled(at, radius, color, 10);
}

ImU32 Solid(Color color) { return IM_COL32(color.r, color.g, color.b, 255); }

// The ground that a mark stands out from, and the rim.
void Roundel(ImDrawList* draw, ImVec2 at, float radius, ImU32 rim) {
  draw->AddCircleFilled(at, radius + Ui(1.5f), kSheet);
  draw->AddCircle(at, radius, rim, 0, Ui(1.8f));
}

void DrawYou(ImDrawList* draw, ImVec2 at, ImVec2 ahead, float r) {
  const auto point = [&](float along, float across) {
    return ImVec2{at.x + (ahead.x * along - ahead.y * across) * r,
                  at.y + (ahead.y * along + ahead.x * across) * r};
  };
  const Path arrow = Clockwise({point(1.0f, 0.0f), point(-0.7f, 0.6f),
                                point(-0.3f, 0.0f), point(-0.7f, -0.6f)});
  Stroke(draw, arrow, Even(Ui(7.0f)), kSheet, true);
  Fill(draw, arrow, kRed);
  Stroke(draw, arrow, Even(Ui(1.6f)), kInk, true);
}

// A wash with a rim drawn by hand, and claws where there's room for them.
void DrawHaunt(ImDrawList* draw, const ChartView& view, const Haunt& haunt) {
  constexpr int kTurns = 20;
  const ImVec2 at = view.on(haunt.middle.x, haunt.middle.z);
  const ImVec2 aside = view.on(haunt.middle.x + haunt.radius, haunt.middle.z);
  const float radius =
      std::max(std::hypot(aside.x - at.x, aside.y - at.y), Ui(5.0f));
  if (at.x + radius < view.min.x || at.x - radius > view.max.x ||
      at.y + radius < view.min.y || at.y - radius > view.max.y) {
    return;
  }
  const auto seed = static_cast<uint32_t>(
      std::lround(haunt.middle.x * 31.0f + haunt.middle.z * 17.0f));
  Path rim;
  rim.reserve(kTurns);
  for (int i = 0; i < kTurns; ++i) {
    const float turn =
        2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / kTurns;
    const float out =
        radius * (0.9f + 0.2f * Chance(seed + static_cast<uint32_t>(i)));
    rim.emplace_back(at.x + out * std::cos(turn), at.y + out * std::sin(turn));
  }
  Fill(draw, rim, Faded(kOchre, 0.2f));
  Stroke(draw, rim, Even(Ui(1.4f)), kOchre, true);
  if (const float side = Ui(15.0f); radius > 0.8f * side) {
    DrawIconOn(draw, "claws", at, side, kOchre);
  }
}

const ChartSite* SiteOf(const ChartMarks& marks, int land) {
  const auto site = std::ranges::find(marks.sites, land, &ChartSite::land);
  return site != marks.sites.end() ? &*site : nullptr;
}

// Height of an NPC's name on the full map.
constexpr float kNpcName = 21.0f;

// Centered on x, with the top at y.
ImRect NameBox(const std::string& text, ImVec2 at, float size) {
  const ImVec2 extent = Extent(GetFonts().title, size, text);
  return {at.x - extent.x / 2.0f, at.y, at.x + extent.x / 2.0f,
          at.y + extent.y};
}

bool OnLevel(const Figure& figure, std::optional<float> level) {
  return !level || std::abs(figure.position.y - *level) < 3.0f;
}

// What an NPC without a quest does for players, as an icon, or empty.
std::string_view SignOf(const Figure& figure) {
  if (!figure.sells.empty()) {
    return "coin";
  }
  return figure.teaches.empty() ? "" : "skills";
}

bool IsDot(const Figure& npc) { return npc.mark == 0 && SignOf(npc).empty(); }

// Whether the map is large enough for the names of the gates in a town or at a
// crossing and of NPCs without a quest.
bool IsClose(const ChartView& view) {
  constexpr float kPointsPerMeter = 5.0f;
  const ImVec2 middle = view.on(0.0f, 0.0f);
  const ImVec2 aside = view.on(1.0f, 0.0f);
  return std::hypot(aside.x - middle.x, aside.y - middle.y) >
         Ui(kPointsPerMeter);
}

// A name on the full map.
struct Label {
  // nullptr for the name of a place.
  const Figure* npc = nullptr;
  std::string text;
  float size = 0.0f;
  ImRect box;
};

// Places names one after another and leaves out those without room.
class Labels {
 public:
  explicit Labels(const ChartView& view) : inside_(view.min, view.max) {}

  void Reserve(const ImRect& box) { taken_.push_back(box); }

  // Centered on `at.x` with the top at `at.y`.
  bool Add(std::string text, ImVec2 at, float size,
           const Figure* npc = nullptr) {
    const ImRect box = NameBox(text, at, size);
    if (!inside_.Contains(box) ||
        std::ranges::any_of(
            taken_, [&](const ImRect& other) { return other.Overlaps(box); })) {
      return false;
    }
    Reserve(box);
    labels_.push_back(
        {.npc = npc, .text = std::move(text), .size = size, .box = box});
    return true;
  }

  std::vector<Label> Take() && { return std::move(labels_); }

 private:
  ImRect inside_;
  std::vector<ImRect> taken_;
  std::vector<Label> labels_;
};

void AddPlaces(Labels& labels, const ChartView& view, const ChartMarks& marks) {
  for (const ChartSite& site : marks.sites) {
    if (!site.town.empty()) {
      labels.Add(
          site.town,
          view.on(site.middle.x, site.middle.z + site.town_radius + 2.0f),
          Ui(30.0f));
    }
    if (!site.crossing.empty()) {
      const Crossing& at = site.crossing_at;
      labels.Add(site.crossing, view.on(at.x, at.z + at.radius), Ui(26.0f));
    }
  }
  for (const Gate& gate : Gates()) {
    const ChartSite* site = SiteOf(marks, gate.land);
    if (site == nullptr) {
      continue;
    }
    const bool grouped =
        !gate.pillars ||
        std::hypot(gate.place.x - site->middle.x,
                   gate.place.z - site->middle.z) < site->town_radius;
    if (!grouped || IsClose(view)) {
      const ImVec2 at = view.on(gate.place.x, gate.place.z);
      labels.Add(std::string(LandName(Lands()[gate.to].name)),
                 {at.x, at.y + Ui(11.0f)}, Ui(24.0f));
    }
  }
}

// Under the mark, or over it where something else is below.
void AddNpc(Labels& labels, const ChartView& view, const Figure& npc) {
  const ImVec2 at = view.on(npc.position.x, npc.position.z);
  const float aside = Ui(IsDot(npc) ? 6.0f : 14.0f);
  const float size = Ui(kNpcName);
  if (!labels.Add(npc.name, {at.x, at.y + aside}, size, &npc)) {
    const float tall = Extent(GetFonts().title, size, npc.name).y;
    labels.Add(npc.name, {at.x, at.y - aside - tall}, size, &npc);
  }
}

// Of NPCs with a quest, or of those without one.
void ReserveMarks(Labels& labels, const ChartView& view,
                  const std::vector<Figure>& figures, bool quests) {
  for (const Figure& figure : figures) {
    if (figure.npc && (figure.mark != 0) == quests) {
      const ImVec2 at = view.on(figure.position.x, figure.position.z);
      const float half = Ui(IsDot(figure) ? 4.0f : 10.0f);
      labels.Reserve({at.x - half, at.y - half, at.x + half, at.y + half});
    }
  }
}

// The names on the full map. Places come first, then NPCs with a quest.
std::vector<Label> LabelsOn(const ChartView& view,
                            const std::vector<Figure>& figures,
                            const ChartMarks& marks) {
  Labels labels(view);
  if (marks.far) {
    for (const ChartSite& site : marks.sites) {
      labels.Add(std::string(LandName(Lands()[site.land].name)),
                 view.on(site.middle.x, site.middle.z), Ui(30.0f));
    }
    return std::move(labels).Take();
  }
  AddPlaces(labels, view, marks);
  ReserveMarks(labels, view, figures, /*quests=*/true);
  for (const Figure& figure : figures) {
    if (figure.npc && figure.mark != 0) {
      AddNpc(labels, view, figure);
    }
  }
  if (IsClose(view)) {
    ReserveMarks(labels, view, figures, /*quests=*/false);
    for (const Figure& figure : figures) {
      if (figure.npc && figure.mark == 0 && Answers(figure) && !figure.animal &&
          OnLevel(figure, marks.level)) {
        AddNpc(labels, view, figure);
      }
    }
  }
  return std::move(labels).Take();
}

void DrawNames(ImDrawList* draw, const ChartView& view,
               const std::vector<Figure>& figures, const ChartMarks& marks) {
  for (const Label& label : LabelsOn(view, figures, marks)) {
    WriteCut(draw, GetFonts().title, label.size, label.box.Min, kInk, kSheet,
             Ui(4.0f), label.text);
  }
}

// From the rim of the map to the middle of a mark that waits there, and the
// radius of a quest's mark on the minimap.
constexpr float kRim = 9.0f;

// Radius of a quest's mark on the full map.
constexpr float kBadge = 12.0f;

// Around the middle of a mark and of a dot, how far off a click counts. The
// corners of a speech bubble are 15 from the middle.
constexpr float kMarkReach = 18.0f;
constexpr float kDotReach = 10.0f;
constexpr float kFingerReach = 24.0f;

}  // namespace

LandPrint CutLand(const Terrain& land, const world::Land& entry, bool lava) {
  constexpr Color kWater{38, 70, 98, 200};
  constexpr Color kMelt{120, 34, 14, 200};
  const float half = land.half_size();
  const int most = TouchScreen() || OnThePage() ? kMostOnSmall : kMostPixels;
  const float scale =
      std::min(kPixelsAMeter, static_cast<float>(most) / (2.0f * half));
  Woodblock block(land.middle(), half, scale, true);
  CutWater(block, land, lava ? kRed : kInk);
  const Relief relief(land);
  CutShore(block, relief);
  CutSlopes(block, land);
  CutRoads(block, entry);
  CutBridges(block, land);
  CutTrees(block, land);
  CutTown(block, land, entry);
  CutCrossing(block, entry);
  const float all = 2.0f * half * scale;
  block.list()->AddRect({0.0f, 0.0f}, {all, all}, kSheet, 0.0f, 0, 8.0f);
  return {.ink = block.Finish(), .wash = WashOf(relief, lava ? kMelt : kWater)};
}

void Unload(const LandPrint& print) {
  UnloadRenderTexture(print.ink);
  UnloadTexture(print.wash);
}

Chalked::Chalked(ImDrawList* draw, bool bare, const ChartFade& fade)
    : draw_(draw) {
  struct Look {
    float bare;
    ChartFade fade;
  };
  Look look{.bare = bare ? 1.0f : 0.0f, .fade = fade};
  draw_->AddCallback(
      [](const ImDrawList* /*list*/, const ImDrawCmd* command) {
        const Program& program = Shaders().chalked;
        const Look& look = *static_cast<const Look*>(command->UserCallbackData);
        const ChartFade& fade = look.fade;
        // ImGui works in units of the display, gl_FragCoord in pixels.
        const float unit = static_cast<float>(GetRenderWidth()) /
                           std::max(1.0f, ImGui::GetIO().DisplaySize.x);
        const auto pixels = [unit](float x, float y, float z, float w) {
          return Vector4{x * unit, y * unit, z * unit, w * unit};
        };
        BeginShaderMode(program.shader());
        program.Set("bare", look.bare);
        program.Set("tall", static_cast<float>(GetRenderHeight()));
        program.Set("around", fade.around * unit);
        program.Set("box",
                    pixels(fade.min.x, fade.min.y, fade.max.x, fade.max.y));
        program.Set("fade",
                    pixels(fade.fade.x, fade.fade.y, fade.fade.z, fade.fade.w));
        program.Set("text", pixels(fade.text_min.x, fade.text_min.y,
                                   fade.text_max.x, fade.text_max.y));
      },
      &look, sizeof(look));
}

Chalked::~Chalked() {
  draw_->AddCallback([](const ImDrawList* /*list*/,
                        const ImDrawCmd* /*command*/) { EndShaderMode(); });
}

const Haunt* ClosestHaunt(std::span<const Haunt> haunts, Place at) {
  const auto to_edge = [at](const Haunt& haunt) {
    return std::hypot(haunt.middle.x - at.x, haunt.middle.z - at.z) -
           haunt.radius;
  };
  const auto closest = std::ranges::min_element(haunts, {}, to_edge);
  return closest == haunts.end() || to_edge(*closest) < 0.0f ? nullptr
                                                             : &*closest;
}

std::vector<Comrade> ComradesOn(const std::vector<Figure>& figures,
                                const ChartMarks& marks) {
  std::vector<Comrade> shown;
  for (const Comrade& comrade : marks.party) {
    const auto figure =
        std::ranges::find_if(figures, [&comrade](const Figure& near) {
          return near.id == comrade.id && !near.monster && !near.npc;
        });
    if (figure == figures.end()) {
      if (SiteOf(marks, comrade.land) != nullptr) {
        shown.push_back(comrade);
      }
    } else if (!figure->you) {
      shown.push_back(comrade);
      shown.back().at = {.x = figure->position.x, .z = figure->position.z};
    }
  }
  return shown;
}

ImVec2 OnRim(const ChartView& view, ImVec2 at, float inset) {
  // Of the fade's width, where most of a mark's strength is back.
  constexpr float kBack = 0.7f;
  const ChartFade& fade = view.fade;
  const ImVec2 rim{std::clamp(at.x, view.min.x + inset + kBack * fade.fade.x,
                              view.max.x - inset - kBack * fade.fade.z),
                   std::clamp(at.y, view.min.y + inset + kBack * fade.fade.y,
                              view.max.y - inset - kBack * fade.fade.w)};
  const float right = fade.text_max.x + inset + kBack * fade.around;
  const float below = fade.text_max.y + inset + kBack * fade.around;
  if (rim.x >= right || rim.y >= below) {
    return rim;
  }
  return right - rim.x < below - rim.y ? ImVec2{right, rim.y}
                                       : ImVec2{rim.x, below};
}

void DrawChartMarks(ImDrawList* draw, const ChartView& view,
                    const std::vector<Figure>& figures,
                    const ChartMarks& marks) {
  const OnSheet sheet(draw);
  if (!marks.far) {
    for (const Haunt& haunt : marks.haunts) {
      DrawHaunt(draw, view, haunt);
    }
  }
  const auto yours = std::ranges::find_if(figures, &Figure::you);
  const Figure* you = yours == figures.end() ? nullptr : &*yours;
  // Below the marks, which it would hide for whoever stands beside the player.
  if (you != nullptr && marks.all) {
    Roundel(draw, view.on(you->position.x, you->position.z), Ui(18.0f), kRed);
  }
  const auto in = [&](ImVec2 at) {
    return at.x > view.min.x && at.x < view.max.x && at.y > view.min.y &&
           at.y < view.max.y;
  };
  const auto kept = [&](ImVec2 at) { return OnRim(view, at, Ui(kRim)); };
  for (const Gate& gate : Gates()) {
    if (SiteOf(marks, gate.land) != nullptr) {
      if (const ImVec2 at = view.on(gate.place.x, gate.place.z); in(at)) {
        DrawIconOn(draw, "gate", at, Ui(19.0f));
      }
    }
  }
  if (marks.all) {
    DrawNames(draw, view, figures, marks);
  }
  if (marks.standards != nullptr) {
    for (const Banner& standard : *marks.standards) {
      if (const ImVec2 at = view.on(standard.x, standard.z); in(at)) {
        DrawDiamond(draw, at, Ui(6.0f), Solid(standard.color), kInk);
      }
    }
  }
  const Figure* target = nullptr;
  for (const Figure& figure : figures) {
    const ImVec2 at = view.on(figure.position.x, figure.position.z);
    if (figure.npc) {
      if (figure.mark != 0 || !in(at) || !OnLevel(figure, marks.level)) {
        continue;
      }
      if (const std::string_view sign = SignOf(figure);
          !sign.empty() && !marks.far) {
        DrawIconOn(draw, sign, at, Ui(marks.all ? 20.0f : 16.0f));
      } else {
        Dot(draw, at, Ui(2.2f), kSheet, kInk);
      }
    } else if (figure.monster) {
      const bool dead = figure.to == protocol::MOTION_DEAD;
      if (figure.id == marks.target && !dead) {
        target = &figure;
      } else if (figure.tower && in(at)) {
        const float half = Ui(3.6f);
        Fill(draw,
             Rect({at.x - half * 1.5f, at.y - half * 1.5f},
                  {at.x + half * 1.5f, at.y + half * 1.5f}),
             kInk);
        if (!dead) {
          Fill(draw,
               Rect({at.x - half, at.y - half}, {at.x + half, at.y + half}),
               Solid(figure.color));
        }
      }
    }
  }
  for (const Comrade& comrade : ComradesOn(figures, marks)) {
    const ImVec2 at = view.on(comrade.at.x, comrade.at.z);
    if (!in(at)) {
      continue;
    }
    Dot(draw, at, Ui(marks.all ? 4.0f : 3.2f), kOchre, kInk);
    if (marks.all) {
      ImFont* font = GetFonts().text;
      const float tall = Ui(16.0f);
      const ImVec2 extent = Extent(font, tall, comrade.name);
      WriteCut(draw, font, tall, {at.x - extent.x / 2.0f, at.y + Ui(5.0f)},
               kInk, kSheet, Ui(2.5f), comrade.name);
    }
  }
  const float badge = Ui(marks.all ? kBadge : kRim);
  for (const Figure& figure : figures) {
    if (!figure.npc || figure.mark == 0) {
      continue;
    }
    const ImVec2 at = kept(view.on(figure.position.x, figure.position.z));
    if (figure.mark == kToMeet) {
      DrawIconOn(draw, "chat", at, 1.8f * badge, kOchre);
      continue;
    }
    const std::string mark(1, figure.mark);
    ImFont* font = GetFonts().bold;
    const float tall = 2.0f * badge;
    const ImVec2 extent = Extent(font, tall, mark);
    Roundel(draw, at, badge, kOchre);
    Write(draw, font, tall, {at.x - extent.x / 2.0f, at.y - extent.y / 2.0f},
          kOchre, mark);
  }
  if (target != nullptr) {
    DrawIconOn(draw, "skull",
               kept(view.on(target->position.x, target->position.z)),
               Ui(19.0f));
  }
  if (marks.destination) {
    if (const ImVec2 at = view.on(marks.destination->x, marks.destination->z);
        in(at)) {
      const float arm = Ui(5.0f);
      for (const auto& [color, wide] :
           {std::pair{kSheet, 6.0f}, std::pair{kRed, 3.4f}}) {
        Stroke(draw,
               Between({at.x - arm, at.y - arm}, {at.x + arm, at.y + arm}, 4),
               Swelling(Ui(wide)), color);
        Stroke(draw,
               Between({at.x + arm, at.y - arm}, {at.x - arm, at.y + arm}, 4),
               Swelling(Ui(wide)), color);
      }
    }
  }
  if (you != nullptr && !marks.all) {
    const Haunt* haunt = ClosestHaunt(
        marks.haunts, {.x = you->position.x, .z = you->position.z});
    if (haunt != nullptr) {
      const ImVec2 at = view.on(haunt->middle.x, haunt->middle.z);
      if (!in(at)) {
        DrawIconOn(draw, "claws", kept(at), 1.8f * badge, kOchre);
      }
    }
  }
  for (const Place& place : marks.quests) {
    DrawIconOn(draw, "map", kept(view.on(place.x, place.z)), 1.8f * badge,
               kOchre);
  }
  if (marks.pin) {
    const ImVec2 at = kept(view.on(marks.pin->x, marks.pin->z));
    ImFont* font = GetFonts().text;
    const float size = Ui(18.0f);
    const ImVec2 extent = Extent(font, size, ICON_FA_MAP_PIN);
    WriteCut(draw, font, size, {at.x - extent.x / 2.0f, at.y - extent.y}, kRed,
             kSheet, Ui(2.4f), ICON_FA_MAP_PIN);
  }
  if (you != nullptr) {
    // Yaw 0 faces +z, which is south.
    DrawYou(draw, view.on(you->position.x, you->position.z),
            view.way(std::sin(you->yaw), std::cos(you->yaw)),
            Ui(marks.all ? 13.0f : 11.0f));
  }
}

const Figure* NpcOnChart(const ChartView& view,
                         const std::vector<Figure>& figures,
                         const ChartMarks& marks, ImVec2 point) {
  const float finger = TouchScreen() ? kFingerReach : 0.0f;
  const std::vector<Label> labels = LabelsOn(view, figures, marks);
  const auto on_name = [&](const Figure& npc) {
    const auto label = std::ranges::find(labels, &npc, &Label::npc);
    return label != labels.end() && label->box.Contains(point);
  };
  const Figure* closest = nullptr;
  float least = std::numeric_limits<float>::max();
  for (const Figure& figure : figures) {
    const bool marked = figure.mark != 0;
    if (!Answers(figure) || figure.animal ||
        (!marked && !OnLevel(figure, marks.level))) {
      continue;
    }
    const ImVec2 stands = view.on(figure.position.x, figure.position.z);
    const ImVec2 at = marked ? OnRim(view, stands, Ui(kRim)) : stands;
    const float away = std::hypot(at.x - point.x, at.y - point.y);
    const float reach =
        std::max(IsDot(figure) ? kDotReach : kMarkReach, finger);
    if (away < least && (away < Ui(reach) || on_name(figure))) {
      closest = &figure;
      least = away;
    }
  }
  return closest;
}

void DrawNorth(ImDrawList* draw, ImVec2 min, ImVec2 max, float bearing,
               float over) {
  const ImVec2 middle{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  const ImVec2 way{std::sin(bearing), -std::cos(bearing)};
  const float half = (max.x - min.x) / 2.0f + over;
  const float out = half / std::max({std::abs(way.x), std::abs(way.y), 0.01f});
  const ImVec2 at{middle.x + way.x * out, middle.y + way.y * out};
  ImFont* font = GetFonts().bold;
  const float size = Ui(36.0f);
  const std::string north = Tr("compass", "N");
  const ImVec2 extent = Extent(font, size, north);
  WriteCut(draw, font, size, {at.x - extent.x / 2.0f, at.y - extent.y / 2.0f},
           kChalk, kSoot, Ui(3.0f), north);
}

}  // namespace nanommo::looks
