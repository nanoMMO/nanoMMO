#include "client/ui/character_looks.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "google/protobuf/repeated_ptr_field.h"

#include "client/figures/face.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/control.h"
#include "client/ui/login_form.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/theme.h"
#include "client/ui/told.h"
#include "common/content/figures.h"
#include "common/content/looks.h"

namespace nanommo {

namespace {

using form::BeginRow;
using form::EndRow;
using form::LabelRow;
using form::Pointed;
using form::Space;
using form::Stepper;
using form::Swatches;
using form::Tight;
using form::WidthLeft;
using looks::kAsh;
using looks::kOchre;
using looks::kPeat;

// `scale` is in pixels per radius of the head. Mirrored for a `side` of -1.
void DrawPieces(ImDrawList* draw, ImVec2 middle, float scale, float side,
                const std::vector<FacePiece>& pieces, Color skin) {
  for (const FacePiece& piece : pieces) {
    std::vector<ImVec2> outline;
    outline.reserve(piece.outline.size());
    for (const Vector2 corner : piece.outline) {
      outline.emplace_back(middle.x + side * scale * corner.x,
                           middle.y - scale * corner.y);
    }
    // Clockwise, for the smooth edges of ImGui.
    if (side < 0.0f) {
      std::ranges::reverse(outline);
    }
    const Color ink = ColorTint(GetColor(piece.color), skin);
    draw->AddConvexPolyFilled(outline.data(), static_cast<int>(outline.size()),
                              IM_COL32(ink.r, ink.g, ink.b, 255));
  }
}

// `count` pieces of a face on discs in the color of the skin, `scale` radii of
// a disc to one of the head. Hidden for content with one kind.
void FaceSwatches(
    const char* label, Color skin, uint32_t count, float scale, uint32_t* at,
    const std::function<std::vector<FacePiece>(uint32_t)>& pieces) {
  if (count < 2) {
    return;
  }
  *at %= count;
  ImGui::PushID(label);
  const LabelRow row = BeginRow(Tr(label));
  const float step = std::min(Ui(46.0f), row.room / static_cast<float>(count));
  const ImVec2 from = ImGui::GetCursorScreenPos();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (uint32_t i = 0; i < count; ++i) {
    ImGui::PushID(static_cast<int>(i));
    ImGui::SetCursorScreenPos({from.x + step * static_cast<float>(i), from.y});
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
    if (Control("##face", {step, row.tall})) {
      *at = i;
    }
    TellAbout(Tr(label));
    TellAbout(absl::StrCat(i + 1));
    ImGui::PopStyleColor();
    const bool picked = *at == i;
    const ImVec2 middle{from.x + step * (static_cast<float>(i) + 0.5f),
                        from.y + row.tall / 2.0f};
    const float round = std::min(0.42f * step, 0.43f * row.tall);
    draw->AddCircleFilled(middle, round, IM_COL32(skin.r, skin.g, skin.b, 255));
    DrawPieces(draw, {middle.x, middle.y + 0.08f * round}, scale * round, 1.0f,
               pieces(i), skin);
    if (picked || Pointed()) {
      draw->AddCircle(middle, round + Ui(2.0f), picked ? kOchre : kAsh, 0,
                      Ui(2.0f));
    }
    ImGui::PopID();
  }
  EndRow(row);
  ImGui::PopID();
}

/// A bust with the colors, the face and the hair of a preset.
void DrawBust(ImDrawList* draw, ImVec2 min, float size,
              const figures::Figures& figures, const figures::Preset& preset,
              Color cloth) {
  const auto paint = [](uint32_t rgba) {
    const Color c = GetColor(rgba);
    return IM_COL32(c.r, c.g, c.b, 255);
  };
  const ImU32 skin = paint(figures.skins(static_cast<int>(preset.skin())));
  const ImU32 hair =
      paint(figures.hair_colors(static_cast<int>(preset.hair_color())));
  const figures::Hair& style = figures.hairs(static_cast<int>(preset.hair()));
  const figures::Locks& locks = style.locks();
  const bool bald = locks.layers().empty();
  const ImVec2 head{min.x + 0.5f * size, min.y + 0.43f * size};
  const float radius = 0.22f * size;
  const float broad = 0.25f + 0.035f * static_cast<float>(preset.build());
  // How far down the hair falls at the back, in head radii.
  const float fall = bald ? 0.0f : -locks.layers(0).ends().back();
  draw->PushClipRect(min, {min.x + size, min.y + size}, true);
  if (locks.has_tail()) {
    draw->AddCircleFilled({head.x + 1.05f * radius, head.y - 0.5f * radius},
                          0.42f * radius, hair);
  }
  if (fall > 1.0f) {
    draw->AddRectFilled(
        {head.x - 1.15f * radius, head.y - 0.3f * radius},
        {head.x + 1.15f * radius, head.y + std::min(fall, 2.2f) * radius}, hair,
        0.5f * radius);
  }
  draw->AddRectFilled({head.x - broad * size, head.y + 1.25f * radius},
                      {head.x + broad * size, min.y + 1.3f * size},
                      IM_COL32(cloth.r, cloth.g, cloth.b, 255), 0.16f * size);
  draw->AddRectFilled({head.x - 0.36f * radius, head.y + 0.6f * radius},
                      {head.x + 0.36f * radius, head.y + 1.5f * radius}, skin,
                      0.2f * radius);
  draw->AddCircleFilled(head, radius, skin);
  const figures::Point& eye = figures.face().eye();
  const FacePick pick{.eyes = static_cast<int>(preset.eyes()),
                      .lines = static_cast<int>(preset.eye_lines()),
                      .mouth = static_cast<int>(preset.mouth())};
  const Color bare = GetColor(figures.skins(static_cast<int>(preset.skin())));
  for (const float side : {-1.0f, 1.0f}) {
    DrawPieces(draw,
               {head.x + side * eye.x() * radius, head.y - eye.y() * radius},
               radius, side, EyePieces(figures, pick), bare);
  }
  DrawPieces(draw, {head.x, head.y - figures.face().mouth().y() * radius},
             radius, 1.0f, MouthPieces(figures, pick), bare);
  if (locks.has_beard()) {
    draw->PathArcTo(head, 1.06f * radius, 0.16f * PI, 0.84f * PI);
    draw->PathFillConvex(hair);
  }
  if (!bald) {
    draw->PathArcTo({head.x, head.y - 0.06f * radius}, 1.14f * radius,
                    1.12f * PI, 1.88f * PI);
    draw->PathFillConvex(hair);
  }
  draw->PopClipRect();
}

/// Returns the preset that was clicked, or null.
const figures::Preset* Presets(const figures::Figures& figures,
                               const protocol::Looks& looks, Color cloth) {
  const int count = figures.presets_size();
  if (count == 0) {
    return nullptr;
  }
  const figures::Preset* clicked = nullptr;
  const float gap = Ui(8.0f);
  const float size =
      std::min(Ui(Tight() ? 50.0f : 60.0f),
               (WidthLeft() + gap) / static_cast<float>(count) - gap);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImGui::PushID("presets");
  for (int i = 0; i < count; ++i) {
    const figures::Preset& preset = figures.presets(i);
    if (i > 0) {
      ImGui::SameLine(0.0f, gap);
    }
    ImGui::PushID(i);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
    if (Control("##preset", {size, size})) {
      clicked = &preset;
    }
    // Translators: Read aloud on a face that sets all looks at once. $0 is the
    // place in the row.
    TellAbout(absl::Substitute(Tr("Face $0"), i + 1));
    ImGui::PopStyleColor();
    const bool picked = looks.build() == preset.build() &&
                        looks.skin() == preset.skin() &&
                        looks.hair() == preset.hair() &&
                        looks.hair_color() == preset.hair_color() &&
                        looks.eyes() == preset.eyes() &&
                        looks.eye_lines() == preset.eye_lines() &&
                        looks.mouth() == preset.mouth();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    draw->AddRectFilled(min, max, kPeat);
    DrawBust(draw, min, size, figures, preset, cloth);
    if (picked || Pointed()) {
      draw->AddRect(min, max, picked ? kOchre : kAsh, 0.0f, 0, Ui(2.0f));
    }
    ImGui::PopID();
  }
  ImGui::PopID();
  return clicked;
}

template <typename Named>
std::vector<std::string> NamesOf(
    const google::protobuf::RepeatedPtrField<Named>& each) {
  std::vector<std::string> names;
  names.reserve(each.size());
  for (int i = 0; i < each.size(); ++i) {
    names.push_back(each[i].name().empty() ? absl::StrCat(i + 1)
                                           : NameOf(each[i]));
  }
  return names;
}

}  // namespace

void LooksRows(const figures::Figures& figures, const rig::Rig& rig,
               Color cloth, protocol::Looks* looks) {
  if (const figures::Preset* preset = Presets(figures, *looks, cloth)) {
    *looks = LooksOf(*preset);
  }
  Space(12.0f);
  uint32_t build = looks->build();
  uint32_t skin = looks->skin();
  uint32_t hair = looks->hair();
  uint32_t hair_color = looks->hair_color();
  // Each shape of the eyes without lines and with them.
  const uint32_t lines =
      std::max(static_cast<uint32_t>(figures.eye_lines_size()), 1u);
  uint32_t eyes = looks->eyes() * lines + looks->eye_lines() % lines;
  uint32_t mouth = looks->mouth();
  Stepper("Build", NamesOf(rig.builds()), &build);
  Swatches("Skin", figures.skins(), &skin, true);
  if (!figures.skins().empty()) {
    const Color bare = GetColor(figures.skins(
        static_cast<int>(skin % static_cast<uint32_t>(figures.skins_size()))));
    FaceSwatches(
        "Eyes", bare, static_cast<uint32_t>(figures.eyes_size()) * lines, 2.5f,
        &eyes, [&](uint32_t i) {
          return EyePieces(figures, {.eyes = static_cast<int>(i / lines),
                                     .lines = static_cast<int>(i % lines)});
        });
    FaceSwatches("Mouth", bare, static_cast<uint32_t>(figures.mouths_size()),
                 4.2f, &mouth, [&](uint32_t i) {
                   return MouthPieces(figures, {.mouth = static_cast<int>(i)});
                 });
  }
  Stepper("Hair", NamesOf(figures.hairs()), &hair);
  Swatches("Hair color", figures.hair_colors(), &hair_color);
  looks->set_build(build);
  looks->set_skin(skin);
  looks->set_hair(hair);
  looks->set_hair_color(hair_color);
  looks->set_eyes(eyes / lines);
  looks->set_eye_lines(eyes % lines);
  looks->set_mouth(mouth);
}

protocol::Looks FirstLooks(const figures::Figures& figures,
                           const rig::Rig& rig) {
  if (figures.presets().empty()) {
    return AnyLooks(figures, rig);
  }
  return LooksOf(
      figures.presets(GetRandomValue(0, figures.presets_size() - 1)));
}

protocol::Looks AnyLooks(const figures::Figures& figures, const rig::Rig& rig) {
  const auto any = [](int count) {
    return count > 0 ? static_cast<uint32_t>(GetRandomValue(0, count - 1)) : 0u;
  };
  protocol::Looks looks;
  looks.set_build(any(rig.builds_size()));
  looks.set_skin(any(figures.skins_size()));
  looks.set_hair_color(any(figures.hair_colors_size()));
  looks.set_hair(any(figures.hairs_size()));
  looks.set_eyes(any(figures.eyes_size()));
  looks.set_eye_lines(any(figures.eye_lines_size()));
  looks.set_mouth(any(figures.mouths_size()));
  return looks;
}

}  // namespace nanommo
