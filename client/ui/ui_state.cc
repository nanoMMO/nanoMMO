#include "client/ui/ui_state.h"

#include <memory>

#include <imgui.h>
#include <imgui_internal.h>

namespace nanommo {

UiState& State() {
  ImGuiIO& io = ImGui::GetIO();
  if (io.UserData == nullptr) {
    ImGuiContextHook hook;
    hook.Type = ImGuiContextHookType_Shutdown;
    hook.Callback = [](ImGuiContext* context, ImGuiContextHook* /*hook*/) {
      const std::unique_ptr<UiState> state(
          static_cast<UiState*>(context->IO.UserData));
      context->IO.UserData = nullptr;
    };
    ImGui::AddContextHook(ImGui::GetCurrentContext(), &hook);
    io.UserData = std::make_unique<UiState>().release();
  }
  return *static_cast<UiState*>(io.UserData);
}

}  // namespace nanommo
