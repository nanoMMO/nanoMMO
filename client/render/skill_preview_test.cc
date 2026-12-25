#include "client/render/skill_preview.h"

#include <algorithm>
#include <memory>

#include <raylib.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/renderer.h"
#include "common/content/content.h"
#include "common/content/skills.h"

namespace {

/// Pixels in which the two differ.
int Difference(Texture2D one, Texture2D other) {
  const Image first = LoadImageFromTexture(one);
  const Image second = LoadImageFromTexture(other);
  int count = 0;
  for (int y = 0; y < first.height; ++y) {
    for (int x = 0; x < first.width; ++x) {
      count +=
          ColorIsEqual(GetImageColor(first, x, y), GetImageColor(second, x, y))
              ? 0
              : 1;
    }
  }
  UnloadImage(first);
  UnloadImage(second);
  return count;
}

/// Pixels with a figure on them, from the column `from` up to `to`.
int Drawn(Texture2D sheet, int from, int to) {
  const Image image = LoadImageFromTexture(sheet);
  int count = 0;
  for (int y = 0; y < image.height; ++y) {
    for (int x = from; x < to; ++x) {
      count += GetImageColor(image, x, y).a > 0 ? 1 : 0;
    }
  }
  UnloadImage(image);
  return count;
}

TEST(SkillPreview, PlaysTheSkillAndGoesBackToStandingWithoutOne) {
  constexpr float kFrame = 1.0f / 60.0f;
  constexpr int kSide = 380;
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::Renderer renderer(content);
  nanommo::SkillPreview standing(content);
  nanommo::SkillPreview casting(content);
  casting.Show(content.skills.designs.begin()->first);
  casting.Render(renderer, kFrame, kSide);
  EXPECT_EQ(casting.texture().width, kSide);
  EXPECT_GT(Drawn(casting.texture(), 0, kSide / 2), 200);
  EXPECT_GT(Drawn(casting.texture(), kSide / 2, kSide), 200);
  int most = 0;
  for (int frame = 0; frame < 40; ++frame) {
    standing.Render(renderer, kFrame, kSide);
    casting.Render(renderer, kFrame, kSide);
    most = std::max(most, Difference(standing.texture(), casting.texture()));
  }
  EXPECT_GT(most, 600);

  casting.Show(0);
  for (int frame = 0; frame < 300; ++frame) {
    standing.Render(renderer, kFrame, kSide);
    casting.Render(renderer, kFrame, kSide);
  }
  // They breathe in different phases.
  EXPECT_LT(Difference(standing.texture(), casting.texture()), most / 3);
}

}  // namespace
