#include "client/ui/ui_state.h"

#include <gtest/gtest.h>
#include <imgui.h>

#include "client/ui/theme.h"

namespace {

TEST(UiState, IsTheSameWithinAContextAndNewInTheNextOne) {
  ImGuiContext* first = ImGui::CreateContext();
  nanommo::ApplyTheme(2.0f);
  EXPECT_FLOAT_EQ(nanommo::UiScale(), 2.0f);
  ImGuiContext* second = ImGui::CreateContext();
  ImGui::SetCurrentContext(second);
  EXPECT_FLOAT_EQ(nanommo::UiScale(), 1.0f);
  ImGui::SetCurrentContext(first);
  EXPECT_FLOAT_EQ(nanommo::UiScale(), 2.0f);
  ImGui::DestroyContext(first);
  ImGui::SetCurrentContext(second);
  EXPECT_FLOAT_EQ(nanommo::UiScale(), 1.0f);
  ImGui::DestroyContext(second);
}

}  // namespace
