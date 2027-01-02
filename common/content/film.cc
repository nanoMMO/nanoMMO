#include "common/content/film.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "absl/strings/str_cat.h"

#include "common/content/text.h"
#include "common/terrain/lands.h"

namespace nanommo::cinema {

namespace {

// Seconds before a line, and after the last one.
constexpr float kBreath = 0.4f;
constexpr float kAfter = 0.6f;

// Seconds, to forgive the rounding of times in a file.
constexpr float kRounding = 0.001f;

bool HasPlayer(const Shot& shot, uint32_t id) {
  return std::ranges::contains(shot.players(), id, &Player::id);
}

}  // namespace

float ReadingTime(std::string_view text) {
  constexpr float kNotice = 1.2f;
  constexpr float kLetters = 14.0f;
  return kNotice + static_cast<float>(text.size()) / kLetters;
}

absl::Status SetTimes(Shot& shot) {
  float free = shot.fade_in();
  for (Line& line : *shot.mutable_lines()) {
    if (line.text().empty()) {
      return absl::InvalidArgumentError(
          absl::StrCat(shot.id(), " has a line without text"));
    }
    if (!line.has_at()) {
      line.set_at(free + kBreath);
    }
    if (line.at() < free - kRounding && &line != &shot.lines(0)) {
      return absl::InvalidArgumentError(
          absl::StrCat(shot.id(), " has a line at ", line.at(),
                       " s, while the one before is there until ", free, " s"));
    }
    if (line.lasts() <= 0.0f) {
      line.set_lasts(ReadingTime(line.text()));
    }
    free = line.at() + line.lasts();
  }
  if (shot.seconds() <= 0.0f) {
    if (shot.lines().empty()) {
      return absl::InvalidArgumentError(
          absl::StrCat(shot.id(), " has neither seconds nor lines"));
    }
    shot.set_seconds(free + kAfter + shot.fade_out());
  }
  if (!shot.lines().empty() && free > shot.seconds() + kRounding) {
    return absl::InvalidArgumentError(
        absl::StrCat(shot.id(), " is over at ", shot.seconds(),
                     " s, before the last line at ", free, " s"));
  }
  return absl::OkStatus();
}

absl::Status CheckCamera(const Shot& shot) {
  if (shot.has_portrait()) {
    const Portrait& portrait = shot.portrait();
    const bool there =
        portrait.npc() != 0
            ? std::cmp_less_equal(portrait.npc(), shot.npcs_size())
            : HasPlayer(shot, portrait.player());
    return there ? absl::OkStatus()
                 : absl::InvalidArgumentError(absl::StrCat(
                       shot.id(), " has a portrait of nobody in the shot"));
  }
  if (shot.has_shoulder() || shot.has_follow()) {
    const uint32_t player =
        shot.has_shoulder() ? shot.shoulder().player() : shot.follow().player();
    return HasPlayer(shot, player) ? absl::OkStatus()
                                   : absl::InvalidArgumentError(absl::StrCat(
                                         shot.id(), " has no player ", player,
                                         " for the camera to look over"));
  }
  if (shot.camera().empty() && !shot.has_orbit()) {
    return absl::InvalidArgumentError(
        absl::StrCat(shot.id(), " has no camera"));
  }
  return absl::OkStatus();
}

absl::StatusOr<Film> ReadFilm(const std::string& path) {
  const absl::StatusOr<std::string> text = ReadFile(path);
  if (!text.ok()) {
    return text.status();
  }
  Film film;
  if (const absl::Status parsed = ParseText(*text, film); !parsed.ok()) {
    return absl::InvalidArgumentError(
        absl::StrCat(path, ": ", parsed.message()));
  }
  for (Shot& shot : *film.mutable_shots()) {
    if (!IsLand(shot.land())) {
      return absl::InvalidArgumentError(
          absl::StrCat(shot.id(), ": no land called ", shot.land()));
    }
    if (const absl::Status camera = CheckCamera(shot); !camera.ok()) {
      return camera;
    }
    if (const absl::Status times = SetTimes(shot); !times.ok()) {
      return times;
    }
  }
  return film;
}

}  // namespace nanommo::cinema
