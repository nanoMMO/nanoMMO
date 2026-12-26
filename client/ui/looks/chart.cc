#include "client/ui/looks/chart.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/render/glsl.h"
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
  const Place from = land.corner();
  std::vector<float> row(static_cast<std::size_t>(cells) + 1);
  std::vector<float> next(row.size());
  const auto heights = [&](int j, std::vector<float>& into) {
    for (int i = 0; i <= cells; ++i) {
      into[static_cast<std::size_t>(i)] =
          land.Height(from.x + static_cast<float>(i) * cell,
                      from.z + static_cast<float>(j) * cell);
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
        crossed.push_back(
            block.At(from.x + (static_cast<float>(i) + corners[e].x +
                               (corners[f].x - corners[e].x) * t) *
                                  cell,
                     from.z + (static_cast<float>(j) + corners[e].y +
                               (corners[f].y - corners[e].y) * t) *
                                  cell));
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
    std::swap(row, next);
  }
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

void DrawNames(ImDrawList* draw, const ChartView& view,
               const std::vector<Figure>& figures, const ChartMarks& marks) {
  // Points per meter. Below this scale the gates in a town or at a crossing
  // have no names.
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
    name(marks.town,
         view.on(marks.town_at.x, marks.town_at.z + marks.town_radius + 2.0f),
         Ui(30.0f));
  }
  if (!marks.crossing.empty()) {
    const Crossing& at = marks.crossing_at;
    name(marks.crossing, view.on(at.x, at.z + at.radius), Ui(26.0f));
  }
  for (const Gate& gate : Gates()) {
    const bool grouped =
        gate.facing ||
        std::hypot(gate.place.x - marks.town_at.x,
                   gate.place.z - marks.town_at.z) < marks.town_radius;
    if (gate.land == marks.land && (!grouped || scale > Ui(kClose))) {
      const ImVec2 at = view.on(gate.place.x, gate.place.z);
      name(std::string(LandName(Lands()[gate.to].name)),
           {at.x, at.y + Ui(11.0f)}, Ui(24.0f));
    }
  }
  for (const Figure& figure : figures) {
    if (figure.npc && figure.mark == kToMeet) {
      const ImVec2 at = view.on(figure.position.x, figure.position.z);
      name(figure.name, {at.x, at.y + Ui(10.0f)}, Ui(21.0f));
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
  Woodblock block(land.middle(), half, scale, true);
  CutWater(block, land, lava ? kRed : kInk);
  CutShore(block, land);
  CutSlopes(block, land);
  CutRoads(block, entry);
  CutBridges(block, land);
  CutTrees(block, land);
  CutTown(block, land, entry);
  CutCrossing(block, entry);
  const float all = 2.0f * half * scale;
  block.list()->AddRect({0.0f, 0.0f}, {all, all}, kSheet, 0.0f, 0, 8.0f);
  return block.Finish();
}

Chalked::Chalked(ImDrawList* draw, bool bare) : draw_(draw) {
  draw_->AddCallback(
      [](const ImDrawList* /*list*/, const ImDrawCmd* command) {
        // Kept until the process ends.
        static const Shader shader = LoadGlslFiles(nullptr, "chalked.frag");
        static const int place = GetShaderLocation(shader, "bare");
        const float share =
            *static_cast<const bool*>(command->UserCallbackData) ? 1.0f : 0.0f;
        BeginShaderMode(shader);
        SetShaderValue(shader, place, &share, SHADER_UNIFORM_FLOAT);
      },
      &bare, sizeof(bare));
}

Chalked::~Chalked() {
  draw_->AddCallback([](const ImDrawList* /*list*/,
                        const ImDrawCmd* /*command*/) { EndShaderMode(); });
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
      if (comrade.land == marks.land) {
        shown.push_back(comrade);
      }
    } else if (!figure->you) {
      shown.push_back(comrade);
      shown.back().at = {.x = figure->position.x, .z = figure->position.z};
    }
  }
  return shown;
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
    DrawNames(draw, view, figures, marks);
  }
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
  for (const Figure& figure : figures) {
    if (!figure.npc || figure.mark == 0) {
      continue;
    }
    const ImVec2 at = kept(view.on(figure.position.x, figure.position.z));
    if (figure.mark == kToMeet) {
      DrawIconOn(draw, "chat", at, Ui(17.0f), kRed);
      continue;
    }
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
