#include "client/figures/pets.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/mounts.h"
#include "client/scenery/weather.h"

namespace nanommo {

namespace {

// Meters. Radius and height of the petals.
constexpr float kWide = 0.3f;
constexpr float kTall = 0.6f;

// The hop after its owner's take-off, in seconds and meters.
constexpr float kHopsAfter = 0.12f;
constexpr float kHopLasts = 0.42f;
constexpr float kHopHigh = 0.4f;

// Meters above the ground up to which an owner stands on it.
constexpr float kOnTheGround = 0.01f;

// Hearts over a stroked animal. Seconds from the first stroke to the first
// heart and between two, and the height that they rise from as a share of the
// animal's.
constexpr float kFirstHeart = 0.6f;
constexpr float kHeartsApart = 0.26f;
constexpr int kMostHearts = 9;
constexpr float kHeartsFrom = 1.05f;

float HopAfter(const Leap& leap) {
  const float t = std::clamp((leap.up - kHopsAfter) / kHopLasts, 0.0f, 1.0f);
  return leap.count > 0 ? 4.0f * kHopHigh * t * (1.0f - t) : 0.0f;
}

// Walks `pet` after its owner, over the ground that it is on.
void Follow(Figure& pet, const Figure& owner, float seconds,
            const Pets::Frame& frame) {
  Heel(pet, owner, seconds);
  const Vector3& at = owner.position;
  pet.position.y = at.y;
  const Terrain* ground = frame.ground(at.x, at.z);
  const Terrain* own = frame.ground(pet.position.x, pet.position.z);
  if (ground != nullptr && own != nullptr &&
      (owner.elevation > 0.0f ||
       at.y <= ground->HeightUnder(at.x, at.y, at.z) + kOnTheGround)) {
    pet.position.y = own->HeightUnder(pet.position.x, at.y, pet.position.z);
  }
  pet.position.y += HopAfter(owner.leap);
}

// Lets the hearts rise that are due, and counts them in `hearts`.
void SendHearts(const Figure& animal, const Characters* looks, int& hearts,
                Weather& weather) {
  if (!animal.petted) {
    hearts = 0;
    return;
  }
  if (hearts >= kMostHearts ||
      animal.to_time <
          kFirstHeart + kHeartsApart * static_cast<float>(hearts)) {
    return;
  }
  ++hearts;
  const float height = looks != nullptr ? looks->height() : 0.0f;
  weather.Heart(
      Vector3Add(animal.position, {0.0f, kHeartsFrom * height, 0.0f}));
}

}  // namespace

uint32_t Pets::WornBy(const Figure& owner) const {
  const auto worn = std::ranges::find_if(
      owner.wearing, [this](uint32_t item) { return looks_.contains(item); });
  return worn == owner.wearing.end() ? 0 : *worn;
}

const Figure* Pets::Of(uint32_t player) const {
  const auto found = pets_.find(Who(Figure{.id = player}));
  return found != pets_.end() && found->second.seen() ? &found->second.figure
                                                      : nullptr;
}

void Pets::ForEach(
    const std::function<void(uint32_t item, const Figure& pet)>& visit) const {
  for (const auto& [owner, pet] : pets_) {
    if (pet.seen()) {
      visit(pet.summons.item, pet.figure);
    }
  }
}

void Pets::Update(std::vector<Figure>& figures, const Frame& frame) {
  std::map<uint64_t, Pet> pets;
  std::set<uint32_t> petted;
  for (Figure& owner : figures) {
    if (owner.monster) {
      continue;
    }
    const uint64_t who = Who(owner);
    const auto was = pets_.find(who);
    const bool known = was != pets_.end();
    Pet pet = known ? std::move(was->second) : Pet{};
    const Figure* animal = PettedBy(owner, figures);
    if (animal != nullptr) {
      petted.insert(animal->id);
      pet.turned = TurnToPet(owner, *animal, pet.turned, frame.seconds);
      // Their pet isn't called.
      owner.pets = false;
    }
    Summon(pet, owner, known, frame);
    if (animal == nullptr) {
      pet.turned = TurnToPet(owner, pet.figure, pet.turned, frame.seconds);
    }
    owner.yaw += pet.turned;
    pets.emplace(who, std::move(pet));
  }
  pets_ = std::move(pets);
  Raise(figures, petted, frame);
}

uint32_t Pets::Wanted(const Figure& owner, const Pet& pet,
                      const Frame& frame) const {
  // From the first petals of a mount until its rider is on the ground.
  if (frame.mounts.WornBy(owner) != 0 || owner.riding ||
      (owner.leap.aloft && !pet.there())) {
    return 0;
  }
  const auto depth = [&](Vector3 at) {
    const Terrain* ground = frame.ground(at.x, at.z);
    return ground != nullptr
               ? ground->Depth({.x = at.x, .z = at.z, .storey = owner.storey})
               : 0.0f;
  };
  const float deepest =
      std::max(depth(owner.position),
               depth(pet.there() ? pet.figure.position : HeelOf(owner)));
  return PetWades(pet.there(), deepest) ? WornBy(owner) : 0;
}

void Pets::Summon(Pet& pet, const Figure& owner, bool known,
                  const Frame& frame) {
  const uint32_t item = Wanted(owner, pet, frame);
  if (pet.summons.Gone(frame.clock)) {
    pet = Pet{};
  }
  const auto shows = [&frame](const Pet& one) {
    return Vector3Distance(one.figure.position, frame.target) < kPetalsShow;
  };
  if (!pet.there() && item != 0) {
    // Players who come into view have their pet with them already.
    pet = Pet{.summons = Summons::Of(item, frame.clock, !known)};
    Follow(pet.figure, owner, 0.0f, frame);
    if (known && shows(pet)) {
      frame.weather.Gather(pet.figure.position, kWide, kTall, owner.color);
    }
  } else if (pet.summons.item != item && !pet.summons.left) {
    pet.summons.left = frame.clock;
    if (pet.figure.dissolve < 1.0f && shows(pet)) {
      frame.weather.Scatter(pet.figure.position, kWide, kTall, owner.color);
    }
  }
  if (pet.summons.left) {
    pet.figure.dissolve += frame.seconds / Animator::kCrumble;
  } else if (pet.there()) {
    if (pet.summons.Formed(frame.clock) > 0.0f) {
      Follow(pet.figure, owner, frame.seconds, frame);
    }
    pet.figure.dissolve =
        std::max(owner.dissolve, pet.summons.Missing(frame.clock));
    SendHearts(pet.figure, looks_.Find(pet.summons.item), pet.hearts,
               frame.weather);
  }
}

void Pets::Raise(std::vector<Figure>& figures, const std::set<uint32_t>& petted,
                 const Frame& frame) {
  std::map<uint32_t, Petting> pettings;
  for (Figure& figure : figures) {
    const auto was = pettings_.find(figure.id);
    const bool stroked = petted.contains(figure.id);
    if (!figure.animal || (was == pettings_.end() && !stroked)) {
      continue;
    }
    Petting& petting = pettings[figure.id];
    if (was != pettings_.end()) {
      petting = was->second;
    }
    RaiseToHand(figure, petting, stroked, frame.seconds);
    SendHearts(figure, frame.animals.Find(figure.kind), petting.hearts,
               frame.weather);
  }
  pettings_ = std::move(pettings);
}

}  // namespace nanommo
