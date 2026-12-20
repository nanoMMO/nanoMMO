#include "client/ui/talk_window.h"

#include <cfloat>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/theme.h"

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
  if (WalkedAway(figures, *npc_, kLeave)) {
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
  const bool asked = GameButton("Tell me a story", -1.0f, true);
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
