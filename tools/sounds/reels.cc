#include "tools/sounds/reels.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>  // NOLINT(build/c++17)
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/strings/str_cat.h"

#include "client/figures/topple.h"
#include "client/sound/audio.h"
#include "client/sound/collapse.h"
#include "client/sound/foley.h"
#include "client/sound/impacts.h"
#include "client/sound/loot.h"
#include "client/sound/mixer.h"
#include "client/sound/pyrotechnics.h"
#include "client/sound/recordings.h"
#include "client/sound/swings.h"
#include "client/sound/synth.h"
#include "tools/sounds/stage.h"

namespace nanommo::sounds {

namespace {

using Act = Stage::Act;

constexpr uint32_t kSword = 1;

Stereo Played(Mixer& mixer, float seconds) {
  const auto length = static_cast<std::size_t>(SamplesIn(seconds));
  Stereo mix = {.left = Samples(length), .right = Samples(length)};
  mixer.Fill(mix.left, mix.right);
  return mix;
}

// Four hits at 1 Hz with rising weight. Swings alone without a material.
Stereo Hits(Arm arm, std::optional<monsters::Material> material,
            uint32_t seed) {
  constexpr std::array<Weight, 4> kFour = {Weight::kLight, Weight::kLight,
                                           Weight::kHeavy, Weight::kFinal};
  constexpr std::array<float, 4> kVolumes = {0.68f, 0.68f, 0.84f, 1.0f};
  Mixer mixer;
  for (std::size_t i = 0; i < kFour.size(); ++i) {
    const float at = 0.35f + static_cast<float>(i);
    const uint32_t take = seed + static_cast<uint32_t>(i);
    mixer.Play({.take = Pack({.left = Swing(arm, take)}),
                .role = Role::kYourSkill,
                .in = at - kSwingPeak - kSwingLead,
                .volume = 0.3f});
    if (material) {
      mixer.Play(
          {.take = Pack({.left = Impact(arm, *material, kFour[i], take)}),
           .role = Role::kYourHit,
           .in = at,
           .volume = kVolumes[i],
           .away = 1.5f});
    }
  }
  return Played(mixer, 4.2f);
}

uint32_t KindNamed(const Content& content, std::string_view name) {
  for (const auto& [id, kind] : content.monsters.kinds) {
    if (kind.name() == name) {
      return id;
    }
  }
  return 0;
}

Stereo Steps(const Content& content, Ground ground, bool run) {
  const Stage stage(
      content, {{.id = 1,
                 .you = true,
                 .weapon = kSword,
                 .acts = {{.kind = Act::Kind::kGo, .x = 60.0f, .run = run}}}});
  return Render(content, stage, ground, 6.0f);
}

// Walks or runs past the listener at 3 m, from `from` meters along its path.
Stereo Pass(const Content& content, std::string_view name, bool run,
            float from) {
  const Stage stage(
      content,
      {{.id = 1, .you = true},
       {.id = 1,
        .monster = true,
        .kind = KindNamed(content, name),
        .x = from,
        .z = -3.0f,
        .acts = {
            {.kind = Act::Kind::kGo, .x = 30.0f, .z = -3.0f, .run = run}}}});
  return Render(content, stage, Ground::kGrass, 6.5f);
}

// Basic attack combos, the last blow of which can kill.
Stereo Combo(const Content& content, std::string_view target, int combos,
             bool kills) {
  Stage::Actor you = {.id = 1, .you = true, .weapon = kSword};
  const items::Weapon& sword = content.items.by_id.at(kSword).weapon();
  const float swing = static_cast<float>(sword.swing_ms()) / 1000.0f;
  float at = 0.1f;
  float lands = 0.0f;
  for (int time = 0; time < combos; ++time) {
    for (uint32_t id = content.skills.attack; id != 0;) {
      const skills::Skill& skill = content.skills.by_id.at(id);
      you.acts.push_back(
          {.from = at, .kind = Act::Kind::kCast, .skill = id, .target = 1});
      lands = at + BeatsOf(skill, &sword).back().at;
      at += swing * skill.effect().pace();
      id = skill.next() == content.skills.attack ? 0 : skill.next();
    }
  }
  you.acts.push_back({.from = at});
  Stage::Actor monster = {.id = 1,
                          .monster = true,
                          .kind = KindNamed(content, target),
                          .z = -1.6f,
                          .acts = {{.from = 0.0f}}};
  if (kills) {
    monster.acts.push_back(
        {.from = lands + Stage::kStep, .kind = Act::Kind::kDie});
  }
  const Stage stage(content, {you, monster});
  return Render(content, stage, Ground::kGrass,
                kills ? lands + 3.0f : at + 0.8f);
}

Stereo Cast(const Content& content, uint32_t skill) {
  const Stage stage(content, {{.id = 1,
                               .you = true,
                               .weapon = kSword,
                               .acts = {{.from = 0.1f,
                                         .kind = Act::Kind::kCast,
                                         .skill = skill,
                                         .target = 1}}},
                              {.id = 1,
                               .monster = true,
                               .kind = KindNamed(content, "Wild Horse"),
                               .z = -1.6f}});
  return Render(content, stage, Ground::kGrass, 4.0f);
}

}  // namespace

std::vector<Reel> Reels(const Content& content) {
  constexpr std::array<std::string_view, kArms.size()> kArmNames = {
      "sword", "greatsword", "spear", "axe", "hammer", "staff", "fist"};
  constexpr std::array<std::pair<monsters::Material, std::string_view>, 3>
      kHardNames = {{{monsters::BONE, "bone"},
                     {monsters::PLATE, "armor"},
                     {monsters::STONE, "stone"}}};
  constexpr std::array<std::string_view, kGrounds.size()> kGroundNames = {
      "grass", "sand", "rock", "snow", "ash", "stone", "water", "wood"};
  std::vector<Reel> reels;
  for (const Arm arm : kArms) {
    const std::string_view name = kArmNames[static_cast<std::size_t>(arm)];
    const uint32_t seed = 100 * (static_cast<uint32_t>(arm) + 1);
    reels.push_back({absl::StrCat("miss-", name),
                     [=] { return Hits(arm, std::nullopt, seed); }});
    for (const auto& [material, on] : kHardNames) {
      reels.push_back({absl::StrCat("hit-", name, "-", on),
                       [=, hard = material] { return Hits(arm, hard, seed); }});
    }
  }
  for (const Ground ground : kGrounds) {
    for (const bool run : {false, true}) {
      reels.push_back(
          {absl::StrCat("steps-",
                        kGroundNames[static_cast<std::size_t>(ground)],
                        run ? "-run" : "-walk"),
           [&content, ground, run] { return Steps(content, ground, run); }});
    }
  }
  for (const auto& [id, skill] : content.skills.by_id) {
    if (!skill.look().fx().empty() && !skill.effect().weapon()) {
      reels.push_back({absl::StrCat("skill-", FileNameOf(skill.name())),
                       [&content, id = id] { return Cast(content, id); }});
    }
  }
  reels.push_back({"pick-up", [] {
                     Stereo reel;
                     for (uint32_t take = 1; take <= 3; ++take) {
                       Mix(reel.left, PickUp(take), 0.8f * (take - 1), 1.0f);
                     }
                     reel.right = reel.left;
                     return reel;
                   }});
  for (const auto& [name, make] : {std::pair{"firework-liftoff", &Liftoff},
                                   std::pair{"firework-burst", &ShellBurst},
                                   std::pair{"firework-sparkles", &Sparkles}}) {
    reels.push_back({name, [make = make] {
                       Stereo reel;
                       for (uint32_t take = 1; take <= 3; ++take) {
                         Mix(reel.left, make(take), 3.5f * (take - 1), 1.0f);
                       }
                       reel.right = reel.left;
                       return reel;
                     }});
  }
  reels.push_back({"tower-collapse", [] {
                     Stereo reel;
                     for (uint32_t take = 1; take <= 3; ++take) {
                       Mix(reel.left, Collapse(take, Topple::kDown),
                           4.5f * (take - 1), 1.0f);
                     }
                     reel.right = reel.left;
                     return reel;
                   }});
  reels.push_back({"hooves-grass-gallop",
                   [&] { return Pass(content, "Wild Horse", true, -20.0f); }});
  reels.push_back({"bones-grass-walk",
                   [&] { return Pass(content, "Skeleton", false, -5.0f); }});
  for (const auto& [name, kind] :
       {std::pair{"skeleton", "Skeleton"}, std::pair{"hound", "Bone Hound"},
        std::pair{"colossus", "Bone Colossus"}}) {
    reels.push_back(
        {absl::StrCat("bones-fall-", name),
         [&content, kind = kind] { return Combo(content, kind, 1, true); }});
  }
  for (const auto& [kind, on] :
       {std::pair{"Wild Horse", "animal"}, std::pair{"Skeleton", "bone"},
        std::pair{"Living Armor", "armor"}}) {
    reels.push_back({absl::StrCat("combo-sword-", on), [&content, kind = kind] {
                       return Combo(content, kind, 2, false);
                     }});
  }
  reels.push_back({"fight-20s", [&] {
                     return Render(content,
                                   Stage(content, MeadowsFight(content)),
                                   Ground::kGrass, 20.0f);
                   }});
  return reels;
}

bool Write(const std::vector<Reel>& reels, const std::string& folder) {
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  if (error) {
    return false;
  }
  SetTraceLogLevel(LOG_WARNING);
  for (const Reel& reel : reels) {
    const Stereo sound = reel.make();
    std::vector<float> both = Interleaved(sound.left, sound.right);
    if (!ExportWave({.frameCount = static_cast<unsigned int>(sound.left.size()),
                     .sampleRate = kRate,
                     .sampleSize = 32,
                     .channels = 2,
                     .data = both.data()},
                    absl::StrCat(folder, "/", reel.name, ".wav").c_str())) {
      return false;
    }
  }
  return true;
}

}  // namespace nanommo::sounds
