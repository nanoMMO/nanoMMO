#include "client/ui/quest_window.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/terrain/lands.h"

namespace {
using Kind = nanommo::TrackerLine::Kind;

constexpr uint32_t kBones = 1;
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
                                          Giver(2, {kBones})};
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
  (*yours.mutable_on())[kBones] = 2;
  (*yours.mutable_on())[kFirst] = 0;
  const std::vector<nanommo::TrackerLine> lines = Lines(yours);
  ASSERT_EQ(lines.size(), 4u);
  EXPECT_EQ(lines[0].text, "New in Kindlewick");
  EXPECT_EQ(lines[2].text, "Bones by the Gate");
  EXPECT_EQ(lines[3].kind, Kind::kLeft);
  EXPECT_TRUE(lines[3].text.starts_with("2 / 3 "));

  const std::vector<nanommo::TrackerLine> single =
      Lines(yours, "Meadows", true);
  ASSERT_EQ(single.size(), 2u);
  EXPECT_EQ(single[0].text, "New in Kindlewick");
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
