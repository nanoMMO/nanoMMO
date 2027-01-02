#include "client/ui/compass.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/scenery/atmosphere.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/chart.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

constexpr float kSpan = kPi;

// Marks within this fraction of the center show their distance.
constexpr float kNear = 0.12f;

constexpr std::array<const char*, 8> kPoints = {
    N_("compass", "N"),  N_("compass", "NE"), N_("compass", "E"),
    N_("compass", "SE"), N_("compass", "S"),  N_("compass", "SW"),
    N_("compass", "W"),  N_("compass", "NW")};

float Drum(float at) { return std::sin(at * kPi / 2.0f); }

ImU32 SkyOf(int land) {
  const std::array<float, 3> sky = LookOf(land).atmosphere.sky;
  const auto byte = [](float value) {
    return static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255.0f);
  };
  return IM_COL32(byte(sky[0]), byte(sky[1]), byte(sky[2]), 255);
}

void DrawMark(ImDrawList* draw, const CompassMark& mark, ImVec2 at) {
  const auto carved = [&](std::string_view icon, float size,
                          ImU32 body = looks::kBone) {
    looks::CarvedOver(draw, icon, at, Ui(size),
                      {.body = body, .other = looks::kRed, .cut = looks::kInk},
                      Ui(2.6f));
  };
  const auto written = [&](ImFont* font, float size, ImU32 color,
                           const char* text) {
    const ImVec2 extent = looks::Extent(font, Ui(size), text);
    looks::WriteCut(draw, font, Ui(size),
                    {at.x - extent.x / 2.0f, at.y - extent.y / 2.0f}, color,
                    looks::kInk, Ui(2.6f), text);
  };
  switch (mark.kind) {
    case CompassMark::Kind::kTarget:
      return carved("skull", 24.0f);
    case CompassMark::Kind::kQuest:
      return written(GetFonts().title, 27.0f, looks::kOchre, "!");
    case CompassMark::Kind::kTurnIn:
      return written(GetFonts().title, 27.0f, looks::kOchre, "?");
    case CompassMark::Kind::kMeet:
      return carved("chat", 21.0f, looks::kOchre);
    case CompassMark::Kind::kPlace:
      return carved("map", 21.0f, looks::kOchre);
    case CompassMark::Kind::kHaunt:
      return carved("claws", 21.0f, looks::kOchre);
    case CompassMark::Kind::kGate:
      return carved("gate", 23.0f);
    case CompassMark::Kind::kPin:
      return written(GetFonts().text, 17.0f, looks::kRed, ICON_FA_MAP_PIN);
    case CompassMark::Kind::kDestination:
      return written(GetFonts().text, 17.0f, looks::kRed, ICON_FA_XMARK);
    case CompassMark::Kind::kStandard:
      return DrawDiamond(draw, at, Ui(6.5f), mark.color, looks::kInk);
  }
}

}  // namespace

float Bearing(Vector3 from, Vector3 to) {
  return std::atan2(to.x - from.x, -(to.z - from.z));
}

float Heading(const Camera3D& camera) {
  return Bearing(camera.position, camera.target);
}

std::optional<float> CompassAt(float heading, float bearing, float span) {
  const float round = std::remainder(bearing - heading, 2.0f * kPi);
  if (std::abs(round) > span / 2.0f) {
    return std::nullopt;
  }
  return round / (span / 2.0f);
}

std::vector<CompassMark> CompassMarks(const std::vector<Figure>& figures,
                                      const CompassGoals& goals) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end()) {
    return {};
  }
  const Vector3 here = you->position;
  std::vector<CompassMark> marks;
  const auto add = [&](CompassMark::Kind kind, Vector3 to, ImU32 color) {
    marks.push_back({.kind = kind,
                     .bearing = Bearing(here, to),
                     .distance = std::hypot(to.x - here.x, to.z - here.z),
                     .color = color});
  };
  for (const Gate& gate : Gates()) {
    if (gate.land == goals.land) {
      add(CompassMark::Kind::kGate, {gate.place.x, 0.0f, gate.place.z},
          SkyOf(gate.to));
    }
  }
  for (const Banner& standard : goals.standards) {
    add(CompassMark::Kind::kStandard, {standard.x, 0.0f, standard.z},
        IM_COL32(standard.color.r, standard.color.g, standard.color.b, 255));
  }
  for (const Figure& figure : figures) {
    if (figure.npc && figure.mark == '!') {
      add(CompassMark::Kind::kQuest, figure.position, colors::kGold);
    } else if (figure.npc && figure.mark == '?') {
      add(CompassMark::Kind::kTurnIn, figure.position, colors::kGold);
    } else if (figure.npc && figure.mark == kToMeet) {
      add(CompassMark::Kind::kMeet, figure.position, colors::kGold);
    }
  }
  for (const Place& place : goals.to_visit) {
    add(CompassMark::Kind::kPlace, {place.x, 0.0f, place.z}, colors::kGold);
  }
  if (const looks::Haunt* haunt =
          looks::ClosestHaunt(goals.haunts, {.x = here.x, .z = here.z})) {
    add(CompassMark::Kind::kHaunt, {haunt->middle.x, 0.0f, haunt->middle.z},
        colors::kGold);
  }
  if (goals.destination) {
    add(CompassMark::Kind::kDestination, *goals.destination,
        colors::kGoldLight);
  }
  if (goals.pin) {
    add(CompassMark::Kind::kPin, *goals.pin, colors::kPin);
  }
  for (const Figure& figure : figures) {
    if (figure.monster && figure.id == goals.target && goals.target != 0 &&
        figure.to != protocol::MOTION_DEAD) {
      add(CompassMark::Kind::kTarget, figure.position, colors::kEmber);
    }
  }
  return marks;
}

void DrawCompass(float heading, const std::vector<CompassMark>& marks,
                 const Box& place) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const ImVec2 min{place.min.x, place.min.y};
  const ImVec2 max{place.max.x, place.max.y};
  const float middle = (min.x + max.x) / 2.0f;
  const float half = (max.x - min.x) / 2.0f - Ui(14.0f);
  const float line = (min.y + max.y) / 2.0f;
  looks::Dusk(min, max, 0.7f);
  ImFont* bold = GetFonts().bold;
  for (int degrees = 0; degrees < 360; degrees += 15) {
    const std::optional<float> at =
        CompassAt(heading, static_cast<float>(degrees) * kPi / 180.0f, kSpan);
    if (!at) {
      continue;
    }
    const float x = std::round(middle + Drum(*at) * half);
    if (degrees % 45 == 0) {
      const bool cardinal = degrees % 90 == 0;
      looks::WriteMiddle(draw, bold,
                         Ui(degrees == 0 ? 24.0f
                            : cardinal   ? 19.0f
                                         : 15.0f),
                         {x, line}, cardinal ? looks::kChalk : looks::kDust,
                         Tr("compass", kPoints[degrees / 45]));
    } else {
      const float wide = Ui(1.2f);
      draw->AddRectFilled({x - wide, max.y - Ui(9.0f)},
                          {x + wide, max.y - Ui(3.0f)}, looks::kDust);
    }
  }
  const CompassMark* nearest = nullptr;
  float nearest_x = middle;
  float nearest_at = kNear;
  for (const CompassMark& mark : marks) {
    const std::optional<float> at = CompassAt(heading, mark.bearing, kSpan);
    const bool sought = mark.kind != CompassMark::Kind::kGate &&
                        mark.kind != CompassMark::Kind::kDestination &&
                        mark.kind != CompassMark::Kind::kStandard;
    if (!at && !sought) {
      continue;
    }
    const float side = std::remainder(mark.bearing - heading, 2.0f * kPi) < 0.0f
                           ? -1.0f
                           : 1.0f;
    const float x = middle + (at ? Drum(*at) : side) * half;
    DrawMark(draw, mark, {x, line});
    if (at && std::abs(*at) < nearest_at) {
      nearest = &mark;
      nearest_x = x;
      nearest_at = std::abs(*at);
    }
  }
  if (nearest != nullptr) {
    const std::string distance = absl::Substitute(
        Tr("$0 m"), static_cast<int>(std::lround(nearest->distance)));
    const ImVec2 extent = looks::Extent(bold, Ui(15.0f), distance);
    looks::WriteCut(draw, bold, Ui(15.0f),
                    {nearest_x - extent.x / 2.0f, max.y + Ui(1.0f)},
                    looks::kBone, looks::kInk, Ui(3.0f), distance);
  }
  looks::Wedge(draw, {middle, min.y - Ui(7.0f)}, {middle, min.y + Ui(6.0f)},
               Ui(6.0f), looks::kVermilion);
}

}  // namespace nanommo
