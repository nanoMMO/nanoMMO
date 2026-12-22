#include "tools/sounds/reels.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>  // NOLINT(build/c++17)
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <raylib.h>
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/str_replace.h"

#include "client/sound/audio.h"
#include "client/sound/skill_sounds.h"
#include "client/sound/soundscape.h"
#include "client/sound/strikes.h"
#include "common/content/skills.h"

namespace nanommo::sounds {

namespace {

constexpr float kRest = 1.0f;
constexpr uint32_t kSword = 1;

bool WriteWave(const Stereo& sound, const std::string& path) {
  std::vector<float> both = Interleaved(sound.left, sound.right);
  return ExportWave({.frameCount = static_cast<unsigned int>(sound.left.size()),
                     .sampleRate = kRate,
                     .sampleSize = 32,
                     .channels = 2,
                     .data = both.data()},
                    path.c_str());
}

// As raylib resamples and pans it.
void MixIn(Samples& mix, const Samples& sound, float at, float volume,
           float share, float pitch) {
  const float level = volume * 0.5f * share * (3.0f - share * share);
  const auto start = static_cast<std::size_t>(SamplesIn(at));
  const auto length =
      static_cast<std::size_t>(static_cast<float>(sound.size()) / pitch);
  if (mix.size() < start + length) {
    mix.resize(start + length, 0.0f);
  }
  for (std::size_t i = 0; i < length; ++i) {
    const float from = static_cast<float>(i) * pitch;
    const auto a = static_cast<std::size_t>(from);
    if (a + 1 >= sound.size()) {
      break;
    }
    mix[start + i] +=
        level * std::lerp(sound[a], sound[a + 1], from - static_cast<float>(a));
  }
}

// The swings in their run, then what else hurts or heals, in the file's order.
std::vector<uint32_t> Fighting(const SkillTable& skills) {
  std::vector<uint32_t> ids;
  for (uint32_t id = skills.attack; id != 0; id = skills.by_id.at(id).next()) {
    ids.push_back(id);
  }
  for (const auto& [id, skill] : skills.by_id) {
    const bool fights =
        skill.effect().damage() > 0 || skill.effect().heal() > 0;
    if (fights && !skill.look().fx().empty()) {
      ids.push_back(id);
    }
  }
  return ids;
}

float CastSeconds(const Content& content, const skills::Skill& skill,
                  uint32_t weapon) {
  const skills::Effect& effect = skill.effect();
  if (!effect.weapon()) {
    return static_cast<float>(effect.cast_ms()) / 1000.0f;
  }
  const float swing =
      static_cast<float>(content.items.by_id.at(weapon).weapon().swing_ms());
  return swing * (effect.pace() > 0.0f ? effect.pace() : 1.0f) / 1000.0f;
}

/// The soundboard without a device, which plays into a mix.
class Mixdown {
 public:
  explicit Mixdown(const SkillTable& skills) : sounds_(skills) {}

  /// Call it in the order of the times, for the crowd to be right.
  void Use(const SkillUse& use, float at, Heard heard) {
    sounds_.Update(at - now_);
    now_ = at;
    for (const Cue& cue : sounds_.CuesOf(use, heard)) {
      const Stereo& clip = sounds_.clips()[cue.clip];
      const float right = (cue.heard.pan + 1.0f) / 2.0f;
      MixIn(mix_.left, clip.left, at + cue.in, cue.heard.volume, 1.0f - right,
            cue.pitch);
      MixIn(mix_.right, clip.right, at + cue.in, cue.heard.volume, right,
            cue.pitch);
    }
  }

  const Stereo& mix() const { return mix_; }

 private:
  SkillSounds sounds_;
  float now_ = 0.0f;
  Stereo mix_;
};

uint32_t Named(const SkillTable& skills, std::string_view name) {
  for (const auto& [id, skill] : skills.by_id) {
    if (skill.name() == name) {
      return id;
    }
  }
  return 0;
}

bool WriteSwordReel(const Content& content, const std::string& folder) {
  Mixdown mixdown(content.skills);
  std::ofstream order(folder + "/sword-order.txt");
  float at = 0.5f;
  for (const uint32_t id : Fighting(content.skills)) {
    const skills::Skill& skill = content.skills.by_id.at(id);
    order << absl::StrFormat("%6.2f  %s\n", at, skill.name());
    mixdown.Use({.skill = id,
                 .target = true,
                 .substance = Substance::kBone,
                 .yours = true},
                at, {});
    at += CastSeconds(content, skill, kSword) + kRest;
  }
  return order.good() && WriteWave(mixdown.mix(), folder + "/sword.wav");
}

// Each weapon's run of swings.
bool WriteWeaponReel(const Content& content, const std::string& folder) {
  constexpr std::array<const char*, kArms.size()> kNames = {
      "sword", "greatsword", "spear", "axe", "hammer", "staff"};
  Mixdown mixdown(content.skills);
  std::ofstream order(folder + "/weapons-order.txt");
  float at = 0.5f;
  for (const Arm arm : kArms) {
    order << absl::StrFormat("%6.2f  %s\n", at,
                             kNames[static_cast<std::size_t>(arm)]);
    for (uint32_t id = content.skills.attack; id != 0;
         id = content.skills.by_id.at(id).next()) {
      mixdown.Use({.skill = id,
                   .arm = arm,
                   .target = true,
                   .substance = Substance::kFlesh,
                   .yours = true},
                  at, {});
      at += CastSeconds(content, content.skills.by_id.at(id), kSword);
    }
    at += kRest;
  }
  return order.good() && WriteWave(mixdown.mix(), folder + "/weapons.wav");
}

bool WriteFight(const Content& content, const std::string& folder) {
  struct Turn {
    float at;
    SkillUse use;
    Heard heard;
  };
  std::vector<Turn> turns;
  float at = 0.3f;
  for (const std::string_view name :
       {"Strike", "Return Cut", "Overhead Cut", "Phantom Rush",
        "Tempest Flurry", "Kick", "Earthsplitter", "Skyrend",
        "Severing Moon"}) {
    const uint32_t id = Named(content.skills, name);
    turns.push_back({.at = at,
                     .use = {.skill = id,
                             .target = true,
                             .substance = Substance::kBone,
                             .yours = true},
                     .heard = {}});
    at += CastSeconds(content, content.skills.by_id.at(id), kSword);
  }
  // Two skeletons swing back from either side.
  const float end = at - 1.5f;
  const SkillUse swing = {.skill = content.skills.attack};
  for (float next = 0.9f; next < end; next += 0.9f) {
    turns.push_back(
        {.at = next, .use = swing, .heard = {.volume = 0.8f, .pan = -0.4f}});
    turns.push_back({.at = next + 0.37f,
                     .use = swing,
                     .heard = {.volume = 0.8f, .pan = 0.5f}});
  }
  std::ranges::sort(turns, {}, &Turn::at);
  Mixdown mixdown(content.skills);
  for (const Turn& turn : turns) {
    mixdown.Use(turn.use, turn.at, turn.heard);
  }
  return WriteWave(mixdown.mix(), folder + "/fight.wav");
}

}  // namespace

bool Write(const Content& content, const std::vector<Entry>& entries,
           const std::string& folder) {
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  if (error) {
    return false;
  }
  SetTraceLogLevel(LOG_WARNING);
  const auto started = std::chrono::steady_clock::now();
  const SkillSounds sounds(content.skills);
  const std::chrono::duration<float, std::milli> took =
      std::chrono::steady_clock::now() - started;
  std::size_t samples = 0;
  for (const Stereo& clip : sounds.clips()) {
    samples += clip.left.size();
  }
  std::cout << absl::StrFormat(
      "%d clips of %.0f s in all, made in %.0f ms\n", sounds.clips().size(),
      static_cast<float>(samples) / kRate, took.count());
  for (const Entry& entry : entries) {
    const std::string name =
        absl::StrReplaceAll(absl::AsciiStrToLower(entry.name), {{" ", "-"}});
    if (!WriteWave(entry.make(1), absl::StrCat(folder, "/", name, ".wav"))) {
      return false;
    }
  }
  return WriteSwordReel(content, folder) && WriteWeaponReel(content, folder) &&
         WriteFight(content, folder);
}

}  // namespace nanommo::sounds
