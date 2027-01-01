#include "client/ui/looks/plates.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <imgui.h>
#include <raymath.h>
#include "absl/strings/str_cat.h"

#include "client/figures/emblems.h"
#include "client/i18n/names.h"
#include "client/render/picking.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/palette.h"
#include "client/ui/looks/sight.h"
#include "client/ui/theme.h"
#include "client/ui/ui_state.h"
#include "common/terrain/house_rooms.h"

namespace nanommo::looks {

namespace {

// Meters.
constexpr float kFarthest = 45.0f;
constexpr float kNear = 11.0f;
constexpr float kEnemyNear = 22.0f;
/// Enemies, and as many others.
constexpr std::size_t kNamed = 6;

bool Apart(const ImVec4& a, const ImVec4& b) {
  return a.z <= b.x || b.z <= a.x || a.w <= b.y || b.w <= a.y;
}

/// `guild` is the player's, which is on one side as a whole in a guild war,
/// with those in the party.
ImU32 NameInk(const Plate& plate, const Hostility& enemies,
              std::string_view guild) {
  switch (plate.kind) {
    case Plate::Kind::kYou:
      return kOchre;
    case Plate::Kind::kAlly:
      return !enemies.guild.empty() && plate.figure->guild == guild ? kOurSide
                                                                    : kOchre;
    case Plate::Kind::kGuildmate:
      return kOurSide;
    case Plate::Kind::kNpc:
      return kNpcName;
    case Plate::Kind::kMonster:
      return plate.figure->faction != 0 && Ours(*plate.figure, enemies.rival_of)
                 ? kBone
                 : kMonsterName;
    case Plate::Kind::kEnemy:
      return kTheirSide;
    case Plate::Kind::kPlayer:
      return kBone;
  }
  return kBone;
}

/// `guild` is the player's.
Plate::Kind KindOf(const Figure& figure, const Noticed& noticed,
                   const Hostility& enemies, std::string_view guild) {
  if (figure.you) {
    return Plate::Kind::kYou;
  }
  if (figure.npc || figure.peaceful) {
    return Plate::Kind::kNpc;
  }
  if (figure.monster) {
    return Plate::Kind::kMonster;
  }
  if (Enemy(figure, enemies)) {
    return Plate::Kind::kEnemy;
  }
  if (noticed.party != nullptr &&
      std::ranges::contains(noticed.party->members(), figure.id,
                            &protocol::PartyMember::id)) {
    return Plate::Kind::kAlly;
  }
  return !guild.empty() && figure.guild == guild ? Plate::Kind::kGuildmate
                                                 : Plate::Kind::kPlayer;
}

/// How soon it gets the room for its name.
int TurnOf(Plate::Kind kind) {
  switch (kind) {
    case Plate::Kind::kAlly:
      return 0;
    case Plate::Kind::kEnemy:
      return 1;
    default:
      return 2;
  }
}

/// How far off it has its name without being asked for. Meters.
float NamedWithin(Plate::Kind kind) {
  switch (kind) {
    case Plate::Kind::kAlly:
      return kFarthest;
    case Plate::Kind::kEnemy:
      return kEnemyNear;
    case Plate::Kind::kGuildmate:
    case Plate::Kind::kPlayer:
    case Plate::Kind::kNpc:
      return kNear;
    default:
      return 0.0f;
  }
}

}  // namespace

void DrawPennant(ImDrawList* draw, ImVec2 at, const factions::Faction& faction,
                 float scale) {
  const float tall = Ui(kPennantTall) * scale;
  const float half = kFlagHalf * tall;
  const float rim = std::max(1.0f, Ui(2.0f) * scale);
  const float top = at.y - tall;
  const auto edge = [&](float side) {
    const float notch = at.y - kFlagNotch * tall + rim;
    draw->AddQuadFilled(
        {at.x, top - rim}, {at.x + side * (half + rim), top - rim},
        {at.x + side * (half + rim), at.y + 1.4f * rim}, {at.x, notch}, kInk);
  };
  edge(-1.0f);
  edge(1.0f);
  const Color color = GetColor(faction.color());
  const Color ink = EmblemInk(color);
  const auto on = [&](Vector2 point) {
    return ImVec2{at.x + half * point.x, top + tall * point.y};
  };
  TraceFlag(faction.emblem(), 2, 1,
            [&](const std::array<Vector2, 4>& quad, Thread thread) {
              const Color& dye = thread == Thread::kCloth ? color : ink;
              draw->AddQuadFilled(on(quad[0]), on(quad[1]), on(quad[2]),
                                  on(quad[3]),
                                  IM_COL32(dye.r, dye.g, dye.b, 255));
            });
}

void DrawBlades(ImDrawList* draw, ImVec2 middle, float side, ImU32 color) {
  constexpr float kAcross = -std::numbers::pi_v<float> / 2.0f;
  const ImU32 cut =
      Faded(kInk, static_cast<float>(color >> IM_COL32_A_SHIFT) / 255.0f);
  for (const float turn : {0.0f, kAcross}) {
    CarvedOver(draw, "sword", middle, side,
               {.body = color, .other = color, .cut = cut}, Ui(2.6f), turn);
  }
}

void Settle(std::vector<Plate>& plates, const std::vector<ImVec4>& taken) {
  const auto rank = [](const Plate& plate) {
    return std::tuple(!plate.asked, TurnOf(plate.kind), plate.away);
  };
  std::ranges::sort(plates, {}, rank);
  std::vector<ImVec4> full = taken;
  std::size_t enemies = 0;
  std::size_t others = 0;
  for (Plate& plate : plates) {
    const bool counted = !plate.asked && plate.kind != Plate::Kind::kAlly;
    std::size_t& before = plate.kind == Plate::Kind::kEnemy ? enemies : others;
    if (plate.shown <= 0.0f ||
        (counted &&
         (plate.away >= NamedWithin(plate.kind) || before >= kNamed))) {
      continue;
    }
    const float room = Ui(6.0f);
    const ImVec4 box{plate.at.x - plate.extent.x / 2.0f - room,
                     plate.at.y - plate.extent.y - room,
                     plate.at.x + plate.extent.x / 2.0f + room,
                     plate.at.y + room};
    if (std::ranges::all_of(
            full, [&](const ImVec4& other) { return Apart(box, other); })) {
      plate.named = true;
      full.push_back(box);
      before += counted ? 1 : 0;
    }
  }
  std::ranges::sort(plates, std::ranges::greater{}, &Plate::away);
}

std::vector<ImVec4> TakenBy(const Layout& layout, bool party) {
  std::vector<ImVec4> taken;
  const auto take = [&](const Box& box) {
    if (box.max.x > box.min.x && box.max.y > box.min.y) {
      taken.push_back({box.min.x, box.min.y, box.max.x, box.max.y});
    }
  };
  take(layout.minimap);
  take(layout.target_frame);
  take(layout.board);
  take(layout.buttons);
  if (!layout.touch) {
    take(layout.chat);
    take(layout.events);
    take({{layout.minimap.min.x, layout.minimap.max.y},
          {layout.minimap.max.x, layout.minimap.max.y + Ui(190.0f)}});
    take({{layout.hotbar.x - Ui(372.0f), layout.hotbar.y - Ui(150.0f)},
          {layout.hotbar.x + Ui(372.0f), layout.hotbar.y + Ui(30.0f)}});
    if (party) {
      const Vector2 at = layout.player_frame.min;
      take({at, {at.x + Ui(240.0f), at.y + Ui(260.0f)}});
    }
    return taken;
  }
  take(layout.player_frame);
  if (party) {
    take({layout.party,
          {layout.party.x + 4.0f * Ui(kHood.x), layout.party.y + Ui(kHood.y)}});
  }
  take({layout.quests,
        {layout.quests.x + Ui(200.0f), layout.quests.y + Ui(56.0f)}});
  const auto disc = [&](const Circle& circle) {
    take({{circle.centre.x - circle.radius, circle.centre.y - circle.radius},
          {circle.centre.x + circle.radius, circle.centre.y + circle.radius}});
  };
  disc(layout.controls.attack);
  disc(layout.controls.page);
  for (const Circle& skill : layout.controls.skills) {
    disc(skill);
  }
  return taken;
}

void DrawPlates(const std::vector<Figure>& figures, const Camera3D& camera,
                const std::map<uint32_t, Telegraph>& telegraphs,
                const Hostility& enemies, const Noticed& noticed) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  ImFont* font = GetFonts().bold;
  const float size = std::round(Ui(18.0f));
  const float small = std::round(Ui(15.0f));
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const Vector3 from = you != figures.end() ? you->position : camera.target;
  const std::string_view guild =
      you != figures.end() ? std::string_view(you->guild) : std::string_view();
  std::optional<Sight> sight;
  if (noticed.land != nullptr) {
    sight.emplace(*noticed.land, camera.position, Parting(camera),
                  noticed.land->RoomWith(from.x, from.z, HouseRoom::kWall));
  }
  UiState& state = State();
  ++state.seen_frame;
  const float seconds = std::min(ImGui::GetIO().DeltaTime, 0.1f);
  const ImVec2 screen = ImGui::GetIO().DisplaySize;

  std::vector<Plate> plates;
  std::vector<std::string> levels;
  for (const Figure& figure : figures) {
    const bool anonymous = noticed.battle && !figure.monster && !figure.npc;
    if (!HasNameplate(figure) || (anonymous && !Enemy(figure, enemies))) {
      continue;
    }
    Plate plate{.kind = KindOf(figure, noticed, enemies, guild),
                .figure = &figure};
    plate.target = Picked(figure, noticed.target, noticed.target_player);
    const bool pointed = noticed.pointed && *noticed.pointed == Who(figure);
    if (figure.you && !noticed.settings.yours && !pointed) {
      continue;
    }
    plate.asked = !plate.target && ShowsName(figure, noticed);
    const Vector3 position = figure.position;
    if (Vector3DotProduct(Vector3Subtract(position, camera.position),
                          forward) <= 0.0f) {
      continue;
    }
    plate.away = std::hypot(position.x - from.x, position.z - from.z);
    if (plate.away > kFarthest) {
      continue;
    }
    const Vector3 over{position.x, position.y + Above(figure), position.z};
    const Vector2 at = GetWorldToScreen(over, camera);
    if (at.x < 0.0f || at.y < 0.0f || at.x > screen.x || at.y > screen.y) {
      continue;
    }
    plate.at = {at.x, at.y};
    if (sight && !plate.target && !pointed) {
      plate.shown = state.seen.Of(*sight, Who(figure),
                                  Vector3Subtract(over, {0.0f, 0.5f, 0.0f}),
                                  state.seen_frame, seconds);
    }
    if (!anonymous) {
      plate.extent = Extent(font, size, figure.name);
    }
    if (plate.kind == Plate::Kind::kMonster) {
      plate.extent.x += Extent(font, size, absl::StrCat(figure.level, "  ")).x;
    }
    plates.push_back(plate);
  }
  state.seen.Forget(state.seen_frame);
  Settle(plates, noticed.taken);

  for (const Plate& plate : plates) {
    const Figure& figure = *plate.figure;
    if (plate.shown <= 0.02f) {
      continue;
    }
    ImVec2 at = plate.at;
    // Has the crystal, and the target frame for the rest.
    if (plate.target) {
      continue;
    }
    const ImU32 ink = InSet(NameInk(plate, enemies, guild));
    const ImU32 block = Faded(kInk, plate.shown);
    const bool hurt = figure.health < figure.max_health;
    if (plate.kind == Plate::Kind::kMonster) {
      const auto cast = telegraphs.find(figure.id);
      if (cast != telegraphs.end()) {
        Meter(draw, {at.x - Ui(30.0f), at.y - Ui(8.0f)},
              {at.x + Ui(30.0f), at.y}, cast->second.Filled(), 712, kOchre);
        at.y -= Ui(10.0f);
      }
    }
    if ((plate.kind == Plate::Kind::kMonster ||
         plate.kind == Plate::Kind::kEnemy) &&
        (hurt || plate.named)) {
      BloodMeter(
          draw, {at.x - Ui(30.0f), at.y - Ui(9.0f)}, {at.x + Ui(30.0f), at.y},
          figure.max_health > 0 ? static_cast<float>(figure.health) /
                                      static_cast<float>(figure.max_health)
                                : 0.0f,
          710);
      at.y -= Ui(10.0f);
    }
    float top = at.y;
    if (plate.named && plate.extent.x > 0.0f) {
      const std::string level = plate.kind == Plate::Kind::kMonster
                                    ? absl::StrCat(figure.level, "  ")
                                    : "";
      const std::optional<Color> faction = FactionMark(figure);
      const float marked = faction ? size * 0.8f : 0.0f;
      const float wide = plate.extent.x + marked;
      const ImVec2 min{at.x - wide / 2.0f, at.y - plate.extent.y - Ui(1.0f)};
      if (faction) {
        DrawDiamond(draw, {min.x + size * 0.3f, min.y + plate.extent.y / 2.0f},
                    size * 0.32f,
                    IM_COL32(faction->r, faction->g, faction->b, 255), kInk);
      }
      WriteCut(draw, font, size, {min.x + marked, min.y},
               Faded(ink, plate.shown), block, Ui(2.6f),
               absl::StrCat(level, figure.name));
      top = min.y;
      const bool sided = plate.kind == Plate::Kind::kGuildmate ||
                         plate.kind == Plate::Kind::kEnemy;
      if (plate.asked && !sided && !figure.guild.empty()) {
        const ImVec2 guild = Extent(font, small, figure.guild);
        top -= guild.y - Ui(2.0f);
        WriteCut(draw, font, small, {at.x - guild.x / 2.0f, top},
                 Faded(kWaiting, plate.shown), block, Ui(2.2f), figure.guild);
      }
    }
    if (plate.kind == Plate::Kind::kEnemy &&
        figure.to != protocol::MOTION_DEAD) {
      const float ahead = Vector3DotProduct(
          Vector3Subtract(figure.position, camera.position), forward);
      const float side = Ui(34.0f) * std::clamp(14.0f / ahead, 0.55f, 1.0f);
      DrawBlades(draw, {at.x, top - side * 0.6f}, side,
                 Faded(InSet(kTheirSide), plate.shown));
    }
    // Over the place of the name, also while it is hidden, which keeps the mark
    // still.
    const float mark = at.y - plate.extent.y - Ui(1.0f);
    if (figure.npc && figure.mark == kToMeet) {
      const float side = Ui(30.0f);
      CarvedOver(draw, "chat", {at.x, mark - side * 0.62f}, side,
                 {.body = Faded(kOchre, plate.shown), .cut = block}, Ui(3.4f));
    }
  }
}

void DrawBubble(ImDrawList* draw, ImVec2 min, ImVec2 max, ImVec2 tip,
                bool pointed, ImFont* font, float size,
                const std::vector<std::string>& rows, float alpha) {
  const float pad = size * 0.4f;
  const ImU32 ground = Faded(kSoot, 0.72f * alpha);
  draw->AddRectFilled(min, max, ground);
  if (pointed) {
    draw->AddTriangleFilled({tip.x - pad * 0.7f, max.y},
                            {tip.x + pad * 0.9f, max.y},
                            {tip.x - pad * 0.2f, tip.y}, ground);
  }
  for (std::size_t i = 0; i < rows.size(); ++i) {
    Write(draw, font, size,
          {min.x + pad, min.y + pad + static_cast<float>(i) * size},
          Faded(kChalk, alpha), rows[i]);
  }
}

}  // namespace nanommo::looks
