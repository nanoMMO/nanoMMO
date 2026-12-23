#include "client/sound/soundboard.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <utility>

namespace nanommo {

namespace {

constexpr float kStepPitch = 0.08f;
constexpr float kStepVolume = 0.3f;

constexpr float kStepLevel = 0.6f;
constexpr float kSlideLevel = 0.25f;

// How many can use one skill at once before the first of them is cut short.
constexpr int kSkillVoices = 3;

}  // namespace

Soundboard::Soundboard(const AudioDevice& device, const SkillTable& skills,
                       std::optional<Samples> departure)
    : slide_variety_(1, kStepPitch, kStepVolume),
      pick_up_variety_(2, kStepPitch, kStepVolume),
      skills_(skills) {
  for (const Ground ground : kGrounds) {
    Takes& takes = steps_[ground];
    for (int take = 0; take < kStepTakes; ++take) {
      const auto seed = static_cast<uint32_t>(
          static_cast<int>(ground) * kStepTakes + take + 1);
      takes.push_back(Clip::Load(device, nanommo::Step(ground, seed), 4));
    }
    step_varieties_.emplace(ground, Variety(static_cast<uint32_t>(ground),
                                            kStepPitch, kStepVolume));
  }
  for (const bool drawn : {false, true}) {
    for (uint32_t take = 1; take <= kSlideTakes; ++take) {
      slides_[drawn].push_back(
          Clip::Load(device, nanommo::Slide(drawn, take), 2));
    }
  }
  for (const bool gold : {false, true}) {
    for (uint32_t take = 1; take <= kSlideTakes; ++take) {
      pick_ups_[gold].push_back(
          Clip::Load(device, nanommo::PickUp(gold, take), 2));
    }
  }
  for (const Stereo& clip : skills_.TakeClips()) {
    skill_clips_.push_back(Clip::Load(device, clip, kSkillVoices));
  }
  // At the loudness of the sound it replaces.
  Samples made = nanommo::Departure(1);
  if (departure && Peak(*departure) > 0.0f) {
    Normalize(*departure, Peak(made));
    made = *std::move(departure);
  }
  departure_ = Clip::Load(device, made, 1);
  for (std::size_t land = 0; land < Lands().size(); ++land) {
    arrivals_.push_back(
        Clip::Load(device, nanommo::Arrival(static_cast<int>(land)), 1));
  }
  mention_ = Clip::Load(device, nanommo::Mention(), 1);
}

void Soundboard::Play(const Takes& takes, Variety& variety, Heard heard) {
  if (takes.empty() || heard.volume <= 0.0f) {
    return;
  }
  const Variety::Take take = variety.Next(static_cast<int>(takes.size()));
  takes[take.take]->Play(volume_ * heard.volume * take.volume, heard.pan,
                         take.pitch);
}

void Soundboard::Step(Ground ground, Heard heard) {
  heard.volume *= kStepLevel;
  Play(steps_.at(ground), step_varieties_.at(ground), heard);
}

void Soundboard::Slide(bool drawn, Heard heard) {
  heard.volume *= kSlideLevel;
  Play(slides_[drawn], slide_variety_, heard);
}

void Soundboard::Play(const Cue& cue) {
  skill_clips_[cue.clip]->Play(volume_ * cue.heard.volume, cue.heard.pan,
                               cue.pitch);
}

void Soundboard::Skill(const SkillUse& use, Heard heard) {
  for (const Cue& cue : skills_.CuesOf(use, heard)) {
    if (cue.in <= 0.0f) {
      Play(cue);
    } else {
      due_.push_back(cue);
    }
  }
}

void Soundboard::Update(float seconds) {
  skills_.Update(seconds);
  for (Cue& cue : due_) {
    cue.in -= seconds;
    if (cue.in <= 0.0f) {
      Play(cue);
    }
  }
  std::erase_if(due_, [](const Cue& cue) { return cue.in <= 0.0f; });
}

void Soundboard::Departure() { departure_->Play(volume_, 0.0f, 1.0f); }

void Soundboard::PickUp(bool gold) {
  Play(pick_ups_[gold], pick_up_variety_, {.volume = 1.0f});
}

void Soundboard::Mention() { mention_->Play(volume_, 0.0f, 1.0f); }

void Soundboard::Arrival(int land) {
  if (land >= 0 && land < static_cast<int>(arrivals_.size())) {
    arrivals_[land]->Play(volume_, 0.0f, 1.0f);
  }
}

}  // namespace nanommo
