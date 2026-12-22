#include "client/ui/looks/plates.h"

#include <algorithm>
#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"

namespace {

using nanommo::looks::Plate;

class Plates : public testing::Test {
 protected:
  Plates() : context_(ImGui::CreateContext()) { nanommo::ApplyTheme(1.0f); }
  ~Plates() override { ImGui::DestroyContext(context_); }

 private:
  ImGuiContext* context_;
};

Plate At(float x, float away, Plate::Kind kind = Plate::Kind::kPlayer) {
  return {
      .kind = kind, .at = {x, 400.0f}, .away = away, .extent = {60.0f, 18.0f}};
}

int Named(const std::vector<Plate>& plates) {
  return static_cast<int>(std::ranges::count_if(plates, &Plate::named));
}

}  // namespace

TEST_F(Plates, NamesTheSixNearestStrangers) {
  std::vector<Plate> plates;
  for (int i = 0; i < 12; ++i) {
    plates.push_back(At(100.0f * static_cast<float>(i),
                        2.0f + 0.5f * static_cast<float>(i)));
  }
  nanommo::looks::Settle(plates, {});
  EXPECT_EQ(Named(plates), 6);
  for (const Plate& plate : plates) {
    EXPECT_EQ(plate.named, plate.away < 5.0f) << plate.away;
  }
}

TEST_F(Plates, NamesYourPartyFromAfarAndStrangersFromNearby) {
  std::vector<Plate> plates = {At(100.0f, 40.0f),
                               At(300.0f, 40.0f, Plate::Kind::kAlly)};
  nanommo::looks::Settle(plates, {});
  for (const Plate& plate : plates) {
    EXPECT_EQ(plate.named, plate.kind == Plate::Kind::kAlly);
  }
}

TEST_F(Plates, GivesTheRoomToWhoIsAskedFor) {
  std::vector<Plate> plates = {At(100.0f, 2.0f), At(110.0f, 30.0f)};
  plates[1].asked = true;
  nanommo::looks::Settle(plates, {});
  for (const Plate& plate : plates) {
    EXPECT_EQ(plate.named, plate.asked);
  }
}

TEST_F(Plates, KeepsNamesFromUnderTheHud) {
  std::vector<Plate> plates = {At(100.0f, 2.0f), At(500.0f, 3.0f)};
  nanommo::looks::Settle(plates, {{0.0f, 300.0f, 200.0f, 500.0f}});
  for (const Plate& plate : plates) {
    EXPECT_EQ(plate.named, plate.at.x > 200.0f);
  }
}

TEST_F(Plates, LeavesAHiddenHeadWithoutAName) {
  std::vector<Plate> plates = {At(100.0f, 2.0f), At(500.0f, 3.0f)};
  plates[0].shown = 0.0f;
  nanommo::looks::Settle(plates, {});
  EXPECT_EQ(Named(plates), 1);
}
