#include "client/ui/looks/chart.h"

#include <cstdint>
#include <vector>

#include "gtest/gtest.h"

#include "client/figures/animator.h"

namespace {

using nanommo::Figure;
using nanommo::looks::ChartMarks;
using nanommo::looks::Comrade;

Figure At(uint32_t id, float x) {
  Figure figure;
  figure.id = id;
  figure.position = {x, 0.0f, 0.0f};
  return figure;
}

}  // namespace

TEST(Chart, ShowsThePartyAloneOfThePlayersInSight) {
  std::vector<Figure> figures = {At(1, 0.0f), At(2, 10.0f), At(3, 20.0f)};
  figures[0].you = true;
  const ChartMarks marks{
      .party = {{.id = 1, .name = "Ada"},
                {.id = 3, .name = "Bob", .at = {.x = 17.0f, .z = 0.0f}}}};
  const std::vector<Comrade> shown = nanommo::looks::ComradesOn(figures, marks);
  ASSERT_EQ(shown.size(), 1u);
  EXPECT_EQ(shown[0].name, "Bob");
  EXPECT_FLOAT_EQ(shown[0].at.x, 20.0f);
}

TEST(Chart, ShowsThePartyOutOfSightInTheSameLand) {
  const ChartMarks marks{
      .land = 1,
      .party = {
          {.id = 4, .name = "Cy", .land = 1, .at = {.x = 200.0f, .z = 5.0f}},
          {.id = 5, .name = "Di", .land = 2, .at = {.x = 9.0f, .z = 9.0f}}}};
  const std::vector<Comrade> shown = nanommo::looks::ComradesOn({}, marks);
  ASSERT_EQ(shown.size(), 1u);
  EXPECT_EQ(shown[0].id, 4u);
  EXPECT_FLOAT_EQ(shown[0].at.x, 200.0f);
}

TEST(Chart, TellsAMonsterWithTheIdOfAPlayerApart) {
  std::vector<Figure> figures = {At(6, 50.0f)};
  figures[0].monster = true;
  const ChartMarks marks{
      .party = {{.id = 6, .name = "Eve", .at = {.x = 8.0f, .z = 0.0f}}}};
  const std::vector<Comrade> shown = nanommo::looks::ComradesOn(figures, marks);
  ASSERT_EQ(shown.size(), 1u);
  EXPECT_FLOAT_EQ(shown[0].at.x, 8.0f);
}
