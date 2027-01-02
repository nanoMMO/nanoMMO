#include "common/content/made.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"

namespace nanommo {

namespace {

constexpr uint32_t kBeatBits = 5;
constexpr uint32_t kBeatMask = (1u << kBeatBits) - 1;
constexpr uint32_t kElementAt = 25;
constexpr uint32_t kElementMask = 7;

constexpr float kThrown = 1.2f;
constexpr float kSlammed = 1.5f;
constexpr float kLeapt = 1.3f;
constexpr float kRepeated = 0.7f;
constexpr float kLast = 1.25f;
// Beats after a throw that find the target in the air.
constexpr int kThrownFor = 2;

// Cooldown for a point of damage, near that of the trainers' skills.
constexpr float kMsPerDamage = 225.0f;
constexpr float kAreaCosts = 1.25f;
constexpr uint32_t kLeastCooldownMs = 4000;

constexpr uint32_t kRestMs = 380;
// Hold of a blow that lands, by weight.
constexpr uint32_t kStopMs = 45;
constexpr float kLastPush = 1.8f;

float Factor(float times) { return times != 0.0f ? times : 1.0f; }

bool Slams(const skills::Cut& cut) {
  return std::ranges::any_of(
      cut.blows(), [](const skills::Blow& blow) { return blow.lift() < 0.0f; });
}

bool Throws(const skills::Cut& cut) {
  return std::ranges::any_of(
      cut.blows(), [](const skills::Blow& blow) { return blow.lift() > 0.0f; });
}

float HipsYaw(const skills::Key& key) {
  for (const skills::Turn& turn : key.turns()) {
    if (turn.joint() == skills::HIPS && turn.bone().empty()) {
      return turn.yaw();
    }
  }
  return 0.0f;
}

void TurnHips(skills::Key& key, float degrees) {
  if (degrees == 0.0f) {
    return;
  }
  for (skills::Turn& turn : *key.mutable_turns()) {
    if (turn.joint() == skills::HIPS && turn.bone().empty()) {
      turn.set_yaw(turn.yaw() + degrees);
      return;
    }
  }
  skills::Turn& turn = *key.add_turns();
  turn.set_joint(skills::HIPS);
  turn.set_yaw(degrees);
}

// Where one beat leaves the player for the next.
struct Flow {
  uint32_t ms = 0;
  float ahead = 0.0f;
  // Whole turns of the hips in degrees, which later keys keep. Going back to 0
  // would unwind them.
  float turned = 0.0f;
  float aloft = 0.0f;
  float glide = 0.0f;
  bool left = false;
  bool leapt = false;
  int thrown = 0;
};

Carry CarryOf(const Flow& flow, const skills::Cut& cut, bool again) {
  if (cut.blows().empty()) {
    return Carry::kNone;
  }
  if (flow.leapt) {
    return Carry::kMomentum;
  }
  if (flow.thrown > 0) {
    return Carry::kAirborne;
  }
  return again ? Carry::kAgain : Carry::kNone;
}

float Worth(Carry carry, bool slams) {
  switch (carry) {
    case Carry::kAirborne:
      return slams ? kSlammed : kThrown;
    case Carry::kMomentum:
      return slams ? kSlammed : kLeapt;
    case Carry::kAgain:
      return kRepeated;
    case Carry::kNone:
      break;
  }
  return 1.0f;
}

void Bend(skills::Key& key, skills::Joint joint, float pitch) {
  for (skills::Turn& turn : *key.mutable_turns()) {
    if (turn.joint() == joint && turn.bone().empty()) {
      turn.set_pitch(pitch);
      return;
    }
  }
  skills::Turn& turn = *key.add_turns();
  turn.set_joint(joint);
  turn.set_pitch(pitch);
}

void BendLegs(skills::Key& key, float right, float right_knee, float left,
              float left_knee) {
  Bend(key, skills::RIGHT_LEG, right);
  Bend(key, skills::RIGHT_KNEE, right_knee);
  Bend(key, skills::LEFT_LEG, left);
  Bend(key, skills::LEFT_KNEE, left_knee);
}

// Up to the first blow for a beat that comes down on the target, and
// throughout for one whose target is up there as well.
bool IsUp(const Flow& flow, const skills::Cut& cut, uint32_t ms) {
  return flow.aloft > 0.0f &&
         ((flow.thrown > 0 && !Slams(cut)) || cut.blows().empty() ||
          ms < cut.blows(0).at_ms());
}

void AddKeys(const skills::Cut& cut, Flow& flow, skills::Move& move) {
  float hips = 0.0f;
  for (const skills::Key& from : cut.move().keys()) {
    skills::Key& key = *move.add_keys();
    key = from;
    hips = HipsYaw(from);
    key.set_at_ms(flow.ms + from.at_ms());
    TurnHips(key, flow.turned);
    if (IsUp(flow, cut, from.at_ms())) {
      key.set_lift(key.lift() + flow.aloft);
      BendLegs(key, -58.0f, 100.0f, -24.0f, 78.0f);
    }
  }
  flow.turned += 360.0f * std::round(hips / 360.0f);
}

// The fall from the air into a crouch, with the arms as they are.
void ComeDown(Flow& flow, skills::Look& look, skills::Effect& effect) {
  constexpr uint32_t kFallMs = 210;
  skills::Key key = *look.move().keys().rbegin();
  flow.ms += kFallMs;
  key.set_at_ms(flow.ms);
  key.set_ease(skills::GATHER);
  key.set_lift(-0.38f);
  BendLegs(key, -52.0f, 78.0f, -14.0f, 74.0f);
  *look.mutable_move()->add_keys() = std::move(key);
  if (flow.glide > 0.0f) {
    flow.ahead += flow.glide;
    skills::Stride& stride = *effect.add_strides();
    stride.set_at_ms(flow.ms);
    stride.set_ahead(flow.ahead);
    stride.set_ease(skills::LINEAR);
  }
  flow.aloft = 0.0f;
  flow.glide = 0.0f;
  flow.leapt = false;
}

// Whether a beat in the air is followed by another one from there.
bool StaysUp(const Flow& flow, const skills::Beat* next) {
  return (flow.leapt || flow.thrown > 0) && next != nullptr &&
         !next->cut().blows().empty() && next->cut().aloft() == 0.0f;
}

void AddStrides(const skills::Cut& cut, Flow& flow, skills::Effect& effect) {
  const auto add = [&](uint32_t ms, float ahead, skills::Ease ease) {
    skills::Stride& stride = *effect.add_strides();
    stride.set_at_ms(flow.ms + ms);
    stride.set_ahead(flow.ahead + ahead);
    stride.set_ease(ease);
  };
  const float walks =
      cut.strides().empty() ? 0.0f : cut.strides().rbegin()->ahead();
  if (flow.glide > 0.0f && !cut.blows().empty()) {
    add(0, 0.0f, skills::LINEAR);
    add(cut.blows(0).at_ms(), flow.glide + walks, skills::LINEAR);
    flow.ahead += flow.glide + walks;
    return;
  }
  for (const skills::Stride& stride : cut.strides()) {
    add(stride.at_ms(), stride.ahead(), stride.ease());
  }
  flow.ahead += walks;
}

void Color(skills::Fx& fx, const skills::Part* element) {
  if (element != nullptr && fx.color() == 0 && fx.shades().empty()) {
    fx.set_color(element->color());
  }
}

void AddLook(const skills::Cut& cut, const Flow& flow,
             const skills::Part* element, skills::Look& look) {
  const uint32_t ms = flow.ms;
  const bool above = flow.aloft > 0.0f && !Slams(cut);
  for (skills::Fx fx : cut.fx()) {
    fx.set_from_ms(fx.from_ms() + ms);
    Color(fx, element);
    // Sounds take their pitch from the color.
    if (fx.color() == 0) {
      fx.set_color(0xD8E8FFFF);
    }
    *look.add_fx() = std::move(fx);
  }
  for (skills::Fx art : cut.art()) {
    if (above && art.kind() == skills::Fx::SHOCK) {
      continue;
    }
    art.set_from_ms(art.from_ms() + ms);
    Color(art, element);
    *look.add_art() = std::move(art);
  }
}

// The element shows once, where the last blow lands.
void Finish(const skills::Part& element, const skills::Blow& last,
            skills::Look& look) {
  for (skills::Fx fx : element.look().fx()) {
    fx.set_from_ms(fx.from_ms() + last.at_ms());
    *look.add_fx() = std::move(fx);
  }
  for (skills::Fx art : element.look().art()) {
    art.set_from_ms(art.from_ms() + last.at_ms());
    if (last.all() && art.at() == skills::Fx::TARGET) {
      art.set_at(skills::Fx::EACH);
    }
    *look.add_art() = std::move(art);
  }
}

// What a beat is to the others of the same recipe.
struct Place {
  const skills::Beat* next = nullptr;
  // The beat before is the same, and has no `back` to alternate with.
  bool again = false;
  // The last one that hits.
  bool finishes = false;
};

void AddBeat(const skills::Beat& beat, const Place& place,
             const skills::Part* element, Flow& flow, Composed& composed) {
  skills::Effect& effect = *composed.skill.mutable_effect();
  skills::Look& look = *composed.skill.mutable_look();
  const skills::Cut& cut =
      flow.left && beat.has_back() ? beat.back() : beat.cut();
  MadeStep step{.beat = beat.id(),
                .from_ms = flow.ms,
                .carry = CarryOf(flow, cut, place.again)};
  const float worth =
      (element != nullptr ? Factor(element->times().damage()) : 1.0f) *
      Worth(step.carry, Slams(cut)) * (place.finishes ? kLast : 1.0f);
  for (skills::Blow blow : cut.blows()) {
    blow.set_at_ms(blow.at_ms() + flow.ms);
    blow.set_damage(static_cast<uint32_t>(
        std::lround(static_cast<float>(blow.damage()) * worth)));
    if (place.finishes) {
      blow.set_push(blow.push() * kLastPush);
    }
    step.damage += blow.damage();
    *effect.add_blows() = std::move(blow);
  }
  composed.steps.push_back(step);
  AddStrides(cut, flow, effect);
  AddKeys(cut, flow, *look.mutable_move());
  AddLook(cut, flow, element, look);
  const float up = IsUp(flow, cut, cut.ms()) ? flow.aloft : 0.0f;
  flow.aloft = cut.aloft() > 0.0f ? cut.aloft() : up;
  flow.ms += cut.ms();
  flow.left = cut.left();
  flow.leapt = cut.glide() > 0.0f;
  flow.glide = cut.glide();
  flow.thrown = Throws(cut)  ? kThrownFor
                : Slams(cut) ? 0
                             : std::max(flow.thrown - 1, 0);
  if (flow.aloft > 0.0f && !StaysUp(flow, place.next)) {
    ComeDown(flow, look, effect);
  }
}

// What the whole effect takes from the blows, which NeedsTarget() and the
// distance that a cast starts from go by.
void SumUp(skills::Effect& effect) {
  uint32_t damage = 0;
  bool all = true;
  for (const skills::Blow& blow : effect.blows()) {
    damage += blow.damage();
    all = all && blow.all();
  }
  effect.set_damage(damage);
  effect.set_all(all);
  if (effect.blows().empty()) {
    return;
  }
  const skills::Blow& first = effect.blows(0);
  effect.set_hit_ms(first.at_ms());
  float ahead = 0.0f;
  for (const skills::Stride& stride : effect.strides()) {
    if (stride.at_ms() <= first.at_ms()) {
      ahead = stride.ahead();
    }
  }
  effect.set_reach(first.reach() + ahead);
}

uint32_t CooldownOf(const skills::Effect& effect, const skills::Part* element) {
  constexpr float kHalfSecond = 500.0f;
  float cost = 0.0f;
  for (const skills::Blow& blow : effect.blows()) {
    cost +=
        static_cast<float>(blow.damage()) * (blow.all() ? kAreaCosts : 1.0f);
  }
  if (element != nullptr) {
    cost *=
        Factor(element->times().cooldown()) / Factor(element->times().damage());
  }
  return std::max(
      kLeastCooldownMs,
      static_cast<uint32_t>(kHalfSecond *
                            std::round(cost * kMsPerDamage / kHalfSecond)));
}

// "Rising Cut Slam", or "Triple Slash". The server takes names of up to 20
// letters.
std::string NameFor(const std::vector<const skills::Beat*>& beats,
                    const skills::Part* element) {
  constexpr std::size_t kLongest = 20;
  constexpr std::array<const char*, kMostBeats> kTimes = {
      "", "Twin ", "Triple ", "Fourfold ", "Fivefold "};
  const std::string& first = beats.front()->name();
  const auto other = std::ranges::find_if(
      beats.rbegin(), beats.rend(),
      [&beats](const skills::Beat* beat) { return beat != beats.front(); });
  std::string name = other != beats.rend()
                         ? absl::StrCat(first, " ", (*other)->name())
                         : absl::StrCat(kTimes[beats.size() - 1], first);
  if (element != nullptr &&
      element->name().size() + 1 + name.size() <= kLongest) {
    name = absl::StrCat(element->name(), " ", name);
  }
  return name;
}

}  // namespace

uint32_t MadeId(const MadeRecipe& recipe) {
  if (recipe.beats.empty() || recipe.beats.size() > kMostBeats ||
      recipe.element > kElementMask) {
    return 0;
  }
  uint32_t id = kMadeSkill | recipe.element << kElementAt;
  uint32_t at = 0;
  for (const uint32_t beat : recipe.beats) {
    if (beat == 0 || beat > kBeatMask) {
      return 0;
    }
    id |= beat << at;
    at += kBeatBits;
  }
  return id;
}

std::optional<MadeRecipe> RecipeOf(uint32_t id) {
  if (!IsMade(id)) {
    return std::nullopt;
  }
  MadeRecipe recipe{.element = id >> kElementAt & kElementMask};
  for (std::size_t at = 0; at < kMostBeats; ++at) {
    if (const uint32_t beat = id >> (at * kBeatBits) & kBeatMask; beat != 0) {
      recipe.beats.push_back(beat);
    } else {
      break;
    }
  }
  return MadeId(recipe) == id ? std::optional(std::move(recipe)) : std::nullopt;
}

absl::Status CheckBeat(const skills::Beat& beat) {
  const auto wrong = [&beat](const char* what) {
    return absl::InvalidArgumentError(
        absl::StrCat("the beat ", beat.name(), " ", what));
  };
  if (beat.id() > kBeatMask) {
    return wrong("has an id past 31");
  }
  if (beat.level() == 0) {
    return wrong("has no level");
  }
  std::vector<const skills::Cut*> cuts = {&beat.cut()};
  if (beat.has_back()) {
    cuts.push_back(&beat.back());
  }
  for (const skills::Cut* cut : cuts) {
    if (cut->move().keys().empty()) {
      return wrong("has no move");
    }
    uint32_t last = 0;
    for (const skills::Key& key : cut->move().keys()) {
      if (key.at_ms() < last || key.at_ms() > cut->ms()) {
        return wrong("has a key out of order or past the end");
      }
      last = key.at_ms();
    }
    last = 0;
    for (const skills::Blow& blow : cut->blows()) {
      if (blow.at_ms() < last || blow.at_ms() > cut->ms() ||
          blow.damage() == 0 || blow.reach() <= 0.0f) {
        return wrong("has a blow out of order, or without damage or reach");
      }
      last = blow.at_ms();
    }
    last = 0;
    for (const skills::Stride& stride : cut->strides()) {
      if (stride.at_ms() < last || stride.at_ms() > cut->ms()) {
        return wrong("has a stride out of order or past the end");
      }
      last = stride.at_ms();
    }
    for (const skills::Fx& art : cut->art()) {
      if (art.for_ms() == 0) {
        return wrong("has an art that's over at once");
      }
    }
  }
  return absl::OkStatus();
}

std::optional<Composed> Compose(const MadeRecipe& recipe,
                                const std::map<uint32_t, skills::Beat>& beats,
                                const std::map<uint32_t, skills::Part>& parts) {
  const skills::Part* element = nullptr;
  if (recipe.element != 0) {
    const auto found = parts.find(recipe.element);
    if (found == parts.end() || found->second.kind() != skills::Part::ELEMENT) {
      return std::nullopt;
    }
    element = &found->second;
  }
  std::vector<const skills::Beat*> found;
  std::size_t last = 0;
  for (const uint32_t id : recipe.beats) {
    const auto beat = beats.find(id);
    if (beat == beats.end()) {
      return std::nullopt;
    }
    if (!beat->second.cut().blows().empty()) {
      last = found.size();
    }
    found.push_back(&beat->second);
  }
  if (found.empty() || found.size() > kMostBeats) {
    return std::nullopt;
  }
  Composed composed;
  skills::Skill& skill = composed.skill;
  skills::Effect& effect = *skill.mutable_effect();
  skills::Look& look = *skill.mutable_look();
  Flow flow;
  for (std::size_t at = 0; at < found.size(); ++at) {
    const skills::Beat& beat = *found[at];
    AddBeat(beat,
            {.next = at + 1 < found.size() ? found[at + 1] : nullptr,
             .again = at > 0 && found[at - 1] == found[at] && !beat.has_back(),
             .finishes = at == last},
            element, flow, composed);
    skill.set_level(std::max(skill.level(), beat.level()));
  }
  skills::Key& rest = *look.mutable_move()->add_keys();
  rest.set_at_ms(flow.ms + kRestMs);
  TurnHips(rest, flow.turned);
  effect.set_cast_ms(rest.at_ms());
  effect.set_closes(true);
  look.set_stop_ms(kStopMs);
  look.set_icon(found[last]->icon());
  SumUp(effect);
  if (element != nullptr) {
    look.set_element(element->id());
    look.set_mark(element->look().icon());
    look.set_mark_color(element->color());
    effect.set_burn(element->effect().burn());
    effect.set_burn_ms(element->effect().burn_ms());
    effect.set_chill_ms(element->effect().chill_ms());
    if (!effect.blows().empty()) {
      Finish(*element, *effect.blows().rbegin(), look);
    }
  }
  skill.set_id(MadeId(recipe));
  skill.set_cooldown_ms(CooldownOf(effect, element));
  skill.set_name(NameFor(found, element));
  return composed;
}

MadeSkills::MadeSkills(std::map<uint32_t, skills::Beat> beats,
                       std::map<uint32_t, skills::Part> parts)
    : beats_(std::move(beats)), parts_(std::move(parts)) {}

const Composed* MadeSkills::Look(uint32_t id) const {
  const std::scoped_lock lock(mutex_);
  if (const auto found = made_.find(id); found != made_.end()) {
    return &found->second;
  }
  const std::optional<MadeRecipe> recipe = RecipeOf(id);
  std::optional<Composed> composed =
      recipe ? Compose(*recipe, beats_, parts_) : std::nullopt;
  if (!composed) {
    return nullptr;
  }
  return &made_.emplace(id, *std::move(composed)).first->second;
}

const skills::Skill* MadeSkills::Find(uint32_t id) const {
  const Composed* composed = Look(id);
  return composed != nullptr ? &composed->skill : nullptr;
}

}  // namespace nanommo
