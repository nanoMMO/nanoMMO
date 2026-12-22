#include "client/render/glsl.h"

#include <fstream>
#include <sstream>
#include <string>

#include "gtest/gtest.h"

namespace {
TEST(Glsl, TheBuildEmbedsEachShaderFileAsItIs) {
  std::ifstream file(NANOMMO_SHADERS "/world.frag", std::ios::binary);
  std::stringstream text;
  text << file.rdbuf();
  ASSERT_NE(nanommo::EmbeddedGlsl("world.frag"), nullptr);
  EXPECT_EQ(nanommo::EmbeddedGlsl("world.frag"), text.str());
  EXPECT_EQ(nanommo::EmbeddedGlsl("nowhere.frag"), nullptr);
}

TEST(Glsl, AnIncludeLineBecomesTheFileItNames) {
  const char* wires = nanommo::EmbeddedGlsl("wires.glsl");
  ASSERT_NE(wires, nullptr);

  const std::string whole =
      nanommo::WithIncludes("before\n#include \"wires.glsl\"\nafter\n");

  EXPECT_EQ(whole, std::string("before\n") + wires + "\nafter\n");
}

TEST(Glsl, EachIncludeLineOfASourceIsFilledIn) {
  const std::string wires = nanommo::EmbeddedGlsl("wires.glsl");

  const std::string whole = nanommo::WithIncludes(
      "#include \"wires.glsl\"\nbetween\n#include \"wires.glsl\"");

  EXPECT_EQ(whole, wires + "\nbetween\n" + wires);
}

TEST(Glsl, AnIncludeOfAFileThatIsMissingLeavesItsLineEmpty) {
  EXPECT_EQ(nanommo::WithIncludes("before\n#include \"nowhere.glsl\"\nafter"),
            "before\n\nafter");
}

TEST(Glsl, ASourceWithoutIncludesStaysAsItIs) {
  EXPECT_EQ(nanommo::WithIncludes("void main() {}\n"), "void main() {}\n");
}

TEST(Glsl, HasOneVersionWhenAShaderIncludesAnother) {
  const std::string whole = nanommo::WithIncludes(
      "#version 330\n#define MASONRY\n#include \"world.frag\"\n");
  EXPECT_TRUE(whole.starts_with("#version 330\n#define MASONRY\n"));
  EXPECT_EQ(whole.find("#version", 1), std::string::npos);
  EXPECT_NE(whole.find("Stonework Lay("), std::string::npos);
  EXPECT_NE(whole.find("void main()"), std::string::npos);
}

}  // namespace
