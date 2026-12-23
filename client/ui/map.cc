#include "client/ui/map.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/input.h"
#include "client/scenery/atmosphere.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/chart.h"
#include "client/ui/looks/dark.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Points at scale 1. Maps up to this size, as on a phone, have no labels.
constexpr float kSmall = 70.0f;

looks::ChartView ChartOf(const MapView& view, ImVec2 min, ImVec2 max) {
  return {.on = view,
          .way = [view](float x, float z) { return view.Way(x, z); },
          .min = min,
          .max = max};
}

void DrawSquare(ImDrawList* draw, ImTextureID texture, float half,
                const MapView& view, ImVec2 min, ImVec2 max) {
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
                     uv(max), uv(left));
}

}  // namespace

LandMap::~LandMap() {
  if (sheet_.id != 0) {
    UnloadRenderTexture(sheet_);
  }
  DropCastles(0);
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
          .level = level_,
          .town = town_.empty() ? "" : TownName(town_),
          .town_radius = town_radius_,
          .crossing = crossing_.empty() ? "" : CrossingName(crossing_),
          .crossing_at = crossing_at_,
          .all = all};
}

void LandMap::Build(const Terrain& terrain, int land,
                    const world::Land& entry) {
  town_ = entry.town().name();
  town_radius_ = terrain.town();
  crossing_ = entry.crossing().name();
  crossing_at_ = terrain.shape().crossing;
  land_ = land;
  half_ = terrain.half_size();
  wide_ = 1.0f;
  middle_ = {};
  if (sheet_.id != 0) {
    UnloadRenderTexture(sheet_);
  }
  sheet_ = looks::CutLand(terrain, entry, LookOf(land).sea.emission > 0.0f);
  DropCastles(0);
  level_.reset();
  if (terrain.storeys() != nullptr) {
    ShowCastle(terrain, level_);
  }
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
    DropCastles(kKept - 1);
    castles_.push_back(looks::CutCastle(terrain, level));
    print = castles_.end() - 1;
  }
  std::rotate(castles_.begin(), print, print + 1);
}

void LandMap::Follow(const Terrain& terrain,
                     const std::vector<Figure>& figures) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (castles_.empty() || you == figures.end()) {
    return;
  }
  const std::optional<float> level = looks::LevelAt(terrain, you->position);
  if (level == level_) {
    return;
  }
  level_ = level;
  ShowCastle(terrain, level_);
}

void LandMap::DrawSheets(ImDrawList* draw, const MapView& view, ImVec2 min,
                         ImVec2 max) const {
  DrawSquare(draw, static_cast<ImTextureID>(sheet_.texture.id), half_, view,
             min, max);
  if (castles_.empty()) {
    return;
  }
  const looks::CastlePrint& castle = castles_.front();
  const float half = castle.half;
  const auto corner = [&](float x, float z) {
    return view(castle.middle.x + x * half, castle.middle.z + z * half);
  };
  draw->PushClipRect(min, max, true);
  draw->AddImageQuad(static_cast<ImTextureID>(castle.sheet.texture.id),
                     corner(-1.0f, -1.0f), corner(1.0f, -1.0f),
                     corner(1.0f, 1.0f), corner(-1.0f, 1.0f));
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
  if (sheet_.id == 0 || you == figures.end()) {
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
  bottom_ = corner.y + size.y;

  const float around = kZooms[zoom_];
  const MapView view{.centre = {you->position.x, you->position.z},
                     .origin = centre,
                     .scale = radius / around,
                     .turn = turn == MinimapTurn::kWithCamera ? heading : 0.0f};
  const ImVec2 max{corner.x + size.x, corner.y + size.y};
  draw->PushClipRectFullScreen();
  looks::DrawMapSheet(draw, corner, max);
  DrawSheets(draw, view, corner, max);
  draw->PushClipRect(corner, max, true);
  looks::DrawChartMarks(draw, ChartOf(view, corner, max), figures,
                        MarksOf(target, destination, standards, false));
  draw->PopClipRect();
  looks::DrawNorth(draw, corner, max, -view.turn);
  if (radius_points > kSmall) {
    bottom_ = looks::DrawPlace(draw, corner, max,
                               std::string(LandName(Lands()[land_].name)));
    looks::Dusk({corner.x - Ui(150.0f), max.y - Ui(60.0f)},
                {ImGui::GetIO().DisplaySize.x, max.y + Ui(150.0f)},
                {1.0f, 0.5f}, 0.5f);
    if (const std::string crowd = looks::CrowdLine(figures); !crowd.empty()) {
      bottom_ =
          looks::RightRibbon(draw, GetFonts().text, Ui(17.0f), max.x + Ui(8.0f),
                             bottom_, crowd, looks::kBone);
    }
  }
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
  if (sheet_.id == 0 || !Lands()[land_].minimap) {
    looks::Say(draw, fonts.title, Ui(page.small ? 36.0f : 60.0f), page.min,
               looks::kChalk, LandTitle(Lands()[land_]));
    looks::Say(draw, fonts.text, Ui(20.0f),
               {page.min.x, page.min.y + Ui(page.small ? 50.0f : 84.0f)},
               looks::kAsh, Tr("Nobody has drawn a map of this land."));
    return;
  }
  const float out = Ui(10.0f);
  const ImVec2 min{page.min.x + (page.small ? page.wide() * 0.3f : Ui(380.0f)),
                   page.min.y + out};
  const ImVec2 max{page.max.x - out,
                   page.max.y + Ui(page.small ? 40.0f : 56.0f)};
  // 12 % larger than the view, to crop the sea at the edges.
  const float across = (max.y - min.y) * 1.12f;
  const ImVec2 origin{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  ImGui::SetCursorScreenPos(min);
  ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
  ImGui::InvisibleButton("##land", {max.x - min.x, max.y - min.y});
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
  looks::DrawMapSheet(draw, min, max);
  DrawSheets(draw, view, min, max);
  draw->PushClipRect(min, max, true);
  looks::DrawChartMarks(
      draw, ChartOf(view, min, max), figures,
      MarksOf(marked_.target, marked_.destination, marked_.standards, true));
  draw->PopClipRect();
  looks::DrawNorth(draw, min, max, 0.0f);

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

}  // namespace nanommo
