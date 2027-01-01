#include "common/content/skills.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "google/protobuf/repeated_ptr_field.h"

#include "common/content/checks.h"
#include "common/content/glyphs.h"
#include "common/content/text.h"

namespace nanommo {

namespace {

float Factor(float times) { return times != 0.0f ? times : 1.0f; }

uint32_t Scaled(uint32_t number, float times) {
  return static_cast<uint32_t>(std::lround(static_cast<float>(number) * times));
}

skills::Skill Designed(const skills::Part& shape, const skills::Part& element,
                       const skills::Part* modifier) {
  skills::Skill skill;
  skill.set_id(DesignedId(shape.id(), element.id(),
                          modifier != nullptr ? modifier->id() : 0));
  skill.set_name(absl::StrCat(element.name(), " ", shape.name()));
  *skill.mutable_effect() = shape.effect();
  *skill.mutable_look() = shape.look();
  skill.mutable_look()->set_mark(element.look().icon());
  skill.mutable_look()->set_mark_color(element.color());
  skills::Effect& effect = *skill.mutable_effect();
  float damage = 1.0f;
  float reach = 1.0f;
  float cooldown = 1.0f;
  for (const skills::Part* part : {&shape, &element, modifier}) {
    if (part == nullptr) {
      continue;
    }
    skill.set_level(std::max(skill.level(), part->level()));
    skill.set_cooldown_ms(skill.cooldown_ms() + part->cooldown_ms());
    if (part != &shape) {
      const skills::Effect& adds = part->effect();
      effect.set_damage(effect.damage() + adds.damage());
      effect.set_reach(effect.reach() + adds.reach());
      effect.set_burn(effect.burn() + adds.burn());
      effect.set_burn_ms(effect.burn_ms() + adds.burn_ms());
      effect.set_chill_ms(effect.chill_ms() + adds.chill_ms());
    }
    damage *= Factor(part->times().damage());
    reach *= Factor(part->times().reach());
    cooldown *= Factor(part->times().cooldown());
  }
  effect.set_damage(Scaled(effect.damage(), damage));
  effect.set_burn(Scaled(effect.burn(), damage));
  effect.set_reach(effect.reach() * reach);
  skill.set_cooldown_ms(Scaled(skill.cooldown_ms(), cooldown));
  for (skills::Fx& fx : *skill.mutable_look()->mutable_fx()) {
    if (fx.color() != 0) {
      fx.set_color(element.color());
    }
    if (fx.at() == skills::Fx::PLAYER) {
      fx.set_size(fx.size() * reach);
    }
  }
  for (skills::Fx fx : element.look().fx()) {
    fx.set_from_ms(fx.from_ms() + effect.hit_ms());
    *skill.mutable_look()->add_fx() = std::move(fx);
  }
  for (skills::Fx& art : *skill.mutable_look()->mutable_art()) {
    if (art.shades().empty() && !TakesLand(art)) {
      art.set_color(element.color());
    }
    if (art.at() == skills::Fx::PLAYER) {
      art.set_size(art.size() * reach);
    }
  }
  for (skills::Fx art : element.look().art()) {
    art.set_from_ms(art.from_ms() + effect.hit_ms());
    // Without a target, an area skill has them at the player.
    if (effect.all() && art.at() == skills::Fx::TARGET) {
      art.set_at(skills::Fx::EACH);
    }
    *skill.mutable_look()->add_art() = std::move(art);
  }
  return skill;
}

absl::Status CheckArt(
    std::string_view name,
    const google::protobuf::RepeatedPtrField<skills::Fx>& arts) {
  for (const skills::Fx& art : arts) {
    if (art.for_ms() == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " has an art that's over at once"));
    }
    if (art.kind() == skills::Fx::LETTER &&
        FindGlyph(art.letter()) == nullptr) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " writes a letter \"", art.letter(),
                       "\" that isn't one of the glyphs"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckCelebration(std::string_view name,
                              const skills::Celebration& celebration) {
  for (const skills::Fx& art : celebration.art()) {
    if (art.at() != skills::Fx::PLAYER && art.at() != skills::Fx::TARGET) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", name, " has an art at a place that it doesn't have"));
    }
  }
  return CheckArt(name, celebration.art());
}

absl::Status CheckSpots(const skills::Skill& skill) {
  const skills::Effect& effect = skill.effect();
  const auto& spots = skill.look().spots();
  if (effect.hops() &&
      (effect.all() || effect.weapon() || effect.blast() > 0.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", skill.name(),
                     " hops, which goes with a target and damage alone"));
  }
  if (effect.hops() && spots.size() != effect.blows_size() + 1) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", skill.name(), " hops for ", effect.blows_size(),
                     " blows with ", spots.size(), " spots"));
  }
  uint32_t last = 0;
  for (int i = 0; i < spots.size(); ++i) {
    if (spots[i].at_ms() < last || spots[i].at_ms() > effect.cast_ms()) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), "'s spots go back in time or past its end"));
    }
    if (spots[i].home() != (i == spots.size() - 1)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), "'s last spot, and no other, is home"));
    }
    last = spots[i].at_ms();
  }
  return absl::OkStatus();
}

template <typename Entry>
bool UnrollEntries(google::protobuf::RepeatedPtrField<Entry>& entries) {
  google::protobuf::RepeatedPtrField<Entry> all;
  for (const Entry& entry : entries) {
    all.Add()->CopyFrom(entry);
    all.rbegin()->clear_repeat();
    const skills::Repeat& repeat = entry.repeat();
    const auto last = static_cast<int>(std::max(repeat.last(), 1u));
    const int first = all.size() - last;
    if (first < 0) {
      return false;
    }
    for (uint32_t time = 1; time <= repeat.times(); ++time) {
      for (int i = 0; i < last; ++i) {
        Entry again = all[first + i];
        again.set_at_ms(again.at_ms() + time * repeat.every_ms());
        *all.Add() = std::move(again);
      }
    }
  }
  entries.Swap(&all);
  return true;
}

bool UnrollMoves(skills::Look& look) {
  return (!look.has_move() || Unroll(*look.mutable_move())) &&
         std::ranges::all_of(*look.mutable_variants(),
                             [](skills::Move& move) { return Unroll(move); }) &&
         std::ranges::all_of(*look.mutable_casts(), [](skills::Cast& cast) {
           return Unroll(*cast.mutable_move());
         });
}

absl::Status CheckBlows(const skills::Skill& skill) {
  uint32_t last = 0;
  for (const skills::Blow& blow : skill.effect().blows()) {
    if (blow.at_ms() < last) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(), "'s blows go back in time"));
    }
    if (blow.at_ms() > skill.effect().cast_ms()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(), " lands a blow after it's over"));
    }
    last = blow.at_ms();
  }
  return absl::OkStatus();
}

// The end of a weapon swing depends on the weapon, which isn't known here.
absl::Status CheckStrides(const skills::Skill& skill) {
  uint32_t last = 0;
  for (const skills::Stride& stride : skill.effect().strides()) {
    if (stride.at_ms() < last) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(), "'s strides go back in time"));
    }
    if (!skill.effect().weapon() && stride.at_ms() > skill.effect().cast_ms()) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), " takes a stride after it's over"));
    }
    last = stride.at_ms();
  }
  return absl::OkStatus();
}

// As above for weapon swings.
absl::Status CheckMoves(const skills::Skill& skill) {
  uint32_t last = 0;
  for (const skills::Key& key : skill.look().move().keys()) {
    if (key.at_ms() < last) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(), "'s move goes back in time"));
    }
    last = key.at_ms();
  }
  if (!skill.effect().weapon() && last > skill.effect().cast_ms()) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", skill.name(), "'s move runs on after it's over"));
  }
  for (const skills::Move& variant : skill.look().variants()) {
    const uint32_t ends =
        variant.keys().empty() ? 0 : variant.keys().rbegin()->at_ms();
    if (ends != last) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(), " has a move of ", last,
                       " ms and a variant of ", ends, " ms"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckGlyphs(const skills::Skill& skill) {
  for (const skills::Fx& fx : skill.look().fx()) {
    if (fx.kind() == skills::Fx::GLYPH && FindGlyph(fx.letter()) == nullptr) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(), " cuts a letter \"", fx.letter(),
                       "\" that isn't one of the glyphs"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckPushChance(std::string_view whose, float chance) {
  if (chance >= 0.0f && chance <= 1.0f) {
    return absl::OkStatus();
  }
  return absl::InvalidArgumentError(absl::StrCat(
      whose, " a chance to push of ", chance, ", which has to be from 0 to 1"));
}

absl::Status CheckPushChance(std::string_view name,
                             const skills::Effect& effect) {
  return effect.has_push_chance()
             ? CheckPushChance(absl::StrCat("the ", name, " has"),
                               effect.push_chance())
             : absl::OkStatus();
}

absl::Status CheckSkill(const skills::Skill& skill) {
  const skills::Effect& effect = skill.effect();
  if (skill.level() == 0) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", skill.name(), " has no level"));
  }
  if (effect.hit_ms() > effect.cast_ms()) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", skill.name(), " lands after it's over"));
  }
  if (effect.blast() > 0.0f && (effect.all() || effect.weapon())) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", skill.name(), " has a blast, which goes with a target alone"));
  }
  if (absl::Status sound = CheckPushChance(skill.name(), effect); !sound.ok()) {
    return sound;
  }
  for (const auto& check :
       {CheckBlows, CheckStrides, CheckMoves, CheckGlyphs, CheckSpots}) {
    if (absl::Status sound = check(skill); !sound.ok()) {
      return sound;
    }
  }
  return CheckArt(skill.name(), skill.look().art());
}

absl::Status CheckPart(const skills::Part& part) {
  if (part.id() > 0xFF) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", part.name(), "'s id is past 255"));
  }
  if (absl::Status sound = CheckPushChance(part.name(), part.effect());
      !sound.ok()) {
    return sound;
  }
  return CheckArt(part.name(), part.look().art());
}

// The ids that the file and its skills name.
absl::Status CheckReferences(const skills::Skills& file,
                             const std::map<uint32_t, skills::Skill>& by_id,
                             const std::map<uint32_t, skills::Part>& parts) {
  for (const uint32_t id : file.starting()) {
    if (!by_id.contains(id)) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no skill ", id, " to start with"));
    }
  }
  if (file.attack() != 0 && !by_id.contains(file.attack())) {
    return absl::InvalidArgumentError(
        absl::StrCat("there's no skill ", file.attack(), " to swing with"));
  }
  const skills::Fishing& fishing = file.fishing();
  for (const uint32_t id :
       {fishing.cast(), fishing.wait(), fishing.bite(), fishing.reel()}) {
    if (id != 0 && !by_id.contains(id)) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no skill ", id, " to fish with"));
    }
  }
  for (const auto& [id, skill] : by_id) {
    if (skill.next() != 0 && !by_id.contains(skill.next())) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), " goes on into a skill that isn't there"));
    }
    const uint32_t element = skill.look().element();
    if (element != 0 && (!parts.contains(element) ||
                         parts.at(element).kind() != skills::Part::ELEMENT)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), "'s element isn't one of the elements"));
    }
  }
  return absl::OkStatus();
}

absl::StatusOr<std::map<uint32_t, uint32_t>> Replaced(
    const std::map<uint32_t, skills::Skill>& by_id) {
  std::map<uint32_t, uint32_t> replaced;
  for (const auto& [id, skill] : by_id) {
    for (const uint32_t old : skill.replaces()) {
      if (by_id.contains(old) || !replaced.emplace(old, id).second) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", skill.name(), " replaces skill ", old,
                         ", which is still there or replaced already"));
      }
    }
  }
  return replaced;
}

// With the swings that the attack key goes through.
std::set<uint32_t> Starting(const skills::Skills& file,
                            const std::map<uint32_t, skills::Skill>& by_id) {
  std::set<uint32_t> starting(file.starting().begin(), file.starting().end());
  for (uint32_t id = file.attack(); id != 0 && !starting.contains(id);
       id = by_id.at(id).next()) {
    starting.insert(id);
  }
  return starting;
}

// One of each shape with each element, with and without each modifier.
std::map<uint32_t, skills::Skill> Designs(
    const std::map<uint32_t, skills::Part>& parts) {
  std::map<skills::Part::Kind, std::vector<const skills::Part*>> kinds = {
      {skills::Part::MODIFIER, {nullptr}}};
  for (const auto& [id, part] : parts) {
    kinds[part.kind()].push_back(&part);
  }
  std::map<uint32_t, skills::Skill> designs;
  for (const skills::Part* shape : kinds[skills::Part::SHAPE]) {
    for (const skills::Part* element : kinds[skills::Part::ELEMENT]) {
      for (const skills::Part* modifier : kinds[skills::Part::MODIFIER]) {
        skills::Skill skill = Designed(*shape, *element, modifier);
        designs.emplace(skill.id(), std::move(skill));
      }
    }
  }
  return designs;
}

}  // namespace

bool TakesLand(const skills::Fx& art) {
  const bool thrown =
      art.kind() == skills::Fx::SCATTER || art.kind() == skills::Fx::HURL;
  const bool loose = art.kind() == skills::Fx::PUFFS ||
                     (thrown && art.piece() == skills::Fx::STONE);
  return loose && art.color() == 0 && art.shades().empty() &&
         art.at() != skills::Fx::HARVEST;
}

absl::StatusOr<SkillTable> ParseSkills(std::string_view text) {
  skills::Skills file;
  if (const absl::Status parsed = ParseText(text, file); !parsed.ok()) {
    return parsed;
  }
  for (skills::Skill& skill : *file.mutable_skills()) {
    if (skill.has_look() && !UnrollMoves(*skill.mutable_look())) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), "'s move repeats more than it has"));
    }
  }
  absl::StatusOr<std::map<uint32_t, skills::Skill>> by_id = ById(file.skills());
  if (!by_id.ok()) {
    return by_id.status();
  }
  absl::StatusOr<std::map<uint32_t, skills::Part>> parts = ById(file.parts());
  if (!parts.ok()) {
    return parts.status();
  }
  absl::StatusOr<std::map<uint32_t, skills::Beat>> beats = ById(file.beats());
  if (!beats.ok()) {
    return beats.status();
  }
  for (const auto& [id, skill] : *by_id) {
    if (const absl::Status sound = CheckSkill(skill); !sound.ok()) {
      return sound;
    }
  }
  for (const auto& [id, part] : *parts) {
    if (const absl::Status sound = CheckPart(part); !sound.ok()) {
      return sound;
    }
  }
  for (const auto& [id, beat] : *beats) {
    if (const absl::Status sound = CheckBeat(beat); !sound.ok()) {
      return sound;
    }
  }
  const float push_chance = file.has_push_chance() ? file.push_chance() : 1.0f;
  for (const absl::Status& sound :
       {CheckReferences(file, *by_id, *parts),
        CheckPushChance("the skills have", push_chance),
        CheckCelebration("new level", file.new_level()),
        CheckCelebration("finished quest", file.quest_done())}) {
    if (!sound.ok()) {
      return sound;
    }
  }
  absl::StatusOr<std::map<uint32_t, uint32_t>> replaced = Replaced(*by_id);
  if (!replaced.ok()) {
    return replaced.status();
  }
  std::set<uint32_t> starting = Starting(file, *by_id);
  std::map<uint32_t, skills::Skill> designs = Designs(*parts);
  auto made = std::make_shared<const MadeSkills>(*std::move(beats), *parts);
  return SkillTable{.by_id = *std::move(by_id),
                    .starting = std::move(starting),
                    .replaced = *std::move(replaced),
                    .attack = file.attack(),
                    .push_chance = push_chance,
                    .parts = *std::move(parts),
                    .designs = std::move(designs),
                    .fishing = file.fishing(),
                    .new_level = file.new_level(),
                    .quest_done = file.quest_done(),
                    .made = std::move(made)};
}

absl::StatusOr<std::map<uint32_t, skills::Emote>> ParseEmotes(
    std::string_view text) {
  skills::Emotes file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  absl::StatusOr<std::map<uint32_t, skills::Emote>> by_id = ById(file.emotes());
  if (!by_id.ok()) {
    return by_id.status();
  }
  std::set<std::string> names;
  for (const auto& [id, emote] : *by_id) {
    if (emote.name().empty() || !names.insert(emote.name()).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("emote ", id, " has no name, or another's"));
    }
    if (emote.says().empty()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", emote.name(), " emote says nothing"));
    }
    if (emote.needs_pet() != absl::StrContains(emote.says(), "$1")) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", emote.name(),
          emote.needs_pet() ? " emote doesn't name the pet, as $1"
                            : " emote names a pet, which it doesn't need"));
    }
    if (emote.seated() != skills::Emote::NOWHERE &&
        emote.ending() != skills::Emote::HOLD) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", emote.name(), " emote is for a seat, and has to HOLD"));
    }
    uint32_t last = 0;
    for (const skills::Key& key : emote.move().keys()) {
      if (key.at_ms() < last) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the ", emote.name(), " emote's move goes back in time"));
      }
      last = key.at_ms();
    }
    if (last == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", emote.name(), " emote has no move"));
    }
  }
  return by_id;
}

uint32_t SeatedEmote(const std::map<uint32_t, skills::Emote>& emotes,
                     skills::Emote::Seated seated) {
  const auto found = std::ranges::find_if(emotes, [seated](const auto& emote) {
    return emote.second.seated() == seated;
  });
  return found != emotes.end() ? found->first : 0;
}

const skills::Skill* FindSkill(const SkillTable& skills, uint32_t id) {
  if (const auto found = skills.by_id.find(id); found != skills.by_id.end()) {
    return &found->second;
  }
  if (IsMade(id)) {
    return skills.made != nullptr ? skills.made->Find(id) : nullptr;
  }
  const auto designed = skills.designs.find(id);
  return designed != skills.designs.end() ? &designed->second : nullptr;
}

bool Unroll(skills::Move& move) {
  return UnrollEntries(*move.mutable_keys()) &&
         std::ranges::all_of(*move.mutable_tracks(), [](skills::Track& track) {
           return UnrollEntries(*track.mutable_places());
         });
}

float Eased(skills::Ease ease, float t) {
  switch (ease) {
    case skills::SNAP:
      return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    case skills::GATHER:
      return t * t * t;
    case skills::SETTLE: {
      constexpr float kPast = 1.70158f;
      const float left = t - 1.0f;
      return 1.0f + left * left * ((kPast + 1.0f) * left + kPast);
    }
    case skills::LINEAR:
      return t;
    default:
      return t * t * (3.0f - 2.0f * t);
  }
}

std::optional<uint32_t> HopAt(const std::vector<uint32_t>& near, uint32_t first,
                              int blow) {
  if (near.empty()) {
    return std::nullopt;
  }
  const auto found = std::ranges::find(near, first);
  const std::size_t start =
      found != near.end() ? static_cast<std::size_t>(found - near.begin()) : 0;
  return near[(start + static_cast<std::size_t>(blow)) % near.size()];
}

skills::Effect EffectAt(const skills::Effect& effect, int index) {
  skills::Effect own = effect;
  if (index < effect.blows_size() && effect.blows(index).damage() > 0) {
    const skills::Blow& blow = effect.blows(index);
    own.set_reach(blow.reach());
    own.set_all(blow.all());
    own.set_arc(blow.arc());
  }
  return own;
}

float AheadAt(const skills::Effect& effect, float ms) {
  float at = 0.0f;
  float ahead = 0.0f;
  for (const skills::Stride& stride : effect.strides()) {
    if (ms < static_cast<float>(stride.at_ms())) {
      const float span = static_cast<float>(stride.at_ms()) - at;
      const float t = span > 0.0f ? (ms - at) / span : 1.0f;
      return ahead + (stride.ahead() - ahead) * Eased(stride.ease(), t);
    }
    at = static_cast<float>(stride.at_ms());
    ahead = stride.ahead();
  }
  return ahead;
}

}  // namespace nanommo
