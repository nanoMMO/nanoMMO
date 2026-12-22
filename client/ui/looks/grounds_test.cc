#include "client/ui/looks/grounds.h"

#include <imgui.h>
#include <imgui_internal.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"

namespace {

using nanommo::looks::Ground;
using nanommo::looks::InkFor;

int Light(ImU32 color) {
  return static_cast<int>((color >> IM_COL32_R_SHIFT) & 0xFF) +
         static_cast<int>((color >> IM_COL32_G_SHIFT) & 0xFF) +
         static_cast<int>((color >> IM_COL32_B_SHIFT) & 0xFF);
}

}  // namespace

TEST(Grounds, PrintsTheGamesTextDarkOnPaperAndLightOnInk) {
  for (const ImU32 color : {nanommo::colors::kPaper, nanommo::colors::kMuted}) {
    EXPECT_LT(Light(InkFor(color, Ground::kPaper)), 330);
    EXPECT_GT(Light(InkFor(color, Ground::kInk)), 430);
  }
}

TEST(Grounds, KeepsHowFaintAColorIsAndLeavesAnItemsOwnColor) {
  const ImU32 faint = nanommo::Faded(nanommo::colors::kPaper, 0.5f);
  EXPECT_EQ(InkFor(faint, Ground::kPaper) & IM_COL32_A_MASK,
            faint & IM_COL32_A_MASK);
  constexpr ImU32 kCloth = IM_COL32(12, 200, 133, 255);
  EXPECT_EQ(InkFor(kCloth, Ground::kPaper), kCloth);
}

TEST(Grounds, KeepsASheetOnASlabAsItWasDrawn) {
  ImGuiContext* context = ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {640.0f, 480.0f};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  io.Fonts->AddFontDefault();
  ImGui::NewFrame();
  ImGui::Begin("slab", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const auto square = [&] {
    draw->AddRectFilled({10.0f, 10.0f}, {20.0f, 20.0f},
                        nanommo::colors::kPaper);
    return draw->VtxBuffer.back().col;
  };
  square();
  const int first = draw->VtxBuffer.Size - 1;
  {
    const nanommo::looks::AsDrawn drawn(draw);
    square();
  }
  const int second = draw->VtxBuffer.Size - 1;
  nanommo::looks::Reink(ImGui::GetCurrentWindow(), Ground::kSlab);
  EXPECT_EQ(draw->VtxBuffer[first].col,
            InkFor(nanommo::colors::kPaper, Ground::kSlab));
  EXPECT_NE(draw->VtxBuffer[first].col, nanommo::colors::kPaper);
  EXPECT_EQ(draw->VtxBuffer[second].col, nanommo::colors::kPaper);
  ImGui::End();
  ImGui::Render();
  ImGui::DestroyContext(context);
}
