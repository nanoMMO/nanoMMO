#include "client/ui/map.h"

#include <algorithm>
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
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/scenery/atmosphere.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/chart.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/town_print.h"
#include "client/ui/theme.h"
#include "common/terrain/bridges.h"
#include "common/terrain/paths.h"

namespace nanommo {

namespace {

// Over which a sheet fades out, in meters.
constexpr float kThins = 44.0f;

// Size of the coordinates on the full map, in points.
constexpr float kCoordinates = 19.0f;

looks::ChartView ChartOf(const MapView& view, ImVec2 min, ImVec2 max) {
  return {.on = view,
          .way = [view](float x, float z) { return view.Way(x, z); },
          .min = min,
          .max = max};
}

void DrawSquare(ImDrawList* draw, const Texture2D& texture, Place middle,
                float half, const MapView& view) {
  const auto corner = [&](float x, float z) {
    return view(middle.x + x * half, middle.z + z * half);
  };
  draw->AddImageQuad(static_cast<ImTextureID>(texture.id), corner(-1.0f, -1.0f),
                     corner(1.0f, -1.0f), corner(1.0f, 1.0f),
                     corner(-1.0f, 1.0f));
}

/// In whole meters from the middle of a land.
std::string Coordinates(LocalPlace at) {
  return absl::StrCat("x ", std::lround(at.x), "   z ", std::lround(at.z));
}

}  // namespace

std::optional<MapSpot> SpotAt(Place place, std::span<const MapTile> tiles) {
  for (const MapTile& tile : tiles) {
    const LocalPlace at{.x = place.x - tile.middle.x,
                        .z = place.z - tile.middle.z};
    if (std::abs(at.x) <= tile.half && std::abs(at.z) <= tile.half) {
      return MapSpot{.land = tile.land, .at = at};
    }
  }
  return std::nullopt;
}

namespace {

// A house is 8 m wide.
constexpr float kBeside = 8.0f;

// The place in deep water, or the closest one short of the current at the outer
// edges, where no path goes.
std::optional<Position> AfloatOnMap(const WorldGround& ground, Position at) {
  const float x = at.x.metres();
  const float z = at.z.metres();
  const Terrain& terrain = ground.At(at);
  const SwimRules& liquid = terrain.shape().liquid;
  if (liquid.lava() || !terrain.Swimmable(x, z)) {
    return std::nullopt;
  }
  const Place middle = ground.middle();
  const float off = liquid.current_from + Paths::kSquare;
  const float reach_x = ground.reach_x() - off;
  const float reach_z = ground.reach_z() - off;
  const Position to{.x = std::clamp(x, middle.x - reach_x, middle.x + reach_x),
                    .z = std::clamp(z, middle.z - reach_z, middle.z + reach_z)};
  return ground.At(to).Swimmable(to.x.metres(), to.z.metres())
             ? std::optional(to)
             : ground.WalkableBy(to, kBeside);
}

}  // namespace

std::optional<Position> StandingOnMap(const WorldGround& ground, Position at) {
  const Terrain& terrain = ground.At(at);
  if (at.storey != 0) {
    return terrain.Standing(at);
  }
  for (const Bridge& bridge : terrain.bridges()) {
    const auto [along, across] = bridge.Along(at.x.metres(), at.z.metres());
    if (along < 0.0f || along > bridge.length() ||
        std::abs(across) > looks::kBridgeHalf) {
      continue;
    }
    const auto [x, z] = bridge.At(along, 0.0f);
    return terrain.Standing({.x = x, .z = z, .storey = Bridge::kStorey});
  }
  // The map leaves out the islands in the sky, which no path leads to.
  if (const std::optional<Position> to = terrain.Standing(at);
      to && !terrain.OnSkyIsland(*to)) {
    return to;
  }
  if (const std::optional<Position> to = AfloatOnMap(ground, at)) {
    return to;
  }
  return ground.WalkableBy(at, kBeside);
}

LandMap::~LandMap() { Clear(); }

void LandMap::Clear() {
  for (const Sheet& sheet : sheets_) {
    looks::Unload(sheet.print);
  }
  sheets_.clear();
  DropCastles(0);
  level_.reset();
}

bool LandMap::Has(int land) const {
  return std::ranges::any_of(
      sheets_, [land](const Sheet& sheet) { return sheet.site.land == land; });
}

looks::ChartMarks LandMap::MarksOf(uint32_t target,
                                   std::optional<Vector3> destination,
                                   const std::vector<Banner>& standards,
                                   bool all) const {
  std::vector<looks::ChartSite> sites;
  for (const Sheet& sheet : sheets_) {
    looks::ChartSite& site = sites.emplace_back(sheet.site);
    site.town = site.town.empty() ? "" : TownName(site.town);
    site.crossing = site.crossing.empty() ? "" : CrossingName(site.crossing);
  }
  return {.sites = std::move(sites),
          .target = target,
          .destination = destination,
          .pin = pin_,
          .quests = quests_,
          .haunts = haunts_,
          .standards = &standards,
          .party = party_,
          .level = level_,
          .all = all,
          .far = all && wide_ < 0.7f};
}

void LandMap::Add(const Terrain& terrain, int land, const world::Land& entry) {
  const bool buried = entry.castle().buried();
  sheets_.push_back(
      {.site = {.land = land,
                .middle = terrain.middle(),
                .town = entry.town().name(),
                .town_radius = terrain.town(),
                .crossing = entry.crossing().name(),
                .crossing_at = terrain.shape().crossing},
       .half = terrain.half_size(),
       .print = buried ? looks::LandPrint{}
                       : looks::CutLand(terrain, entry,
                                        LookOf(land).sea.emission > 0.0f)});
  if (terrain.castle() != nullptr) {
    if (buried) {
      level_ = looks::CourtLevel(terrain);
    }
    ShowCastle(terrain, level_);
  }
}

void LandMap::Show(const Terrain& terrain, int land) {
  land_ = land;
  land_middle_ = terrain.middle();
  const auto sheet = std::ranges::find(
      sheets_, land, [](const Sheet& each) { return each.site.land; });
  buried_ =
      sheet != sheets_.end() && sheet->print.ink.id == 0 && !castles_.empty();
  if (buried_) {
    charted_ = castles_.front().middle;
    half_ = castles_.front().half;
  } else {
    charted_ = land_middle_;
    half_ = terrain.half_size();
  }
  wide_ = 1.0f;
  middle_ = charted_;
  moved_ = false;
}

void LandMap::DropCastles(std::size_t kept) {
  while (castles_.size() > kept) {
    UnloadRenderTexture(castles_.back().sheet);
    castles_.pop_back();
  }
}

void LandMap::ShowCastle(const Terrain& terrain, std::optional<float> level) {
  constexpr std::size_t kKept = 5;
  auto print = std::ranges::find(castles_, level, &looks::CastlePrint::level);
  if (print == castles_.end()) {
    if (terrain.castle() == nullptr) {
      return;
    }
    DropCastles(kKept - 1);
    castles_.push_back(looks::CutCastle(terrain, level));
    print = castles_.end() - 1;
  }
  std::rotate(castles_.begin(), print, print + 1);
}

void LandMap::Follow(const Terrain& terrain,
                     const std::vector<Figure>& figures) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (castles_.empty() || you == figures.end() ||
      sheets_.front().print.ink.id == 0) {
    return;
  }
  const std::optional<float> level =
      terrain.castle() != nullptr ? looks::LevelAt(terrain, you->position)
                                  : std::nullopt;
  if (level == level_) {
    return;
  }
  level_ = level;
  ShowCastle(terrain, level_);
}

void LandMap::DrawSheet(ImDrawList* draw, const Sheet& sheet,
                        const Texture2D& layer, const MapView& view) const {
  const Place middle = sheet.site.middle;
  const float half = sheet.half;
  const auto goes_on = [&](float x, float z) {
    return std::ranges::any_of(sheets_, [&](const Sheet& other) {
      return std::hypot(other.site.middle.x - middle.x - 2.0f * half * x,
                        other.site.middle.z - middle.z - 2.0f * half * z) <
             1.0f;
    });
  };
  const bool west = goes_on(-1.0f, 0.0f);
  const bool east = goes_on(1.0f, 0.0f);
  const bool north = goes_on(0.0f, -1.0f);
  const bool south = goes_on(0.0f, 1.0f);
  // Four lines each way, the outer ones clear where the sheet ends.
  constexpr unsigned int kLines = 4;
  const float inner = 1.0f - kThins / half;
  const std::array<float, kLines> lines{-1.0f, -inner, inner, 1.0f};
  draw->PushTexture(static_cast<ImTextureID>(layer.id));
  draw->PrimReserve((kLines - 1) * (kLines - 1) * 6, kLines * kLines);
  const unsigned int first = draw->_VtxCurrentIdx;
  for (unsigned int j = 0; j < kLines; ++j) {
    for (unsigned int i = 0; i < kLines; ++i) {
      const bool ends = (i == 0 && !west) || (i == kLines - 1 && !east) ||
                        (j == 0 && !north) || (j == kLines - 1 && !south);
      draw->PrimWriteVtx(
          view(middle.x + lines[i] * half, middle.z + lines[j] * half),
          {(1.0f + lines[i]) / 2.0f, (1.0f + lines[j]) / 2.0f},
          ends ? IM_COL32(255, 255, 255, 0) : IM_COL32_WHITE);
    }
  }
  for (unsigned int j = 0; j + 1 < kLines; ++j) {
    for (unsigned int i = 0; i + 1 < kLines; ++i) {
      const unsigned int at = first + j * kLines + i;
      for (const unsigned int corner :
           {at, at + 1, at + kLines + 1, at, at + kLines + 1, at + kLines}) {
        draw->PrimWriteIdx(static_cast<ImDrawIdx>(corner));
      }
    }
  }
  draw->PopTexture();
}

void LandMap::DrawWaters(ImDrawList* draw, const MapView& view, ImVec2 min,
                         ImVec2 max) const {
  draw->PushClipRect(min, max, true);
  for (const Sheet& sheet : sheets_) {
    if (sheet.print.wash.id != 0) {
      DrawSheet(draw, sheet, sheet.print.wash, view);
    }
  }
  draw->PopClipRect();
}

void LandMap::DrawSheets(ImDrawList* draw, const MapView& view, ImVec2 min,
                         ImVec2 max) const {
  draw->PushClipRect(min, max, true);
  for (const Sheet& sheet : sheets_) {
    if (sheet.print.ink.id != 0) {
      DrawSheet(draw, sheet, sheet.print.ink.texture, view);
    }
  }
  if (!castles_.empty()) {
    const looks::CastlePrint& castle = castles_.front();
    DrawSquare(draw, castle.sheet.texture, castle.middle, castle.half, view);
  }
  draw->PopClipRect();
}

void LandMap::set_zoom(int zoom) {
  zoom_ = std::clamp(zoom, 0, static_cast<int>(kZooms.size()) - 1);
}

bool LandMap::DrawMinimap(const std::vector<Figure>& figures, uint32_t target,
                          std::optional<Vector3> destination, float heading,
                          MinimapTurn turn, Vector2 top_left,
                          float radius_points,
                          const std::vector<Banner>& standards) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (sheets_.empty() || you == figures.end()) {
    bottom_ = 0.0f;
    return false;
  }
  const float radius = Ui(radius_points);
  const ImVec2 size{2.0f * radius, 2.0f * radius};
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
  const ImVec2 centre{corner.x + size.x / 2.0f, corner.y + radius};
  bottom_ = corner.y + size.y + Ui(8.0f);

  const float around = kZooms[zoom_];
  const MapView view{.centre = {you->position.x, you->position.z},
                     .origin = centre,
                     .scale = radius / around,
                     .turn = turn == MinimapTurn::kWithCamera ? heading : 0.0f};
  const ImVec2 max{corner.x + size.x, corner.y + size.y};
  draw->PushClipRectFullScreen();
  looks::Dusk(corner, max, 0.8f);
  {
    const looks::Chalked chalked(draw, true);
    DrawWaters(draw, view, corner, max);
    DrawSheets(draw, view, corner, max);
  }
  {
    const looks::Chalked chalked(draw, false);
    draw->PushClipRect(corner, max, true);
    looks::DrawChartMarks(draw, ChartOf(view, corner, max), figures,
                          MarksOf(target, destination, standards, false));
    draw->PopClipRect();
  }
  // Half outside the smoke.
  looks::DrawNorth(draw, corner, max, -view.turn, Ui(12.0f));
  draw->PopClipRect();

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

LandMap::PageFrame LandMap::FrameOf(const MenuPage& page) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  // Beside the tabs.
  const ImVec2 min{page.min.x - Ui(page.small ? 18.0f : 48.0f), 0.0f};
  const float close = Ui(page.small ? 24.0f : 60.0f);
  return {.min = min,
          .max = screen,
          .origin = {(min.x + screen.x) / 2.0f, screen.y / 2.0f},
          .reach = {(screen.x - min.x) / 2.0f, screen.y / 2.0f - close}};
}

void LandMap::KeepOnLand(const PageFrame& frame) {
  Place least = charted_;
  Place most = charted_;
  for (const Sheet& sheet : sheets_) {
    const Place& middle = buried_ ? charted_ : sheet.site.middle;
    least = {.x = std::min(least.x, middle.x),
             .z = std::min(least.z, middle.z)};
    most = {.x = std::max(most.x, middle.x), .z = std::max(most.z, middle.z)};
  }
  const float scale = ScaleOn(frame);
  // The middle of the row where all of it fits.
  const auto kept = [this, scale](float at, float from, float to, float reach) {
    const float room = half_ - reach / scale;
    return from - room < to + room ? std::clamp(at, from - room, to + room)
                                   : (from + to) / 2.0f;
  };
  middle_ = {.x = kept(middle_.x, least.x, most.x, frame.reach.x),
             .z = kept(middle_.z, least.z, most.z, frame.reach.y)};
}

void LandMap::Zoom(float by, ImVec2 at, const PageFrame& frame) {
  const ImVec2 off{at.x - frame.origin.x, at.y - frame.origin.y};
  const float before = ScaleOn(frame);
  const Place under{.x = middle_.x + off.x / before,
                    .z = middle_.z + off.y / before};
  wide_ = std::clamp(wide_ * by, 1.0f / static_cast<float>(sheets_.size()),
                     kWidest);
  moved_ = true;
  const float after = ScaleOn(frame);
  middle_ = {.x = under.x - off.x / after, .z = under.z - off.y / after};
  KeepOnLand(frame);
}

std::optional<MapSpot> LandMap::SpotOnSheets(Place place) const {
  std::vector<MapTile> tiles;
  tiles.reserve(sheets_.size());
  for (const Sheet& sheet : sheets_) {
    tiles.push_back({.land = sheet.site.land,
                     .middle = sheet.site.middle,
                     .half = sheet.half});
  }
  return SpotAt(place, tiles);
}

void LandMap::Steer(const PageFrame& frame, const std::vector<Figure>& figures,
                    float wheel) {
  const ImVec2 min = frame.min;
  ImGui::SetCursorScreenPos(min);
  ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
  ImGui::InvisibleButton("##land", {frame.max.x - min.x, frame.max.y - min.y});
  ImGui::PopItemFlag();
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 mouse = ImGui::GetMousePos();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (!moved_ && !buried_ && you != figures.end()) {
    // The player's land across the screen.
    wide_ = std::clamp((frame.max.x - min.x) / frame.across(), 1.0f, kWidest);
    middle_ = {.x = you->position.x, .z = you->position.z};
    KeepOnLand(frame);
  }
  if (hovered && wheel != 0.0f) {
    Zoom(std::pow(1.25f, wheel), mouse, frame);
  }
  const float scale = ScaleOn(frame);
  if (ImGui::IsItemActivated()) {
    dragged_ = false;
  }
  if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
    dragged_ = true;
    moved_ = true;
    const ImVec2 by = ImGui::GetIO().MouseDelta;
    middle_.x -= by.x / scale;
    middle_.z -= by.y / scale;
    KeepOnLand(frame);
  }
  const Place under = ViewOn(frame).Under(mouse);
  if (ImGui::IsItemDeactivated() && hovered && !dragged_) {
    walk_ = under;
  }
  pointed_ = hovered && !TouchScreen() ? SpotOnSheets(under) : std::nullopt;
}

void LandMap::PointAtNpc(const looks::ChartView& chart,
                         const std::vector<Figure>& figures,
                         const looks::ChartMarks& marks) {
  const Figure* npc =
      walk_ || pointed_
          ? looks::NpcOnChart(chart, figures, marks, ImGui::GetMousePos())
          : nullptr;
  if (npc == nullptr || ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    return;
  }
  if (walk_) {
    walk_.reset();
    npc_ = npc->id;
  }
  if (!TouchScreen()) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    Tooltip(npc->name);
  }
}

LandMap::Written LandMap::WritePage(const MenuPage& page,
                                    const std::vector<Figure>& figures) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const std::string land(LandName(Lands()[land_].name));
  const float title = Ui(page.small ? 28.0f : 40.0f);
  const float right = page.min.x + looks::Extent(fonts.title, title, land).x;
  float y = page.min.y;
  y += looks::Say(draw, fonts.title, title, {page.min.x, y}, looks::kChalk,
                  land);
  ImVec2 next{page.min.x, y + Ui(2.0f)};
  if (const auto you = std::ranges::find_if(figures, &Figure::you);
      you != figures.end()) {
    const std::string place =
        Coordinates({.x = you->position.x - land_middle_.x,
                     .z = you->position.z - land_middle_.z});
    const float size = Ui(kCoordinates);
    y = next.y + looks::Say(draw, fonts.text, size, next, looks::kAsh, place);
    next.x += looks::Extent(fonts.text, size, place).x + Ui(28.0f);
  }
  return {.max = {right, y}, .next = next};
}

ImVec2 LandMap::WritePointed(const Written& written) const {
  if (!pointed_) {
    return written.max;
  }
  std::string place = Coordinates(pointed_->at);
  if (pointed_->land != land_) {
    place = absl::StrCat(LandName(Lands()[pointed_->land].name), "   ", place);
  }
  ImFont* font = GetFonts().text;
  const float size = Ui(kCoordinates);
  const float tall = looks::Say(ImGui::GetWindowDrawList(), font, size,
                                written.next, looks::kChalk, place);
  return {std::max(written.max.x,
                   written.next.x + looks::Extent(font, size, place).x),
          std::max(written.max.y, written.next.y + tall)};
}

void LandMap::BuildPage(const MenuPage& page,
                        const std::vector<Figure>& figures, float wheel) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  pointed_.reset();
  if (sheets_.empty() || !Lands()[land_].minimap) {
    looks::Say(draw, fonts.title, Ui(page.small ? 36.0f : 60.0f), page.min,
               looks::kChalk, LandTitle(Lands()[land_]));
    looks::Say(draw, fonts.text, Ui(20.0f),
               {page.min.x, page.min.y + Ui(page.small ? 50.0f : 84.0f)},
               looks::kAsh, Tr("Nobody has drawn a map of this land."));
    return;
  }
  // The text comes first, since the map is sized by it, and lies over the map.
  draw->ChannelsSplit(2);
  draw->ChannelsSetCurrent(1);
  const Written written = WritePage(page, figures);
  const PageFrame frame = FrameOf(page);
  Steer(frame, figures, wheel);
  const ImVec2 text_max = WritePointed(written);
  draw->ChannelsSetCurrent(0);
  const ImVec2 min = frame.min;
  const ImVec2 max = frame.max;
  // Up to three edges of the screen, and faded toward the tabs alone.
  looks::ChartFade fade{
      .min = min,
      .max = max,
      .fade = {Ui(page.small ? 16.0f : 40.0f), 0.0f, 0.0f, 0.0f}};
  const MapView view = ViewOn(frame);
  looks::ChartView chart = ChartOf(view, min, max);
  {
    // Goes on under the text, which the lines keep clear of.
    const looks::Chalked chalked(draw, true, fade);
    DrawWaters(draw, view, min, max);
  }
  fade.text_min = page.min;
  fade.text_max = text_max;
  fade.around = Ui(page.small ? 16.0f : 24.0f);
  {
    const looks::Chalked chalked(draw, true, fade);
    DrawSheets(draw, view, min, max);
  }
  const looks::ChartMarks marks =
      MarksOf(marked_.target, marked_.destination, marked_.standards, true);
  {
    const looks::Chalked chalked(draw, false, fade);
    draw->PushClipRect(min, max, true);
    chart.fade = fade;
    looks::DrawChartMarks(draw, chart, figures, marks);
    draw->PopClipRect();
  }
  draw->ChannelsMerge();
  PointAtNpc(chart, figures, marks);
}

}  // namespace nanommo
