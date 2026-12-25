#include "common/content/skills.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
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
    if (art.shades().empty()) {
      art.set_color(element.color());
    }
    if (art.at() == skills::Fx::PLAYER) {
      art.set_size(art.size() * reach);
    }
  }
  for (skills::Fx art : element.look().art()) {
    art.set_from_ms(art.from_ms() + effect.hit_ms());
    // Effects on the target become effects over the area of an area skill.
    if (effect.all() && art.at() == skills::Fx::TARGET) {
      const bool ahead = effect.arc() > 0.0f;
      const float wide = (ahead ? 0.5f : 1.0f) * effect.reach();
      art.set_at(skills::Fx::PLAYER);
      art.set_ahead(ahead ? 0.55f * effect.reach() : 0.0f);
      art.set_size(art.size() * wide);
      art.set_count(3 * art.count());
    }
    *skill.mutable_look()->add_art() = std::move(art);
  }
  return skill;
}

absl::Status CheckArt(std::string_view name, const skills::Look& look) {
  for (const skills::Fx& art : look.art()) {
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

template <typename Entry>
bool Unroll(google::protobuf::RepeatedPtrField<Entry>& entries) {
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

}  // namespace

absl::StatusOr<SkillTable> ParseSkills(std::string_view text) {
  skills::Skills file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  for (skills::Skill& skill : *file.mutable_skills()) {
    if (!skill.has_look()) {
      continue;
    }
    skills::Look& look = *skill.mutable_look();
    if ((look.has_move() && !Unroll(*look.mutable_move())) ||
        !std::ranges::all_of(*look.mutable_variants(),
                             [](skills::Move& move) { return Unroll(move); }) ||
        !std::ranges::all_of(*look.mutable_casts(), [](skills::Cast& cast) {
          return Unroll(*cast.mutable_move());
        })) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), "'s move repeats more than it has"));
    }
  }
  absl::StatusOr<std::map<uint32_t, skills::Skill>> by_id = ById(file.skills());
  if (!by_id.ok()) {
    return by_id.status();
  }
  for (const auto& [id, skill] : *by_id) {
    if (skill.level() == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(), " has no level"));
    }
    if (skill.effect().hit_ms() > skill.effect().cast_ms()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(), " lands after it's over"));
    }
    if (skill.effect().blast() > 0.0f &&
        (skill.effect().all() || skill.effect().weapon())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", skill.name(),
                       " has a blast, which goes with a target alone"));
    }
    uint32_t blow = 0;
    for (const skills::Blow& each : skill.effect().blows()) {
      if (each.at_ms() < blow) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", skill.name(), "'s blows go back in time"));
      }
      if (each.at_ms() > skill.effect().cast_ms()) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the ", skill.name(), " lands a blow after it's over"));
      }
      blow = each.at_ms();
    }
    uint32_t stride = 0;
    for (const skills::Stride& each : skill.effect().strides()) {
      if (each.at_ms() < stride) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", skill.name(), "'s strides go back in time"));
      }
      // The duration of a weapon swing depends on the weapon, unknown here.
      if (!skill.effect().weapon() && each.at_ms() > skill.effect().cast_ms()) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the ", skill.name(), " takes a stride after it's over"));
      }
      stride = each.at_ms();
    }
    // As above for weapon swings.
    uint32_t last = 0;
    for (const skills::Key& key : skill.look().move().keys()) {
      if (key.at_ms() < last) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", skill.name(), "'s move goes back in time"));
      }
      last = key.at_ms();
    }
    if (!skill.effect().weapon() && last > skill.effect().cast_ms()) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), "'s move runs on after it's over"));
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
    for (const skills::Fx& fx : skill.look().fx()) {
      if (fx.kind() == skills::Fx::GLYPH && FindGlyph(fx.letter()) == nullptr) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", skill.name(), " cuts a letter \"", fx.letter(),
                         "\" that isn't one of the glyphs"));
      }
    }
    if (const absl::Status art = CheckArt(skill.name(), skill.look());
        !art.ok()) {
      return art;
    }
  }
  std::set<uint32_t> starting(file.starting().begin(), file.starting().end());
  for (const uint32_t id : starting) {
    if (!by_id->contains(id)) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no skill ", id, " to start with"));
    }
  }
  for (const auto& [id, skill] : *by_id) {
    if (skill.next() != 0 && !by_id->contains(skill.next())) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), " goes on into a skill that isn't there"));
    }
  }
  if (file.attack() != 0) {
    if (!by_id->contains(file.attack())) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no skill ", file.attack(), " to swing with"));
    }
    for (uint32_t id = file.attack(); id != 0 && !starting.contains(id);
         id = by_id->at(id).next()) {
      starting.insert(id);
    }
  }
  const skills::Fishing& fishing = file.fishing();
  for (const uint32_t id :
       {fishing.cast(), fishing.wait(), fishing.bite(), fishing.reel()}) {
    if (id != 0 && !by_id->contains(id)) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no skill ", id, " to fish with"));
    }
  }
  absl::StatusOr<std::map<uint32_t, skills::Part>> parts = ById(file.parts());
  if (!parts.ok()) {
    return parts.status();
  }
  // The modifier is optional.
  std::map<skills::Part::Kind, std::vector<const skills::Part*>> kinds = {
      {skills::Part::MODIFIER, {nullptr}}};
  for (const auto& [id, part] : *parts) {
    if (id > 0xFF) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", part.name(), "'s id is past 255"));
    }
    if (const absl::Status art = CheckArt(part.name(), part.look());
        !art.ok()) {
      return art;
    }
    kinds[part.kind()].push_back(&part);
  }
  for (const auto& [id, skill] : *by_id) {
    const uint32_t element = skill.look().element();
    if (element != 0 && (!parts->contains(element) ||
                         parts->at(element).kind() != skills::Part::ELEMENT)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", skill.name(), "'s element isn't one of the elements"));
    }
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
  return SkillTable{.by_id = *std::move(by_id),
                    .starting = std::move(starting),
                    .attack = file.attack(),
                    .parts = *std::move(parts),
                    .designs = std::move(designs),
                    .fishing = file.fishing()};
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

const skills::Skill* FindSkill(const SkillTable& skills, uint32_t id) {
  if (const auto found = skills.by_id.find(id); found != skills.by_id.end()) {
    return &found->second;
  }
  const auto designed = skills.designs.find(id);
  return designed != skills.designs.end() ? &designed->second : nullptr;
}

bool Unroll(skills::Move& move) {
  return Unroll(*move.mutable_keys()) &&
         std::ranges::all_of(*move.mutable_tracks(), [](skills::Track& track) {
           return Unroll(*track.mutable_places());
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
