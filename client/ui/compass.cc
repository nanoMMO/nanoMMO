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
#include "client/ui/looks/hand.h"
#include "client/ui/looks/look.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// In radians, half the world.
constexpr float kSpan = kPi;

// A mark nearer the middle than this share of each half shows its distance.
constexpr float kNear = 0.12f;

constexpr std::array<const char*, 8> kPoints = {
    N_("compass", "N"),  N_("compass", "NE"), N_("compass", "E"),
    N_("compass", "SE"), N_("compass", "S"),  N_("compass", "SW"),
    N_("compass", "W"),  N_("compass", "NW")};

float EdgeFade(float at) {
  const float t = std::clamp((0.95f - std::abs(at)) / 0.4f, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float Drum(float at) { return std::sin(at * kPi / 2.0f); }

constexpr int kSlices = 24;

void DrawFaded(ImDrawList* draw, float left, float right, float top,
               float bottom, ImU32 color) {
  const float step = (right - left) / static_cast<float>(kSlices);
  for (int i = 0; i < kSlices; ++i) {
    const auto share = [&](int edge) {
      const float t = static_cast<float>(edge) / static_cast<float>(kSlices);
      return 0.5f - 0.5f * std::cos(t * 2.0f * kPi);
    };
    const float x = left + step * static_cast<float>(i);
    const ImU32 from = Faded(color, share(i));
    const ImU32 to = Faded(color, share(i + 1));
    draw->AddRectFilledMultiColor({x, top}, {x + step, bottom}, from, to, to,
                                  from);
  }
}

void DrawCentred(ImDrawList* draw, ImFont* font, float size, ImVec2 centre,
                 ImU32 color, const char* text) {
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
  const ImVec2 at{std::floor(centre.x - extent.x / 2.0f),
                  std::floor(centre.y - extent.y / 2.0f)};
  const float alpha =
      static_cast<float>((color >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f;
  const ImU32 shadow = Faded(IM_COL32_BLACK, 0.7f * alpha);
  const float off = std::max(1.0f, Ui(1.0f));
  for (const ImVec2 step : {ImVec2{off, off}, ImVec2{-off, off},
                            ImVec2{off, -off}, ImVec2{-off, -off}}) {
    draw->AddText(font, size, {at.x + step.x, at.y + step.y}, shadow, text);
  }
  DrawShadowedText(draw, font, size, at, color, text);
}

ImU32 SkyOf(int land) {
  const std::array<float, 3> sky = LookOf(land).atmosphere.sky;
  const auto byte = [](float value) {
    return static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255.0f);
  };
  return IM_COL32(byte(sky[0]), byte(sky[1]), byte(sky[2]), 255);
}

void DrawMark(ImDrawList* draw, const CompassMark& mark, ImVec2 at,
              float alpha) {
  const Fonts& fonts = GetFonts();
  switch (mark.kind) {
    case CompassMark::Kind::kTarget:
      DrawCentred(draw, fonts.text, Ui(16.0f), at, Faded(mark.color, alpha),
                  ICON_FA_SKULL);
      break;
    case CompassMark::Kind::kQuest:
    case CompassMark::Kind::kTurnIn:
      DrawCentred(draw, fonts.title, Ui(22.0f), at, Faded(mark.color, alpha),
                  mark.kind == CompassMark::Kind::kQuest ? "!" : "?");
      break;
    case CompassMark::Kind::kGate:
      draw->AddCircle(at, Ui(6.5f), Faded(IM_COL32_BLACK, 0.8f * alpha), 0,
                      Ui(4.5f));
      draw->AddCircle(at, Ui(6.5f), Faded(mark.color, alpha), 0, Ui(2.5f));
      break;
    case CompassMark::Kind::kPin:
      DrawCentred(draw, fonts.text, Ui(15.0f), at, Faded(mark.color, alpha),
                  ICON_FA_MAP_PIN);
      break;
    case CompassMark::Kind::kDestination:
      DrawCentred(draw, fonts.text, Ui(15.0f), at, Faded(mark.color, alpha),
                  ICON_FA_LOCATION_DOT);
      break;
    case CompassMark::Kind::kStandard:
      DrawDiamond(draw, at, Ui(6.5f), Faded(mark.color, alpha),
                  Faded(colors::kShadow, alpha));
      break;
  }
}

void DrawCutMark(ImDrawList* draw, const CompassMark& mark, ImVec2 at) {
  const auto carved = [&](std::string_view icon, float size) {
    looks::CarvedOver(
        draw, icon, at, Ui(size),
        {.body = looks::kBone, .other = looks::kRed, .cut = looks::kInk},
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

// A strip of ink with the points of the compass cut into its foot.
void DrawCut(float heading, const std::vector<CompassMark>& marks,
             const Box& place) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const ImVec2 min{place.min.x, place.min.y};
  const ImVec2 max{place.max.x, place.max.y};
  const float middle = (min.x + max.x) / 2.0f;
  const float half = (max.x - min.x) / 2.0f - Ui(14.0f);
  const float line = (min.y + max.y) / 2.0f;
  looks::Block(draw, min, max, 280);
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
      looks::WriteMiddle(draw, bold, Ui(cardinal ? 19.0f : 15.0f), {x, line},
                         cardinal ? looks::kBone : looks::kWaiting,
                         Tr("compass", kPoints[degrees / 45]));
    } else {
      const float wide = Ui(1.2f);
      draw->AddRectFilled({x - wide, max.y - Ui(9.0f)},
                          {x + wide, max.y - Ui(3.0f)}, looks::kWaiting);
    }
  }
  const CompassMark* nearest = nullptr;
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
    DrawCutMark(draw, mark, {x, line});
    if (at && std::abs(*at) < nearest_at) {
      nearest = &mark;
      nearest_at = std::abs(*at);
    }
  }
  if (nearest != nullptr) {
    const std::string distance = absl::Substitute(
        Tr("$0 m"), static_cast<int>(std::lround(nearest->distance)));
    const ImVec2 extent = looks::Extent(bold, Ui(15.0f), distance);
    looks::WriteCut(
        draw, bold, Ui(15.0f),
        {middle + Drum(*CompassAt(heading, nearest->bearing, kSpan)) * half -
             extent.x / 2.0f,
         max.y + Ui(1.0f)},
        looks::kBone, looks::kInk, Ui(3.0f), distance);
  }
  looks::Wedge(draw, {middle, min.y - Ui(7.0f)}, {middle, min.y + Ui(6.0f)},
               Ui(6.0f), looks::kRed);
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
                                      int land, uint32_t target,
                                      std::optional<Vector3> destination,
                                      const std::vector<Banner>& standards,
                                      std::optional<Vector3> pin) {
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
    if (gate.land == land) {
      add(CompassMark::Kind::kGate, {gate.place.x, 0.0f, gate.place.z},
          SkyOf(gate.to));
    }
  }
  for (const Banner& standard : standards) {
    add(CompassMark::Kind::kStandard, {standard.x, 0.0f, standard.z},
        IM_COL32(standard.color.r, standard.color.g, standard.color.b, 255));
  }
  for (const Figure& figure : figures) {
    if (figure.npc && figure.mark == '!') {
      add(CompassMark::Kind::kQuest, figure.position, colors::kGold);
    } else if (figure.npc && figure.mark == '?') {
      add(CompassMark::Kind::kTurnIn, figure.position, colors::kGold);
    }
  }
  if (destination) {
    add(CompassMark::Kind::kDestination, *destination, colors::kGoldLight);
  }
  if (pin) {
    add(CompassMark::Kind::kPin, *pin, colors::kPin);
  }
  for (const Figure& figure : figures) {
    if (figure.monster && figure.id == target && target != 0 &&
        figure.to != protocol::MOTION_DEAD) {
      add(CompassMark::Kind::kTarget, figure.position, colors::kEmber);
    }
  }
  return marks;
}

void DrawCompass(float heading, const std::vector<CompassMark>& marks,
                 const Box& place) {
  if (looks::Woodcut()) {
    return DrawCut(heading, marks, place);
  }
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Fonts& fonts = GetFonts();
  const float width = place.max.x - place.min.x;
  const float height = place.max.y - place.min.y;
  const ImVec2 min{place.min.x, place.min.y};
  const ImVec2 max{min.x + width, min.y + height};
  const float middle = (min.x + max.x) / 2.0f;
  const float half = width / 2.0f;

  const bool hovered = ImGui::IsMouseHoveringRect(min, max, false);
  const float dark = hovered ? 0.8f : 0.6f;
  const float rim = height * 0.25f;
  DrawFaded(draw, min.x, max.x, min.y + rim, max.y - rim,
            Faded(colors::kNight, dark));
  const int first = draw->VtxBuffer.Size;
  DrawFaded(draw, min.x, max.x, min.y, min.y + rim,
            Faded(colors::kNight, dark));
  for (int i = first; i < draw->VtxBuffer.Size; ++i) {
    ImDrawVert& vertex = draw->VtxBuffer[i];
    if (vertex.pos.y <= min.y + 0.5f) {
      vertex.col &= ~IM_COL32_A_MASK;
    }
  }
  const int lower = draw->VtxBuffer.Size;
  DrawFaded(draw, min.x, max.x, max.y - rim, max.y,
            Faded(colors::kNight, dark));
  for (int i = lower; i < draw->VtxBuffer.Size; ++i) {
    ImDrawVert& vertex = draw->VtxBuffer[i];
    if (vertex.pos.y >= max.y - 0.5f) {
      vertex.col &= ~IM_COL32_A_MASK;
    }
  }
  const float thin = std::max(1.0f, Ui(1.0f));
  DrawFaded(draw, min.x + half * 0.35f, max.x - half * 0.35f,
            max.y - Ui(1.0f) - thin, max.y - Ui(1.0f),
            Faded(colors::kGoldDark, 0.5f));

  for (int degrees = 0; degrees < 360; degrees += 5) {
    const std::optional<float> at =
        CompassAt(heading, static_cast<float>(degrees) * kPi / 180.0f, kSpan);
    if (!at) {
      continue;
    }
    const float x = middle + Drum(*at) * half;
    const float alpha = EdgeFade(*at);
    if (alpha <= 0.0f) {
      continue;
    }
    if (degrees % 45 == 0) {
      const bool cardinal = degrees % 90 == 0;
      const ImU32 color =
          degrees == 0 ? colors::kEmber
                       : (cardinal ? colors::kGoldLight : colors::kMuted);
      const float size = (cardinal ? Ui(21.0f) : Ui(15.0f)) *
                         (0.85f + 0.15f * std::cos(*at * kPi / 2.0f));
      DrawCentred(draw, fonts.title, size, {x, (min.y + max.y) / 2.0f},
                  Faded(color, alpha), Tr("compass", kPoints[degrees / 45]));
    } else {
      const bool major = degrees % 15 == 0;
      const float tall = major ? Ui(7.0f) : Ui(3.5f);
      const ImU32 color = major ? colors::kGoldDark : colors::kFaint;
      const float bottom = max.y - Ui(4.0f);
      draw->AddLine({x, bottom - tall}, {x, bottom},
                    Faded(color, alpha * (major ? 0.9f : 0.6f)),
                    std::max(1.0f, Ui(1.0f)));
    }
  }

  const CompassMark* nearest = nullptr;
  float nearest_at = kNear;
  for (const CompassMark& mark : marks) {
    if (const std::optional<float> at = CompassAt(heading, mark.bearing, kSpan);
        at && std::abs(*at) < nearest_at) {
      nearest = &mark;
      nearest_at = std::abs(*at);
    }
  }
  for (const CompassMark& mark : marks) {
    const std::optional<float> at = CompassAt(heading, mark.bearing, kSpan);
    const bool kept = mark.kind == CompassMark::Kind::kTarget ||
                      mark.kind == CompassMark::Kind::kQuest ||
                      mark.kind == CompassMark::Kind::kTurnIn ||
                      mark.kind == CompassMark::Kind::kPin;
    if (!at && !kept) {
      continue;
    }
    const float side =
        at ? *at
           : (std::remainder(mark.bearing - heading, 2.0f * kPi) < 0.0f ? -1.0f
                                                                        : 1.0f);
    const float x =
        at ? middle + Drum(*at) * half : middle + side * (half - Ui(10.0f));
    const float alpha = at ? std::max(EdgeFade(*at), 0.0f) : 0.8f;
    if (alpha <= 0.0f) {
      continue;
    }
    DrawMark(draw, mark, {x, (min.y + max.y) / 2.0f}, alpha);
    if (!at) {
      const float tip = side < 0.0f ? min.x - Ui(2.0f) : max.x + Ui(2.0f);
      const float back = tip - side * Ui(7.0f);
      const float y = (min.y + max.y) / 2.0f;
      draw->AddTriangleFilled({tip, y}, {back, y - Ui(5.0f)},
                              {back, y + Ui(5.0f)}, Faded(mark.color, 0.8f));
    } else if (&mark == nearest) {
      const std::string distance = absl::Substitute(
          Tr("$0 m"), static_cast<int>(std::lround(mark.distance)));
      DrawCentred(draw, fonts.bold, Ui(13.0f), {x, max.y + Ui(9.0f)},
                  Faded(colors::kPaper, 0.9f), distance.c_str());
    }
  }

  const float line = std::max(1.0f, Ui(1.0f));
  const float centre = (min.y + max.y) / 2.0f;
  draw->AddRectFilledMultiColor(
      {middle - line / 2.0f, min.y + Ui(2.0f)}, {middle + line / 2.0f, centre},
      Faded(colors::kGold, 0.0f), Faded(colors::kGold, 0.0f),
      Faded(colors::kGold, 0.45f), Faded(colors::kGold, 0.45f));
  draw->AddRectFilledMultiColor(
      {middle - line / 2.0f, centre}, {middle + line / 2.0f, max.y - Ui(2.0f)},
      Faded(colors::kGold, 0.45f), Faded(colors::kGold, 0.45f),
      Faded(colors::kGold, 0.0f), Faded(colors::kGold, 0.0f));
  const float caret = Ui(5.0f);
  draw->PathLineTo({middle - caret, min.y - Ui(2.0f)});
  draw->PathLineTo({middle, min.y + caret * 0.6f});
  draw->PathLineTo({middle + caret, min.y - Ui(2.0f)});
  draw->PathStroke(colors::kGold, 0, std::max(1.0f, Ui(1.5f)));
}

}  // namespace nanommo
