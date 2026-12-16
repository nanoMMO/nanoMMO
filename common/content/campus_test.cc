#include "common/content/campus.h"

#include <cstdint>
#include <optional>
#include <string_view>

#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

namespace {

// Midnight at the start of 23 November 2026, in UTC, in seconds since the
// epoch, and an hour and a minute in them.
constexpr int64_t kMidnight = 1795392000;
constexpr int64_t kHour = 60 * 60;
constexpr int64_t kMinute = 60;

nanommo::campus::Campus Parsed(std::string_view text) {
  return *nanommo::ParseCampus(text);
}

// Open every day at seven in the evening, for half an hour.
nanommo::campus::Campus AtSeven() {
  return Parsed("openings { hour: 19 minute: 0 } minutes: 30");
}

}  // namespace

TEST(Campus, RefusesHoursAndBasesThatDontAddUp) {
  const auto campus = [](std::string_view fields) {
    return nanommo::ParseCampus(fields).status();
  };
  EXPECT_TRUE(campus("openings { hour: 19 } minutes: 30 "
                     "bases { faction: 1 } bases { faction: 2 }")
                  .ok());
  EXPECT_EQ(campus("minutes: 30").message(), "Campus Martius never opens");
  EXPECT_EQ(campus("openings { hour: 24 } minutes: 30").message(),
            "Campus Martius opens at 24:0, which isn't a time of day");
  EXPECT_EQ(campus("openings { hour: 19 minute: 60 } minutes: 30").message(),
            "Campus Martius opens at 19:60, which isn't a time of day");
  EXPECT_EQ(campus("openings { hour: 19 }").message(),
            "Campus Martius is open for no minutes, or for more than a day");
  EXPECT_EQ(campus("openings { hour: 19 } minutes: 1441").message(),
            "Campus Martius is open for no minutes, or for more than a day");
  EXPECT_EQ(
      campus("openings { hour: 19 } minutes: 30 bases { x: 1 }").message(),
      "Campus Martius has a base for no faction");
  EXPECT_EQ(campus("openings { hour: 19 } minutes: 30 "
                   "bases { faction: 1 } bases { faction: 1 }")
                .message(),
            "Campus Martius has two bases for faction 1");
}

TEST(Campus, IsOpenForHalfAnHourFromSevenInTheEvening) {
  const nanommo::campus::Campus campus = AtSeven();
  const int64_t seven = kMidnight + 19 * kHour;

  EXPECT_EQ(nanommo::ClosesAt(campus, seven - 1), std::nullopt);
  EXPECT_EQ(nanommo::ClosesAt(campus, seven), seven + 30 * kMinute);
  EXPECT_EQ(nanommo::ClosesAt(campus, seven + 30 * kMinute - 1),
            seven + 30 * kMinute);
  EXPECT_EQ(nanommo::ClosesAt(campus, seven + 30 * kMinute), std::nullopt);
  // And again the next day.
  EXPECT_EQ(nanommo::ClosesAt(campus, seven + 24 * kHour + 10 * kMinute),
            seven + 24 * kHour + 30 * kMinute);
}

TEST(Campus, StaysOpenPastMidnight) {
  const nanommo::campus::Campus campus =
      Parsed("openings { hour: 23 minute: 45 } minutes: 30");
  const int64_t tomorrow = kMidnight + 24 * kHour;

  EXPECT_EQ(nanommo::ClosesAt(campus, tomorrow - 10 * kMinute),
            tomorrow + 15 * kMinute);
  EXPECT_EQ(nanommo::ClosesAt(campus, tomorrow + 10 * kMinute),
            tomorrow + 15 * kMinute);
  EXPECT_EQ(nanommo::ClosesAt(campus, tomorrow + 15 * kMinute), std::nullopt);
}

TEST(Campus, AnAdminCallsItOpenUntilTheCallIsOver) {
  const nanommo::campus::Campus campus = AtSeven();
  const int64_t noon = kMidnight + 12 * kHour;
  const int64_t seven = kMidnight + 19 * kHour;

  // Called at noon for ten minutes, it's open until then, out of its hours.
  EXPECT_EQ(nanommo::ClosesAt(campus, noon, noon + 10 * kMinute),
            noon + 10 * kMinute);
  // A call that's over opens nothing.
  EXPECT_EQ(nanommo::ClosesAt(campus, noon + 10 * kMinute, noon + 10 * kMinute),
            std::nullopt);
  // In its hours, whichever closes later: the window's, or the call's.
  EXPECT_EQ(nanommo::ClosesAt(campus, seven, seven + 5 * kMinute),
            seven + 30 * kMinute);
  EXPECT_EQ(nanommo::ClosesAt(campus, seven, seven + 45 * kMinute),
            seven + 45 * kMinute);
}

TEST(Campus, OpensNextTodayOrTomorrow) {
  const nanommo::campus::Campus campus = AtSeven();
  const int64_t seven = kMidnight + 19 * kHour;

  EXPECT_EQ(nanommo::NextOpening(campus, kMidnight + 12 * kHour), seven);
  // Once it's opened, the next is tomorrow's.
  EXPECT_EQ(nanommo::NextOpening(campus, seven), seven + 24 * kHour);
  EXPECT_EQ(nanommo::NextOpening(campus, seven + 2 * kHour),
            seven + 24 * kHour);
}

TEST(Campus, HasABaseForEachFactionInIt) {
  const nanommo::campus::Campus campus = Parsed(
      "openings { hour: 19 } minutes: 30 "
      "bases { faction: 1 x: 0 z: -40 } bases { faction: 2 x: 34.6 }");

  ASSERT_TRUE(nanommo::BaseOf(campus, 1).has_value());
  EXPECT_FLOAT_EQ(nanommo::BaseOf(campus, 1)->z, -40.0f);
  EXPECT_FLOAT_EQ(nanommo::BaseOf(campus, 2)->x, 34.6f);
  EXPECT_EQ(nanommo::BaseOf(campus, 3), std::nullopt);
  EXPECT_EQ(nanommo::BaseOf(campus, 0), std::nullopt);
}

TEST(Campus, RefusesStandardsThatDontAddUp) {
  const auto campus = [](std::string_view points) {
    return nanommo::ParseCampus(
               absl::StrCat("openings { hour: 19 } minutes: 30 ", points))
        .status();
  };
  EXPECT_TRUE(campus("points { id: 1 name: \"Eagle\" } "
                     "points { id: 2 name: \"Wolf\" }")
                  .ok());
  EXPECT_EQ(campus("points { name: \"Eagle\" }").message(),
            "Campus Martius has a standard without an id or a name");
  EXPECT_EQ(campus("points { id: 1 }").message(),
            "Campus Martius has a standard without an id or a name");
  EXPECT_EQ(campus("points { id: 1 name: \"Eagle\" } "
                   "points { id: 1 name: \"Wolf\" }")
                .message(),
            "Campus Martius has two standards with the id 1");
}

TEST(Campus, FindsEachStandardByItsId) {
  const nanommo::campus::Campus campus = Parsed(
      "openings { hour: 19 } minutes: 30 "
      "points { id: 1 name: \"Eagle\" } "
      "points { id: 4 name: \"Boar\" x: -24.2 }");

  ASSERT_NE(nanommo::PointOf(campus, 4), nullptr);
  EXPECT_EQ(nanommo::PointOf(campus, 4)->name(), "Boar");
  EXPECT_FLOAT_EQ(nanommo::PointOf(campus, 4)->x(), -24.2f);
  EXPECT_EQ(nanommo::PointOf(campus, 2), nullptr);
}

TEST(Campus, OpensItsLobbiesBeforeTheFight) {
  // Half an hour of lobbies from seven, then half an hour of fighting.
  const nanommo::campus::Campus campus =
      Parsed("openings { hour: 19 minute: 0 } minutes: 30 lobby_minutes: 30");
  const int64_t seven = kMidnight + 19 * kHour;

  EXPECT_EQ(nanommo::OpeningAt(campus, seven - 1), std::nullopt);
  for (const int64_t now : {seven, seven + 29 * kMinute, seven + 45 * kMinute,
                            seven + 60 * kMinute - 1}) {
    const std::optional<nanommo::Opening> opening =
        nanommo::OpeningAt(campus, now);
    ASSERT_TRUE(opening.has_value()) << now - seven;
    EXPECT_EQ(opening->fights, seven + 30 * kMinute);
    EXPECT_EQ(opening->closes, seven + 60 * kMinute);
  }
  EXPECT_EQ(nanommo::OpeningAt(campus, seven + 60 * kMinute), std::nullopt);
  EXPECT_EQ(nanommo::ClosesAt(campus, seven + 45 * kMinute),
            seven + 60 * kMinute);

  // Without lobbies, the fight starts as it opens, which 0 says.
  const std::optional<nanommo::Opening> fight =
      nanommo::OpeningAt(AtSeven(), seven);
  ASSERT_TRUE(fight.has_value());
  EXPECT_EQ(fight->fights, 0);
  EXPECT_EQ(fight->closes, seven + 30 * kMinute);
}

TEST(Campus, AnAdminCallsItsLobbiesAndFightOpen) {
  const nanommo::campus::Campus campus = AtSeven();
  const int64_t noon = kMidnight + 12 * kHour;

  // Called at noon for five minutes of lobbies and ten of fighting.
  const nanommo::Opening called{.fights = noon + 5 * kMinute,
                                .closes = noon + 15 * kMinute};
  const std::optional<nanommo::Opening> opening =
      nanommo::OpeningAt(campus, noon, called);
  ASSERT_TRUE(opening.has_value());
  EXPECT_EQ(opening->fights, called.fights);
  EXPECT_EQ(opening->closes, called.closes);
  EXPECT_EQ(nanommo::OpeningAt(campus, called.closes, called), std::nullopt);
}

TEST(Campus, RefusesLobbiesAndAFightLongerThanADay) {
  const auto campus = [](std::string_view fields) {
    return nanommo::ParseCampus(fields).status();
  };
  EXPECT_TRUE(
      campus("openings { hour: 19 } minutes: 720 lobby_minutes: 720").ok());
  EXPECT_EQ(
      campus("openings { hour: 19 } minutes: 721 lobby_minutes: 720").message(),
      "Campus Martius is open for no minutes, or for more than a day");
  EXPECT_EQ(campus("openings { hour: 19 } lobby_minutes: 30").message(),
            "Campus Martius is open for no minutes, or for more than a day");
}
