#include "client/ui/map.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/input.h"
#include "client/render/spread.h"
#include "client/scenery/atmosphere.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/chart.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// In points at a scale of one.
constexpr float kRing = 9.0f;
// A map no larger than this, as on a phone, has no words under it.
constexpr float kSmall = 70.0f;

constexpr ImU32 kOutline = IM_COL32(0, 0, 0, 210);
constexpr ImU32 kPlayer = IM_COL32(150, 200, 255, 255);
constexpr ImU32 kMonster = IM_COL32(235, 80, 64, 255);
constexpr ImU32 kNpc = IM_COL32(255, 211, 77, 255);

ImU32 Opaque(Color color) { return IM_COL32(color.r, color.g, color.b, 255); }

ImU32 Sky(int land) {
  const std::array<float, 3> sky = LookOf(land).atmosphere.sky;
  return Opaque(ColorFromNormalized({sky[0], sky[1], sky[2], 1.0f}));
}

void DrawDot(ImDrawList* draw, ImVec2 at, float radius, ImU32 color) {
  draw->AddCircleFilled(at, radius + Ui(1.2f), kOutline);
  draw->AddCircleFilled(at, radius, color);
}

void DrawTower(ImDrawList* draw, ImVec2 at, float half, Color color,
               bool fallen) {
  const float edge = Ui(1.2f);
  draw->AddRectFilled({at.x - half - edge, at.y - half - edge},
                      {at.x + half + edge, at.y + half + edge}, kOutline);
  if (fallen) {
    draw->AddRect({at.x - half, at.y - half}, {at.x + half, at.y + half},
                  Opaque(color), 0.0f, 0, edge);
  } else {
    draw->AddRectFilled({at.x - half, at.y - half}, {at.x + half, at.y + half},
                        Opaque(color));
  }
}

void DrawGlyph(ImDrawList* draw, ImVec2 at, float size, ImU32 color,
               const char* glyph) {
  ImFont* font = GetFonts().title;
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, glyph);
  const ImVec2 corner{at.x - extent.x / 2.0f, at.y - extent.y / 2.0f};
  for (const ImVec2 offset : {ImVec2{-1, 0}, ImVec2{1, 0}, ImVec2{0, -1},
                              ImVec2{0, 1}, ImVec2{1, 1}}) {
    draw->AddText(font, size, {corner.x + offset.x, corner.y + offset.y},
                  kOutline, glyph);
  }
  draw->AddText(font, size, corner, color, glyph);
}

// Past a round map's rim, a mark goes to the rim when keep is true.
std::optional<ImVec2> OnDisc(ImVec2 at, const MapView& view, float radius,
                             bool keep) {
  if (radius <= 0.0f) {
    return at;
  }
  const float dx = at.x - view.origin.x;
  const float dy = at.y - view.origin.y;
  const float distance = std::hypot(dx, dy);
  if (distance <= radius) {
    return at;
  }
  if (!keep) {
    return std::nullopt;
  }
  return ImVec2{view.origin.x + dx / distance * radius,
                view.origin.y + dy / distance * radius};
}

// A round map drops monsters, other players and what's past its rim.
void DrawMarkers(ImDrawList* draw, const MapView& view, int land,
                 const std::vector<Figure>& figures, uint32_t target,
                 std::optional<Vector3> destination, std::optional<Place> pin,
                 const std::vector<Banner>& standards, float radius = 0.0f) {
  const float rim = radius > 0.0f ? radius - Ui(6.0f) : 0.0f;
  for (const Gate& gate : Gates()) {
    if (gate.land == land) {
      if (const std::optional<ImVec2> at =
              OnDisc(view(gate.place.x, gate.place.z), view, rim, false)) {
        draw->AddCircleFilled(*at, Ui(4.6f), kOutline);
        draw->AddCircleFilled(*at, Ui(3.4f), Sky(gate.to));
        for (int stone = 0; stone < 7; ++stone) {
          const float angle = 2.0f * kPi * static_cast<float>(stone) / 7.0f;
          DrawDot(draw,
                  {at->x + std::cos(angle) * Ui(6.2f),
                   at->y + std::sin(angle) * Ui(6.2f)},
                  Ui(1.5f), IM_COL32(176, 172, 164, 255));
        }
      }
    }
  }
  for (const Banner& standard : standards) {
    if (const std::optional<ImVec2> at =
            OnDisc(view(standard.x, standard.z), view, rim, false)) {
      DrawDiamond(draw, *at, Ui(6.0f), Opaque(standard.color), kOutline);
    }
  }
  const Figure* you = nullptr;
  for (const Figure& figure : figures) {
    const ImVec2 where = view(figure.position.x, figure.position.z);
    if (figure.you) {
      you = &figure;
    } else if (figure.npc) {
      const bool quest = figure.mark != 0;
      const std::optional<ImVec2> at = OnDisc(where, view, rim, quest);
      if (!at) {
        continue;
      }
      if (quest) {
        const char mark[2] = {figure.mark, 0};
        draw->AddCircleFilled(*at, Ui(7.5f), Faded(colors::kNight, 0.85f));
        draw->AddCircle(*at, Ui(7.5f), colors::kGoldDark, 0, Ui(1.4f));
        DrawGlyph(draw, *at, Ui(14.0f), kNpc, mark);
      } else {
        DrawDiamond(draw, *at, Ui(3.6f), kNpc, kOutline);
      }
    } else if (figure.monster) {
      const bool picked = figure.id == target;
      if (radius > 0.0f && !picked && !figure.tower) {
        continue;
      }
      const std::optional<ImVec2> at = OnDisc(where, view, rim, picked);
      if (!at) {
        continue;
      }
      if (figure.tower) {
        DrawTower(draw, *at, Ui(3.2f), figure.color,
                  figure.to == protocol::MOTION_DEAD);
      } else if (figure.to != protocol::MOTION_DEAD) {
        DrawDot(draw, *at, Ui(2.4f), kMonster);
      }
      if (picked) {
        draw->AddCircle(*at, Ui(5.5f), kOutline, 0, Ui(3.0f));
        draw->AddCircle(*at, Ui(5.5f), colors::kEmber, 0, Ui(1.6f));
      }
    } else if (radius > 0.0f) {
      continue;
    } else if (const std::optional<ImVec2> at =
                   OnDisc(where, view, rim, false)) {
      DrawDot(draw, *at, Ui(2.8f), kPlayer);
    }
  }
  if (destination) {
    if (const std::optional<ImVec2> at =
            OnDisc(view(destination->x, destination->z), view, rim, false)) {
      const float arm = Ui(4.0f);
      for (const ImU32 color : {kOutline, colors::kGoldLight}) {
        const float width = color == kOutline ? Ui(3.5f) : Ui(1.5f);
        draw->AddLine({at->x - arm, at->y - arm}, {at->x + arm, at->y + arm},
                      color, width);
        draw->AddLine({at->x - arm, at->y + arm}, {at->x + arm, at->y - arm},
                      color, width);
      }
    }
  }
  if (pin) {
    if (const std::optional<ImVec2> at =
            OnDisc(view(pin->x, pin->z), view, rim, true)) {
      ImFont* font = GetFonts().text;
      const float size = Ui(17.0f);
      const ImVec2 extent =
          font->CalcTextSizeA(size, FLT_MAX, 0.0f, ICON_FA_MAP_PIN);
      const ImVec2 corner{std::floor(at->x - extent.x / 2.0f),
                          std::floor(at->y - extent.y)};
      for (const ImVec2 off : {ImVec2{-1.0f, 0.0f}, ImVec2{1.0f, 0.0f},
                               ImVec2{0.0f, -1.0f}, ImVec2{0.0f, 1.0f}}) {
        draw->AddText(font, size, {corner.x + Ui(off.x), corner.y + Ui(off.y)},
                      kOutline, ICON_FA_MAP_PIN);
      }
      draw->AddText(font, size, corner, colors::kPin, ICON_FA_MAP_PIN);
    }
  }
  if (you != nullptr) {
    // A yaw of zero faces along z, which is down the map.
    const ImVec2 at = view(you->position.x, you->position.z);
    const ImVec2 ahead = view.Way(std::sin(you->yaw), std::cos(you->yaw));
    const ImVec2 side{-ahead.y, ahead.x};
    const auto point = [&](float across, float along) {
      return ImVec2{at.x + Ui(along * ahead.x + across * side.x),
                    at.y + Ui(along * ahead.y + across * side.y)};
    };
    const ImVec2 tip = point(0.0f, 9.0f);
    const ImVec2 left = point(-6.0f, -6.0f);
    const ImVec2 notch = point(0.0f, -2.5f);
    const ImVec2 right = point(6.0f, -6.0f);
    draw->AddTriangleFilled(tip, left, notch, colors::kGold);
    draw->AddTriangleFilled(tip, notch, right, colors::kGoldDark);
    draw->PathLineTo(tip);
    draw->PathLineTo(right);
    draw->PathLineTo(notch);
    draw->PathLineTo(left);
    draw->PathStroke(kOutline, ImDrawFlags_Closed, Ui(1.5f));
  }
}

looks::ChartView ChartOf(const MapView& view, ImVec2 min, ImVec2 max) {
  return {.on = view,
          .way = [view](float x, float z) { return view.Way(x, z); },
          .min = min,
          .max = max};
}

// A square of the land, turned with the view.
void DrawSquare(ImDrawList* draw, ImTextureID texture, float half,
                const MapView& view, ImVec2 min, ImVec2 max,
                ImU32 tint = IM_COL32_WHITE) {
  const float c = std::cos(view.turn);
  const float s = std::sin(view.turn);
  const auto uv = [&](ImVec2 at) {
    const float across = (at.x - view.origin.x) / view.scale;
    const float down = (at.y - view.origin.y) / view.scale;
    const float x = view.centre.x + across * c - down * s;
    const float z = view.centre.z + across * s + down * c;
    return ImVec2{(x + half) / (2.0f * half), (z + half) / (2.0f * half)};
  };
  const ImVec2 right{max.x, min.y};
  const ImVec2 left{min.x, max.y};
  draw->AddImageQuad(texture, min, right, max, left, uv(min), uv(right),
                     uv(max), uv(left), tint);
}

// The same, going out toward its edges.
void DrawSoftSquare(ImDrawList* draw, ImTextureID texture, float half,
                    const MapView& view, ImVec2 min, ImVec2 max, float edge,
                    float strength) {
  constexpr int kAcross = 4;
  const std::array<float, kAcross> xs{min.x, min.x + edge, max.x - edge, max.x};
  const std::array<float, kAcross> ys{min.y, min.y + edge, max.y - edge, max.y};
  const float c = std::cos(view.turn);
  const float s = std::sin(view.turn);
  draw->PushTexture(texture);
  draw->PrimReserve((kAcross - 1) * (kAcross - 1) * 6, kAcross * kAcross);
  const unsigned int first = draw->_VtxCurrentIdx;
  for (int row = 0; row < kAcross; ++row) {
    for (int column = 0; column < kAcross; ++column) {
      const ImVec2 at{xs[static_cast<std::size_t>(column)],
                      ys[static_cast<std::size_t>(row)]};
      const float across = (at.x - view.origin.x) / view.scale;
      const float down = (at.y - view.origin.y) / view.scale;
      const float x = view.centre.x + across * c - down * s;
      const float z = view.centre.z + across * s + down * c;
      const bool inner =
          row > 0 && row < kAcross - 1 && column > 0 && column < kAcross - 1;
      draw->PrimWriteVtx(
          at, {(x + half) / (2.0f * half), (z + half) / (2.0f * half)},
          Faded(IM_COL32_WHITE, inner ? strength : 0.0f));
    }
  }
  for (int row = 0; row + 1 < kAcross; ++row) {
    for (int column = 0; column + 1 < kAcross; ++column) {
      const auto corner = [&](int below, int right) {
        return static_cast<ImDrawIdx>(
            first + static_cast<unsigned int>((row + below) * kAcross + column +
                                              right));
      };
      // Its seam goes to the middle, or a corner would have a crease.
      const bool falls = (row == 0) == (column == 0);
      const std::array<ImDrawIdx, 6> ends =
          falls ? std::array<ImDrawIdx, 6>{corner(0, 0), corner(0, 1),
                                           corner(1, 1), corner(0, 0),
                                           corner(1, 1), corner(1, 0)}
                : std::array<ImDrawIdx, 6>{corner(0, 1), corner(1, 1),
                                           corner(1, 0), corner(0, 1),
                                           corner(1, 0), corner(0, 0)};
      for (const ImDrawIdx index : ends) {
        draw->PrimWriteIdx(index);
      }
    }
  }
  draw->PopTexture();
}

void DrawDisc(ImDrawList* draw, ImTextureID texture, float half,
              const MapView& view, float radius, float around) {
  constexpr int kSegments = 72;
  const float size = 2.0f * half;
  const ImVec2 middle{(view.centre.x + half) / size,
                      (view.centre.z + half) / size};
  draw->PushTexture(texture);
  draw->PrimReserve(kSegments * 3, kSegments + 1);
  const unsigned int first = draw->_VtxCurrentIdx;
  draw->PrimWriteVtx(view.origin, middle, IM_COL32_WHITE);
  for (int i = 0; i < kSegments; ++i) {
    const float angle = 2.0f * kPi * static_cast<float>(i) / kSegments;
    const float across = std::cos(angle);
    const float down = std::sin(angle);
    const float c = std::cos(view.turn);
    const float s = std::sin(view.turn);
    const float x = across * c - down * s;
    const float z = across * s + down * c;
    draw->PrimWriteVtx(
        {view.origin.x + across * radius, view.origin.y + down * radius},
        {middle.x + x * around / size, middle.y + z * around / size},
        IM_COL32_WHITE);
  }
  for (int i = 0; i < kSegments; ++i) {
    draw->PrimWriteIdx(static_cast<ImDrawIdx>(first));
    draw->PrimWriteIdx(static_cast<ImDrawIdx>(first + 1 + i));
    draw->PrimWriteIdx(static_cast<ImDrawIdx>(first + 1 + (i + 1) % kSegments));
  }
  draw->PopTexture();
}

}  // namespace

LandMap::~LandMap() {
  if (texture_.id != 0) {
    UnloadTexture(texture_);
  }
  if (sheet_.id != 0) {
    UnloadRenderTexture(sheet_);
  }
}

const Texture2D& LandMap::Sheet() {
  if (sheet_.id != 0 && sheet_look_ != looks::Current()) {
    UnloadRenderTexture(sheet_);
    sheet_ = {};
  }
  sheet_look_ = looks::Current();
  if (sheet_.id == 0 && terrain_ != nullptr) {
    sheet_ = looks::CutLand(*terrain_, LookOf(land_).sea.emission > 0.0f);
  }
  return sheet_.texture;
}

looks::ChartMarks LandMap::MarksOf(uint32_t target,
                                   std::optional<Vector3> destination,
                                   const std::vector<Banner>& standards,
                                   bool all) const {
  return {.land = land_,
          .target = target,
          .destination = destination,
          .pin = pin_,
          .standards = &standards,
          .party = party_,
          .all = all};
}

namespace {

// In meters, how wide the line is where the shallows end.
constexpr float kShallows = 0.14f;

// Catmull-Rom curves, which have no creases where the ground's triangles meet.
class Heights {
 public:
  explicit Heights(const Terrain& terrain) : cells_(terrain.cells()) {
    const int n = cells_ + 1;
    corners_.resize(static_cast<size_t>(n) * n);
    for (int j = 0; j < n; ++j) {
      for (int i = 0; i < n; ++i) {
        corners_[static_cast<size_t>(j) * n + i] = terrain.Corner(i, j);
      }
    }
    half_ = terrain.half_size();
  }

  float operator()(float x, float z) const {
    const float u = (x + half_) / Terrain::kCell;
    const float v = (z + half_) / Terrain::kCell;
    const int i = static_cast<int>(std::floor(u));
    const int j = static_cast<int>(std::floor(v));
    const float tu = u - static_cast<float>(i);
    const float tv = v - static_cast<float>(j);
    float rows[4];
    for (int r = 0; r < 4; ++r) {
      const int jj = std::clamp(j - 1 + r, 0, cells_);
      rows[r] = Curve(Corner(std::clamp(i - 1, 0, cells_), jj),
                      Corner(std::clamp(i, 0, cells_), jj),
                      Corner(std::clamp(i + 1, 0, cells_), jj),
                      Corner(std::clamp(i + 2, 0, cells_), jj), tu);
    }
    return Curve(rows[0], rows[1], rows[2], rows[3], tv);
  }

 private:
  static float Curve(float a, float b, float c, float d, float t) {
    return b + 0.5f * t *
                   (c - a +
                    t * (2.0f * a - 5.0f * b + 4.0f * c - d +
                         t * (3.0f * (b - c) + d - a)));
  }

  float Corner(int i, int j) const {
    return corners_[static_cast<size_t>(j) * (cells_ + 1) + i];
  }

  int cells_;
  float half_ = 0.0f;
  std::vector<float> corners_;
};

Color Scaled(Color color, float by) {
  auto scaled = [by](unsigned char value) {
    return static_cast<unsigned char>(std::clamp(value * by, 0.0f, 255.0f));
  };
  return {scaled(color.r), scaled(color.g), scaled(color.b), 255};
}

Color Mixed(Color a, Color b, float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  auto mixed = [t](unsigned char x, unsigned char y) {
    return static_cast<unsigned char>(std::lround(x + (y - x) * t));
  };
  return {mixed(a.r, b.r), mixed(a.g, b.g), mixed(a.b, b.b), 255};
}

float Ease(float from, float to, float x) {
  const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

}  // namespace

Image DrawLand(const Terrain& terrain, int land, const Image& overhead) {
  const Look look = LookOf(land);
  const float half = terrain.half_size();
  const int per = LandMap::kPixelsPerMetre;
  const int size = static_cast<int>(2.0f * half) * per;
  Image image = GenImageColor(size, size, BLACK);
  const Grid<Color> pixels(static_cast<Color*>(image.data), size, size);
  const Heights heights(terrain);
  const float step = 1.0f / static_cast<float>(per);
  const Color shallow = {look.sea.shallow.r, look.sea.shallow.g,
                         look.sea.shallow.b, 255};
  const Color deep = {look.sea.deep.r, look.sea.deep.g, look.sea.deep.b, 255};
  const Color foam = {look.sea.edge.r, look.sea.edge.g, look.sea.edge.b, 255};
  Spread(size, [&](int down) {
    for (int across = 0; across < size; ++across) {
      const float x = (static_cast<float>(across) + 0.5f) * step - half;
      const float z = (static_cast<float>(down) + 0.5f) * step - half;
      const float here = heights(x, z);
      // How far this place is from a height h along the ground.
      const float dx =
          (heights(x + step, z) - heights(x - step, z)) / (2.0f * step);
      const float dz =
          (heights(x, z + step) - heights(x, z - step)) / (2.0f * step);
      const float steepness = std::max(std::hypot(dx, dz), 1e-4f);
      auto away = [&](float h) { return std::fabs(here - h) / steepness; };
      auto line = [&](float distance, float width) {
        return 1.0f - Ease(width, width + step, distance);
      };
      Color color;
      if (here < Terrain::kSeaLevel) {
        color = Mixed(shallow, deep, Ease(0.2f, 4.0f, -here));
        color = Mixed(color, Scaled(color, 1.12f),
                      0.6f * line(away(-1.5f), kShallows));
        color = Mixed(color, foam, 0.85f * line(away(0.0f), 0.35f));
      } else {
        const int i =
            std::min(across * overhead.width / size, overhead.width - 1);
        const int j =
            std::min(down * overhead.height / size, overhead.height - 1);
        color = static_cast<const Color*>(
            overhead.data)[static_cast<size_t>(j) * overhead.width + i];
        color.a = 255;
      }
      pixels[down, across] = color;
    }
  });
  return image;
}

void LandMap::Build(const Terrain& terrain, int land, Image overhead) {
  Image image = DrawLand(terrain, land, overhead);
  UnloadImage(overhead);
  land_ = land;
  terrain_ = &terrain;
  if (sheet_.id != 0) {
    UnloadRenderTexture(sheet_);
    sheet_ = {};
  }
  wide_ = 1.0f;
  middle_ = {};
  half_ = terrain.half_size();
  if (texture_.id != 0) {
    UnloadTexture(texture_);
  }
  texture_ = LoadTextureFromImage(image);
  UnloadImage(image);
  GenTextureMipmaps(&texture_);
  SetTextureFilter(texture_, TEXTURE_FILTER_TRILINEAR);
  // Past the edge is more sea, and not the other side of the island.
  SetTextureWrap(texture_, TEXTURE_WRAP_CLAMP);
}

void LandMap::set_zoom(int zoom) {
  zoom_ = std::clamp(zoom, 0, static_cast<int>(kZooms.size()) - 1);
}

void LandMap::DrawRound(ImDrawList* draw, const MapView& view, float radius,
                        float heading, const std::vector<Figure>& figures,
                        uint32_t target, std::optional<Vector3> destination,
                        const std::vector<Banner>& standards) const {
  const ImVec2 centre = view.origin;
  const float around = kZooms[zoom_];
  const float ring = Ui(kRing);
  const float outer = radius + ring;
  const auto you = std::ranges::find_if(figures, &Figure::you);
  draw->AddCircleFilled(centre, radius, colors::kNight);
  DrawDisc(draw, static_cast<ImTextureID>(texture_.id), half_, view, radius,
           around);
  for (int i = 0; i < 4; ++i) {
    draw->AddCircle(centre, radius - Ui(2.0f + 2.5f * i),
                    Faded(IM_COL32_BLACK, 0.22f - 0.05f * i), 0, Ui(3.0f));
  }
  {
    const ImVec2 at = view(you->position.x, you->position.z);
    constexpr int kSteps = 12;
    constexpr float kWide = 0.75f;
    const float reach = radius * 0.6f;
    const float ahead =
        std::atan2(view.Way(std::sin(heading), -std::cos(heading)).y,
                   view.Way(std::sin(heading), -std::cos(heading)).x);
    draw->PrimReserve(kSteps * 3, kSteps + 2);
    const unsigned int first = draw->_VtxCurrentIdx;
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
    draw->PrimWriteVtx(at, white, IM_COL32(255, 255, 255, 70));
    for (int i = 0; i <= kSteps; ++i) {
      const float angle =
          ahead - kWide / 2.0f + kWide * static_cast<float>(i) / kSteps;
      draw->PrimWriteVtx(
          {at.x + std::cos(angle) * reach, at.y + std::sin(angle) * reach},
          white, IM_COL32(255, 255, 255, 0));
    }
    for (int i = 0; i < kSteps; ++i) {
      draw->PrimWriteIdx(static_cast<ImDrawIdx>(first));
      draw->PrimWriteIdx(static_cast<ImDrawIdx>(first + 1 + i));
      draw->PrimWriteIdx(static_cast<ImDrawIdx>(first + 2 + i));
    }
  }
  DrawMarkers(draw, view, land_, figures, target, destination, pin_, standards,
              radius);

  const float band = radius + ring / 2.0f;
  draw->AddCircle(centre, band, colors::kBrass, 0, ring);
  draw->PathArcTo(centre, band, kPi * 0.95f, kPi * 1.75f, 32);
  draw->PathStroke(Faded(colors::kGoldLight, 0.4f), 0, ring * 0.5f);
  draw->PathArcTo(centre, band, kPi * -0.05f, kPi * 0.75f, 32);
  draw->PathStroke(Faded(colors::kNight, 0.35f), 0, ring * 0.6f);
  draw->AddCircle(centre, outer - Ui(1.2f), Faded(colors::kGoldLight, 0.35f), 0,
                  Ui(1.0f));
  draw->AddCircle(centre, outer, colors::kNight, 0, Ui(1.8f));
  draw->AddCircle(centre, radius + Ui(1.0f), Faded(colors::kGoldLight, 0.25f),
                  0, Ui(1.0f));
  draw->AddCircle(centre, radius, Faded(colors::kNight, 0.95f), 0, Ui(1.8f));
  for (int quarter = 0; quarter < 4; ++quarter) {
    const float bearing = static_cast<float>(quarter) * kPi / 2.0f - view.turn;
    const ImVec2 way{std::sin(bearing), -std::cos(bearing)};
    if (quarter == 0) {
      const ImVec2 at{centre.x + way.x * (radius + ring / 2.0f),
                      centre.y + way.y * (radius + ring / 2.0f)};
      ImFont* font = GetFonts().bold;
      const float letter = Ui(20.0f);
      const char* north = Tr("compass", "N");
      const ImVec2 extent = font->CalcTextSizeA(letter, FLT_MAX, 0.0f, north);
      DrawShadowedText(draw, font, letter,
                       {at.x - extent.x / 2.0f, at.y - extent.y / 2.0f},
                       colors::kGoldLight, north);
      continue;
    }
    draw->AddLine({centre.x + way.x * radius, centre.y + way.y * radius},
                  {centre.x + way.x * outer, centre.y + way.y * outer},
                  colors::kNight, Ui(2.0f));
  }
}

bool LandMap::DrawMinimap(const std::vector<Figure>& figures, uint32_t target,
                          std::optional<Vector3> destination, float heading,
                          MinimapTurn turn, Vector2 top_left,
                          float radius_points,
                          const std::vector<Banner>& standards) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (texture_.id == 0 || you == figures.end()) {
    bottom_ = 0.0f;
    return false;
  }
  const float radius = Ui(radius_points);
  const float ring = Ui(kRing);
  const float outer = radius + ring;
  const bool cut = looks::Drawn();
  const ImVec2 size =
      cut ? ImVec2{2.0f * radius, 2.0f * radius}
          : ImVec2{2.0f * outer + Ui(8.0f), 2.0f * outer + Ui(14.0f)};
  ImGui::SetNextWindowPos({top_left.x, top_left.y}, ImGuiCond_Always);
  ImGui::SetNextWindowSize(size);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("Minimap", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);
  ImGui::PopStyleVar();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 corner = ImGui::GetWindowPos();
  const ImVec2 centre{corner.x + size.x / 2.0f,
                      cut ? corner.y + radius : corner.y + Ui(6.0f) + outer};
  bottom_ = corner.y + size.y;

  const float around = kZooms[zoom_];
  const MapView view{.centre = {you->position.x, you->position.z},
                     .origin = centre,
                     .scale = radius / around,
                     .turn = turn == MinimapTurn::kWithCamera ? heading : 0.0f};
  if (cut) {
    const ImVec2 max{corner.x + size.x, corner.y + size.y};
    draw->PushClipRectFullScreen();
    looks::DrawMapSheet(draw, corner, max);
    const auto sheet = static_cast<ImTextureID>(Sheet().id);
    if (looks::Modern()) {
      DrawSoftSquare(draw, sheet, half_, view, corner, max, Ui(44.0f), 0.86f);
    } else {
      DrawSquare(draw, sheet, half_, view, corner, max);
    }
    draw->PushClipRect(corner, max, true);
    looks::DrawChartMarks(draw, ChartOf(view, corner, max), figures,
                          MarksOf(target, destination, standards, false));
    draw->PopClipRect();
    looks::DrawNorth(draw, corner, max, -view.turn);
    if (radius_points > kSmall) {
      bottom_ = looks::DrawPlace(draw, corner, max,
                                 std::string(LandName(Lands()[land_].name)));
      if (looks::Modern()) {
        looks::Dusk({corner.x - Ui(150.0f), max.y - Ui(60.0f)},
                    {ImGui::GetIO().DisplaySize.x, max.y + Ui(150.0f)},
                    {1.0f, 0.5f}, 0.5f);
      }
      if (const std::string crowd = looks::CrowdLine(figures); !crowd.empty()) {
        bottom_ = looks::RightRibbon(draw, GetFonts().text, Ui(17.0f),
                                     max.x + Ui(8.0f), bottom_, crowd, 320,
                                     looks::kBone);
      }
    }
    draw->PopClipRect();
  } else {
    DrawRound(draw, view, radius, heading, figures, target, destination,
              standards);
  }

  ImGui::SetCursorScreenPos({centre.x - radius, centre.y - radius});
  ImGui::InvisibleButton("##disc", {radius * 2.0f, radius * 2.0f});
  if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0.0f) {
    set_zoom(zoom_ + (ImGui::GetIO().MouseWheel > 0.0f ? -1 : 1));
  }
  const bool map = ImGui::IsItemHovered() &&
                   ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
  FadeWhenLeftAlone();
  ImGui::End();
  return map;
}

namespace {

void DrawRose(ImDrawList* draw, ImVec2 centre, float radius, float heading) {
  draw->AddCircleFilled(centre, radius + Ui(18.0f),
                        Faded(colors::kNight, 0.7f));
  draw->AddCircle(centre, radius, colors::kBrass, 0, Ui(2.0f));
  constexpr std::array<const char*, 4> kQuarters = {"N", "E", "S", "W"};
  ImFont* font = GetFonts().title;
  const float letter = Ui(12.0f);
  for (int quarter = 0; quarter < 4; ++quarter) {
    const float bearing = static_cast<float>(quarter) * kPi / 2.0f;
    const ImVec2 at{centre.x + std::sin(bearing) * (radius + Ui(9.0f)),
                    centre.y - std::cos(bearing) * (radius + Ui(9.0f))};
    const char* point = Tr("compass", kQuarters[quarter]);
    const ImVec2 extent = font->CalcTextSizeA(letter, FLT_MAX, 0.0f, point);
    draw->AddText(font, letter,
                  {at.x - extent.x / 2.0f, at.y - extent.y / 2.0f},
                  quarter == 0 ? colors::kGoldLight : colors::kMuted, point);
  }
  const ImVec2 way{std::sin(heading), -std::cos(heading)};
  const ImVec2 side{-way.y * radius * 0.24f, way.x * radius * 0.24f};
  const ImVec2 tip{centre.x + way.x * radius * 0.82f,
                   centre.y + way.y * radius * 0.82f};
  const ImVec2 tail{centre.x - way.x * radius * 0.82f,
                    centre.y - way.y * radius * 0.82f};
  const ImVec2 left{centre.x + side.x, centre.y + side.y};
  const ImVec2 right{centre.x - side.x, centre.y - side.y};
  draw->AddTriangleFilled(tail, left, right, colors::kMuted);
  draw->AddTriangleFilled(tip, left, right, colors::kGold);
  draw->AddCircleFilled(centre, Ui(2.5f), colors::kNight);
}

}  // namespace

namespace {

// Four to eight lines. Returns the meters between two.
float DrawGrid(ImDrawList* draw, ImVec2 min, ImVec2 max, const MapView& view,
               float seen, bool labels) {
  float step = 10.0f;
  for (const float each : {10.0f, 25.0f, 50.0f, 100.0f, 200.0f, 250.0f, 500.0f,
                           1000.0f, 2000.0f}) {
    step = each;
    if (2.0f * seen / each <= 8.0f) {
      break;
    }
  }
  const ImU32 line = Faded(colors::kGoldLight, 0.14f);
  const ImU32 label = Faded(colors::kPaper, 0.75f);
  ImFont* font = GetFonts().bold;
  const float size = Ui(11.0f);
  const float thin = std::max(1.0f, Ui(1.0f));
  draw->PushClipRect(min, max, true);
  // Whole steps, which a float counter would drift from.
  const auto lines = [&](float centre) {
    return std::pair{static_cast<int>(std::ceil((centre - seen) / step)),
                     static_cast<int>(std::floor((centre + seen) / step))};
  };
  const auto [first_x, last_x] = lines(view.centre.x);
  for (int i = first_x; i <= last_x; ++i) {
    const float x = static_cast<float>(i) * step;
    const float at = view.origin.x + (x - view.centre.x) * view.scale;
    if (!labels) {
      draw->AddLine({at, min.y}, {at, max.y}, line, thin);
      continue;
    }
    const std::string text = absl::StrCat(static_cast<int>(std::lround(x)));
    DrawShadowedText(draw, font, size, {at + Ui(3.0f), min.y + Ui(2.0f)}, label,
                     text.c_str());
  }
  const auto [first_z, last_z] = lines(view.centre.z);
  for (int i = first_z; i <= last_z; ++i) {
    const float z = static_cast<float>(i) * step;
    const float at = view.origin.y + (z - view.centre.z) * view.scale;
    if (!labels) {
      draw->AddLine({min.x, at}, {max.x, at}, line, thin);
      continue;
    }
    const std::string text = absl::StrCat(static_cast<int>(std::lround(z)));
    DrawShadowedText(draw, font, size, {min.x + Ui(3.0f), at + Ui(1.0f)}, label,
                     text.c_str());
  }
  draw->PopClipRect();
  return step;
}

void DrawShade(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  const float fade = Ui(22.0f);
  const ImU32 dark = Faded(IM_COL32(20, 9, 11, 255), 0.85f);
  const ImU32 clear = Faded(IM_COL32(20, 9, 11, 255), 0.0f);
  draw->AddRectFilledMultiColor(min, {max.x, min.y + fade}, dark, dark, clear,
                                clear);
  draw->AddRectFilledMultiColor({min.x, max.y - fade}, max, clear, clear, dark,
                                dark);
  draw->AddRectFilledMultiColor(min, {min.x + fade, max.y}, dark, clear, clear,
                                dark);
  draw->AddRectFilledMultiColor({max.x - fade, min.y}, max, clear, dark, dark,
                                clear);
}

void DrawFrame(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  const float out = Ui(4.0f);
  draw->AddRect({min.x - out, min.y - out}, {max.x + out, max.y + out},
                colors::kBrass, 0.0f, 0, std::max(1.0f, Ui(1.2f)));
  draw->AddRect(min, max, Faded(colors::kNight, 0.9f), 0.0f, 0,
                std::max(1.0f, Ui(1.0f)));
}

}  // namespace

void LandMap::KeepOnLand() {
  const float room = half_ - half_ / wide_;
  middle_ = {.x = std::clamp(middle_.x, -room, room),
             .z = std::clamp(middle_.z, -room, room)};
}

void LandMap::Zoom(float by, ImVec2 at, ImVec2 origin, float across) {
  const float before = across * wide_ / (2.0f * half_);
  const Place under{.x = middle_.x + (at.x - origin.x) / before,
                    .z = middle_.z + (at.y - origin.y) / before};
  wide_ = std::clamp(wide_ * by, 1.0f, kWidest);
  const float after = across * wide_ / (2.0f * half_);
  middle_ = {.x = under.x - (at.x - origin.x) / after,
             .z = under.z - (at.y - origin.y) / after};
  KeepOnLand();
}

void LandMap::BuildPage(const MenuPage& page,
                        const std::vector<Figure>& figures) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const std::string land(LandName(Lands()[land_].name));
  if (texture_.id == 0 || !Lands()[land_].minimap) {
    looks::Say(draw, fonts.title, Ui(page.small ? 36.0f : 60.0f), page.min,
               looks::kChalk, absl::Substitute(Tr("The $0"), land));
    looks::Say(draw, fonts.text, Ui(20.0f),
               {page.min.x, page.min.y + Ui(page.small ? 50.0f : 84.0f)},
               looks::kAsh, Tr("Nobody has drawn a map of this land."));
    return;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const ImVec2 max{screen.x, page.max.y + Ui(page.small ? 10.0f : 20.0f)};
  const float top = page.min.y - Ui(page.small ? 14.0f : 30.0f);
  // The sea round the land runs past the page.
  const float across = (max.y - top) * 1.3f;
  const ImVec2 origin{page.min.x + page.wide() * (page.small ? 0.6f : 0.56f),
                      (top + max.y) / 2.0f};
  ImGui::SetCursorScreenPos({0.0f, top});
  ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
  ImGui::SetNextItemAllowOverlap();
  ImGui::InvisibleButton("##land", {screen.x, max.y - top});
  ImGui::PopItemFlag();
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 mouse = ImGui::GetMousePos();
  if (const float wheel = WheelMove(); hovered && wheel != 0.0f) {
    Zoom(std::pow(1.25f, wheel), mouse, origin, across);
  }
  const float scale = across * wide_ / (2.0f * half_);
  if (ImGui::IsItemActivated()) {
    dragged_ = false;
  }
  if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
    dragged_ = true;
    const ImVec2 by = ImGui::GetIO().MouseDelta;
    middle_.x -= by.x / scale;
    middle_.z -= by.y / scale;
    KeepOnLand();
  }
  if (ImGui::IsItemDeactivated() && hovered && !dragged_) {
    walk_ = Place{.x = middle_.x + (mouse.x - origin.x) / scale,
                  .z = middle_.z + (mouse.y - origin.y) / scale};
  }
  const MapView view{.centre = middle_, .origin = origin, .scale = scale};
  DrawSquare(draw, static_cast<ImTextureID>(Sheet().id), half_, view,
             {0.0f, 0.0f}, screen, Faded(IM_COL32_WHITE, 0.8f));
  looks::DrawChartMarks(
      draw, ChartOf(view, {0.0f, top}, max), figures,
      MarksOf(marked_.target, marked_.destination, marked_.standards, true));

  float y = page.min.y;
  y += looks::Say(draw, fonts.title, Ui(page.small ? 36.0f : 60.0f),
                  {page.min.x, y}, looks::kChalk, land);
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you != figures.end()) {
    const std::string place =
        absl::StrCat("x ", static_cast<int>(std::lround(you->position.x)),
                     "   z ", static_cast<int>(std::lround(you->position.z)));
    y += looks::Say(draw, fonts.text, Ui(19.0f), {page.min.x, y + Ui(2.0f)},
                    looks::kAsh, place) +
         Ui(page.small ? 10.0f : 26.0f);
    ImGui::SetCursorScreenPos({page.min.x, y});
    share_ = GameButton("Share where you stand");
    y += Ui(kButtonHeight) + Ui(page.small ? 8.0f : 34.0f);
  }
  if (!page.small) {
    looks::Say(draw, fonts.text, Ui(17.0f), {page.min.x, y}, looks::kAsh,
               Tr("Click a place to walk there. Drag the map to move it, and "
                  "turn the wheel to come closer."),
               Ui(300.0f));
  }
}

std::optional<Place> LandMap::DrawMap(const std::vector<Figure>& figures,
                                      uint32_t target,
                                      std::optional<Vector3> destination,
                                      float heading, bool* open,
                                      const std::vector<Banner>& standards) {
  if (texture_.id == 0 || !*open) {
    return std::nullopt;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float size = std::min(screen.x, screen.y) * 0.72f;
  ImGui::SetNextWindowPos({screen.x / 2, screen.y / 2}, ImGuiCond_FirstUseEver,
                          {0.5f, 0.5f});
  const float edge = Ui(16.0f);
  const float footer = Ui(30.0f);
  ImGui::SetNextWindowSize({size + 2.0f * edge, size + Ui(40.0f) + footer},
                           ImGuiCond_FirstUseEver);
  const std::string title = absl::StrCat(LandTitle(Lands()[land_]), "###Map");
  BeginPanel(title.c_str(), open,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollWithMouse |
                 ImGuiWindowFlags_NoSavedSettings);
  const float top = ImGui::GetCursorPosY();
  ImGui::SetWindowSize({size + 2.0f * edge, top + size + footer});
  ImGui::SetCursorPos({edge, top});
  // A button, which keeps a click on the land from dragging the window.
  ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
  ImGui::InvisibleButton("##land", {size, size});
  ImGui::PopItemFlag();
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 origin{(min.x + max.x) / 2, (min.y + max.y) / 2};
  const ImVec2 mouse = ImGui::GetMousePos();
  const bool hovered = ImGui::IsItemHovered();
  if (const float wheel = WheelMove(); hovered && wheel != 0.0f) {
    Zoom(std::pow(1.25f, wheel), mouse, origin, size);
  }
  const float seen = half_ / wide_;
  const auto part = [&](float metres) {
    return (metres + half_) / (2.0f * half_);
  };
  const ImVec2 first{part(middle_.x - seen), part(middle_.z - seen)};
  const ImVec2 last{part(middle_.x + seen), part(middle_.z + seen)};
  const bool cut = looks::Drawn();
  draw->AddImage(static_cast<ImTextureID>(cut ? Sheet().id : texture_.id), min,
                 max, first, last);
  const MapView view{
      .centre = middle_, .origin = origin, .scale = size / (2.0f * seen)};
  const float step = DrawGrid(draw, min, max, view, seen, false);
  if (!cut) {
    DrawShade(draw, min, max);
  }
  DrawGrid(draw, min, max, view, seen, true);
  std::optional<Place> clicked;
  if (hovered) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
      clicked = Place{.x = middle_.x + (mouse.x - origin.x) / view.scale,
                      .z = middle_.z + (mouse.y - origin.y) / view.scale};
    }
  }
  draw->PushClipRect(min, max, true);
  if (cut) {
    looks::DrawChartMarks(draw, ChartOf(view, min, max), figures,
                          MarksOf(target, destination, standards, true));
  } else {
    DrawMarkers(draw, view, land_, figures, target, destination, pin_,
                standards);
  }
  draw->PopClipRect();
  if (cut) {
    looks::DrawEdge(draw, min, max);
  } else {
    DrawFrame(draw, min, max);
  }
  const float row = max.y + footer / 2.0f;
  ImFont* bold = GetFonts().bold;
  const float text_size = Ui(14.0f);
  if (const auto you = std::ranges::find_if(figures, &Figure::you);
      you != figures.end()) {
    const std::string place =
        absl::StrCat("x ", static_cast<int>(std::lround(you->position.x)),
                     "   z ", static_cast<int>(std::lround(you->position.z)));
    const std::string shown = absl::StrCat(ICON_FA_SHARE_NODES "  ", place);
    const ImVec2 extent =
        bold->CalcTextSizeA(text_size, FLT_MAX, 0.0f, shown.c_str());
    ImGui::SetCursorScreenPos({min.x + Ui(2.0f), row - extent.y / 2.0f});
    share_ = ImGui::InvisibleButton("##share", extent);
    const bool over = ImGui::IsItemHovered();
    if (over) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      ImGui::SetTooltip("%s", Tr("Share where you stand in the chat"));
    }
    DrawShadowedText(draw, bold, text_size,
                     {min.x + Ui(2.0f), row - extent.y / 2.0f},
                     over ? colors::kGoldLight : colors::kMuted, shown.c_str());
  }
  const std::string metres =
      absl::Substitute(Tr("$0 m"), static_cast<int>(std::lround(step)));
  const ImVec2 extent =
      bold->CalcTextSizeA(text_size, FLT_MAX, 0.0f, metres.c_str());
  const float bar = step * view.scale;
  const float bar_right = max.x - Ui(2.0f);
  const float bar_left = bar_right - bar;
  const float thin = std::max(1.0f, Ui(1.2f));
  draw->AddLine({bar_left, row}, {bar_right, row}, colors::kGoldDark, thin);
  for (const float x : {bar_left, bar_right}) {
    draw->AddLine({x, row - Ui(4.0f)}, {x, row + Ui(4.0f)}, colors::kGoldDark,
                  thin);
  }
  DrawShadowedText(draw, bold, text_size,
                   {bar_left - Ui(8.0f) - extent.x, row - extent.y / 2.0f},
                   colors::kMuted, metres.c_str());
  DrawRose(draw, {max.x - Ui(52.0f), min.y + Ui(52.0f)}, Ui(24.0f), heading);
  EndPanel();
  return clicked;
}

}  // namespace nanommo
