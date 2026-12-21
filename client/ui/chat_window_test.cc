#include "client/ui/chat_window.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gtest/gtest.h"

TEST(ChatWindow, SendsALineThatStartsWithSlashGToTheGuild) {
  EXPECT_EQ(nanommo::GuildLine("/g meet at the gate"), "meet at the gate");
  EXPECT_EQ(nanommo::GuildLine("meet at the gate"), std::nullopt);
  // Nothing for the guild is still for the guild, not the world.
  EXPECT_EQ(nanommo::GuildLine("/g "), "");
  EXPECT_EQ(nanommo::GuildLine("/go away"), std::nullopt);
}

TEST(ChatWindow, WhispersTheLineAfterSlashWToThePlayerNamed) {
  const auto whisper = nanommo::WhisperLine("/w Morgan meet at the gate");
  ASSERT_TRUE(whisper.has_value());
  EXPECT_EQ(whisper->name(), "Morgan");
  EXPECT_EQ(whisper->text(), "meet at the gate");
  EXPECT_EQ(nanommo::WhisperLine("/whisper Morgan hi"), std::nullopt);
}

TEST(ChatWindow, AsksToTradeWithThePlayerNamedAfterSlashTrade) {
  EXPECT_EQ(nanommo::TradeName("/trade bob"), "bob");
  EXPECT_EQ(nanommo::TradeName("trade bob"), std::nullopt);
  EXPECT_EQ(nanommo::TradeName("/trader"), std::nullopt);
}

TEST(ChatWindow, AsksTheGuildNamedAfterSlashWarToWar) {
  EXPECT_EQ(nanommo::WarName("/war Stone Bears"), "Stone Bears");
  EXPECT_EQ(nanommo::WarName("war Stone Bears"), std::nullopt);
  EXPECT_EQ(nanommo::WarName("/warlock"), std::nullopt);
}

TEST(ChatWindow, AsksToDuelOrAnswersAfterSlashDuel) {
  const auto duel = [](std::string_view typed) {
    return nanommo::DuelLine(typed).value_or(nanommo::protocol::DuelAction());
  };
  EXPECT_EQ(duel("/duel bob").ask(), "bob");
  EXPECT_TRUE(duel("/duel yes").accept());
  EXPECT_TRUE(duel("/duel no").decline());
  EXPECT_TRUE(duel("/duel yield").yield());
  EXPECT_FALSE(nanommo::DuelLine("duel bob").has_value());
  EXPECT_FALSE(nanommo::DuelLine("/duelling").has_value());
}

TEST(ChatWindow, TakesAGameMasterToTheTwoNumbersAfterSlashTp) {
  const std::optional<nanommo::protocol::Position> place =
      nanommo::TeleportPlace("/tp 184 -12.5");
  ASSERT_TRUE(place.has_value());
  EXPECT_EQ(place->x_cm(), 18'400);
  EXPECT_EQ(place->z_cm(), -1'250);
  EXPECT_TRUE(nanommo::TeleportPlace("/tp  3   4").has_value());
  // Two numbers, and nothing else.
  EXPECT_FALSE(nanommo::TeleportPlace("/tp 184").has_value());
  EXPECT_FALSE(nanommo::TeleportPlace("/tp 1 2 3").has_value());
  EXPECT_FALSE(nanommo::TeleportPlace("/tp here there").has_value());
  // Numbers that are places.
  EXPECT_FALSE(nanommo::TeleportPlace("/tp nan 2").has_value());
  EXPECT_FALSE(nanommo::TeleportPlace("/tp 1 inf").has_value());
  EXPECT_FALSE(nanommo::TeleportPlace("/tpx 1 2").has_value());
  EXPECT_FALSE(nanommo::TeleportPlace("tp 1 2").has_value());
}

TEST(ChatWindow, HidesAGameMasterOnSlashInvisible) {
  EXPECT_TRUE(nanommo::VanishLine("/invisible"));
  EXPECT_FALSE(nanommo::VanishLine("invisible"));
  EXPECT_FALSE(nanommo::VanishLine("/invisible now"));
}

TEST(ChatWindow, ShieldsAGameMasterOnSlashInvincible) {
  EXPECT_TRUE(nanommo::ShieldLine("/invincible"));
  EXPECT_FALSE(nanommo::ShieldLine("/invincible please"));
}

TEST(ChatWindow, PutsAGameMastersCommandIntoTheInput) {
  nanommo::protocol::Input input;
  EXPECT_TRUE(nanommo::GameMasterLine("/invincible", input));
  EXPECT_TRUE(input.invincible());
  EXPECT_TRUE(nanommo::GameMasterLine("/time noon", input));
  EXPECT_FLOAT_EQ(input.time().day(), 0.5f);
  EXPECT_TRUE(nanommo::GameMasterLine("/wind 5 north", input));
  EXPECT_TRUE(input.weather().has_wind());

  // A line that isn't one, such as a mistyped command, is said as it is.
  nanommo::protocol::Input said;
  EXPECT_FALSE(nanommo::GameMasterLine("/tme noon", said));
  EXPECT_FALSE(nanommo::GameMasterLine("hello", said));
  EXPECT_EQ(said.ByteSizeLong(), 0u);
}

TEST(ChatWindow, SaysALineThatIsNoCommand) {
  nanommo::protocol::Input input;
  EXPECT_TRUE(nanommo::ChatLine("hello", false, input));
  EXPECT_EQ(input.say(), "hello");
}

TEST(ChatWindow, LeavesAGameMastersCommandToGameMasters) {
  nanommo::protocol::Input input;
  EXPECT_FALSE(nanommo::ChatLine("/time noon", false, input));
  EXPECT_TRUE(nanommo::ChatLine("/time noon", true, input));
  EXPECT_FLOAT_EQ(input.time().day(), 0.5f);
}

TEST(ChatWindow, CallsCampusMartiusOpenOnSlashBattle) {
  EXPECT_EQ(nanommo::BattleMinutes("/battle"), 0u);
  EXPECT_EQ(nanommo::BattleMinutes("/battle 10"), 10u);
  EXPECT_EQ(nanommo::BattleMinutes("/battle soon"), std::nullopt);
  EXPECT_EQ(nanommo::BattleMinutes("/battle -5"), std::nullopt);
  EXPECT_EQ(nanommo::BattleMinutes("/battles"), std::nullopt);
  EXPECT_EQ(nanommo::BattleMinutes("battle"), std::nullopt);
}

TEST(ChatWindow, TakesTheLobbyMinutesBeforeTheFightMinutes) {
  EXPECT_EQ(nanommo::BattleMinutes("/battle 10 30"), 30u);
  EXPECT_EQ(nanommo::LobbyMinutes("/battle 10 30"), 10u);
  EXPECT_EQ(nanommo::LobbyMinutes("/battle 0 30"), 0u);
  // With one number, the lobbies last as long as the campus file says.
  EXPECT_EQ(nanommo::LobbyMinutes("/battle 30"), std::nullopt);
  EXPECT_EQ(nanommo::LobbyMinutes("/battle"), std::nullopt);
  EXPECT_EQ(nanommo::BattleMinutes("/battle 10 soon"), std::nullopt);
  EXPECT_EQ(nanommo::LobbyMinutes("/battle soon 30"), std::nullopt);
  EXPECT_EQ(nanommo::BattleMinutes("/battle 1 2 3"), std::nullopt);
  EXPECT_EQ(nanommo::LobbyMinutes("/battle 1 2 3"), std::nullopt);

  nanommo::protocol::Input input;
  ASSERT_TRUE(nanommo::GameMasterLine("/battle 5 20", input));
  EXPECT_EQ(input.battle(), 20u);
  ASSERT_TRUE(input.has_lobby());
  EXPECT_EQ(input.lobby(), 5u);
  nanommo::protocol::Input usual;
  ASSERT_TRUE(nanommo::GameMasterLine("/battle 20", usual));
  EXPECT_FALSE(usual.has_lobby());
}

TEST(ChatWindow, SetsTheTimeOfDayAfterSlashTime) {
  const auto day = [](std::string_view typed) {
    return nanommo::TimeLine(typed).value().day();
  };
  EXPECT_FLOAT_EQ(day("/time midnight"), 0.0f);
  EXPECT_FLOAT_EQ(day("/time sunrise"), 0.25f);
  EXPECT_FLOAT_EQ(day("/time noon"), 0.5f);
  EXPECT_FLOAT_EQ(day("/time sunset"), 0.75f);
  EXPECT_FLOAT_EQ(day("/time 18"), 0.75f);
  EXPECT_FLOAT_EQ(day("/time 24"), 0.0f);
  EXPECT_TRUE(nanommo::TimeLine("/time 0")->has_day());
  ASSERT_TRUE(nanommo::TimeLine("/time auto").has_value());
  EXPECT_FALSE(nanommo::TimeLine("/time auto")->has_day());
  EXPECT_FALSE(nanommo::TimeLine("/time 25").has_value());
  EXPECT_FALSE(nanommo::TimeLine("/time later").has_value());
  EXPECT_FALSE(nanommo::TimeLine("/time").has_value());
  EXPECT_FALSE(nanommo::TimeLine("time noon").has_value());
}

TEST(ChatWindow, SetsTheWeatherAfterSlashWeather) {
  const std::optional<nanommo::protocol::SetWeather> storm =
      nanommo::WeatherLine("/weather storm");
  ASSERT_TRUE(storm.has_value());
  EXPECT_EQ(storm->weather(), nanommo::protocol::WEATHER_STORM);
  EXPECT_FLOAT_EQ(storm->strength(), 1.0f);
  const std::optional<nanommo::protocol::SetWeather> mist =
      nanommo::WeatherLine("/weather mist 0.4");
  ASSERT_TRUE(mist.has_value());
  EXPECT_EQ(mist->weather(), nanommo::protocol::WEATHER_MIST);
  EXPECT_FLOAT_EQ(mist->strength(), 0.4f);
  EXPECT_TRUE(nanommo::WeatherLine("/weather clear")->has_weather());
  ASSERT_TRUE(nanommo::WeatherLine("/weather auto").has_value());
  EXPECT_FALSE(nanommo::WeatherLine("/weather auto")->has_weather());
  EXPECT_FALSE(nanommo::WeatherLine("/weather snow").has_value());
  EXPECT_FALSE(nanommo::WeatherLine("/weather rain 2").has_value());
  EXPECT_FALSE(nanommo::WeatherLine("/weather rain 1 2").has_value());
  EXPECT_FALSE(nanommo::WeatherLine("/weather").has_value());
}

TEST(ChatWindow, TurnsTheWindAfterSlashWind) {
  const std::optional<nanommo::protocol::SetWeather> north =
      nanommo::WindLine("/wind 5 north");
  ASSERT_TRUE(north.has_value());
  EXPECT_FALSE(north->has_weather());
  EXPECT_NEAR(north->wind().x(), 0.0f, 1e-4f);
  EXPECT_NEAR(north->wind().z(), -5.0f, 1e-4f);
  const std::optional<nanommo::protocol::SetWeather> east =
      nanommo::WindLine("/wind 3 90");
  ASSERT_TRUE(east.has_value());
  EXPECT_NEAR(east->wind().x(), 3.0f, 1e-4f);
  EXPECT_NEAR(east->wind().z(), 0.0f, 1e-4f);
  EXPECT_NEAR(nanommo::WindLine("/wind 2 west")->wind().x(), -2.0f, 1e-4f);
  EXPECT_FALSE(nanommo::WindLine("/wind 5").has_value());
  EXPECT_FALSE(nanommo::WindLine("/wind 5 up").has_value());
  EXPECT_FALSE(nanommo::WindLine("/wind 500 north").has_value());
  EXPECT_FALSE(nanommo::WindLine("/wind fast north").has_value());
}

TEST(ChatWindow, GivesAGameMasterTheItemAfterSlashGive) {
  const std::optional<nanommo::protocol::Give> potions =
      nanommo::GiveLine("/give Health Potion 3");
  ASSERT_TRUE(potions.has_value());
  EXPECT_EQ(potions->item(), "Health Potion");
  EXPECT_EQ(potions->count(), 3u);
}

TEST(ChatWindow, MutesForAMinuteToADayAfterSlashMute) {
  EXPECT_EQ(nanommo::MuteLine("/mute bob 1440").value().minutes(), 1440u);
  EXPECT_FALSE(nanommo::MuteLine("/mute bob 0").has_value());
  EXPECT_FALSE(nanommo::MuteLine("/mute bob 1441").has_value());
}

TEST(ChatWindow, NamesTheItemALineLinksWhereItsTextHasBrackets) {
  const nanommo::ItemTable items;
  nanommo::items::Stack stack;
  stack.set_item(999999);
  stack.set_count(1);
  // An item the client doesn't know is named as something.
  EXPECT_EQ(nanommo::LinkedText("look at [] here", stack, items),
            "look at [something] here");
  // A line without brackets has the link at its end.
  EXPECT_EQ(nanommo::LinkedText("look ", stack, items), "look [something]");
}

TEST(ChatWindow, RollsUpToAHundredOrTheNumberAfterSlashRoll) {
  EXPECT_EQ(nanommo::RollLine("/roll"), 100u);
  EXPECT_EQ(nanommo::RollLine("/roll 20"), 20u);
  EXPECT_EQ(nanommo::RollLine("/roll 0"), 1u);
  EXPECT_EQ(nanommo::RollLine("/roll twenty"), std::nullopt);
  EXPECT_EQ(nanommo::RollLine("/rolling"), std::nullopt);
  nanommo::protocol::Input input;
  EXPECT_TRUE(nanommo::ChatLine("/roll 6", false, input));
  EXPECT_EQ(input.roll(), 6u);
  EXPECT_TRUE(input.say().empty());
}

TEST(ChatWindow, BringsBackTheLinesSentWithUpAndDown) {
  nanommo::FieldHistory history;
  EXPECT_EQ(history.Up("draft"), std::nullopt);
  history.Add("one");
  history.Add("two");
  history.Add("two");
  EXPECT_EQ(history.Up("draft"), "two");
  EXPECT_EQ(history.Up("two"), "one");
  EXPECT_EQ(history.Up("one"), std::nullopt);
  EXPECT_EQ(history.Down(), "two");
  EXPECT_EQ(history.Down(), "draft");
  EXPECT_EQ(history.Down(), std::nullopt);
  for (int line = 0; line < 30; ++line) {
    history.Add(std::to_string(line));
  }
  int back = 0;
  while (history.Up("")) {
    ++back;
  }
  EXPECT_EQ(back, nanommo::FieldHistory::kKept);
}

TEST(ChatWindow, TabFinishesACommandOrAName) {
  const std::vector<std::string> commands = {"/roll", "/report", "/wave"};
  const std::vector<std::string> names = {"Morgan", "Morrigan", "Arthur"};
  EXPECT_EQ(nanommo::Completed("/ro", commands, names), "/roll ");
  EXPECT_EQ(nanommo::Completed("/r", commands, names), "/r");
  EXPECT_EQ(nanommo::Completed("/w", commands, names), "/wave ");
  EXPECT_EQ(nanommo::Completed("/w ar", commands, names), "/w Arthur ");
  EXPECT_EQ(nanommo::Completed("hi mor", commands, names), "hi Mor");
  EXPECT_EQ(nanommo::Completed("hi morg", commands, names), "hi Morgan ");
  EXPECT_EQ(nanommo::Completed("hi zed", commands, names), "hi zed");
  EXPECT_EQ(nanommo::Completed("hi ", commands, names), "hi ");
}

TEST(ChatWindow, NamesThePlaceALineMarksWhereItsTextHasBraces) {
  nanommo::protocol::Mark mark;
  mark.set_land(0);
  mark.set_x(12.4f);
  mark.set_z(-39.6f);
  EXPECT_EQ(nanommo::MarkName(mark), "[Meadows 12, -40]");
  EXPECT_EQ(nanommo::MarkedText("meet at {} soon", mark),
            "meet at [Meadows 12, -40] soon");
  EXPECT_EQ(nanommo::MarkedText("here", mark), "here [Meadows 12, -40]");
  mark.set_land(9999);
  EXPECT_EQ(nanommo::MarkName(mark), "[somewhere 12, -40]");
}

TEST(ChatWindow, SendsTheMarkInTheFieldAsBraces) {
  nanommo::ChatWindow chat;
  nanommo::protocol::Mark here;
  here.set_x(3.0f);
  here.set_z(4.0f);
  chat.Mark(here);
  std::string line = "come to [Meadows 3, 4] now";
  EXPECT_TRUE(chat.TakeMark(line));
  EXPECT_EQ(line, "come to {} now");
  // Once, and not when the name was taken out of the line.
  EXPECT_FALSE(chat.TakeMark(line));
  chat.Mark(here);
  std::string plain = "come now";
  EXPECT_FALSE(chat.TakeMark(plain));
}

TEST(ChatWindow, TheMenuOnANameSendsACommandOrFillsTheField) {
  using Action = nanommo::ChatWindow::NameAction;
  const auto whisper = nanommo::ChatWindow::ChoiceFor(Action::kWhisper, "Bob");
  EXPECT_EQ(whisper.line, "/w Bob ");
  EXPECT_FALSE(whisper.send);
  const auto trade = nanommo::ChatWindow::ChoiceFor(Action::kTrade, "Bob");
  EXPECT_EQ(trade.line, "/trade Bob");
  EXPECT_TRUE(trade.send);
  EXPECT_EQ(nanommo::ChatWindow::ChoiceFor(Action::kDuel, "Bob").line,
            "/duel Bob");
  EXPECT_EQ(nanommo::ChatWindow::ChoiceFor(Action::kInvite, "Bob").line,
            "/invite Bob");
  const auto report = nanommo::ChatWindow::ChoiceFor(Action::kReport, "Bob");
  EXPECT_EQ(report.line, "/report Bob ");
  EXPECT_FALSE(report.send);
  // Each line it sends is a command the chat knows.
  for (const Action action : {Action::kTrade, Action::kDuel, Action::kInvite}) {
    nanommo::protocol::Input input;
    EXPECT_TRUE(nanommo::ChatLine(
        nanommo::ChatWindow::ChoiceFor(action, "Bob").line, false, input));
    EXPECT_TRUE(input.say().empty());
  }
}

TEST(ChatWindow, PutsALineInTheTabsOfItsChannel) {
  using nanommo::ChatTab;
  nanommo::protocol::Chat guild;
  guild.set_name("Bob");
  guild.set_channel(nanommo::protocol::CHANNEL_GUILD);
  EXPECT_TRUE(nanommo::InTab(guild, ChatTab::kAll, true));
  EXPECT_TRUE(nanommo::InTab(guild, ChatTab::kGuild, true));
  EXPECT_FALSE(nanommo::InTab(guild, ChatTab::kWhispers, true));
  EXPECT_FALSE(nanommo::InTab(guild, ChatTab::kServer, true));
  nanommo::protocol::Chat whisper;
  whisper.set_name("Bob");
  whisper.set_channel(nanommo::protocol::CHANNEL_WHISPER);
  EXPECT_TRUE(nanommo::InTab(whisper, ChatTab::kWhispers, true));
  // A server's sentence, and not what a player nearby does.
  nanommo::protocol::Chat notice;
  notice.mutable_message()->set_text("You're talking too fast.");
  EXPECT_TRUE(nanommo::InTab(notice, ChatTab::kServer, true));
  EXPECT_FALSE(nanommo::InTab(notice, ChatTab::kGuild, true));
  nanommo::protocol::Chat wave;
  wave.set_channel(nanommo::protocol::CHANNEL_NEARBY);
  EXPECT_FALSE(nanommo::InTab(wave, ChatTab::kServer, true));
  EXPECT_TRUE(nanommo::InTab(wave, ChatTab::kAll, true));
}

TEST(ChatWindow, ShowsARefusalWhileTheEventsHaveAWindowOfTheirOwn) {
  using nanommo::ChatTab;
  nanommo::protocol::Chat loot;
  loot.mutable_message()->set_text("The $0 dropped $1.");
  EXPECT_FALSE(nanommo::InTab(loot, ChatTab::kAll, false));
  EXPECT_FALSE(nanommo::InTab(loot, ChatTab::kServer, false));
  nanommo::protocol::Chat refusal;
  refusal.mutable_message()->set_text("Nobody can stand there.");
  refusal.set_refused(true);
  EXPECT_TRUE(nanommo::InTab(refusal, ChatTab::kAll, false));
  EXPECT_TRUE(nanommo::InTab(refusal, ChatTab::kServer, false));
  EXPECT_FALSE(nanommo::InTab(refusal, ChatTab::kGuild, false));
  EXPECT_EQ(
      nanommo::ChatWindow::Unread({refusal, loot, loot}, std::nullopt, false),
      1u);
}

TEST(ChatWindow, FindsThePlayersNameAsAWordInAnotherPlayersLine) {
  nanommo::protocol::Chat line;
  line.set_name("Bob");
  line.set_text("hey ALICE, over here");
  EXPECT_TRUE(nanommo::Mentions(line, "Alice"));
  line.set_text("alice");
  EXPECT_TRUE(nanommo::Mentions(line, "Alice"));
  // Inside another word, it's not her.
  line.set_text("malice aforethought");
  EXPECT_FALSE(nanommo::Mentions(line, "Alice"));
  // Her own line, an NPC's and the server's don't chime.
  line.set_text("alice here");
  line.set_name("alice");
  EXPECT_FALSE(nanommo::Mentions(line, "Alice"));
  line.set_name("");
  EXPECT_FALSE(nanommo::Mentions(line, "Alice"));
  line.set_npc(3);
  EXPECT_FALSE(nanommo::Mentions(line, "Alice"));
  EXPECT_FALSE(nanommo::Mentions(line, ""));
}
