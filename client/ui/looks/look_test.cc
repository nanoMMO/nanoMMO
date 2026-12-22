#include "client/ui/looks/look.h"

#include <imgui.h>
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

TEST(Look, PrintsTheGamesTextDarkOnPaperAndLightOnInk) {
  for (const ImU32 color : {nanommo::colors::kPaper, nanommo::colors::kMuted}) {
    EXPECT_LT(Light(InkFor(color, Ground::kPaper)), 330);
    EXPECT_GT(Light(InkFor(color, Ground::kInk)), 430);
  }
}

TEST(Look, KeepsHowFaintAColorIsAndLeavesAnItemsOwnColor) {
  const ImU32 faint = nanommo::Faded(nanommo::colors::kPaper, 0.5f);
  EXPECT_EQ(InkFor(faint, Ground::kPaper) & IM_COL32_A_MASK,
            faint & IM_COL32_A_MASK);
  constexpr ImU32 kCloth = IM_COL32(12, 200, 133, 255);
  EXPECT_EQ(InkFor(kCloth, Ground::kPaper), kCloth);
}

TEST(Look, StartsWithThePresentOne) {
  EXPECT_EQ(nanommo::looks::Current(), nanommo::UiLook::kWineAndGold);
}
