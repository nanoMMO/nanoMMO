// Up and down pick a sound, Space plays a new take. With a folder, writes the
// sounds as WAV files.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"

#include "client/figures/characters.h"
#include "client/platform/window.h"
#include "client/sound/audio.h"
#include "client/sound/foley.h"
#include "client/sound/strikes.h"
#include "client/sound/synth.h"
#include "common/content/content.h"
#include "common/terrain/lands.h"
#include "tools/sounds/reels.h"

namespace {

using nanommo::sounds::Entry;

constexpr std::array<const char*, 7> kGroundNames = {
    "grass", "sand", "rock", "snow", "ash", "stone", "water"};

nanommo::Stereo Both(const nanommo::Samples& one) {
  return {.left = one, .right = one};
}

std::vector<Entry> Entries(const nanommo::SkillTable& skills) {
  std::vector<Entry> entries;
  entries.reserve(nanommo::kGrounds.size() + skills.by_id.size() + 5 +
                  nanommo::Lands().size());
  for (const nanommo::Ground ground : nanommo::kGrounds) {
    entries.push_back(
        {absl::StrCat("Step on ", kGroundNames[static_cast<int>(ground)]),
         [ground](uint32_t seed) {
           return Both(nanommo::Step(ground, seed));
         }});
  }
  for (const bool drawn : {false, true}) {
    entries.push_back(
        {drawn ? "Drawing a weapon" : "Stowing a weapon",
         [drawn](uint32_t seed) { return Both(nanommo::Slide(drawn, seed)); }});
  }
  for (const bool gold : {false, true}) {
    entries.push_back(
        {gold ? "Picking up gold" : "Picking up an item",
         [gold](uint32_t seed) { return Both(nanommo::PickUp(gold, seed)); }});
  }
  for (const auto& [id, skill] : skills.by_id) {
    if (skill.look().fx().empty()) {
      continue;
    }
    // With a target, so that the fx at the target sounds too.
    entries.push_back({skill.name(), [skill](uint32_t seed) {
                         return nanommo::SkillSound(skill, {}, seed);
                       }});
  }
  entries.push_back({"Going through a gate", [](uint32_t seed) {
                       return Both(nanommo::Departure(seed));
                     }});
  for (int land = 0; land < static_cast<int>(nanommo::Lands().size()); ++land) {
    entries.push_back(
        {absl::StrCat("Arriving in the ", nanommo::Lands()[land].name),
         [land](uint32_t) { return Both(nanommo::Arrival(land)); }});
  }
  return entries;
}

// Minimum and maximum sample per column.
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
  const std::vector<Entry> entries = Entries(content->skills);
  if (argc > 1) {
    if (!nanommo::sounds::Write(*content, entries, argv[1])) {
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

  int picked = 0;
  uint32_t seed = 0;
  nanommo::Stereo shown;
  std::unique_ptr<nanommo::Clip> playing;
  while (!(*window)->ShouldClose()) {
    if (IsKeyPressed(KEY_DOWN)) {
      picked = (picked + 1) % static_cast<int>(entries.size());
    }
    if (IsKeyPressed(KEY_UP)) {
      picked = (picked + static_cast<int>(entries.size()) - 1) %
               static_cast<int>(entries.size());
    }
    if (IsKeyPressed(KEY_SPACE)) {
      shown = entries[picked].make(++seed);
      if (audio.ok()) {
        playing = nanommo::Clip::Load(**audio, shown, 1);
        playing->Play(1.0f, 0.0f, 1.0f);
      }
    }

    BeginDrawing();
    ClearBackground({18, 20, 26, 255});
    for (std::size_t i = 0; i < entries.size(); ++i) {
      const int y = 20 + 22 * static_cast<int>(i);
      const bool here = static_cast<int>(i) == picked;
      if (here) {
        DrawRectangle(12, y - 3, 300, 22, {179, 18, 42, 255});
      }
      DrawText(entries[i].name.c_str(), 20, y, 18, here ? WHITE : LIGHTGRAY);
    }
    DrawWave(shown.left, {340.0f, 60.0f, 600.0f, 420.0f}, {255, 140, 90, 255});
    DrawText(absl::StrCat(entries[picked].name, ", take ", seed).c_str(), 340,
             20, 20, WHITE);
    DrawText(
        absl::StrCat(static_cast<float>(shown.left.size()) / nanommo::kRate,
                     " seconds")
            .c_str(),
        340, 492, 18, GRAY);
    EndDrawing();
  }
  return 0;
}
