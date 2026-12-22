#include "client/sound/skill_sounds.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "client/render/spread.h"

namespace nanommo {

namespace {

// Little, or a long skill's blows would sound early or late.
constexpr float kPitch = 0.02f;
constexpr float kVolume = 0.1f;
constexpr float kStruckPitch = 0.1f;
constexpr float kStruckVolume = 0.25f;

// Of those of others, next to your own.
constexpr float kOthers = 0.6f;
constexpr float kStruckLevel = 0.8f;

// Below it a sound is lost under the others, and is left out.
constexpr float kFaintest = 0.01f;

// A designed skill's modifier doesn't change its sound.
uint32_t SoundsLike(uint32_t skill) {
  return (skill & kDesigned) != 0 ? skill & ~0xFFu : skill;
}

bool ShowsOnTarget(const skills::Skill& skill) {
  return std::ranges::any_of(skill.look().fx(), [](const skills::Fx& fx) {
    return fx.at() == skills::Fx::TARGET;
  });
}

/// How far a swing is through the run it's in, from 0 to 1.
float ShareOfRun(const SkillTable& skills, uint32_t swing) {
  std::vector<uint32_t> run;
  for (uint32_t id = skills.attack; id != 0 && !std::ranges::contains(run, id);
       id = skills.by_id.at(id).next()) {
    run.push_back(id);
  }
  const auto found = std::ranges::find(run, swing);
  if (found == run.end() || run.size() < 2) {
    return 0.0f;
  }
  return static_cast<float>(found - run.begin()) /
         static_cast<float>(run.size() - 1);
}

}  // namespace

// Sounds at once add up by the root of how many there are.
float Crowd::Join() {
  crowd_ += 1.0f;
  return 1.0f / std::sqrt(crowd_);
}

void Crowd::Update(float seconds) {
  // In seconds, for about two thirds of them to be over.
  constexpr float kOver = 0.6f;
  crowd_ *= std::exp(-seconds / kOver);
}

SkillSounds::SkillSounds(const SkillTable& skills)
    : variety_(1, kPitch, kVolume),
      struck_variety_(2, kStruckPitch, kStruckVolume) {
  for (const auto* table : {&skills.by_id, &skills.designs}) {
    for (const auto& [id, skill] : *table) {
      if (!skill.look().fx().empty() && SoundsLike(id) == id) {
        Add(skills, skill);
      }
    }
  }
  Make();
  for (std::size_t substance = 0; substance < kSubstances.size(); ++substance) {
    for (int take = 0; take < kStruckTakes; ++take) {
      const Samples struck =
          Struck(kSubstances[substance], static_cast<uint32_t>(clips_.size()));
      struck_[substance].push_back(clips_.size());
      clips_.push_back({.left = struck, .right = struck});
    }
  }
}

void SkillSounds::Add(const SkillTable& skills, const skills::Skill& skill) {
  if (skill.effect().weapon()) {
    const float run = ShareOfRun(skills, skill.id());
    for (const Arm arm : kArms) {
      Add(skill, {.arm = arm, .run = run}, kTakes, true);
      if (skill.id() == skills.attack) {
        // A monster's swing, as we see no target of its own.
        Add(skill, {.arm = arm, .target = false, .run = run}, 0, true);
      }
    }
    return;
  }
  Add(skill, {}, (skill.id() & kDesigned) != 0 ? 1 : kTakes, true);
  if (ShowsOnTarget(skill) && !NeedsTarget(skill.effect())) {
    Add(skill, {.target = false}, 1, false);
  }
}

void SkillSounds::Add(const skills::Skill& skill, const Manner& manner,
                      int clear, bool muffled) {
  Takes& takes = takes_[{skill.id(), manner.arm, manner.target}];
  takes.blows = BlowsOf(skill);
  for (int take = 0; take < std::max(clear, 1); ++take) {
    Job job = {.skill = &skill,
               .manner = manner,
               .seed = 31u * skill.id() + static_cast<uint32_t>(take)};
    if (take < clear) {
      job.clear = clips_.size();
      takes.clear.push_back(clips_.size());
      clips_.emplace_back();
    }
    if (take == 0 && muffled) {
      job.muffled = clips_.size();
      takes.muffled = clips_.size();
      clips_.emplace_back();
    }
    jobs_.push_back(job);
  }
}

void SkillSounds::Make() {
  Spread(static_cast<int>(jobs_.size()), [&](int at) {
    const Job& job = jobs_[static_cast<std::size_t>(at)];
    Stereo sound = SkillSound(*job.skill, job.manner, job.seed);
    if (job.muffled) {
      clips_[*job.muffled] = Muffled(sound);
    }
    if (job.clear) {
      clips_[*job.clear] = std::move(sound);
    }
  });
  jobs_.clear();
}

std::vector<Stereo> SkillSounds::TakeClips() {
  return std::exchange(clips_, {});
}

const SkillSounds::Takes* SkillSounds::Find(const SkillUse& use) const {
  for (const bool target : {use.target, !use.target}) {
    for (const Arm arm : {use.arm, Arm::kSword}) {
      const auto found = takes_.find({SoundsLike(use.skill), arm, target});
      if (found != takes_.end() &&
          (use.yours ? !found->second.clear.empty()
                     : found->second.muffled.has_value())) {
        return &found->second;
      }
    }
  }
  return nullptr;
}

std::vector<Cue> SkillSounds::CuesOf(const SkillUse& use, Heard heard) {
  const Takes* takes = Find(use);
  if (takes == nullptr || heard.volume <= 0.0f) {
    return {};
  }
  if (!use.yours) {
    heard.volume *= kOthers * crowd_.Join();
  }
  if (heard.volume < kFaintest) {
    return {};
  }
  const Variety::Take take =
      variety_.Next(use.yours ? static_cast<int>(takes->clear.size()) : 1);
  std::vector<Cue> cues = {
      {.clip = use.yours ? takes->clear[static_cast<std::size_t>(take.take)]
                         : *takes->muffled,
       .in = use.in,
       .heard = {.volume = heard.volume * take.volume, .pan = heard.pan},
       .pitch = take.pitch}};
  if (use.yours && use.target && use.substance) {
    AddStruck(*takes, *use.substance, cues);
  }
  return cues;
}

void SkillSounds::AddStruck(const Takes& takes, Substance substance,
                            std::vector<Cue>& cues) {
  const Cue skill = cues.front();
  const std::vector<std::size_t>& struck =
      struck_[static_cast<std::size_t>(substance)];
  for (const float blow : takes.blows) {
    const Variety::Take take =
        struck_variety_.Next(static_cast<int>(struck.size()));
    cues.push_back(
        {.clip = struck[static_cast<std::size_t>(take.take)],
         .in = skill.in + blow / skill.pitch,
         .heard = {.volume = skill.heard.volume * kStruckLevel * take.volume,
                   .pan = skill.heard.pan},
         .pitch = take.pitch});
  }
}

}  // namespace nanommo
