#include "client/ui/looks/plates.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <imgui.h>
#include <raymath.h>
#include "absl/base/no_destructor.h"
#include "absl/strings/str_cat.h"

#include "client/figures/emblems.h"
#include "client/i18n/names.h"
#include "client/render/picking.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/sight.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

// Meters.
constexpr float kFarthest = 45.0f;
constexpr float kNear = 11.0f;
constexpr std::size_t kNamed = 6;

bool Apart(const ImVec4& a, const ImVec4& b) {
  return a.z <= b.x || b.z <= a.x || a.w <= b.y || b.w <= a.y;
}

ImU32 NameInk(const Plate& plate, std::string_view enemy, uint32_t rival_of) {
  const Figure& figure = *plate.figure;
  if (plate.kind == Plate::Kind::kFoe) {
    return figure.faction != 0 && Ours(figure, rival_of)
               ? kBone
               : IM_COL32(235, 120, 88, 255);
  }
  if (Enemy(figure, enemy, rival_of)) {
    return IM_COL32(235, 96, 66, 255);
  }
  switch (plate.kind) {
    case Plate::Kind::kYou:
    case Plate::Kind::kAlly:
      return kOchre;
    case Plate::Kind::kNpc:
      return IM_COL32(178, 194, 110, 255);
    default:
      return kBone;
  }
}

void DrawTick(ImDrawList* draw, ImVec2 at, ImU32 color, float shown) {
  Stamped(
      draw, {std::round(at.x), std::round(at.y)},
      StampKey("tick", 720, Faded(color, shown)), [&](ImVec2 to) {
        Stroke(
            draw, Between({to.x, to.y - Ui(11.0f)}, to, 4),
            [](float s) { return Ui(4.4f) * (1.0f - s); }, Faded(kInk, shown));
        Stroke(
            draw, Between({to.x, to.y - Ui(9.0f)}, {to.x, to.y - Ui(2.5f)}, 4),
            [](float s) { return Ui(2.2f) * (1.0f - s); }, Faded(color, shown));
      });
}

void DrawWedge(ImDrawList* draw, ImVec2 at) {
  Stamped(draw, {std::round(at.x), std::round(at.y)},
          StampKey("wedge", 700, kRed), [&](ImVec2 to) {
            const Path wedge = Knifed({{to.x - Ui(13.0f), to.y - Ui(26.0f)},
                                       {to.x + Ui(13.0f), to.y - Ui(26.0f)},
                                       {to.x, to.y}},
                                      700, Ui(8.0f), Ui(1.2f));
            Stroke(draw, wedge, Even(Ui(6.0f)), kInk, true);
            Fill(draw, wedge, kRed);
          });
}

// Swallowtail flag with its foot at `at`.
void DrawPennant(ImDrawList* draw, ImVec2 at, const factions::Faction& faction,
                 float scale, float shown) {
  const float half = Ui(16.0f) * scale;
  const float tall = Ui(42.0f) * scale;
  const float notch = Ui(8.0f) * scale;
  const float rim = std::max(1.0f, Ui(2.0f) * scale);
  const auto cloth = [&](float out, ImU32 color) {
    const float left = at.x - half - out;
    const float right = at.x + half + out;
    const float top = at.y - tall - out;
    const float foot = at.y + 1.4f * out;
    draw->AddQuadFilled({left, top}, {at.x, top}, {at.x, foot - notch},
                        {left, foot}, color);
    draw->AddQuadFilled({at.x, top}, {right, top}, {right, foot},
                        {at.x, foot - notch}, color);
  };
  const Color color = GetColor(faction.color());
  const Color ink = EmblemInk(color);
  cloth(rim, Faded(kInk, shown));
  cloth(0.0f, Faded(IM_COL32(color.r, color.g, color.b, 255), shown));
  const ImVec2 middle{at.x, at.y - 0.58f * tall};
  const float size = 0.76f * half;
  const auto on = [&](Vector2 point) {
    return ImVec2{middle.x + size * point.x, middle.y - size * point.y};
  };
  TraceEmblem(
      faction.emblem(), [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
        draw->AddQuadFilled(on(a), on(b), on(c), on(d),
                            Faded(IM_COL32(ink.r, ink.g, ink.b, 255), shown));
      });
}

struct Heads {
  Seen seen;
  int frame = 0;
};

Heads& Known() {
  static absl::NoDestructor<Heads> heads;
  return *heads;
}

Plate::Kind KindOf(const Figure& figure, const Noticed& noticed) {
  if (figure.you) {
    return Plate::Kind::kYou;
  }
  if (figure.npc) {
    return Plate::Kind::kNpc;
  }
  if (figure.monster) {
    return Plate::Kind::kFoe;
  }
  const bool ally = noticed.party != nullptr &&
                    std::ranges::contains(noticed.party->members(), figure.id,
                                          &protocol::PartyMember::id);
  return ally ? Plate::Kind::kAlly : Plate::Kind::kPlayer;
}

}  // namespace

void Settle(std::vector<Plate>& plates, const std::vector<ImVec4>& taken) {
  const auto rank = [](const Plate& plate) {
    return std::tuple(!plate.asked, plate.kind != Plate::Kind::kAlly,
                      plate.away);
  };
  std::ranges::sort(plates, {}, rank);
  std::vector<ImVec4> full = taken;
  std::size_t strangers = 0;
  for (Plate& plate : plates) {
    const bool stranger = (plate.kind == Plate::Kind::kPlayer ||
                           plate.kind == Plate::Kind::kNpc) &&
                          plate.away < kNear && strangers < kNamed;
    if (plate.shown <= 0.0f ||
        (!plate.asked && plate.kind != Plate::Kind::kAlly && !stranger)) {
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
      strangers += stranger && !plate.asked ? 1 : 0;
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
                std::string_view enemy, uint32_t rival_of,
                const Noticed& noticed) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  ImFont* font = GetFonts().bold;
  const float size = std::round(Ui(18.0f));
  const float small = std::round(Ui(15.0f));
  const NameplateSettings& with = noticed.settings;
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const Vector3 from = you != figures.end() ? you->position : camera.target;
  std::optional<Sight> sight;
  if (noticed.land != nullptr) {
    sight.emplace(*noticed.land, camera.position, Parting(camera));
  }
  Heads& heads = Known();
  ++heads.frame;
  const float seconds = std::min(ImGui::GetIO().DeltaTime, 0.1f);
  const ImVec2 screen = ImGui::GetIO().DisplaySize;

  std::vector<Plate> plates;
  std::vector<std::string> levels;
  for (const Figure& figure : figures) {
    if (!HasNameplate(figure)) {
      continue;
    }
    Plate plate{.kind = KindOf(figure, noticed), .figure = &figure};
    plate.target = Picked(figure, noticed.target, noticed.target_player);
    const bool pointed = noticed.pointed && *noticed.pointed == Who(figure);
    if (figure.you && !with.yours && !pointed) {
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
      plate.shown = heads.seen.Of(*sight, Who(figure),
                                  Vector3Subtract(over, {0.0f, 0.5f, 0.0f}),
                                  heads.frame, seconds);
    }
    plate.extent = noticed.emblems != nullptr && !figure.monster && !figure.npc
                       ? ImVec2{Ui(36.0f), Ui(48.0f)}
                       : Extent(font, size, figure.name);
    if (figure.monster && with.levels) {
      plate.extent.x += Extent(font, size, absl::StrCat(figure.level, "  ")).x;
    }
    plates.push_back(plate);
  }
  heads.seen.Forget(heads.frame);
  Settle(plates, noticed.taken);

  for (const Plate& plate : plates) {
    const Figure& figure = *plate.figure;
    if (plate.shown <= 0.02f) {
      continue;
    }
    ImVec2 at = plate.at;
    if (noticed.emblems != nullptr && !figure.monster && !figure.npc) {
      if (const auto side = noticed.emblems->find(figure.faction);
          side != noticed.emblems->end()) {
        DrawPennant(draw, at, side->second,
                    1.0f - 0.5f * plate.away / kFarthest, plate.shown);
        at.y -= Ui(52.0f);
      }
      if (plate.target) {
        DrawWedge(draw, at);
      }
      continue;
    }
    const ImU32 ink = NameInk(plate, enemy, rival_of);
    const ImU32 block = Faded(kInk, plate.shown);
    if (plate.target) {
      DrawWedge(draw, at);
      continue;
    }
    const bool hurt = figure.health < figure.max_health;
    if (plate.kind == Plate::Kind::kFoe) {
      const auto cast = telegraphs.find(figure.id);
      if (cast != telegraphs.end()) {
        Meter(draw, {at.x - Ui(30.0f), at.y - Ui(8.0f)},
              {at.x + Ui(30.0f), at.y}, cast->second.Filled(), 712, kOchre);
        at.y -= Ui(10.0f);
      }
      if (with.health && (hurt || plate.named)) {
        Meter(draw, {at.x - Ui(30.0f), at.y - Ui(9.0f)},
              {at.x + Ui(30.0f), at.y},
              figure.max_health > 0 ? static_cast<float>(figure.health) /
                                          static_cast<float>(figure.max_health)
                                    : 0.0f,
              710, kRed);
        at.y -= Ui(10.0f);
      } else if (!plate.named && cast == telegraphs.end()) {
        DrawTick(draw, at, kRed, plate.shown);
      }
    }
    float top = at.y;
    if (plate.named) {
      const std::string level =
          figure.monster && with.levels ? absl::StrCat(figure.level, "  ") : "";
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
      if (plate.asked && with.guilds && !figure.guild.empty()) {
        const ImVec2 guild = Extent(font, small, figure.guild);
        top -= guild.y - Ui(2.0f);
        WriteCut(draw, font, small, {at.x - guild.x / 2.0f, top},
                 Faded(kWaiting, plate.shown), block, Ui(2.2f), figure.guild);
      }
    } else if (plate.kind == Plate::Kind::kPlayer ||
               plate.kind == Plate::Kind::kAlly) {
      DrawTick(draw, at, ink, plate.shown);
      top -= Ui(12.0f);
    }
    if (figure.npc && figure.mark == kToMeet) {
      const float side = Ui(30.0f);
      CarvedOver(draw, "chat", {at.x, top - side * 0.62f}, side,
                 {.body = Faded(kOchre, plate.shown), .cut = block}, Ui(3.4f));
    } else if (figure.npc && figure.mark != 0) {
      const std::string mark(1, figure.mark);
      const float tall = Ui(46.0f);
      const ImVec2 extent = Extent(GetFonts().title, tall, mark);
      WriteCut(draw, GetFonts().title, tall,
               {at.x - extent.x / 2.0f, top - extent.y * 0.92f},
               Faded(kOchre, plate.shown), block, Ui(4.0f), mark);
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
