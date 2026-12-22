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
#include <raylib.h>
#include <rlgl.h>
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

namespace {

constexpr float kTau = 2.0f * std::numbers::pi_v<float>;
constexpr int kMostPixels = 2048;
constexpr float kPixelsAMeter = 8.0f;
// As many as a list's indices reach, with room for one more shape.
constexpr int kFull = 40000;

// Shapes in the land's meters, printed on a texture as the list fills up.
// The modern look's map is light on the dark, as the block itself is.
ImU32 Tone(ImU32 color) {
  if (!Modern()) {
    return color;
  }
  switch (color | IM_COL32_A_MASK) {
    case kInk:
      return (color & IM_COL32_A_MASK) | (kChalk & ~IM_COL32_A_MASK);
    case kSheet:
    case kBone:
      return (color & IM_COL32_A_MASK) | (kSoot & ~IM_COL32_A_MASK);
    case kRed:
      return (color & IM_COL32_A_MASK) | (kVermilion & ~IM_COL32_A_MASK);
    case kOchre:
      return (color & IM_COL32_A_MASK) | (kChalk & ~IM_COL32_A_MASK);
    default:
      return color;
  }
}

// The land's lines are quieter than what's marked on it.
ImU32 PlateTone(ImU32 color) {
  constexpr ImU32 kLine = IM_COL32(172, 164, 153, 255);
  const ImU32 tone = Tone(color);
  return Modern() && (tone | IM_COL32_A_MASK) == kChalk
             ? (color & IM_COL32_A_MASK) | (kLine & ~IM_COL32_A_MASK)
             : tone;
}

class Plate {
 public:
  Plate(float half, float scale)
      : half_(half), scale_(scale), list_(ImGui::GetDrawListSharedData()) {
    Clean();
  }

  ImVec2 At(float x, float z) const {
    return {(x + half_) * scale_, (z + half_) * scale_};
  }
  float Wide(float meters) const { return meters * scale_; }

  ImDrawList* list() {
    if (list_.VtxBuffer.Size > kFull) {
      Print();
    }
    return &list_;
  }

  void Print() {
    const float tall = 2.0f * half_ * scale_;
    rlSetTexture(0);
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i + 2 < list_.IdxBuffer.Size; i += 3) {
      rlCheckRenderBatchLimit(3);
      for (int k = 0; k < 3; ++k) {
        const ImDrawVert& vertex = list_.VtxBuffer[list_.IdxBuffer[i + k]];
        const ImU32 color = PlateTone(vertex.col);
        rlColor4ub(static_cast<unsigned char>(color >> IM_COL32_R_SHIFT),
                   static_cast<unsigned char>(color >> IM_COL32_G_SHIFT),
                   static_cast<unsigned char>(color >> IM_COL32_B_SHIFT),
                   static_cast<unsigned char>(color >> IM_COL32_A_SHIFT));
        // Its first row is north, as in the painted map.
        rlVertex2f(vertex.pos.x, tall - vertex.pos.y);
      }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    Clean();
  }

 private:
  void Clean() {
    list_._ResetForNewFrame();
    list_.Flags |= ImDrawListFlags_AntiAliasedFill;
    list_.PushTexture(ImGui::GetIO().Fonts->TexRef);
    list_.PushClipRect({-1e6f, -1e6f}, {1e6f, 1e6f});
  }

  float half_;
  float scale_;
  ImDrawList list_;
};

void CutShore(Plate& plate, const Terrain& land) {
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
        crossed.push_back(plate.At((static_cast<float>(i) + corners[e].x +
                                    (corners[f].x - corners[e].x) * t) *
                                           cell -
                                       half,
                                   (static_cast<float>(j) + corners[e].y +
                                    (corners[f].y - corners[e].y) * t) *
                                           cell -
                                       half));
      }
      for (std::size_t p = 0; p + 1 < crossed.size(); p += 2) {
        // A little past both ends, for the pieces to join up.
        const ImVec2 a = crossed[p];
        const ImVec2 b = crossed[p + 1];
        const float long_ = std::max(std::hypot(b.x - a.x, b.y - a.y), 0.1f);
        const ImVec2 over{(b.x - a.x) / long_, (b.y - a.y) / long_};
        Stroke(plate.list(),
               {{a.x - over.x, a.y - over.y}, {b.x + over.x, b.y + over.y}},
               Even(plate.Wide(0.85f)), kInk);
      }
    }
    std::swap(row, next);
  }
}

// Water is lines across it, close to the shore, and fewer further out.
void CutWater(Plate& plate, const Terrain& land, ImU32 color) {
  constexpr float kRow = 1.9f;
  constexpr float kStep = 0.75f;
  constexpr float kDeep = 1.6f;
  const float half = land.half_size() - 1.0f;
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
      const bool here = height < 0.0f && height > -reach && x + kStep < half;
      if (here && !wet) {
        from = x;
      } else if (!here && wet && x - from > 1.4f) {
        Stroke(plate.list(),
               Between(plate.At(from, z), plate.At(x - 0.7f, z), 5),
               Swelling(plate.Wide(0.8f)), color);
      }
      if (!here) {
        reach = 0.0f;
      }
      wet = here;
    }
  }
}

// Short cuts down the steeper slopes.
void CutSlopes(Plate& plate, const Terrain& land) {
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
      const ImVec2 from = plate.At(at_x, at_z);
      const ImVec2 to =
          plate.At(at_x - dx / steep * reach, at_z - dz / steep * reach);
      Stroke(plate.list(), Between(from, to, 4), Tapering(plate.Wide(0.62f)),
             kInk);
    }
  }
}

void CutTrees(Plate& plate, const Terrain& land) {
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
    const ImVec2 at = plate.At(tree.x, tree.z);
    const float r =
        plate.Wide(1.75f * std::clamp(std::sqrt(tree.scale), 0.85f, 2.0f));
    const float lean = (Chance(static_cast<uint32_t>(at.x)) - 0.5f) * 0.4f * r;
    const auto crown = [&](float grown) {
      return Clockwise({{at.x + lean, at.y - 2.0f * r - 1.6f * grown},
                        {at.x + r + grown, at.y - 0.3f * r + 0.4f * grown},
                        {at.x + 0.3f * r, at.y + grown},
                        {at.x - r - grown, at.y - 0.2f * r + 0.4f * grown}});
    };
    Fill(plate.list(), crown(plate.Wide(0.4f)), kSheet);
    Fill(plate.list(), crown(0.0f), kInk);
    Stroke(plate.list(),
           Between({at.x - 0.6f * r, at.y - 0.5f * r},
                   {at.x + lean * 0.6f, at.y - 1.3f * r}, 3),
           Swelling(plate.Wide(0.54f)), kSheet);
    Stroke(plate.list(), Between(at, {at.x, at.y + 0.6f * r}, 2),
           Even(plate.Wide(0.54f)), kInk);
  }
}

void CutTown(Plate& plate, const Terrain& land) {
  if (land.town() > 0.0f) {
    const auto stakes = static_cast<int>(kTau * land.town() / 1.5f);
    for (int i = 0; i < stakes; ++i) {
      const float turn =
          kTau * static_cast<float>(i) / static_cast<float>(stakes);
      const float out = land.TownEdge(std::cos(turn), std::sin(turn));
      const float x = out * std::cos(turn);
      const float z = out * std::sin(turn);
      if (!land.InTheWall(x, z)) {
        continue;
      }
      const ImVec2 at = plate.At(x, z);
      Stroke(
          plate.list(),
          Between({at.x, at.y + plate.Wide(1.0f)},
                  {at.x, at.y - plate.Wide(1.7f)}, 3),
          [&](float s) {
            return plate.Wide(0.57f) * (s < 0.6f ? 1.0f : 1.2f - s);
          },
          kInk);
    }
  }
  std::vector<Footprint> buildings = land.footprints();
  std::ranges::sort(buildings, {}, &Footprint::z);
  for (const Footprint& building : buildings) {
    const ImVec2 at = plate.At(building.x, building.z);
    if (building.round && building.half_x < 0.8f) {
      continue;
    }
    if (building.round && building.half_x < 1.5f) {
      const Path ring = Round(at, plate.Wide(0.9f), 10);
      Fill(plate.list(), ring, kSheet);
      Stroke(plate.list(), ring, Even(plate.Wide(0.5f)), kInk, true);
      continue;
    }
    const bool tower = building.round;
    const bool stall =
        !tower && std::min(building.half_x, building.half_z) < 1.6f;
    const float r = plate.Wide(tower ? 1.9f : stall ? 2.0f : 3.05f);
    const float tall = plate.Wide(tower ? 5.0f : stall ? 1.2f : 2.3f);
    const float roof = plate.Wide(stall ? 1.4f : 3.05f);
    const ImVec2 low{at.x - r, at.y - tall / 2.0f};
    const ImVec2 high{at.x + r, at.y + tall / 2.0f};
    const float eaves = plate.Wide(0.95f);
    const auto gable = [&](float grown) {
      return Path{{at.x, low.y - roof - 1.4f * grown},
                  {high.x + eaves + 1.5f * grown, low.y + grown * 0.6f},
                  {low.x - eaves - 1.5f * grown, low.y + grown * 0.6f}};
    };
    const float edge = plate.Wide(0.35f);
    Fill(plate.list(), gable(edge * 1.6f), kInk);
    Fill(plate.list(), Rect(low, high), kSheet);
    Stroke(plate.list(), Rect(low, high), Even(plate.Wide(0.6f)), kInk, true);
    Fill(plate.list(), gable(0.0f), tower ? kInk : kRed);
  }
}

void DrawIconOn(ImDrawList* draw, std::string_view icon, ImVec2 at,
                float size) {
  Stamped(draw, {std::round(at.x), std::round(at.y)},
          StampKey(icon, 340, Tone(kInk), size), [&](ImVec2 to) {
            DrawSilhouette(draw, IconNamed(icon), to, size, Tone(kSheet),
                           Ui(2.4f));
            DrawIcon(
                draw, IconNamed(icon), to, size,
                {.body = Tone(kInk), .other = Tone(kRed), .cut = Tone(kSheet)});
          });
}

void Dot(ImDrawList* draw, ImVec2 at, float radius, ImU32 color, ImU32 rim) {
  draw->AddCircleFilled(at, radius + Ui(1.6f), Tone(rim), 10);
  draw->AddCircleFilled(at, radius, Tone(color), 10);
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
  Stroke(draw, arrow, Even(Ui(5.0f)), Tone(kSheet), true);
  Fill(draw, arrow, Tone(kRed));
  Stroke(draw, arrow, Even(Ui(1.6f)), Modern() ? kSoot : kInk, true);
}

}  // namespace

RenderTexture2D CutLand(const Terrain& land, bool lava) {
  const float half = land.half_size();
  const float scale =
      std::min(kPixelsAMeter, static_cast<float>(kMostPixels) / (2.0f * half));
  const int size = static_cast<int>(2.0f * half * scale);
  RenderTexture2D sheet = LoadRenderTexture(size, size);
  BeginTextureMode(sheet);
  ClearBackground(GetColor(Modern() ? 0x12100FFF : 0xE5D6B5FF));
  rlDisableBackfaceCulling();
  // The ink's soft edges would cut holes in the paper.
  rlColorMask(true, true, true, false);
  Plate plate(half, scale);
  CutWater(plate, land, lava ? kRed : kInk);
  CutShore(plate, land);
  CutSlopes(plate, land);
  CutTrees(plate, land);
  CutTown(plate, land);
  const float all = 2.0f * half * scale;
  plate.list()->AddRect({0.0f, 0.0f}, {all, all}, kSheet, 0.0f, 0, 8.0f);
  plate.Print();
  rlColorMask(true, true, true, true);
  rlEnableBackfaceCulling();
  EndTextureMode();
  GenTextureMipmaps(&sheet.texture);
  SetTextureFilter(sheet.texture, TEXTURE_FILTER_TRILINEAR);
  SetTextureWrap(sheet.texture, TEXTURE_WRAP_CLAMP);
  return sheet;
}

void DrawMapSheet(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  if (Modern()) {
    return;
  }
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

void DrawEdge(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  if (Modern()) {
    return;
  }
  Stamped(draw, min, StampKey("edge", 305, kInk, max.x - min.x, max.y - min.y),
          [&](ImVec2 at) {
            const ImVec2 far{at.x + max.x - min.x, at.y + max.y - min.y};
            Stroke(draw, Knifed(Rect(at, far), 305, Ui(16.0f), Ui(1.0f)),
                   Even(Ui(2.6f)), kInk, true);
          });
}

void DrawChartMarks(ImDrawList* draw, const ChartView& view,
                    const std::vector<Figure>& figures,
                    const ChartMarks& marks) {
  const float inset = Ui(9.0f);
  const auto in = [&](ImVec2 at) {
    return at.x > view.min.x && at.x < view.max.x && at.y > view.min.y &&
           at.y < view.max.y;
  };
  // What's past the sheet goes on its edge.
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
      if (figure.mark == 0 && in(at)) {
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
      } else if (marks.all && !dead && in(at)) {
        Dot(draw, at, Ui(2.4f), kRed, kSheet);
      }
    } else if (std::ranges::contains(marks.party, figure.id)) {
      if (in(at)) {
        Dot(draw, at, Ui(3.2f), kOchre, kInk);
      }
    } else if (marks.all && in(at)) {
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
           {std::pair{Tone(kSheet), 6.0f}, std::pair{Tone(kRed), 3.4f}}) {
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
    // A yaw of zero faces along z, which is down the map.
    DrawYou(draw, view.on(you->position.x, you->position.z),
            view.way(std::sin(you->yaw), std::cos(you->yaw)));
  }
}

void DrawNorth(ImDrawList* draw, ImVec2 min, ImVec2 max, float bearing) {
  const ImVec2 middle{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  const ImVec2 way{std::sin(bearing), -std::cos(bearing)};
  const float half = (max.x - min.x) / 2.0f - Ui(3.0f);
  const float out = half / std::max({std::abs(way.x), std::abs(way.y), 0.01f});
  ImFont* font = GetFonts().bold;
  const std::string north = Tr("compass", "N");
  const ImVec2 extent = Extent(font, Ui(24.0f), north);
  WriteCut(draw, font, Ui(24.0f),
           {middle.x + way.x * out - extent.x / 2.0f,
            middle.y + way.y * out - extent.y / 2.0f},
           Tone(kInk), kSheet, Ui(4.0f), north);
}

float DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const std::string& name) {
  ImFont* font = GetFonts().title;
  float size = Ui(Modern() ? 26.0f : 30.0f);
  if (const float wide = Extent(font, size, name).x; wide > max.x - min.x) {
    size = std::floor(size * (max.x - min.x) / wide);
  }
  const ImVec2 extent = Extent(font, size, name);
  if (Modern()) {
    WriteOver(draw, font, size, {max.x - extent.x, max.y + Ui(8.0f)}, kChalk,
              name);
    return max.y + extent.y + Ui(8.0f);
  }
  WriteCut(draw, font, size,
           {max.x - extent.x - Ui(4.0f), max.y - extent.y * 0.45f}, kBone, kInk,
           Ui(4.5f), name);
  return max.y + extent.y * 0.5f + Ui(8.0f);
}

float RightRibbon(ImDrawList* draw, ImFont* font, float size, float right,
                  float y, const std::string& text, uint32_t seed,
                  ImU32 color) {
  if (Modern()) {
    right -= Ui(8.0f);
  }
  const float wide = Extent(font, size, text).x + Ui(16.0f);
  return Ribbon(draw, font, size, {right - wide, y}, text, seed, color).y;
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
