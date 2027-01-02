#include "client/ui/quest_window.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"
#include "common/content/content.h"
#include "common/terrain/lands.h"

namespace {
using Kind = nanommo::TrackerLine::Kind;

constexpr uint32_t kWebs = 1;
constexpr uint32_t kFirst = 4;

nanommo::Content GamesContent() {
  return *nanommo::ReadContent(NANOMMO_CONTENT);
}

std::string At(const nanommo::Content& content, uint32_t kind) {
  const auto spawn = std::ranges::find_if(
      content.npcs.spawns, [kind](const nanommo::npcs::Spawn& stands) {
        return stands.kind() == kind && stands.land() == "Meadows";
      });
  return content.npcs.kinds.at(kind).name() + ", " + spawn->where();
}

std::vector<nanommo::TrackerLine> Lines(const nanommo::protocol::Quests& yours,
                                        const char* land = "Meadows",
                                        bool single = false) {
  return nanommo::TrackerLines(GamesContent(), yours, nanommo::LandNamed(land),
                               single);
}

nanommo::Figure Giver(uint32_t id, std::vector<uint32_t> quests) {
  nanommo::Figure npc;
  npc.id = id;
  npc.npc = true;
  npc.quests = std::move(quests);
  return npc;
}

std::vector<nanommo::protocol::Input> Press(
    nanommo::QuestWindow& window, const nanommo::protocol::Quests& yours,
    const std::vector<bool>& frames = {false, true, false}) {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1280.0f, 720.0f};
  io.DeltaTime = 1.0f / 60.0f;
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  const std::vector<nanommo::Figure> figures = {Giver(9, {})};
  std::vector<nanommo::protocol::Input> asked;
  for (const bool answers : frames) {
    ImGui::NewFrame();
    if (const std::optional<nanommo::protocol::Input> ask =
            window.Build({.figures = figures, .answers = answers}, yours)) {
      asked.push_back(*ask);
    }
    ImGui::Render();
  }
  ImGui::DestroyContext();
  return asked;
}

}  // namespace

TEST(QuestGivers, MarkTheQuestsToTakeAndToTurnIn) {
  nanommo::Content content;
  content.quests = *nanommo::ParseQuests(R"pb(
    quests {
      id: 1
      giver: 1
      kill { monster: 1 count: 3 }
    }
    quests {
      id: 2
      giver: 1
      kill { monster: 1 count: 5 }
    }
    quests {
      id: 3
      giver: 2
      kill { monster: 2 count: 5 }
    }
  )pb");
  std::vector<nanommo::Figure> figures = {Giver(1, {1, 2}), Giver(2, {3})};
  nanommo::protocol::Quests yours;

  nanommo::MarkQuestGivers(figures, content, yours);
  EXPECT_EQ(figures[0].mark, '!');
  EXPECT_EQ(figures[1].mark, '!');

  (*yours.mutable_on())[3] = 2;
  nanommo::MarkQuestGivers(figures, content, yours);
  EXPECT_EQ(figures[1].mark, 0);

  (*yours.mutable_on())[1] = 3;
  nanommo::MarkQuestGivers(figures, content, yours);
  EXPECT_EQ(figures[0].mark, '?');

  yours.mutable_on()->erase(1);
  yours.add_done(1);
  nanommo::MarkQuestGivers(figures, content, yours);
  EXPECT_EQ(figures[0].mark, '!');
}

TEST(QuestGivers, MarkWhoIsLeftToMeet) {
  const nanommo::Content content = GamesContent();
  std::vector<nanommo::Figure> figures = {Giver(1, {kFirst}),
                                          Giver(2, {kWebs})};
  figures[0].kind = 5;
  figures[0].meets = {kFirst};
  figures[1].kind = 1;
  figures[1].meets = {kFirst};
  nanommo::protocol::Quests yours;

  (*yours.mutable_on())[kFirst] = 0;
  nanommo::MarkQuestGivers(figures, content, yours);
  EXPECT_EQ(figures[0].mark, nanommo::kToMeet);
  EXPECT_EQ(figures[1].mark, '!');

  (*yours.mutable_on())[kFirst] = 0b0001;
  nanommo::MarkQuestGivers(figures, content, yours);
  EXPECT_EQ(figures[0].mark, 0);
  EXPECT_EQ(figures[1].mark, nanommo::kToMeet);

  (*yours.mutable_on())[kFirst] = 0b0011;
  nanommo::MarkQuestGivers(figures, content, yours);
  EXPECT_EQ(figures[1].mark, '!');

  (*yours.mutable_on())[kFirst] = 0b1111;
  nanommo::MarkQuestGivers(figures, content, yours);
  EXPECT_EQ(figures[0].mark, '?');
}

TEST(QuestsOfAnNpc, StartWithWhatThePlayerCanTurnInOrTake) {
  nanommo::Content content;
  content.quests = *nanommo::ParseQuests(R"pb(
    quests {
      id: 1
      giver: 1
      kill { monster: 1 count: 3 }
      sets: "helped"
    }
    quests {
      id: 2
      giver: 1
      kill { monster: 1 count: 5 }
    }
    quests {
      id: 3
      giver: 1
      kill { monster: 2 count: 5 }
      needs: "helped"
    }
    quests {
      id: 4
      giver: 1
      kill { monster: 2 count: 2 }
    }
  )pb");
  nanommo::protocol::Quests yours;
  const std::vector<uint32_t> all = {1, 2, 3, 4};
  EXPECT_EQ(nanommo::QuestsInOrder(content, all, yours),
            (std::vector<uint32_t>{1, 2, 4}));

  yours.add_done(1);
  yours.add_flags("helped");
  (*yours.mutable_on())[2] = 4;
  (*yours.mutable_on())[4] = 2;
  EXPECT_EQ(nanommo::QuestsInOrder(content, all, yours),
            (std::vector<uint32_t>{4, 3, 2, 1}));
}

TEST(QuestsOfAnNpc, StartWithTheThanksForTheOneToTurnIn) {
  const nanommo::Content content = GamesContent();
  const nanommo::quests::Quest& webs = content.quests.at(kWebs);
  const auto& guard = content.npcs.kinds.at(webs.giver());
  nanommo::protocol::Quests yours;
  const auto said = [&] {
    return nanommo::SaidFirst(content, webs.giver(), {kWebs}, yours);
  };
  EXPECT_EQ(said(), std::vector<std::string>{guard.lines(0).text()});
  (*yours.mutable_on())[kWebs] = webs.kill().count() - 1;
  EXPECT_EQ(said(), std::vector<std::string>{guard.lines(0).text()});
  (*yours.mutable_on())[kWebs] = webs.kill().count();
  EXPECT_TRUE(said().empty());

  yours.mutable_on()->clear();
  yours.add_done(kWebs);
  *yours.mutable_flags() = webs.sets();
  EXPECT_EQ(said(), std::vector<std::string>{guard.lines(1).text()});
}

TEST(QuestTracker, ListsWhoIsLeftToMeetAndWhere) {
  const nanommo::Content content = GamesContent();
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kFirst] = 0;
  EXPECT_EQ(Lines(yours), (std::vector<nanommo::TrackerLine>{
                              {Kind::kTitle, "New in Kindlewick"},
                              {Kind::kPerson, At(content, 5)}}));
  (*yours.mutable_on())[kFirst] = 0b0101;
  EXPECT_EQ(Lines(yours), (std::vector<nanommo::TrackerLine>{
                              {Kind::kTitle, "New in Kindlewick"},
                              {Kind::kPerson, At(content, 1)},
                              {Kind::kPerson, At(content, 2)}}));
  EXPECT_EQ(Lines(yours, "Ashlands"), (std::vector<nanommo::TrackerLine>{
                                          {Kind::kTitle, "New in Kindlewick"},
                                          {Kind::kLeft, "In the Meadows"}}));
  (*yours.mutable_on())[kFirst] = 0b1111;
  EXPECT_EQ(Lines(yours), (std::vector<nanommo::TrackerLine>{
                              {Kind::kTitle, "New in Kindlewick"},
                              {Kind::kDone, "Go back to the Storyteller"}}));
}

TEST(QuestTracker, StartsWithTheQuestPlayersStartWith) {
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kWebs] = 2;
  (*yours.mutable_on())[kFirst] = 0;
  const std::vector<nanommo::TrackerLine> lines = Lines(yours);
  ASSERT_EQ(lines.size(), 4u);
  EXPECT_EQ(lines[0].text, "New in Kindlewick");
  EXPECT_EQ(lines[2].text, "Webs by the Road");
  EXPECT_EQ(lines[3].kind, Kind::kLeft);
  EXPECT_TRUE(lines[3].text.starts_with("2 / 3 "));

  const std::vector<nanommo::TrackerLine> single =
      Lines(yours, "Meadows", true);
  ASSERT_EQ(single.size(), 2u);
  EXPECT_EQ(single[0].text, "New in Kindlewick");
}

TEST(QuestTracker, NamesTheLandOfMonstersThatLiveInAnother) {
  constexpr uint32_t kBones = 2;
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kBones] = 1;
  const std::vector<nanommo::TrackerLine> away = Lines(yours);
  ASSERT_EQ(away.size(), 3u);
  EXPECT_EQ(away[1].text, "1 / 5 Ash Skeletons");
  EXPECT_EQ(away[2].text, "In the Ashlands");
  EXPECT_EQ(Lines(yours, "Ashlands").size(), 2u);
}

TEST(QuestTracker, SendsPlayersBackToTheGiverOnceTheKillsAreDone) {
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kWebs] = 3;
  EXPECT_EQ(Lines(yours), (std::vector<nanommo::TrackerLine>{
                              {Kind::kTitle, "Webs by the Road"},
                              {Kind::kDone, "Go back to the Guard"}}));
  EXPECT_EQ(Lines(yours, "Ashlands"), (std::vector<nanommo::TrackerLine>{
                                          {Kind::kTitle, "Webs by the Road"},
                                          {Kind::kDone, "Go back to the Guard"},
                                          {Kind::kLeft, "In the Meadows"}}));
}

TEST(QuestTracker, SendsPlayersToWhereAnNpcHasMoved) {
  nanommo::Content content = GamesContent();
  for (nanommo::npcs::Spawn& spawn : content.npcs.spawns) {
    if (spawn.kind() == 5 && spawn.land() == "Meadows") {
      spawn.set_where("by the fountain");
    }
  }
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kFirst] = 0;
  const std::vector<nanommo::TrackerLine> lines = nanommo::TrackerLines(
      content, yours, nanommo::LandNamed("Meadows"), false);
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_EQ(lines[1].text, "Storyteller, by the fountain");
}

TEST(QuestTracker, ListsThePlacesLeftToVisit) {
  nanommo::Content content = GamesContent();
  nanommo::quests::Quest& walk = content.quests.at(kWebs);
  walk.clear_kill();
  walk.add_visit()->set_where("the mill bridge");
  walk.mutable_visit(0)->set_land("Meadows");
  walk.add_visit()->set_where("the old furnace");
  walk.mutable_visit(1)->set_land("Ashlands");
  walk.mutable_visit(1)->set_x(12.0f);
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kWebs] = 0;
  const int ashlands = nanommo::LandNamed("Ashlands");
  EXPECT_EQ(nanommo::TrackerLines(content, yours, ashlands, false),
            (std::vector<nanommo::TrackerLine>{
                {Kind::kTitle, "Webs by the Road"},
                {Kind::kPlace, "the mill bridge, Meadows"},
                {Kind::kPlace, "the old furnace"}}));
  const std::vector<nanommo::Place> places =
      nanommo::PlacesToVisit(content, yours, ashlands);
  ASSERT_EQ(places.size(), 1u);
  EXPECT_FLOAT_EQ(places[0].x, nanommo::Lands()[ashlands].middle.x + 12.0f);
  EXPECT_EQ(nanommo::GoalText(content, walk), "Visit 2 places");

  (*yours.mutable_on())[kWebs] = 0b11;
  EXPECT_TRUE(nanommo::PlacesToVisit(content, yours, ashlands).empty());
  EXPECT_EQ(
      nanommo::TrackerLines(content, yours, ashlands, false),
      (std::vector<nanommo::TrackerLine>{{Kind::kTitle, "Webs by the Road"},
                                         {Kind::kDone, "Go back to the Guard"},
                                         {Kind::kLeft, "In the Meadows"}}));
}

TEST(QuestWindow, TakesTheFirstQuestWithTheKeyAndThenCloses) {
  const nanommo::Content content = GamesContent();
  nanommo::QuestWindow window(content);
  window.Open(9, 1, "Guard", {kWebs}, false);
  nanommo::protocol::Quests yours;
  const std::vector<nanommo::protocol::Input> taken = Press(window, yours);
  ASSERT_EQ(taken.size(), 1u);
  EXPECT_EQ(taken[0].take().quest(), kWebs);
  EXPECT_TRUE(window.open());

  (*yours.mutable_on())[kWebs] = 0;
  window.Open(9, 1, "Guard", {kWebs}, false);
  EXPECT_TRUE(Press(window, yours).empty());
  EXPECT_FALSE(window.open());
}

TEST(QuestWindow, ClosesOnceTheLastQuestIsTurnedIn) {
  const nanommo::Content content = GamesContent();
  nanommo::QuestWindow window(content);
  window.Open(9, 1, "Guard", {kWebs, kFirst}, true);
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kWebs] = content.quests.at(kWebs).kill().count();
  std::vector<nanommo::protocol::Input> asked = Press(window, yours);
  ASSERT_EQ(asked.size(), 1u);
  EXPECT_EQ(asked[0].turn_in().quest(), kWebs);

  yours.mutable_on()->clear();
  yours.add_done(kWebs);
  asked = Press(window, yours);
  ASSERT_EQ(asked.size(), 1u);
  EXPECT_EQ(asked[0].take().quest(), kFirst);

  (*yours.mutable_on())[kFirst] = 0;
  EXPECT_TRUE(Press(window, yours).empty());
  EXPECT_FALSE(window.open());
  EXPECT_FALSE(window.TakeMore());
}

TEST(QuestWindow, StaysForWhatTheNpcSaysNext) {
  const nanommo::Content content = GamesContent();
  nanommo::QuestWindow window(content);
  window.Open(9, 1, "Guard", {kWebs}, false);
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kWebs] = content.quests.at(kWebs).kill().count();
  EXPECT_EQ(Press(window, yours).size(), 1u);

  yours.mutable_on()->clear();
  yours.add_done(kWebs);
  *yours.mutable_flags() = content.quests.at(kWebs).sets();
  EXPECT_TRUE(Press(window, yours, {false}).empty());
  EXPECT_TRUE(window.open());
  EXPECT_TRUE(Press(window, yours).empty());
  EXPECT_FALSE(window.open());
}

TEST(QuestWindow, AsksForTheWaresWithTheKeyWithoutAQuestToAnswer) {
  const nanommo::Content content = GamesContent();
  nanommo::QuestWindow window(content);
  window.Open(9, 1, "Guard", {kWebs}, true);
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kWebs] = 0;
  EXPECT_TRUE(Press(window, yours).empty());
  EXPECT_FALSE(window.open());
  EXPECT_EQ(window.TakeMore(), 9u);
}
