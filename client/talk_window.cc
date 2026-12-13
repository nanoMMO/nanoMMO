#include "client/talk_window.h"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/text_field.h"
#include "client/theme.h"
#include "client/translations.h"

namespace nanommo {

namespace {

constexpr float kLeave = 6.0f;

}  // namespace

void TalkWindow::Open(uint32_t npc, std::string name) {
  npc_ = npc;
  name_ = std::move(name);
  focus_ = true;
}

std::optional<protocol::Talk> TalkWindow::Build(
    const std::vector<Figure>& figures) {
  if (!npc_) {
    return std::nullopt;
  }
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const auto npc = std::ranges::find_if(figures, [this](const Figure& f) {
    return f.npc && f.id == *npc_;
  });
  if (you != figures.end() && npc != figures.end() &&
      std::hypot(you->position.x - npc->position.x,
                 you->position.z - npc->position.z) > kLeave) {
    npc_.reset();
    return std::nullopt;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2, display.y * 0.75f},
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(380.0f), 0.0f});
  bool open = true;
  BeginPanel(name_.c_str(), &open,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextWrapped("%s",
                     Tr("Give me a few words, and I'll tell you a story."));
  // So that the player can type straight away.
  if (focus_) {
    ImGui::SetKeyboardFocusHere();
    focus_ = false;
  }
  ImGui::SetNextItemWidth(-FLT_MIN);
  const bool entered = TextField("##words", Tr("dragon, castle, gold"), words_,
                                 ImGuiInputTextFlags_EnterReturnsTrue);
  const bool asked = GameButton("Tell me a story", {-1.0f, 0.0f}, true);
  std::optional<protocol::Talk> talk;
  if ((entered || asked) && words_[0] != '\0') {
    talk.emplace();
    talk->set_npc(*npc_);
    talk->set_words(words_.data());
    words_.fill('\0');
    open = false;
  }
  EndPanel();
  if (!open) {
    npc_.reset();
  }
  return talk;
}

}  // namespace nanommo
