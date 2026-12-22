#include "client/ui/player_frame.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/render/picking.h"
#include "client/ui/boss_bar.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/press.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points at a scale of one.
constexpr float kPortrait = 40.0f;
constexpr float kPlateWidth = 300.0f;
constexpr float kPlateHeight = 66.0f;

// In meters, the height the portrait's camera is set for.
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

void DrawRing(ImDrawList* draw, ImVec2 centre, float radius) {
  draw->AddCircleFilled({centre.x + Ui(2.0f), centre.y + Ui(3.0f)},
                        radius + Ui(4.0f), Faded(IM_COL32_BLACK, 0.45f));
  draw->AddCircle(centre, radius + Ui(2.0f), colors::kBrass, 0, Ui(4.5f));
  draw->AddCircle(centre, radius + Ui(4.3f), colors::kNight, 0, Ui(1.4f));
  draw->AddCircle(centre, radius, Faded(colors::kGoldLight, 0.35f), 0,
                  Ui(1.0f));
}

void BeginFrame(const char* name, ImVec2 min, ImVec2 max) {
  ImGui::SetNextWindowPos(min);
  ImGui::SetNextWindowSize({max.x - min.x, max.y - min.y});
  ImGui::Begin(name, nullptr, kFrame);
}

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

void DrawPortrait(ImDrawList* draw, const Offscreen& portrait, bool rendered,
                  ImVec2 centre, float radius, ImU32 under) {
  draw->AddCircleFilled(centre, radius, under);
  if (rendered) {
    draw->AddImageRounded(static_cast<ImTextureID>(portrait.texture().id),
                          {centre.x - radius, centre.y - radius},
                          {centre.x + radius, centre.y + radius}, {0.0f, 1.0f},
                          {1.0f, 0.0f}, IM_COL32_WHITE, radius);
  }
  DrawRing(draw, centre, radius);
}

std::string About(const Figure& you) {
  return you.guild.empty()
             ? absl::Substitute(Tr("$0, level $1"), you.name, you.level)
             : absl::Substitute(Tr("$0 of $1, level $2"), you.name, you.guild,
                                you.level);
}

void ExperienceTip(const protocol::World& world) {
  if (ImGui::IsItemHovered()) {
    ImGui::SetTooltip(
        "%s", absl::Substitute(Tr("Experience: $0 / $1"), world.experience(),
                               world.next_level())
                  .c_str());
  }
}

looks::HealthFace HealthOf(const Figure& you, const protocol::World& world) {
  return {.health = static_cast<int>(you.health),
          .most = static_cast<int>(you.max_health),
          .level = static_cast<int>(you.level),
          .experience = Share(static_cast<int>(world.experience()),
                              static_cast<int>(world.next_level()))};
}

// Its health on a line over the skills, and its experience along the screen's
// foot.
bool DrawModernBeside(const Figure& you, const protocol::World& world,
                      const Box& health, ImVec2 number) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float thin = std::max(1.0f, std::round(Ui(2.0f)));
  const Box experience{{0.0f, screen.y - thin}, {screen.x, screen.y}};
  BeginFrame("Your health", {number.x, health.min.y},
             {health.max.x, health.max.y + Ui(4.0f)});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  looks::DrawHealth(draw, health, experience, number, HealthOf(you, world));
  draw->PopClipRect();
  const bool hovered = ImGui::IsWindowHovered();
  if (hovered) {
    ImGui::SetTooltip("%s", About(you).c_str());
  }
  const bool clicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  ImGui::End();
  BeginFrame("You", {0.0f, screen.y - Ui(6.0f)}, screen);
  ImGui::SetCursorScreenPos({0.0f, screen.y - Ui(6.0f)});
  ImGui::InvisibleButton("##experience", {screen.x, Ui(6.0f)});
  ExperienceTip(world);
  ImGui::End();
  return clicked;
}

// Its health over the skills with its number large, and its experience under
// them.
bool DrawCutBeside(const Figure& you, const protocol::World& world,
                   const Box& hotbar) {
  const float padding = Ui(kHotbarPadding);
  const float left = hotbar.min.x + padding;
  const float right = hotbar.max.x - padding;
  const float bottom = hotbar.max.y - padding;
  const float row = left + Ui(looks::kFirstSlot) + Ui(looks::kFirstGap);
  const bool two_rows = hotbar.max.y - hotbar.min.y - 2.0f * padding >
                        Ui(looks::kFirstSlot + 1.0f);
  const float slots =
      two_rows ? hotbar.min.y + padding : bottom - Ui(looks::kSkillSlot);
  if (looks::Modern()) {
    return DrawModernBeside(
        you, world, {{row, slots - Ui(62.0f)}, {right, slots - Ui(14.0f)}},
        {left, bottom - Ui(looks::kFirstSlot + 6.0f)});
  }
  const Box health{{row, slots - Ui(46.0f)}, {right, slots - Ui(16.0f)}};
  const Box experience{{row, bottom + Ui(9.0f)}, {right, bottom + Ui(18.0f)}};
  const float over = two_rows ? health.max.y + Ui(8.0f)
                              : bottom - Ui(looks::kFirstSlot + 5.0f);
  BeginFrame("Your health", {left - Ui(8.0f), health.min.y - Ui(14.0f)},
             {right + Ui(6.0f), over});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  looks::DrawHealth(draw, health, experience,
                    {row - Ui(10.0f), over + Ui(3.0f)}, HealthOf(you, world));
  draw->PopClipRect();
  const bool hovered = ImGui::IsWindowHovered();
  if (hovered) {
    ImGui::SetTooltip("%s", About(you).c_str());
  }
  bool clicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  ImGui::End();
  BeginFrame("You", {left - Ui(8.0f), bottom + Ui(1.0f)},
             {right, bottom + Ui(26.0f)});
  draw = ImGui::GetWindowDrawList();
  looks::Ribbon(draw, GetFonts().bold, Ui(16.0f), {left, bottom + Ui(3.0f)},
                absl::Substitute(Tr("Level $0"), you.level), 92);
  ImGui::SetCursorScreenPos({row, bottom + Ui(4.0f)});
  ImGui::InvisibleButton("##experience", {right - row, Ui(20.0f)});
  ExperienceTip(world);
  clicked = clicked || (ImGui::IsWindowHovered() &&
                        ImGui::IsMouseClicked(ImGuiMouseButton_Left));
  ImGui::End();
  return clicked;
}

bool DrawCutCorner(const Figure& you, const protocol::World& world,
                   Vector2 corner, float wide) {
  const ImVec2 size = Ui(looks::kHealthOnTouch);
  const ImVec2 max{corner.x + std::min(size.x, wide), corner.y + size.y};
  const float left = corner.x + Ui(74.0f);
  const bool modern = looks::Modern();
  const Box health{{modern ? corner.x : left, corner.y + Ui(9.0f)},
                   {max.x, corner.y + Ui(modern ? 54.0f : 37.0f)}};
  const Box experience =
      modern ? Box()
             : Box{{left, corner.y + Ui(45.0f)}, {max.x, corner.y + Ui(54.0f)}};
  BeginFrame("You", {corner.x, corner.y}, max);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  looks::DrawHealth(draw, health, experience,
                    modern ? ImVec2{health.min.x, health.max.y - Ui(19.0f)}
                           : ImVec2{left - Ui(8.0f), corner.y + Ui(56.0f)},
                    HealthOf(you, world));
  draw->PopClipRect();
  const bool clicked =
      ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  ImGui::End();
  return clicked;
}

}  // namespace

Camera3D PortraitCamera(const Figure& figure) {
  const float tall =
      figure.monster && figure.height > 0.0f ? figure.height : kTall;
  const float k = tall / kTall;
  const float back =
      figure.monster ? std::max(1.8f * k, 1.0f + 0.6f * k) : 1.4f;
  return {.position = {0.35f * k, 1.74f * k, back},
          .target = {0.0f, (figure.monster ? 1.5f : 1.62f) * k, 0.0f},
          .up = {0.0f, 1.0f, 0.0f},
          .fovy = 30.0f,
          .projection = CAMERA_PERSPECTIVE};
}

void PlayerFrame::Render(const Renderer& renderer) {
  if (looks::Modern()) {
    return;
  }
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
  if (looks::Modern()) {
    return;
  }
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
  if (looks::Drawn()) {
    return DrawCutBeside(*you, world, hotbar);
  }
  const float radius = Ui(33.0f);
  const float padding = Ui(kHotbarPadding);
  const ImVec2 centre{hotbar.min.x + padding - Ui(14.0f) - radius,
                      hotbar.max.y - padding - Ui(kHotbarSlot) / 2.0f};
  BeginFrame("You",
             {centre.x - radius - Ui(8.0f), centre.y - radius - Ui(8.0f)},
             {centre.x + radius + Ui(8.0f), centre.y + radius + Ui(10.0f)});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawPortrait(draw, portrait_, rendered_, centre, radius, colors::kCoal);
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
    ImGui::SetTooltip("%s", About(*you).c_str());
  }
  const bool clicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  FadeWhenLeftAlone();
  ImGui::End();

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
  ExperienceTip(world);
  FadeWhenLeftAlone();
  ImGui::End();
  return clicked;
}

bool PlayerFrame::Draw(const std::vector<Figure>& figures,
                       const protocol::World& world, const Box& place) const {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || you->level == 0) {
    return false;
  }
  if (looks::Drawn()) {
    return DrawCutCorner(*you, world, place.min, place.max.x - place.min.x);
  }
  const Vector2 corner = place.min;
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

  const float left = centre.x + radius + Ui(12.0f);
  const float right = plate_max.x - Ui(16.0f);
  DrawGradientText(draw, GetFonts().title, Ui(16.0f),
                   {left, plate_min.y + Ui(7.0f)}, colors::kGoldLight,
                   colors::kGold, you->name.c_str());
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
  ExperienceTip(world);
  const bool clicked =
      ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  FadeWhenLeftAlone();
  ImGui::End();
  return clicked;
}

bool TargetFrame::Draw(const std::vector<Figure>& figures, uint32_t target,
                       uint32_t target_player, const Box& place,
                       const MonsterTable& monsters,
                       const std::map<uint32_t, Telegraph>& telegraphs) const {
  const auto picked = std::ranges::find_if(figures, [&](const Figure& f) {
    return Picked(f, target, target_player);
  });
  if (picked == figures.end() || picked->name.empty()) {
    return false;
  }
  const bool rendered = rendered_ == picked->id && monster_ == picked->monster;
  if (looks::Drawn()) {
    looks::TargetFace face{.name = picked->name,
                           .level = static_cast<int>(picked->level),
                           .health = static_cast<int>(picked->health),
                           .most = static_cast<int>(picked->max_health),
                           .phase = static_cast<int>(picked->phase)};
    if (rendered && looks::Woodcut()) {
      face.portrait = looks::Printed(portrait_.texture(), {.around = 0.045f},
                                     looks::kFacePrint);
    }
    if (picked->monster && picked->phase != 0) {
      face.phases = PhasesOf(monsters, picked->kind);
    }
    if (const auto cast = telegraphs.find(picked->id);
        picked->monster && cast != telegraphs.end()) {
      face.cast = NameOf(picked->kind, cast->second.skill);
      face.wound = cast->second.Filled();
    }
    const ImVec2 min{place.min.x, place.min.y};
    const ImVec2 max{place.max.x, place.max.y};
    BeginFrame("Target", min, max);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->PushClipRectFullScreen();
    looks::DrawTarget(draw, min, max, face);
    draw->PopClipRect();
    ImGui::SetCursorScreenPos(min);
    const bool clicked =
        ImGui::InvisibleButton("##frame", {max.x - min.x, max.y - min.y});
    ImGui::End();
    return clicked;
  }
  const Vector2 corner = place.min;
  const float radius = Ui(26.0f);
  const float middle = corner.y + Ui(4.0f) + Ui(kPlateHeight) / 2.0f - Ui(6.0f);
  const ImVec2 centre{corner.x + Ui(6.0f) + radius, middle};
  const ImVec2 plate_min{centre.x, middle - Ui(kPlateHeight) / 2.0f + Ui(6.0f)};
  const ImVec2 plate_max{centre.x + Ui(250.0f),
                         middle + Ui(kPlateHeight) / 2.0f - Ui(6.0f)};
  BeginFrame("Target", {centre.x - radius - Ui(6.0f), plate_min.y - Ui(4.0f)},
             {plate_max.x, plate_max.y + Ui(6.0f)});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawPanel(draw, plate_min, plate_max, 0.92f);
  DrawPortrait(draw, portrait_, rendered, centre, radius, colors::kWine);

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
  ImGui::SetCursorScreenPos(ImGui::GetWindowPos());
  const bool clicked =
      ImGui::InvisibleButton("##frame", ImGui::GetWindowSize());
  FadeWhenLeftAlone();
  ImGui::End();
  return clicked;
}

}  // namespace nanommo
