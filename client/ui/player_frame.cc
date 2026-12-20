#include "client/ui/player_frame.h"

#include <imgui.h>
#include <raylib.h>

#include <algorithm>
#include <cfloat>
#include <string>
#include <vector>

#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/render/picking.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// The portrait's radius, and the plate beside it, in points at a scale of
// one.
constexpr float kPortrait = 40.0f;
constexpr float kPlateWidth = 300.0f;
constexpr float kPlateHeight = 66.0f;

// A player's height, which the portrait's camera is set for, and the hotbar's
// room round its slots, as hotbar.cc has it, in points.
constexpr float kTall = 1.8f;
constexpr float kHotbarPadding = 12.0f;
constexpr float kHotbarSlot = 54.0f;

constexpr ImGuiWindowFlags kFrame =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
    ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

float Share(int value, int most) {
  return most > 0 ? std::clamp(static_cast<float>(value) / most, 0.0f, 1.0f)
                  : 0.0f;
}

// A ring of brass round a circle, with a shadow under it.
void DrawRing(ImDrawList* draw, ImVec2 centre, float radius) {
  draw->AddCircleFilled({centre.x + Ui(2.0f), centre.y + Ui(3.0f)},
                        radius + Ui(4.0f), Faded(IM_COL32_BLACK, 0.45f));
  draw->AddCircle(centre, radius + Ui(2.0f), colors::kBrass, 0, Ui(4.5f));
  draw->AddCircle(centre, radius + Ui(4.3f), colors::kNight, 0, Ui(1.4f));
  draw->AddCircle(centre, radius, Faded(colors::kGoldLight, 0.35f), 0,
                  Ui(1.0f));
}

// The plate beside a portrait, from its middle out to the right, with a window
// over it for the mouse.
void BeginFrame(const char* name, ImVec2 min, ImVec2 max) {
  ImGui::SetNextWindowPos(min);
  ImGui::SetNextWindowSize({max.x - min.x, max.y - min.y});
  ImGui::Begin(name, nullptr, kFrame);
}

// The figure standing still at the middle, facing along z, as a portrait has
// it.
Figure Still(const Figure& figure) {
  Figure still = figure;
  still.position = {};
  still.yaw = 0.0f;
  still.from = protocol::MOTION_IDLE;
  still.to = protocol::MOTION_IDLE;
  still.to_time = static_cast<float>(GetTime());
  still.blend = 1.0f;
  return still;
}

// The portrait in its ring.
void DrawPortrait(ImDrawList* draw, const Offscreen& portrait, bool rendered,
                  ImVec2 centre, float radius, ImU32 under) {
  draw->AddCircleFilled(centre, radius, under);
  if (rendered) {
    // OpenGL keeps the rows bottom up, so the UVs turn the picture over.
    draw->AddImageRounded(static_cast<ImTextureID>(portrait.texture().id),
                          {centre.x - radius, centre.y - radius},
                          {centre.x + radius, centre.y + radius}, {0.0f, 1.0f},
                          {1.0f, 0.0f}, IM_COL32_WHITE, radius);
  }
  DrawRing(draw, centre, radius);
}

}  // namespace

Camera3D PortraitCamera(const Figure& figure) {
  const float tall =
      figure.monster && figure.height > 0.0f ? figure.height : kTall;
  const float k = tall / kTall;
  // A monster further off, as some are long, or wide, or hold their heads
  // out in front.
  const float back =
      figure.monster ? std::max(1.8f * k, 1.0f + 0.6f * k) : 1.4f;
  return {.position = {0.35f * k, 1.74f * k, back},
          .target = {0.0f, (figure.monster ? 1.5f : 1.62f) * k, 0.0f},
          .up = {0.0f, 1.0f, 0.0f},
          .fovy = 30.0f,
          .projection = CAMERA_PERSPECTIVE};
}

void PlayerFrame::Render(const Renderer& renderer) {
  const std::vector<Figure>& figures = renderer.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end()) {
    return;
  }
  portrait_.RenderPreview(renderer, Still(*you), PortraitCamera(*you));
  rendered_ = true;
}

void TargetFrame::Render(const Renderer& renderer, uint32_t target,
                         uint32_t target_player) {
  const std::vector<Figure>& figures = renderer.figures();
  const auto picked = std::ranges::find_if(figures, [&](const Figure& f) {
    return Picked(f, target, target_player);
  });
  if (picked == figures.end()) {
    rendered_ = 0;
    return;
  }
  portrait_.RenderPreview(renderer, Still(*picked), PortraitCamera(*picked));
  rendered_ = picked->id;
  monster_ = picked->monster;
}

bool PlayerFrame::DrawBeside(const std::vector<Figure>& figures,
                             const protocol::World& world,
                             const Box& hotbar) const {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || you->level == 0 || hotbar.max.x <= hotbar.min.x) {
    return false;
  }
  // Left of the slots, level with the bottom row, a little bigger than one.
  const float radius = Ui(33.0f);
  const float padding = Ui(kHotbarPadding);
  const ImVec2 centre{hotbar.min.x + padding - Ui(14.0f) - radius,
                      hotbar.max.y - padding - Ui(kHotbarSlot) / 2.0f};
  BeginFrame("You",
             {centre.x - radius - Ui(8.0f), centre.y - radius - Ui(8.0f)},
             {centre.x + radius + Ui(8.0f), centre.y + radius + Ui(10.0f)});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawPortrait(draw, portrait_, rendered_, centre, radius, colors::kCoal);
  // The level in a disc on the ring, bottom right.
  const std::string level = std::to_string(you->level);
  const ImVec2 badge{centre.x + radius * 0.74f, centre.y + radius * 0.74f};
  ImFont* bold = GetFonts().bold;
  const float size = Ui(13.0f);
  const ImVec2 extent = bold->CalcTextSizeA(size, FLT_MAX, 0.0f, level.c_str());
  const float badge_radius = std::max(Ui(10.0f), extent.x / 2.0f + Ui(4.0f));
  draw->AddCircleFilled(badge, badge_radius, colors::kNight);
  draw->AddCircle(badge, badge_radius, colors::kBrass, 0, Ui(2.0f));
  draw->AddText(bold, size,
                {badge.x - extent.x / 2.0f, badge.y - extent.y / 2.0f},
                colors::kGoldLight, level.c_str());
  const bool hovered = ImGui::IsWindowHovered();
  if (hovered) {
    const std::string about =
        you->guild.empty()
            ? absl::Substitute(Tr("$0, level $1"), you->name, you->level)
            : absl::Substitute(Tr("$0 of $1, level $2"), you->name, you->guild,
                               you->level);
    ImGui::SetTooltip("%s", about.c_str());
  }
  const bool clicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  FadeWhenLeftAlone();
  ImGui::End();

  // Health, and under it experience, over the slots, as wide as they are.
  const float left = hotbar.min.x + padding;
  const float right = hotbar.max.x - padding;
  const float bottom = hotbar.min.y + padding - Ui(5.0f);
  const ImVec2 experience_min{left, bottom - Ui(6.0f)};
  const ImVec2 experience_max{right, bottom};
  const ImVec2 health_min{left, experience_min.y - Ui(4.0f) - Ui(16.0f)};
  const ImVec2 health_max{right, experience_min.y - Ui(4.0f)};
  BeginFrame("Your health", {left, health_min.y}, {right, bottom});
  draw = ImGui::GetWindowDrawList();
  const std::string health = absl::StrCat(you->health, " / ", you->max_health);
  DrawBar(draw, health_min, health_max, Share(you->health, you->max_health),
          colors::kHealth, colors::kHealthDark, health.c_str());
  DrawBar(draw, experience_min, experience_max,
          Share(static_cast<int>(world.experience()),
                static_cast<int>(world.next_level())),
          colors::kGold, colors::kGoldDark, nullptr);
  ImGui::SetCursorScreenPos(experience_min);
  ImGui::InvisibleButton("##experience", {experience_max.x - experience_min.x,
                                          experience_max.y - experience_min.y});
  if (ImGui::IsItemHovered()) {
    ImGui::SetTooltip(
        "%s", absl::Substitute(Tr("Experience: $0 / $1"), world.experience(),
                               world.next_level())
                  .c_str());
  }
  FadeWhenLeftAlone();
  ImGui::End();
  return clicked;
}

bool PlayerFrame::Draw(const std::vector<Figure>& figures,
                       const protocol::World& world, Vector2 corner) const {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  // Our level comes with our name, once a second, so the frame waits for it.
  if (you == figures.end() || you->level == 0) {
    return false;
  }
  const float radius = Ui(kPortrait);
  const ImVec2 centre{corner.x + radius + Ui(4.0f),
                      corner.y + radius + Ui(4.0f)};
  const ImVec2 plate_min{centre.x, centre.y - Ui(kPlateHeight) / 2.0f};
  const ImVec2 plate_max{centre.x + Ui(kPlateWidth),
                         centre.y + Ui(kPlateHeight) / 2.0f};
  BeginFrame("You", {corner.x, corner.y},
             {plate_max.x, centre.y + radius + Ui(8.0f)});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawPanel(draw, plate_min, plate_max, 0.92f);

  DrawPortrait(draw, portrait_, rendered_, centre, radius, colors::kCoal);

  // The name, and the bars beside the portrait.
  const float left = centre.x + radius + Ui(12.0f);
  const float right = plate_max.x - Ui(16.0f);
  DrawGradientText(draw, GetFonts().title, Ui(16.0f),
                   {left, plate_min.y + Ui(7.0f)}, colors::kGoldLight,
                   colors::kGold, you->name.c_str());
  // Your guild, across from your name, as the target's level is.
  if (!you->guild.empty()) {
    ImFont* bold = GetFonts().bold;
    const ImVec2 extent =
        bold->CalcTextSizeA(Ui(13.0f), FLT_MAX, 0.0f, you->guild.c_str());
    DrawShadowedText(draw, bold, Ui(13.0f),
                     {right - extent.x, plate_min.y + Ui(9.0f)}, colors::kMuted,
                     you->guild.c_str());
  }
  const std::string health = absl::StrCat(you->health, " / ", you->max_health);
  const ImVec2 health_min{left, plate_min.y + Ui(30.0f)};
  const ImVec2 health_max{right, health_min.y + Ui(16.0f)};
  DrawBar(draw, health_min, health_max, Share(you->health, you->max_health),
          colors::kHealth, colors::kHealthDark, health.c_str());
  const ImVec2 experience_min{left, health_max.y + Ui(5.0f)};
  const ImVec2 experience_max{right, experience_min.y + Ui(7.0f)};
  DrawBar(draw, experience_min, experience_max,
          Share(static_cast<int>(world.experience()),
                static_cast<int>(world.next_level())),
          colors::kGold, colors::kGoldDark, nullptr);
  ImGui::SetCursorScreenPos(experience_min);
  ImGui::InvisibleButton("##experience", {experience_max.x - experience_min.x,
                                          experience_max.y - experience_min.y});
  if (ImGui::IsItemHovered()) {
    ImGui::SetTooltip(
        "%s", absl::Substitute(Tr("Experience: $0 / $1"), world.experience(),
                               world.next_level())
                  .c_str());
  }
  const bool clicked =
      ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  FadeWhenLeftAlone();
  ImGui::End();
  return clicked;
}

bool TargetFrame::Draw(const std::vector<Figure>& figures, uint32_t target,
                       uint32_t target_player, Vector2 corner) const {
  const auto picked = std::ranges::find_if(figures, [&](const Figure& f) {
    return Picked(f, target, target_player);
  });
  if (picked == figures.end() || picked->name.empty()) {
    return false;
  }
  const float radius = Ui(26.0f);
  // The plate starts at the ring's centre. The box keeps 6 points on the left
  // for the ring's rim, and 4 over the plate.
  const float middle = corner.y + Ui(4.0f) + Ui(kPlateHeight) / 2.0f - Ui(6.0f);
  const ImVec2 centre{corner.x + Ui(6.0f) + radius, middle};
  const ImVec2 plate_min{centre.x, middle - Ui(kPlateHeight) / 2.0f + Ui(6.0f)};
  const ImVec2 plate_max{centre.x + Ui(250.0f),
                         middle + Ui(kPlateHeight) / 2.0f - Ui(6.0f)};
  BeginFrame("Target", {centre.x - radius - Ui(6.0f), plate_min.y - Ui(4.0f)},
             {plate_max.x, plate_max.y + Ui(6.0f)});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawPanel(draw, plate_min, plate_max, 0.92f);
  // Its face, once the portrait has it, as yours is.
  DrawPortrait(draw, portrait_,
               rendered_ == picked->id && monster_ == picked->monster, centre,
               radius, colors::kWine);

  const float inner = centre.x + radius + Ui(10.0f);
  const float right = plate_max.x - Ui(16.0f);
  DrawGradientText(
      draw, GetFonts().title, Ui(15.0f), {inner, plate_min.y + Ui(6.0f)},
      IM_COL32(255, 170, 150, 255), colors::kEmber, picked->name.c_str());
  const std::string level = absl::Substitute(Tr("Level $0"), picked->level);
  ImFont* bold = GetFonts().bold;
  const ImVec2 level_extent =
      bold->CalcTextSizeA(Ui(13.0f), FLT_MAX, 0.0f, level.c_str());
  DrawShadowedText(draw, bold, Ui(13.0f),
                   {right - level_extent.x, plate_min.y + Ui(8.0f)},
                   colors::kMuted, level.c_str());
  const std::string health =
      absl::StrCat(picked->health, " / ", picked->max_health);
  DrawBar(draw, {inner, plate_min.y + Ui(28.0f)},
          {right, plate_min.y + Ui(42.0f)},
          Share(picked->health, picked->max_health), colors::kHealth,
          colors::kHealthDark, health.c_str());
  // The whole frame is a button.
  ImGui::SetCursorScreenPos(ImGui::GetWindowPos());
  const bool clicked =
      ImGui::InvisibleButton("##frame", ImGui::GetWindowSize());
  FadeWhenLeftAlone();
  ImGui::End();
  return clicked;
}

}  // namespace nanommo
