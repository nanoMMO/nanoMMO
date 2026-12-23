// Player for the sound reels, with Up, Down and Space. With a folder as
// argument, exports them as WAV files.
#include <algorithm>
#include <cstddef>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"

#include "client/figures/characters.h"
#include "client/platform/window.h"
#include "client/sound/audio.h"
#include "client/sound/mixer.h"
#include "client/sound/synth.h"
#include "client/sound/takes.h"
#include "common/content/content.h"
#include "tools/sounds/reels.h"

namespace {

// Min-max waveform, one column per pixel.
void DrawWave(const nanommo::Samples& samples, Rectangle box, Color color) {
  DrawRectangleLinesEx(box, 1.0f, DARKGRAY);
  const float middle = box.y + box.height / 2.0f;
  DrawLineV({box.x, middle}, {box.x + box.width, middle}, DARKGRAY);
  if (samples.empty()) {
    return;
  }
  const int columns = static_cast<int>(box.width);
  for (int x = 0; x < columns; ++x) {
    const std::size_t from = samples.size() * x / columns;
    const std::size_t to =
        std::max(samples.size() * (x + 1) / columns, from + 1);
    float low = 0.0f;
    float high = 0.0f;
    for (std::size_t i = from; i < to && i < samples.size(); ++i) {
      low = std::min(low, samples[i]);
      high = std::max(high, samples[i]);
    }
    DrawLineV({box.x + x, middle - high * box.height / 2.0f},
              {box.x + x, middle - low * box.height / 2.0f}, color);
  }
}

}  // namespace

int main(int argc, char* argv[]) {
  const absl::StatusOr<nanommo::Content> content =
      nanommo::ReadContent(nanommo::ContentFolder());
  if (!content.ok()) {
    std::cerr << "nanommo sounds: " << content.status() << "\n";
    return 1;
  }
  const std::vector<nanommo::sounds::Reel> reels =
      nanommo::sounds::Reels(*content);
  if (argc > 1) {
    if (!nanommo::sounds::Write(reels, argv[1])) {
      std::cerr << "nanommo sounds: couldn't write to " << argv[1] << "\n";
      return 1;
    }
    return 0;
  }
  absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("nanoMMO sounds", 960, 540);
  if (!window.ok()) {
    std::cerr << "nanommo sounds: " << window.status() << "\n";
    return 1;
  }
  absl::StatusOr<std::unique_ptr<nanommo::AudioDevice>> audio =
      nanommo::AudioDevice::Create();
  if (!audio.ok()) {
    std::cerr << "nanommo sounds: " << audio.status() << "\n";
  }

  // Visible rows.
  constexpr int kRows = 22;
  int picked = 0;
  nanommo::Stereo shown;
  nanommo::Mixer mixer;
  std::unique_ptr<nanommo::Output> output;
  if (audio.ok()) {
    output = nanommo::Output::Open(**audio, mixer);
  }
  const int count = static_cast<int>(reels.size());
  while (!(*window)->ShouldClose()) {
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) {
      picked = (picked + 1) % count;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) {
      picked = (picked + count - 1) % count;
    }
    if (IsKeyPressed(KEY_SPACE)) {
      shown = reels[picked].make();
      mixer.Play({.take = nanommo::Pack(shown),
                  .role = nanommo::Role::kCall,
                  .volume = 0.7f,
                  .dry = true});
    }

    BeginDrawing();
    ClearBackground({18, 20, 26, 255});
    const int first =
        std::clamp(picked - kRows / 2, 0, std::max(count - kRows, 0));
    for (int row = 0; row < kRows && first + row < count; ++row) {
      const int y = 20 + 22 * row;
      const bool here = first + row == picked;
      if (here) {
        DrawRectangle(12, y - 3, 300, 22, {179, 18, 42, 255});
      }
      DrawText(reels[first + row].name.c_str(), 20, y, 18,
               here ? WHITE : LIGHTGRAY);
    }
    DrawWave(shown.left, {340.0f, 60.0f, 600.0f, 420.0f}, {255, 140, 90, 255});
    DrawText(reels[picked].name.c_str(), 340, 20, 20, WHITE);
    DrawText(
        absl::StrCat(static_cast<float>(shown.left.size()) / nanommo::kRate,
                     " seconds")
            .c_str(),
        340, 492, 18, GRAY);
    EndDrawing();
  }
  return 0;
}
