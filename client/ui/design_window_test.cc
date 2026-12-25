#include "client/ui/design_window.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>

#include "absl/strings/ascii.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/skills.h"

TEST(DesignWindow, SuggestsANameThatTheServerTakesForEachDesign) {
  const nanommo::SkillTable skills =
      nanommo::ReadContent(NANOMMO_CONTENT)->skills;
  std::set<std::string> names;
  for (const auto& [id, skill] : skills.designs) {
    const auto modifier = skills.parts.find(id & 0xFF);
    const std::string name = nanommo::SuggestedName(
        skills.parts.at(id >> 16 & 0xFF), skills.parts.at(id >> 8 & 0xFF),
        modifier != skills.parts.end() ? &modifier->second : nullptr);
    EXPECT_GE(name.size(), 3u);
    EXPECT_LE(name.size(), 20u) << name;
    EXPECT_TRUE(std::ranges::all_of(name, [](char c) {
      return c == ' ' || absl::ascii_isalpha(static_cast<unsigned char>(c));
    })) << name;
    names.insert(name);
  }
  EXPECT_TRUE(names.contains("Fire Bolt of Reach"));
  EXPECT_TRUE(names.contains("Bolt of Reach"));
}
