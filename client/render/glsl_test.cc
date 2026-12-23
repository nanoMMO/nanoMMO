#include "client/render/glsl.h"

#include <fstream>
#include <sstream>
#include <string>

#include <raylib.h>
#include <rlgl.h>
#include "gtest/gtest.h"

#include "client/platform/window.h"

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

TEST(Glsl, DiscardsInTheShaderOfWhatPartsAlone) {
  const std::string world = nanommo::EmbeddedGlsl("world.frag");
  const std::string whole =
      nanommo::WithIncludes(nanommo::EmbeddedGlsl("parting.frag"));
  EXPECT_TRUE(whole.starts_with("#version 330\n#define PARTING\n"));
  EXPECT_EQ(whole.find("#version", 1), std::string::npos);
  EXPECT_NE(whole.find("bool Parted("), std::string::npos);

  const std::size_t discards = world.find("discard;");
  ASSERT_NE(discards, std::string::npos);
  EXPECT_EQ(world.find("discard;", discards + 1), std::string::npos);
  EXPECT_EQ(world.rfind("#ifdef PARTING", discards),
            world.rfind("#if", discards));
  EXPECT_GT(world.rfind("#ifdef PARTING", discards),
            world.rfind("#endif", discards));
}

TEST(Glsl, EachShaderCompiles) {
  const auto window = nanommo::Window::Create(
      "test", 64, 64, nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const FilePathList files = LoadDirectoryFiles(NANOMMO_SHADERS);
  int compiled = 0;
  for (unsigned int i = 0; i < files.count; ++i) {
    const std::string name = GetFileName(files.paths[i]);
    const bool fragment = name.ends_with(".frag");
    if (!fragment && !name.ends_with(".vert")) {
      continue;
    }
    const char* source = nanommo::EmbeddedGlsl(name);
    ASSERT_NE(source, nullptr) << name;
    const unsigned int shader =
        rlLoadShader(nanommo::WithIncludes(source).c_str(),
                     fragment ? RL_FRAGMENT_SHADER : RL_VERTEX_SHADER);
    EXPECT_NE(shader, 0u) << name;
    rlUnloadShader(shader);
    ++compiled;
  }
  UnloadDirectoryFiles(files);
  EXPECT_GT(compiled, 40);
}

}  // namespace
