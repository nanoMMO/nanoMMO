#include "client/ui/looks/chart.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/parts.h"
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
constexpr int kMostOnTouch = 2048;
constexpr float kPixelsAMeter = 8.0f;

void CutShore(Woodblock& block, const Terrain& land) {
  const float cell = 1.0f;
  const int cells = static_cast<int>(2.0f * land.half_size() / cell);
  const float half = land.half_size();
  std::vector<float> row(static_cast<std::size_t>(cells) + 1);
  std::vector<float> next(row.size());
  const auto heights = [&](int j, std::vector<float>& into) {
    for (int i = 0; i <= cells; ++i) {
      into[static_cast<std::size_t>(i)] =
          land.Height(static_cast<float>(i) * cell - half,
                      static_cast<float>(j) * cell - half);
    }
  };
  heights(0, row);
  for (int j = 0; j < cells; ++j) {
    heights(j + 1, next);
    for (int i = 0; i < cells; ++i) {
      const auto k = static_cast<std::size_t>(i);
      const float h[4] = {row[k], row[k + 1], next[k + 1], next[k]};
      const ImVec2 corners[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
      std::vector<ImVec2> crossed;
      for (int e = 0; e < 4; ++e) {
        const int f = (e + 1) % 4;
        if ((h[e] < 0.0f) == (h[f] < 0.0f)) {
          continue;
        }
        const float t = h[e] / (h[e] - h[f]);
        crossed.push_back(block.At((static_cast<float>(i) + corners[e].x +
                                    (corners[f].x - corners[e].x) * t) *
                                           cell -
                                       half,
                                   (static_cast<float>(j) + corners[e].y +
                                    (corners[f].y - corners[e].y) * t) *
                                           cell -
                                       half));
      }
      for (std::size_t p = 0; p + 1 < crossed.size(); p += 2) {
        // Extends both ends, to join the segments of neighboring cells.
        const ImVec2 a = crossed[p];
        const ImVec2 b = crossed[p + 1];
        const float long_ = std::max(std::hypot(b.x - a.x, b.y - a.y), 0.1f);
        const ImVec2 over{(b.x - a.x) / long_, (b.y - a.y) / long_};
        Stroke(block.list(),
               {{a.x - over.x, a.y - over.y}, {b.x + over.x, b.y + over.y}},
               Even(block.Wide(0.85f)), kInk);
      }
    }
    std::swap(row, next);
  }
}

// Horizontal lines on the water near the shore, alternately long and short.
void CutWater(Woodblock& block, const Terrain& land, ImU32 color) {
  constexpr float kRow = 1.9f;
  constexpr float kStep = 0.75f;
  constexpr float kDeep = 1.6f;
  const float half = land.half_size() - 1.0f;
  // The moat of a castle is deep right at the bank, which the depth test below
  // misses. Measures the distance to the shore there.
  const Storeys* castle = land.storeys();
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
  int j = 0;
  for (float z = -half; z < half; z += kRow, ++j) {
    float from = half;
    bool wet = false;
    float reach = 0.0f;
    for (float x = -half; x <= half; x += kStep) {
      const float height = land.Height(x, z);
      if (reach <= 0.0f) {
        reach =
            kDeep * (j % 2 == 0 ? 1.7f : 0.7f) * (0.6f + 0.8f * Chance(++seed));
      }
      const bool here = height < 0.0f && x + kStep < half &&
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
  }
}

// Short strokes down slopes steeper than kSteep.
void CutSlopes(Woodblock& block, const Terrain& land) {
  constexpr float kApart = 2.6f;
  constexpr float kSteep = 0.42f;
  const float half = land.half_size() - 3.0f;
  uint32_t seed = 4000;
  for (float z = -half; z < half; z += kApart) {
    for (float x = -half; x < half; x += kApart) {
      const float at_x = x + kApart * 0.6f * Chance(++seed);
      const float at_z = z + kApart * 0.6f * Chance(++seed);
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

void DrawIconOn(ImDrawList* draw, std::string_view icon, ImVec2 at,
                float size) {
  Stamped(draw, {std::round(at.x), std::round(at.y)},
          StampKey(icon, 340, kInk, size), [&](ImVec2 to) {
            DrawSilhouette(draw, IconNamed(icon), to, size, kSheet, Ui(2.4f));
            DrawIcon(draw, IconNamed(icon), to, size,
                     {.body = kInk, .other = kRed, .cut = kSheet});
          });
}

void Dot(ImDrawList* draw, ImVec2 at, float radius, ImU32 color, ImU32 rim) {
  draw->AddCircleFilled(at, radius + Ui(1.6f), rim, 10);
  draw->AddCircleFilled(at, radius, color, 10);
}

ImU32 Solid(Color color) { return IM_COL32(color.r, color.g, color.b, 255); }

void DrawYou(ImDrawList* draw, ImVec2 at, ImVec2 ahead) {
  const float r = Ui(11.0f);
  const auto point = [&](float along, float across) {
    return ImVec2{at.x + (ahead.x * along - ahead.y * across) * r,
                  at.y + (ahead.y * along + ahead.x * across) * r};
  };
  const Path arrow = Clockwise({point(1.0f, 0.0f), point(-0.7f, 0.6f),
                                point(-0.3f, 0.0f), point(-0.7f, -0.6f)});
  Stroke(draw, arrow, Even(Ui(5.0f)), kSheet, true);
  Fill(draw, arrow, kRed);
  Stroke(draw, arrow, Even(Ui(1.6f)), kInk, true);
}

// Names of the town and of the lands behind the gates, without overlaps.
void DrawNames(ImDrawList* draw, const ChartView& view,
               const ChartMarks& marks) {
  // Points per meter. Below this scale the gates in a town have no names.
  constexpr float kClose = 5.0f;
  const ImVec2 middle = view.on(0.0f, 0.0f);
  const ImVec2 aside = view.on(1.0f, 0.0f);
  const float scale = std::hypot(aside.x - middle.x, aside.y - middle.y);
  std::vector<ImRect> taken;
  const auto name = [&](const std::string& text, ImVec2 at, float size) {
    ImFont* font = GetFonts().title;
    const ImVec2 extent = Extent(font, size, text);
    const ImRect box(at.x - extent.x / 2.0f, at.y, at.x + extent.x / 2.0f,
                     at.y + extent.y);
    if (!ImRect(view.min, view.max).Contains(box) ||
        std::ranges::any_of(
            taken, [&](const ImRect& other) { return other.Overlaps(box); })) {
      return;
    }
    taken.push_back(box);
    WriteCut(draw, font, size, box.Min, kInk, kSheet, Ui(4.0f), text);
  };
  if (!marks.town.empty()) {
    name(marks.town, view.on(0.0f, marks.town_radius + 2.0f), Ui(30.0f));
  }
  for (const Gate& gate : Gates()) {
    const bool in_town =
        std::hypot(gate.place.x, gate.place.z) < marks.town_radius;
    if (gate.land == marks.land && (!in_town || scale > Ui(kClose))) {
      const ImVec2 at = view.on(gate.place.x, gate.place.z);
      name(std::string(LandName(Lands()[gate.to].name)),
           {at.x, at.y + Ui(11.0f)}, Ui(24.0f));
    }
  }
}

}  // namespace

RenderTexture2D CutLand(const Terrain& land, const world::Land& entry,
                        bool lava) {
  const float half = land.half_size();
  const float scale =
      std::min(kPixelsAMeter,
               static_cast<float>(TouchScreen() ? kMostOnTouch : kMostPixels) /
                   (2.0f * half));
  Woodblock block({}, half, scale, true);
  CutWater(block, land, lava ? kRed : kInk);
  CutShore(block, land);
  CutSlopes(block, land);
  CutRoads(block, entry);
  CutTrees(block, land);
  CutTown(block, land, entry);
  const float all = 2.0f * half * scale;
  block.list()->AddRect({0.0f, 0.0f}, {all, all}, kSheet, 0.0f, 0, 8.0f);
  return block.Finish();
}

void DrawMapSheet(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  const AsDrawn drawn(draw);
  Stamped(draw, min,
          StampKey("sheet", 301, kSheet, max.x - min.x, max.y - min.y),
          [&](ImVec2 at) {
            const ImVec2 far{at.x + max.x - min.x, at.y + max.y - min.y};
            const ImVec2 middle{(at.x + far.x) / 2.0f, (at.y + far.y) / 2.0f};
            const auto sheet = [&](uint32_t seed, float lean) {
              return Turned(Knifed(Rect({at.x - Ui(9.0f), at.y - Ui(9.0f)},
                                        {far.x + Ui(9.0f), far.y + Ui(9.0f)}),
                                   seed, Ui(11.0f), Ui(2.2f)),
                            middle, lean);
            };
            Fill(draw, Moved(sheet(301, 0.03f), Ui(ImVec2{4.0f, 5.0f})),
                 Faded(kInk, 0.75f));
            Fill(draw, sheet(302, -0.012f), kSheet);
          });
}

void DrawChartMarks(ImDrawList* draw, const ChartView& view,
                    const std::vector<Figure>& figures,
                    const ChartMarks& marks) {
  const OnSheet sheet(draw);
  const float inset = Ui(9.0f);
  const auto in = [&](ImVec2 at) {
    return at.x > view.min.x && at.x < view.max.x && at.y > view.min.y &&
           at.y < view.max.y;
  };
  // Clamps to the edge of the map.
  const auto kept = [&](ImVec2 at) {
    return ImVec2{std::clamp(at.x, view.min.x + inset, view.max.x - inset),
                  std::clamp(at.y, view.min.y + inset, view.max.y - inset)};
  };
  for (const Gate& gate : Gates()) {
    if (gate.land == marks.land) {
      if (const ImVec2 at = view.on(gate.place.x, gate.place.z); in(at)) {
        DrawIconOn(draw, "gate", at, Ui(19.0f));
      }
    }
  }
  if (marks.all) {
    DrawNames(draw, view, marks);
  }
  // Leaves out figures on other storeys.
  const auto beside = [&](const Figure& figure) {
    return !marks.level || std::abs(figure.position.y - *marks.level) < 3.0f;
  };
  if (marks.standards != nullptr) {
    for (const Banner& standard : *marks.standards) {
      if (const ImVec2 at = view.on(standard.x, standard.z); in(at)) {
        DrawDiamond(draw, at, Ui(6.0f), Solid(standard.color), kInk);
      }
    }
  }
  const Figure* you = nullptr;
  const Figure* target = nullptr;
  for (const Figure& figure : figures) {
    const ImVec2 at = view.on(figure.position.x, figure.position.z);
    if (figure.you) {
      you = &figure;
    } else if (figure.npc) {
      if (figure.mark == 0 && in(at) && beside(figure)) {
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
      } else if (marks.all && !dead && in(at) && beside(figure)) {
        Dot(draw, at, Ui(2.4f), kRed, kSheet);
      }
    } else if (std::ranges::contains(marks.party, figure.id)) {
      if (in(at)) {
        Dot(draw, at, Ui(3.2f), kOchre, kInk);
      }
    } else if (marks.all && in(at) && beside(figure)) {
      Dot(draw, at, Ui(2.2f), kInk, kSheet);
    }
  }
  for (const Figure& figure : figures) {
    if (!figure.npc || figure.mark == 0) {
      continue;
    }
    const ImVec2 at = kept(view.on(figure.position.x, figure.position.z));
    const std::string mark(1, figure.mark);
    ImFont* font = GetFonts().title;
    const float tall = Ui(24.0f);
    const ImVec2 extent = Extent(font, tall, mark);
    WriteCut(draw, font, tall, {at.x - extent.x / 2.0f, at.y - extent.y / 2.0f},
             kRed, kSheet, Ui(3.0f), mark);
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
            view.way(std::sin(you->yaw), std::cos(you->yaw)));
  }
}

void DrawNorth(ImDrawList* draw, ImVec2 min, ImVec2 max, float bearing) {
  const OnSheet sheet(draw);
  const ImVec2 middle{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  const ImVec2 way{std::sin(bearing), -std::cos(bearing)};
  const float half = (max.x - min.x) / 2.0f - Ui(3.0f);
  const float out = half / std::max({std::abs(way.x), std::abs(way.y), 0.01f});
  ImFont* font = GetFonts().title;
  const std::string north = Tr("compass", "N");
  const ImVec2 extent = Extent(font, Ui(27.0f), north);
  WriteCut(draw, font, Ui(27.0f),
           {middle.x + way.x * out - extent.x / 2.0f,
            middle.y + way.y * out - extent.y / 2.0f},
           kInk, kSheet, Ui(4.0f), north);
}

float DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const std::string& name) {
  ImFont* font = GetFonts().title;
  float size = Ui(36.0f);
  if (const float wide = Extent(font, size, name).x; wide > max.x - min.x) {
    size = std::floor(size * (max.x - min.x) / wide);
  }
  const ImVec2 extent = Extent(font, size, name);
  WriteCut(draw, font, size,
           {max.x - extent.x - Ui(4.0f), max.y - extent.y * 0.45f}, kBone, kInk,
           Ui(4.5f), name);
  return max.y + extent.y * 0.5f + Ui(8.0f);
}

float RightRibbon(ImDrawList* draw, ImFont* font, float size, float right,
                  float y, const std::string& text, ImU32 color) {
  right -= Ui(8.0f);
  const float wide = Extent(font, size, text).x + Ui(16.0f);
  return Ribbon(draw, font, size, {right - wide, y}, text, color).y;
}

std::string CrowdLine(const std::vector<Figure>& figures) {
  constexpr int kCrowd = 5;
  std::map<std::string, int> guilds;
  for (const Figure& figure : figures) {
    if (!figure.guild.empty()) {
      ++guilds[figure.guild];
    }
  }
  const auto most = std::ranges::max_element(
      guilds, {}, [](const auto& guild) { return guild.second; });
  return most == guilds.end() || most->second < kCrowd
             ? std::string()
             // Translators: $0 is a count, and $1 a guild's name.
             : absl::Substitute(Tr("$0 of $1 here"), most->second, most->first);
}

}  // namespace nanommo::looks
