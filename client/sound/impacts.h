#ifndef NANOMMO_CLIENT_SOUND_IMPACTS_H_
#define NANOMMO_CLIENT_SOUND_IMPACTS_H_

#include <array>
#include <cstdint>

#include "client/sound/synth.h"
#include "common/content/items.pb.h"
#include "common/content/monsters.pb.h"

namespace nanommo {

/// Class of the weapon, kFist for bare hands.
enum class Arm { kSword, kGreatsword, kSpear, kAxe, kHammer, kStaff, kFist };

constexpr std::array<Arm, 7> kArms = {
    Arm::kSword,  Arm::kGreatsword, Arm::kSpear, Arm::kAxe,
    Arm::kHammer, Arm::kStaff,      Arm::kFist};

/// Defaults to kSword.
Arm ArmOf(const items::Look& look);

/// True for bone, plate and stone, which have an Impact(). Flesh and shell have
/// a HitSound() in strikes.h.
bool Hard(monsters::Material material);

/// kFinal is for the last blow of a skill and for a killing blow.
enum class Weight { kLight, kHeavy, kFinal };

constexpr std::array<Weight, 3> kWeights = {Weight::kLight, Weight::kHeavy,
                                            Weight::kFinal};

/// Contact sound on a hard material, without the swing. Sample 0 is the
/// contact. Each seed gives a different take.
Samples Impact(Arm arm, monsters::Material material, Weight weight,
               uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_IMPACTS_H_
