#include "client/ui/skill_creator.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/control.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/pages.h"
#include "client/ui/text_box.h"
#include "client/ui/theme.h"
#include "server/world/world.h"

namespace nanommo {

namespace {

// Shares of the page's width.
constexpr float kStage = 0.6f;
constexpr float kSide = 0.66f;

constexpr int kMostPixels = 1600;

constexpr std::size_t kLongestName = 20;

bool Throws(const skills::Cut& cut) {
  return std::ranges::any_of(
      cut.blows(), [](const skills::Blow& blow) { return blow.lift() > 0.0f; });
}

// What a move does for the ones after it, or alone.
const char* HintOf(const skills::Beat& beat) {
  const skills::Cut& cut = beat.cut();
  if (Throws(cut)) {
    return Tr("Throws the target up. The next two moves hit it harder there.");
  }
  if (cut.blows().empty()) {
    return Tr("Carries you to the target. The next move lands harder.");
  }
  if (cut.blows(0).lift() < 0.0f) {
    return Tr("Hits all around you, hardest out of the air.");
  }
  if (cut.blows(0).all()) {
    return Tr("Hits all around you.");
  }
  if (beat.has_back()) {
    return Tr("Repeats from side to side without losing strength.");
  }
  return Tr("Reaches the farthest.");
}

const char* NoteOf(Carry carry, bool finishes) {
  switch (carry) {
    case Carry::kAirborne:
      return Tr("In the air");
    case Carry::kMomentum:
      return Tr("Out of the leap");
    case Carry::kAgain:
      return Tr("Again, weaker");
    case Carry::kNone:
      break;
  }
  return finishes ? Tr("Finishing blow") : "";
}

void SayMiddle(ImDrawList* draw, ImFont* font, float size, ImVec2 top,
               float room, ImU32 color, const std::string& text) {
  float letters = size;
  float wide = looks::Extent(font, size, text).x;
  if (wide > room) {
    letters = size * room / wide;
    wide = room;
  }
  looks::Say(draw, font, letters, {top.x - wide / 2.0f, top.y}, color, text);
}

float Heading(ImVec2 at, const char* text) {
  return looks::Say(ImGui::GetWindowDrawList(), GetFonts().text, Ui(17.0f), at,
                    looks::kDust, text) +
         Ui(6.0f);
}

uint32_t FirstOf(const SkillTable& skills, skills::Part::Kind kind) {
  const auto part = std::ranges::find_if(skills.parts, [kind](const auto& one) {
    return one.second.kind() == kind;
  });
  return part != skills.parts.end() ? part->first : 0;
}

// What a skill does, a line each.
std::string Describe(const skills::Skill& skill, bool spell) {
  const skills::Effect& effect = skill.effect();
  const float rests = static_cast<float>(skill.cooldown_ms()) / 1000.0f;
  if (!spell) {
    return absl::Substitute(Tr("$0 damage, ready again after $1 s."),
                            effect.damage(), rests);
  }
  std::string lines =
      absl::Substitute(Tr("$0 damage, $1 m reach, ready again after $2 s."),
                       effect.damage(), effect.reach(), rests);
  if (effect.burn_ms() > 0) {
    absl::StrAppend(&lines, "\n",
                    absl::Substitute(Tr("It burns for $0 a second, for $1 s."),
                                     effect.burn(), effect.burn_ms() / 1000));
  }
  if (effect.chill_ms() > 0) {
    absl::StrAppend(
        &lines, "\n",
        absl::Substitute(Tr("It slows a monster to half speed for $0 s."),
                         effect.chill_ms() / 1000));
  }
  return lines;
}

}  // namespace

std::string SuggestedName(const skills::Part& shape,
                          const skills::Part& element,
                          const skills::Part* modifier) {
  if (modifier == nullptr) {
    return absl::StrCat(element.name(), " ", shape.name());
  }
  const std::string short_name =
      absl::StrCat(shape.name(), " of ", modifier->name());
  std::string name = absl::StrCat(element.name(), " ", short_name);
  return name.size() <= kLongestName ? name : short_name;
}

void SkillCreator::Add(uint32_t beat) {
  if (recipe_.beats.size() < kMostBeats) {
    recipe_.beats.push_back(beat);
  }
}

void SkillCreator::TakeOut(int step) {
  if (step >= 0 && step < static_cast<int>(recipe_.beats.size())) {
    recipe_.beats.erase(recipe_.beats.begin() + step);
  }
}

void SkillCreator::set_element(uint32_t part) { recipe_.element = part; }

void SkillCreator::set_spell(bool spell) {
  spell_ = spell;
  if (spell && shape_ == 0) {
    shape_ = FirstOf(*skills_, skills::Part::SHAPE);
  }
  if (spell && recipe_.element == 0) {
    recipe_.element = FirstOf(*skills_, skills::Part::ELEMENT);
  }
}

uint32_t SkillCreator::picked() const {
  return spell_ ? DesignedId(shape_, recipe_.element, modifier_)
                : MadeId(recipe_);
}

const Composed* SkillCreator::Look() const {
  return !spell_ && skills_->made != nullptr ? skills_->made->Look(picked())
                                             : nullptr;
}

const skills::Skill* SkillCreator::Made() const {
  if (const Composed* composed = Look()) {
    return &composed->skill;
  }
  const auto spell = skills_->designs.find(picked());
  return spell != skills_->designs.end() ? &spell->second : nullptr;
}

std::string SkillCreator::Suggested() const {
  const skills::Skill* made = Made();
  if (made == nullptr || !spell_) {
    return made != nullptr ? made->name() : "";
  }
  const auto modifier = skills_->parts.find(modifier_);
  return SuggestedName(
      skills_->parts.at(shape_), skills_->parts.at(recipe_.element),
      modifier != skills_->parts.end() ? &modifier->second : nullptr);
}

protocol::Design SkillCreator::Ask() const {
  protocol::Design design;
  if (spell_) {
    design.add_parts(shape_);
  } else {
    design.mutable_beats()->Add(recipe_.beats.begin(), recipe_.beats.end());
  }
  if (recipe_.element != 0) {
    design.add_parts(recipe_.element);
  }
  if (spell_ && modifier_ != 0) {
    design.add_parts(modifier_);
  }
  design.set_name(name_[0] != '\0' ? name_.data() : Suggested());
  return design;
}

bool SkillCreator::Works() const {
  if (spell_) {
    return Made() != nullptr;
  }
  const Composed* composed = Look();
  return composed != nullptr && recipe_.beats.size() > 1 &&
         composed->skill.effect().damage() > 0;
}

void SkillCreator::Render(const Renderer& renderer, const Content& content) {
  if (!open_) {
    return;
  }
  if (!preview_ || previewed_ != content.skills.made.get()) {
    preview_.emplace(content);
    previewed_ = content.skills.made.get();
  }
  preview_->Show(picked());
  preview_->Render(
      renderer, GetFrameTime(),
      std::clamp(
          static_cast<int>(kStage * static_cast<float>(GetRenderWidth())), 1,
          kMostPixels));
}

std::optional<protocol::Design> SkillCreator::BuildPage(
    const MenuPage& page, int level, const Hotbar& hotbar,
    const protocol::World& world) {
  if (skills_->made == nullptr) {
    return std::nullopt;
  }
  // The hotbar is below, except on a phone.
  const float foot =
      page.max.y - (TouchScreen() ? 0.0f : Ui(page.small ? 150.0f : 110.0f));
  MenuPage strip = page;
  strip.max = {page.min.x + page.wide() * kStage, foot};
  strip.min.y = spell_ ? foot : foot - Ui(page.small ? 78.0f : 134.0f);
  MenuPage stage = page;
  stage.max = {strip.max.x, strip.min.y};
  DrawStage(stage);
  if (!spell_) {
    BuildStrip(strip, Look());
  }

  MenuPage side = page;
  side.min.x += page.wide() * kSide;
  side.max.y = foot - Ui(kButtonHeight + 14.0f);
  ImGui::SetCursorScreenPos(side.min);
  ImGui::BeginChild("##creator", {side.wide(), side.tall()},
                    ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
  side.min = ImGui::GetCursorScreenPos();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const float gap = Ui(page.small ? 4.0f : 12.0f);
  MenuPage part = side;
  part.min.y = DrawFront(side, world) + Ui(page.small ? 8.0f : 22.0f);
  part.min.y = BuildKinds(part.min) + gap;
  part.min.y = spell_ ? BuildParts(part, Tr("Shape"), skills::Part::SHAPE,
                                   level, shape_, false)
                      : BuildMoves(part, level);
  part.min.y += gap;
  part.min.y = BuildParts(part, Tr("Element"), skills::Part::ELEMENT, level,
                          recipe_.element, !spell_);
  if (spell_) {
    part.min.y += gap;
    part.min.y = BuildParts(part, Tr("Modifier"), skills::Part::MODIFIER, level,
                            modifier_, true);
  }
  float y = part.min.y + gap;
  y += Heading({side.min.x, y}, Tr("A name for it"));
  ImGui::SetCursorScreenPos({side.min.x, y});
  ImGui::SetNextItemWidth(side.wide() - Ui(4.0f));
  const std::string suggested = Suggested();
  const bool entered = TextBox("##name", suggested.c_str(), name_,
                               ImGuiInputTextFlags_EnterReturnsTrue);
  y = ImGui::GetCursorScreenPos().y + Ui(8.0f);
  const std::size_t designs = world.designs().size();
  const std::size_t left =
      World::kMostDesigns - std::min(designs, World::kMostDesigns);
  const bool known = std::ranges::contains(world.skills(), picked());
  const std::optional<std::string> key = hotbar.KeyOf(picked());
  std::string status;
  if (known) {
    status = key ? absl::Substitute(Tr("You have it, on $0."), *key)
                 : Tr("You have it. It's with your skills.");
  } else if (left == 0) {
    status = Tr("You have as many designed skills as you can keep.");
  } else {
    status = absl::Substitute(TrN("You can design $0 more skill.",
                                  "You can design $0 more skills.", left),
                              left);
  }
  y += looks::Say(draw, fonts.text, Ui(17.0f), {side.min.x, y}, looks::kAsh,
                  status, side.wide());
  ImGui::SetCursorScreenPos({side.min.x, y});
  ImGui::Dummy({1.0f, 1.0f});
  looks::ShowMore();
  ImGui::EndChild();

  const bool ready = Works() && !known && left > 0;
  ImGui::SetCursorScreenPos({side.min.x, foot - Ui(kButtonHeight)});
  const float half = (side.wide() - Ui(14.0f)) / 2.0f;
  const bool creates = GameButton("Create", half, true, ready);
  ImGui::SameLine(0.0f, Ui(14.0f));
  if (GameButton("Back", half)) {
    Close();
  }
  if ((!creates && !entered) || !ready) {
    return std::nullopt;
  }
  protocol::Design design = Ask();
  name_ = {};
  return design;
}

void SkillCreator::DrawStage(const MenuPage& page) const {
  if (!preview_) {
    return;
  }
  const float wide = std::min(page.wide(), page.tall() * SkillPreview::kShape);
  const float tall = wide / SkillPreview::kShape;
  const float left = page.min.x + (page.wide() - wide) / 2.0f;
  ImGui::GetWindowDrawList()->AddImage(
      static_cast<ImTextureID>(preview_->texture().id),
      {left, page.max.y - tall}, {left + wide, page.max.y}, {0.0f, 1.0f},
      {1.0f, 0.0f});
}

void SkillCreator::BuildStrip(const MenuPage& page, const Composed* composed) {
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float cell = page.wide() / static_cast<float>(kMostBeats);
  const float figure = Ui(page.small ? 34.0f : 58.0f);
  const float middle =
      page.min.y + Ui(page.small ? 4.0f : 12.0f) + figure / 2.0f;
  looks::Hairline(draw, {page.min.x, page.min.y}, {page.max.x, page.min.y},
                  Faded(looks::kChalk, 0.18f));
  if (composed == nullptr) {
    SayMiddle(draw, fonts.text, Ui(21.0f),
              {page.min.x + page.wide() / 2.0f, page.min.y + Ui(24.0f)},
              page.wide(), looks::kAsh,
              Tr("Pick two to five moves. Each goes on from the one before."));
    return;
  }
  const std::vector<MadeStep>& steps = composed->steps;
  const float at_ms =
      preview_ && preview_->playing() ? 1000.0f * *preview_->playing() : -1.0f;
  int last = 0;
  int playing = -1;
  for (int i = 0; i < static_cast<int>(steps.size()); ++i) {
    last = steps[i].damage > 0 ? i : last;
    playing = at_ms >= static_cast<float>(steps[i].from_ms) ? i : playing;
  }
  int taken = -1;
  for (int i = 0; i < static_cast<int>(kMostBeats); ++i) {
    const float left = page.min.x + static_cast<float>(i) * cell;
    const ImVec2 centre{left + cell / 2.0f, middle};
    if (i > 0) {
      looks::GlyphOver(draw, 0xF054, {left, middle}, Ui(14.0f),
                       Faded(looks::kChalk,
                             i < static_cast<int>(steps.size()) ? 0.6f : 0.2f));
    }
    if (i >= static_cast<int>(steps.size())) {
      draw->AddCircle(centre, figure * 0.3f, Faded(looks::kChalk, 0.2f), 0,
                      Ui(1.5f));
      continue;
    }
    const MadeStep& step = steps[i];
    const skills::Beat& beat = skills_->made->beats().at(step.beat);
    ImGui::PushID(i);
    ImGui::SetCursorScreenPos({left, page.min.y});
    if (Control("##step", {cell, page.tall()})) {
      taken = i;
    }
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    const bool lit = hovered || i == playing;
    looks::DrawSkillFigure(draw, {.icon = beat.icon()}, centre,
                           figure * (i == playing ? 1.12f : 1.0f),
                           lit ? looks::kChalk : looks::kAsh);
    const float room = cell - Ui(10.0f);
    float y = middle + figure * 0.6f;
    SayMiddle(draw, lit ? fonts.bold : fonts.text,
              Ui(page.small ? 16.0f : 20.0f), {centre.x, y}, room,
              lit ? looks::kChalk : looks::kAsh, NameOf(beat));
    y += Ui(page.small ? 18.0f : 25.0f);
    const std::string note =
        hovered ? Tr("Take it out") : NoteOf(step.carry, i == last);
    SayMiddle(draw, fonts.text, Ui(page.small ? 14.0f : 16.0f), {centre.x, y},
              room, hovered ? looks::kVermilion : looks::kOchre, note);
  }
  TakeOut(taken);
}

float SkillCreator::DrawFront(const MenuPage& page,
                              const protocol::World& world) const {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  std::string title = Tr("A new skill");
  std::string line =
      Tr("The moves decide how hard it hits and how long it "
         "rests.");
  if (const skills::Skill* skill = Made()) {
    const auto owned = world.designs().find(skill->id());
    title = name_[0] != '\0'                 ? std::string(name_.data())
            : owned != world.designs().end() ? owned->second
                                             : Suggested();
    line = Describe(*skill, spell_);
  }
  float y = page.min.y;
  y += looks::Say(draw, fonts.title, Ui(page.small ? 26.0f : 44.0f),
                  {page.min.x, y}, looks::kChalk, title, page.wide());
  y += Ui(4.0f);
  y += looks::Say(draw, fonts.text, Ui(19.0f), {page.min.x, y}, looks::kChalk,
                  line, page.wide());
  return y;
}

float SkillCreator::BuildKinds(ImVec2 at) {
  ImGui::SetCursorScreenPos(at);
  if (looks::DrawOption(Tr("Moves"), !spell_)) {
    set_spell(false);
  }
  ImGui::SameLine(0.0f, Ui(6.0f));
  if (looks::DrawOption(Tr("Spell"), spell_)) {
    set_spell(true);
  }
  return ImGui::GetCursorScreenPos().y;
}

float SkillCreator::BuildMoves(const MenuPage& page, int level) {
  constexpr int kAcross = 3;
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  float y = page.min.y;
  const float cell = page.wide() / kAcross;
  const float figure = Ui(page.small ? 38.0f : 54.0f);
  const float tall = figure + Ui(page.small ? 24.0f : 32.0f);
  const bool full = recipe_.beats.size() >= kMostBeats;
  const char* hint = nullptr;
  int index = 0;
  for (const auto& [id, beat] : skills_->made->beats()) {
    const int row = index / kAcross;
    const ImVec2 at{page.min.x + static_cast<float>(index % kAcross) * cell,
                    y + static_cast<float>(row) * tall};
    ++index;
    const bool offered = !full && level >= static_cast<int>(beat.level());
    ImGui::PushID(static_cast<int>(id));
    ImGui::SetCursorScreenPos(at);
    ImGui::BeginDisabled(!offered);
    if (Control("##move", {cell, tall})) {
      Add(id);
    }
    ImGui::EndDisabled();
    const bool hovered =
        ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
    ImGui::PopID();
    if (hovered) {
      hint = HintOf(beat);
    }
    const bool lit = hovered && offered;
    const ImU32 color = lit       ? looks::kChalk
                        : offered ? looks::kAsh
                                  : Faded(looks::kAsh, 0.35f);
    const float middle = at.x + cell / 2.0f;
    looks::DrawSkillFigure(draw, {.icon = beat.icon()},
                           {middle, at.y + figure / 2.0f}, figure * 0.92f,
                           color);
    SayMiddle(draw, lit ? fonts.bold : fonts.text, Ui(18.0f),
              {middle, at.y + figure}, cell - Ui(6.0f), color, NameOf(beat));
  }
  const int rows = (index + kAcross - 1) / kAcross;
  y += static_cast<float>(rows) * tall;
  const std::string line =
      full && hint == nullptr
          ? Tr("Five moves are the most. Click one below the figure to take it "
               "out.")
      : hint != nullptr ? hint
                        : Tr("Click a move to add it at the end.");
  // Room for two lines, which keeps the rest in place.
  looks::Say(draw, fonts.text, Ui(17.0f), {page.min.x, y + Ui(2.0f)},
             hint != nullptr ? looks::kChalk : looks::kDust, line, page.wide());
  return y + Ui(page.small ? 24.0f : 46.0f);
}

float SkillCreator::BuildParts(const MenuPage& page, const char* title,
                               skills::Part::Kind kind, int level,
                               uint32_t& picked, bool optional) {
  ImGui::SetCursorScreenPos(
      {page.min.x, page.min.y + Heading(page.min, title)});
  ImGui::PushID(kind);
  if (optional && looks::DrawOption(Tr("None"), picked == 0)) {
    picked = 0;
  }
  bool first = !optional;
  for (const auto& [id, part] : skills_->parts) {
    if (part.kind() != kind) {
      continue;
    }
    if (!first) {
      ImGui::SameLine(0.0f, Ui(6.0f));
      const float wide =
          looks::Extent(GetFonts().bold, Ui(19.0f), NameOf(part)).x + Ui(20.0f);
      if (ImGui::GetCursorScreenPos().x + wide > page.max.x) {
        ImGui::NewLine();
      }
    }
    first = false;
    ImGui::PushID(static_cast<int>(id));
    ImGui::BeginDisabled(level < static_cast<int>(part.level()));
    if (looks::DrawOption(NameOf(part), picked == id)) {
      picked = id;
    }
    ImGui::EndDisabled();
    ImGui::PopID();
  }
  ImGui::PopID();
  return ImGui::GetCursorScreenPos().y;
}

}  // namespace nanommo
