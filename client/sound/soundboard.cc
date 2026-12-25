#include "client/sound/soundboard.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/sound/boom.h"
#include "client/sound/pyrotechnics.h"
#include "client/sound/strikes.h"
#include "client/sound/swings.h"
#include "client/sound/synth.h"
#include "common/content/monsters.h"

namespace nanommo {

namespace {

/// First element of Takes::Key.
enum What {
  kImpact,
  kSwing,
  kCast,
  kHit,
  kStruck,
  kStep,
  kSlide,
  kGate,
  kPickUp,
  kRush,
  kBurst,
  kFirework
};

constexpr int kImpactTakes = 4;
constexpr int kSwingTakes = 4;
constexpr int kSkillTakes = 2;
constexpr int kStruckTakes = 3;
constexpr int kStepTakes = 8;
constexpr int kSlideTakes = 4;
constexpr int kPickUpTakes = 4;
constexpr int kRushTakes = 4;
constexpr int kBurstTakes = 4;
constexpr int kFireworkTakes = 5;

// Gain of a Swing() ahead of an Impact(), and of one that no hit follows.
constexpr float kAir = 0.5f;
constexpr float kAirAlone = 1.2f;

// Gain of an Impact() by Weight. Over 1.1 the limiter of the mixer sets in.
constexpr std::array<float, 3> kHitLevels = {0.8f, 0.95f, 1.1f};
constexpr float kOthersHit = 0.5f;

// Gain for the swings and skills of others.
constexpr float kOthers = 0.6f;
// Gain of a skill over a swing of the basic attack.
constexpr float kSkillLevel = 1.45f;
constexpr float kStruckLevel = 0.8f;
constexpr float kStepLevel = 0.6f;
// Against a step, for a landing at the full impact.
constexpr float kLandingLevel = 1.5f;
constexpr float kSlideLevel = 0.25f;
constexpr float kRushLevel = 0.6f;
constexpr float kBurstLevel = 0.9f;

// Quieter shots are culled.
constexpr float kFaintest = 0.01f;

uint32_t Number(auto value) { return static_cast<uint32_t>(value); }

// Masks the modifier of a designed skill, which has no fx.
uint32_t SoundsLike(uint32_t skill) {
  return (skill & kDesigned) != 0 ? skill & ~0xFFu : skill;
}

bool ShowsOnTarget(const skills::Skill& skill) {
  return std::ranges::any_of(skill.look().fx(), [](const skills::Fx& fx) {
    return fx.at() == skills::Fx::TARGET;
  });
}

bool Shakes(const skills::Skill& skill) {
  return std::ranges::any_of(skill.look().fx(), [](const skills::Fx& fx) {
    return fx.kind() == skills::Fx::SHAKE;
  });
}

const Figure* Find(const std::vector<Figure>& figures, bool monster,
                   uint32_t id) {
  const auto found = std::ranges::find_if(figures, [&](const Figure& figure) {
    return figure.monster == monster && !figure.npc && figure.id == id;
  });
  return found != figures.end() ? &*found : nullptr;
}

}  // namespace

Weight WeightOf(const skills::Skill& skill, const Contact& contact, float run,
                bool kills) {
  if (kills) {
    return Weight::kFinal;
  }
  const bool last = contact.beat + 1 >= contact.beats;
  if (skill.effect().weapon()) {
    return run >= 1.0f ? Weight::kHeavy : Weight::kLight;
  }
  if (!last) {
    return Weight::kLight;
  }
  return Shakes(skill) ? Weight::kFinal : Weight::kHeavy;
}

// Uncorrelated sounds add up in power.
float Crowd::Join() {
  crowd_ += 1.0f;
  return 1.0f / std::sqrt(crowd_);
}

void Crowd::Update(float seconds) {
  // Time constant in seconds.
  constexpr float kOver = 0.6f;
  crowd_ *= std::exp(-seconds / kOver);
}

Soundboard::Soundboard(const Content& content, Takes::On on,
                       std::optional<Samples> departure)
    : takes_(on) {
  Learn(content);
  // Matches the peak of the synthesized one.
  if (departure && Peak(*departure) > 0.0f) {
    Normalize(*departure, Peak(nanommo::Departure(1)));
    takes_.Want({kGate, 0, 0, 0}, 1, [made = *std::move(departure)](uint32_t) {
      return Stereo{.left = made};
    });
  } else {
    takes_.Want({kGate, 0, 0, 0}, 1,
                [](uint32_t) { return Stereo{.left = nanommo::Departure(1)}; });
  }
  takes_.Want({kGate, 1, 0, 0}, 1,
              [](uint32_t) { return Stereo{.left = nanommo::Mention()}; });
  takes_.Want({kRush, 0, 0, 0}, kRushTakes,
              [](uint32_t seed) { return Stereo{.left = RushOfAir(seed)}; });
  for (const bool gold : {false, true}) {
    takes_.Want({kPickUp, gold ? 1u : 0u, 0, 0}, kPickUpTakes,
                [gold](uint32_t seed) {
                  return Stereo{.left = nanommo::PickUp(gold, seed)};
                });
  }
}

void Soundboard::Learn(const Content& content) {
  for (const auto& [id, item] : content.items.by_id) {
    if (item.has_weapon()) {
      held_[id] = {.arm = ArmOf(item.look()), .weapon = item.weapon()};
    }
  }
  for (const auto* table : {&content.skills.by_id, &content.skills.designs}) {
    for (const auto& [id, skill] : *table) {
      skills_[id] = skill;
    }
  }
  for (const auto& [id, kind] : content.monsters.kinds) {
    materials_[id] = nanommo::MaterialOf(content.monsters, kind);
    if (kind.look().tower() && kind.fight().swing_ms() > 0) {
      casts_.Swings(id, 0, kind.fight().swing_ms());
      takes_.Want({kBurst, 0, 0, 0}, kBurstTakes, [](uint32_t seed) {
        Noise noise(seed);
        return Stereo{
            .left =
                Boom(noise, {.length = 1.7f, .crack = 0.5f, .echoes = true})};
      });
    }
    const skills::Skill* swing = SkillOf(kind.look().swing());
    if (swing != nullptr && !swing->look().fx().empty()) {
      casts_.Swings(id, kind.look().swing(), kind.fight().swing_ms());
      const auto held = held_.find(kind.look().holds());
      swingers_[id] = held != held_.end() ? held->second.arm : Arm::kFist;
    }
  }
  std::vector<uint32_t> run;
  for (uint32_t id = content.skills.attack;
       id != 0 && !std::ranges::contains(run, id) && skills_.contains(id);
       id = skills_.at(id).next()) {
    run.push_back(id);
  }
  for (std::size_t i = 0; i < run.size(); ++i) {
    runs_[run[i]] = run.size() > 1 ? static_cast<float>(i) /
                                         static_cast<float>(run.size() - 1)
                                   : 0.0f;
  }
}

const Soundboard::Held& Soundboard::HeldBy(const Figure& figure) const {
  static const Held* const none = new Held();
  const auto found = held_.find(figure.weapon);
  return found != held_.end() ? found->second : *none;
}

float Soundboard::LevelOf(uint32_t skill) const {
  return runs_.contains(skill) ? 1.0f : kSkillLevel;
}

const skills::Skill* Soundboard::SkillOf(uint32_t id) const {
  const auto found = skills_.find(id);
  return found != skills_.end() ? &found->second : nullptr;
}

monsters::Material Soundboard::MaterialOf(const Figure& monster) const {
  const auto found = materials_.find(monster.kind);
  return found != materials_.end() ? found->second : monsters::FLESH;
}

float Soundboard::ShareOf(const Figure& figure) const {
  const auto share = shares_.find(figure.id);
  return figure.you || share == shares_.end() ? 1.0f : share->second;
}

std::optional<monsters::Material> Soundboard::TargetOf(
    const Scene& scene, const Figure& figure) const {
  if (figure.target_player != 0) {
    return monsters::FLESH;
  }
  const Figure* monster = Find(scene.figures, true, figure.target);
  return monster != nullptr
             ? std::optional<monsters::Material>(MaterialOf(*monster))
             : std::nullopt;
}

void Soundboard::WantImpacts(Arm arm, monsters::Material material) {
  for (const Weight weight : kWeights) {
    takes_.Want({kImpact, Number(arm), Number(material), Number(weight)},
                kImpactTakes, [=](uint32_t seed) {
                  return Stereo{.left = Impact(arm, material, weight, seed)};
                });
  }
}

void Soundboard::WantSwings(Arm arm) {
  takes_.Want({kSwing, Number(arm), 0, 0}, kSwingTakes, [arm](uint32_t seed) {
    return Stereo{.left = Swing(arm, seed)};
  });
}

Soundboard::Voicing Soundboard::VoicingOf(const skills::Skill& skill,
                                          const Figure& figure) const {
  const uint32_t plain = SoundsLike(skill.id());
  Voicing voicing = {.skill = skills_.contains(plain) ? plain : skill.id(),
                     .muffled = !figure.you};
  if (skill.effect().weapon()) {
    const auto run = runs_.find(skill.id());
    voicing.manner = {.arm = HeldBy(figure).arm,
                      .run = run != runs_.end() ? run->second : 0.0f};
  } else if (figure.you && figure.target == 0 && figure.target_player == 0) {
    voicing.manner.target =
        !ShowsOnTarget(skill) || NeedsTarget(skill.effect());
  }
  return voicing;
}

namespace {

uint32_t Bits(const Manner& manner, bool muffled) {
  return Number(manner.arm) | (manner.target ? 1u << 4 : 0u) |
         (muffled ? 1u << 5 : 0u);
}

}  // namespace

Takes::Key Soundboard::WantCast(const Voicing& voicing) {
  const Takes::Key key = {kCast, voicing.skill,
                          Bits(voicing.manner, voicing.muffled), 0};
  const int count =
      voicing.muffled || (voicing.skill & kDesigned) != 0 ? 1 : kSkillTakes;
  takes_.Want(key, count,
              [skill = skills_.at(voicing.skill), manner = voicing.manner,
               muffled = voicing.muffled](uint32_t seed) {
                Stereo sound = CastSound(skill, manner, seed);
                return muffled ? Muffled(sound) : sound;
              });
  return key;
}

Takes::Key Soundboard::WantHit(const Voicing& voicing, int beat) {
  const Takes::Key key = {kHit, voicing.skill,
                          Bits(voicing.manner, voicing.muffled), Number(beat)};
  takes_.Want(key, voicing.muffled ? 1 : kSkillTakes,
              [skill = skills_.at(voicing.skill), manner = voicing.manner,
               muffled = voicing.muffled, beat](uint32_t seed) {
                Stereo sound = HitSound(skill, manner, beat, seed);
                return muffled ? Muffled(sound) : sound;
              });
  return key;
}

void Soundboard::Expect(const Figure& figure) {
  if (!expected_.insert(Who(figure)).second || figure.npc) {
    return;
  }
  if (figure.monster) {
    if (const auto swinger = swingers_.find(figure.kind);
        swinger != swingers_.end()) {
      WantSwings(swinger->second);
    }
    const monsters::Material material = MaterialOf(figure);
    if (Hard(material) && hard_.insert(material).second) {
      for (const Arm arm : arms_) {
        WantImpacts(arm, material);
      }
    }
    return;
  }
  const Arm arm = HeldBy(figure).arm;
  WantSwings(arm);
  if (arms_.insert(arm).second) {
    for (const monsters::Material material : hard_) {
      WantImpacts(arm, material);
    }
  }
  for (const auto& [id, run] : runs_) {
    const Voicing voicing = VoicingOf(skills_.at(id), figure);
    WantCast(voicing);
    WantHit(voicing, 0);
  }
}

// The server reports the death about one RTT after the predicted hit.
bool Soundboard::Falls(const Figure& monster) const {
  const auto wounds = wounds_.find(monster.id);
  return monster.to == protocol::MOTION_DEAD ||
         (wounds != wounds_.end() && wounds->second.lost > 0 &&
          monster.health <= wounds->second.lost);
}

void Soundboard::Swish(Arm arm, const Heard& heard, float volume, Role role,
                       float in) {
  if (heard.volume * volume < kFaintest) {
    return;
  }
  WantSwings(arm);
  mixer_.Play({.take = takes_.Now({kSwing, Number(arm), 0, 0}),
               .role = role,
               .in = in - kSwingPeak - kSwingLead,
               .volume = heard.volume * volume * dice_.Between(0.85f, 1.0f),
               .pan = heard.pan,
               .pitch = dice_.Between(0.93f, 1.07f),
               .away = heard.away});
}

void Soundboard::Burst(const Scene& scene, const Figure& tower) {
  const float in = tower.hit - std::fmod(tower.to_time, tower.swing);
  if (!tower.aim || in < 0.0f) {
    return;
  }
  const Vector3 at{tower.aim->x, tower.position.y + tower.aim->y, tower.aim->z};
  const Heard heard = nanommo::Hear(at, scene.ears, scene.right);
  if (heard.volume < kFaintest) {
    return;
  }
  mixer_.Play({.take = takes_.Now({kBurst, 0, 0, 0}),
               .role = Role::kSkill,
               .in = in,
               .volume = heard.volume * kBurstLevel * dice_.Between(0.9f, 1.0f),
               .pan = heard.pan,
               .pitch = dice_.Between(0.95f, 1.05f),
               .away = heard.away});
}

void Soundboard::Cast(const Scene& scene, const Figure& figure) {
  if (figure.tower) {
    Burst(scene, figure);
    return;
  }
  const skills::Skill* skill = SkillOf(figure.to_skill);
  const Heard heard = nanommo::Hear(figure.position, scene.ears, scene.right);
  if (skill == nullptr || skill->look().fx().empty() || heard.volume <= 0.0f) {
    return;
  }
  if (figure.monster) {
    Swish(swingers_.at(figure.kind), heard, kOthers * kAirAlone, Role::kSkill,
          figure.hit - std::fmod(figure.to_time, figure.swing));
    return;
  }
  if (!figure.you) {
    shares_[figure.id] = crowd_.Join();
  }
  const Role role = figure.you ? Role::kYourSkill : Role::kSkill;
  const Held& held = HeldBy(figure);
  const Beat first =
      BeatsOf(*skill, held.arm != Arm::kFist ? &held.weapon : nullptr).front();
  const std::optional<monsters::Material> target = TargetOf(scene, figure);
  if (skill->effect().weapon() && (!target || Hard(*target))) {
    Swish(held.arm, heard,
          (figure.you ? 1.0f : kOthers) * (target ? kAir : kAirAlone), role,
          first.at - figure.to_time);
    return;
  }
  const float volume = heard.volume * LevelOf(figure.to_skill) *
                       (figure.you ? 1.0f : kOthers * ShareOf(figure));
  if (volume < kFaintest) {
    return;
  }
  // The fx of a basic attack have a fixed time, its hit that of the weapon.
  const float late =
      skill->effect().weapon() ? first.at - FirstCut(*skill) : 0.0f;
  mixer_.Play({.take = takes_.Now(WantCast(VoicingOf(*skill, figure))),
               .role = role,
               .in = late - figure.to_time,
               .volume = volume * dice_.Between(0.9f, 1.0f),
               .pan = heard.pan,
               .pitch = dice_.Between(0.98f, 1.02f),
               .dry = true});
}

void Soundboard::Strike(const Scene& scene, const Contact& contact) {
  const Figure* attacker = Find(scene.figures, false, contact.player);
  const skills::Skill* skill = SkillOf(contact.skill);
  if (attacker == nullptr || skill == nullptr) {
    return;
  }
  const Arm arm = HeldBy(*attacker).arm;
  const auto run = runs_.find(contact.skill);
  const float share = run != runs_.end() ? run->second : 0.0f;
  std::optional<monsters::Material> soft;
  if (contact.struck_player != 0) {
    soft = monsters::FLESH;
  }
  // Cap on impacts per contact.
  constexpr int kAtOnce = 3;
  int impacts = 0;
  for (const uint32_t id : contact.struck) {
    const Figure* struck = Find(scene.figures, true, id);
    if (struck == nullptr) {
      continue;
    }
    const monsters::Material material = MaterialOf(*struck);
    if (!Bladed(*skill) || !Hard(material)) {
      soft = soft.value_or(material);
      continue;
    }
    if (impacts == kAtOnce) {
      continue;
    }
    ++impacts;
    const Weight weight = WeightOf(*skill, contact, share, Falls(*struck));
    const Heard heard =
        nanommo::Hear(struck->position, scene.ears, scene.right);
    const float volume =
        heard.volume * kHitLevels[static_cast<std::size_t>(weight)] /
        std::sqrt(static_cast<float>(impacts)) *
        (attacker->you ? 1.0f : kOthersHit * ShareOf(*attacker));
    if (volume < kFaintest) {
      continue;
    }
    WantImpacts(arm, material);
    mixer_.Play({.take = takes_.Now(
                     {kImpact, Number(arm), Number(material), Number(weight)}),
                 .role = attacker->you ? Role::kYourHit : Role::kHit,
                 .volume = volume * dice_.Between(0.88f, 1.0f),
                 .pan = heard.pan,
                 .pitch = dice_.Between(0.95f, 1.05f),
                 .away = heard.away,
                 .group = Who(*struck)});
  }
  if (soft) {
    Hit(*attacker, contact, *soft,
        nanommo::Hear(attacker->position, scene.ears, scene.right));
  }
}

void Soundboard::Hit(const Figure& attacker, const Contact& contact,
                     monsters::Material material, const Heard& heard) {
  const skills::Skill& skill = skills_.at(contact.skill);
  const Role role = attacker.you ? Role::kYourHit : Role::kHit;
  const float volume =
      heard.volume * (attacker.you ? 1.0f : kOthers * ShareOf(attacker));
  if (volume < kFaintest) {
    return;
  }
  if (Bladed(skill)) {
    mixer_.Play(
        {.take = takes_.Now(WantHit(VoicingOf(skill, attacker), contact.beat)),
         .role = role,
         .volume = volume * LevelOf(contact.skill) * dice_.Between(0.9f, 1.0f),
         .pan = heard.pan,
         .pitch = dice_.Between(0.98f, 1.02f),
         .dry = true});
  }
  if (!attacker.you) {
    return;
  }
  const Takes::Key key = {kStruck, Number(material), 0, 0};
  takes_.Want(key, kStruckTakes, [material](uint32_t seed) {
    return Stereo{.left = Struck(material, seed)};
  });
  mixer_.Play({.take = takes_.Now(key),
               .role = role,
               .volume = volume * kStruckLevel * dice_.Between(0.75f, 1.0f),
               .pan = heard.pan,
               .pitch = dice_.Between(0.9f, 1.1f),
               .dry = true});
}

Takes::Key Soundboard::StepKey(Ground ground) {
  return {kStep, Number(ground), 0, 0};
}

void Soundboard::PlayStep(const Scene& scene, const Figure& figure,
                          float loud) {
  const Heard heard = nanommo::Hear(figure.position, scene.ears, scene.right);
  if (heard.volume <= 0.0f) {
    return;
  }
  const Ground ground = scene.ground(figure);
  const Takes::Key key = StepKey(ground);
  takes_.Want(key, kStepTakes, [ground](uint32_t seed) {
    const uint32_t take = kStepTakes * Number(ground) + seed % kStepTakes + 1;
    return Stereo{.left = Step(ground, take)};
  });
  mixer_.Play(
      {.take = takes_.Now(key),
       .role = figure.you ? Role::kYourStep : Role::kStep,
       .volume = heard.volume * kStepLevel * loud * dice_.Between(0.7f, 1.0f),
       .pan = heard.pan,
       .pitch = dice_.Between(0.92f, 1.08f),
       .dry = true});
}

void Soundboard::Slide(const Scene& scene, const Figure& figure) {
  const bool drawn = !figure.stows[0].hung();
  const Heard heard = nanommo::Hear(figure.position, scene.ears, scene.right);
  const Takes::Key key = {kSlide, drawn ? 1u : 0u, 0, 0};
  takes_.Want(key, kSlideTakes, [drawn](uint32_t seed) {
    return Stereo{.left = nanommo::Slide(drawn, seed % kSlideTakes + 1)};
  });
  mixer_.Play({.take = takes_.Now(key),
               .role = figure.you ? Role::kYourStep : Role::kStep,
               .volume = heard.volume * kSlideLevel * dice_.Between(0.7f, 1.0f),
               .pan = heard.pan,
               .pitch = dice_.Between(0.92f, 1.08f),
               .dry = true});
}

void Soundboard::Rush(const Scene& scene, const Figure& figure) {
  const Heard heard = nanommo::Hear(figure.position, scene.ears, scene.right);
  const float volume =
      heard.volume * kRushLevel * (figure.you ? 1.0f : kOthers * crowd_.Join());
  if (volume < kFaintest) {
    return;
  }
  mixer_.Play({.take = takes_.Now({kRush, 0, 0, 0}),
               .role = figure.you ? Role::kYourSkill : Role::kSkill,
               .volume = volume * dice_.Between(0.9f, 1.0f),
               .pan = heard.pan,
               .pitch = dice_.Between(0.94f, 1.06f),
               .away = heard.away});
}

void Soundboard::Hear(const Scene& scene, float seconds) {
  mixer_.set_space(scene.space);
  crowd_.Update(seconds);
  std::map<uint64_t, Gait> gaits;
  std::map<uint64_t, const Figure*> walking;
  std::set<uint64_t> around;
  std::map<uint32_t, Wounds> wounds;
  std::set<uint64_t> aloft;
  std::map<uint32_t, uint32_t> rushes;
  for (const Figure& figure : scene.figures) {
    if (nanommo::Hear(figure.position, scene.ears, scene.right).away > kFar) {
      continue;
    }
    around.insert(Who(figure));
    Expect(figure);
    if (figure.leap.aloft) {
      aloft.insert(Who(figure));
    } else if (aloft_.contains(Who(figure))) {
      PlayStep(scene, figure,
               std::lerp(1.0f, kLandingLevel, figure.leap.impact));
    }
    if (!figure.monster && !figure.npc) {
      const auto before = rushes_.find(figure.id);
      if (before != rushes_.end() && before->second != figure.rush.count) {
        Rush(scene, figure);
      }
      rushes[figure.id] = figure.rush.count;
    }
    if (const std::optional<Gait> gait = scene.gait(figure)) {
      gaits[Who(figure)] = *gait;
      walking[Who(figure)] = &figure;
    }
    if (figure.monster) {
      const auto before = wounds_.find(figure.id);
      Wounds now = {.health = figure.health};
      if (before != wounds_.end()) {
        now.lost = figure.health < before->second.health
                       ? before->second.health - figure.health
                       : before->second.lost;
      }
      wounds[figure.id] = now;
    } else if (figure.stows[0].changed && figure.weapon != 0) {
      Slide(scene, figure);
    }
  }
  wounds_ = std::move(wounds);
  aloft_ = std::move(aloft);
  rushes_ = std::move(rushes);
  std::erase_if(expected_, [&](uint64_t who) { return !around.contains(who); });
  for (const uint64_t who : footsteps_.Update(gaits)) {
    PlayStep(scene, *walking.at(who));
  }
  for (const Figure& figure : casts_.Update(scene.figures)) {
    Cast(scene, figure);
  }
  for (const Contact& contact : scene.contacts) {
    Strike(scene, contact);
  }
}

void Soundboard::Departure() {
  mixer_.Play(
      {.take = takes_.Now({kGate, 0, 0, 0}), .role = Role::kCall, .dry = true});
}

void Soundboard::PickUp(bool gold) {
  mixer_.Play({.take = takes_.Now({kPickUp, gold ? 1u : 0u, 0, 0}),
               .role = Role::kCall,
               .pitch = dice_.Between(0.94f, 1.06f),
               .dry = true});
}

void Soundboard::Mention() {
  mixer_.Play(
      {.take = takes_.Now({kGate, 1, 0, 0}), .role = Role::kCall, .dry = true});
}

void Soundboard::Arrival(int land) {
  if (land < 0 || land >= static_cast<int>(Lands().size())) {
    return;
  }
  const Takes::Key key = {kGate, 2, Number(land), 0};
  takes_.Want(key, 1, [land](uint32_t) {
    return Stereo{.left = nanommo::Arrival(land)};
  });
  mixer_.Play({.take = takes_.Now(key), .role = Role::kCall, .dry = true});
}

void Soundboard::Firework(const Fireworks::Report& report, Vector3 ears,
                          Vector3 right) {
  enum Part { kLiftoff, kShellBurst, kSparkles };
  constexpr float kSoundSpeed = 343.0f;
  // Meters at which a burst has half its volume.
  constexpr float kHalf = 130.0f;
  const float away = Vector3Distance(report.at, ears);
  const float volume = 1.0f / (1.0f + away / kHalf);
  const float pan = nanommo::Hear(report.at, ears, right).pan;
  const auto play = [&](Part part, Samples (*make)(uint32_t), float in,
                        float level, float pitch) {
    const Takes::Key key = {kFirework, Number(part), 0, 0};
    takes_.Want(key, kFireworkTakes, [make](uint32_t seed) {
      return Stereo{.left = make(seed), .right = {}};
    });
    mixer_.Play({.take = takes_.Now(key),
                 .role = Role::kHit,
                 .in = away / kSoundSpeed + in,
                 .volume = level * volume,
                 .pan = pan,
                 .pitch = pitch * dice_.Between(0.94f, 1.06f),
                 .away = 0.25f * away});
  };
  if (!report.bursts) {
    play(kLiftoff, Liftoff, 0.0f, 0.45f, 1.0f);
    return;
  }
  play(kShellBurst, ShellBurst, 0.0f,
       0.85f * std::min(std::sqrt(report.size), 1.4f),
       1.0f / std::pow(std::max(report.size, 0.2f), 0.25f));
  if (report.crackles) {
    play(kSparkles, Sparkles, 0.95f, 0.6f, 1.0f);
  }
}

}  // namespace nanommo
