#include "client/ui/trainer_window.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/hotbar.h"
#include "client/ui/looks/fight.h"
#include "client/ui/shelf.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {}  // namespace

void TrainerWindow::Open(uint32_t npc, std::string name,
                         std::vector<uint32_t> teaches) {
  npc_ = npc;
  name_ = std::move(name);
  teaches_ = std::move(teaches);
}

std::optional<protocol::Learn> TrainerWindow::Build(
    const Company& company, const protocol::World& world) {
  if (!npc_) {
    return std::nullopt;
  }
  const int level = YourLevel(company);
  if (WalkedAway(company, *npc_)) {
    npc_.reset();
    return std::nullopt;
  }
  const auto count = static_cast<int>(teaches_.size());
  bool open = true;
  BeginMeeting(company, *npc_, name_, ShelfWidth(count), &open);
  SpokenText(Tr("I can teach you these, once you're ready for them."));
  ImGui::Separator();
  std::optional<protocol::Learn> learn;
  {
    Shelf shelf(count, 3);
    for (const uint32_t id : teaches_) {
      const skills::Skill& skill = skills_.by_id.at(id);
      ImGui::PushID(static_cast<int>(id));
      const ImVec2 at = shelf.Next();
      const float side = Shelf::picture();
      looks::DrawSkillBlock(ImGui::GetWindowDrawList(), at,
                            {at.x + side, at.y + side},
                            {.figure = looks::FigureOf(skill.look())}, 0);
      shelf.Describe(NameOf(skill), SkillText(skill));
      if (std::ranges::find(world.skills(), id) != world.skills().end()) {
        shelf.Note(Tr("Known"));
      } else if (level < static_cast<int>(skill.level())) {
        shelf.Note(absl::Substitute(Tr("From level $0"), skill.level()));
      } else if (shelf.Button("Learn", true)) {
        learn.emplace();
        learn->set_npc(*npc_);
        learn->set_skill(id);
      }
      ImGui::PopID();
    }
  }
  EndPanel();
  if (!open) {
    npc_.reset();
  }
  return learn;
}

}  // namespace nanommo
