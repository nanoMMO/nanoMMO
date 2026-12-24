#include "client/sound/impacts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "client/sound/boom.h"
#include "client/sound/matter.h"
#include "common/content/weapons.h"

namespace nanommo {

namespace {

struct Striker {
  /// Contact duration against steel, in seconds.
  float contact;
  /// 0 for blunt, 1 for a blade.
  float edge;
  /// Relative to a sword.
  float mass;
  /// Frequency of the low thud, in Hz.
  float push;
  /// Lowest bending mode in Hz, 0 for no ring.
  float ring;
  /// Modal damping when held, in 1/s at 1 kHz.
  float damping;
  /// 0 for steel, 1 for a wooden haft.
  float wood;
};

// In the order of Arm.
constexpr std::array<Striker, kArms.size()> kStrikers = {{
    {.contact = 0.00012f,
     .edge = 1.0f,
     .mass = 1.0f,
     .push = 118.0f,
     .ring = 310.0f,
     .damping = 15.0f,
     .wood = 0.0f},
    {.contact = 0.00016f,
     .edge = 0.95f,
     .mass = 1.45f,
     .push = 92.0f,
     .ring = 175.0f,
     .damping = 11.0f,
     .wood = 0.0f},
    {.contact = 0.00012f,
     .edge = 0.7f,
     .mass = 0.85f,
     .push = 128.0f,
     .ring = 640.0f,
     .damping = 24.0f,
     .wood = 0.45f},
    {.contact = 0.0002f,
     .edge = 0.7f,
     .mass = 1.4f,
     .push = 98.0f,
     .ring = 880.0f,
     .damping = 22.0f,
     .wood = 0.4f},
    {.contact = 0.00035f,
     .edge = 0.0f,
     .mass = 1.8f,
     .push = 78.0f,
     .ring = 1350.0f,
     .damping = 26.0f,
     .wood = 0.3f},
    {.contact = 0.0006f,
     .edge = 0.0f,
     .mass = 0.9f,
     .push = 120.0f,
     .ring = 0.0f,
     .damping = 0.0f,
     .wood = 1.0f},
    {.contact = 0.003f,
     .edge = 0.0f,
     .mass = 0.7f,
     .push = 135.0f,
     .ring = 0.0f,
     .damping = 0.0f,
     .wood = 0.0f},
}};

struct Heft {
  /// Factors on the length and level of the low end.
  float length;
  float body;
  /// Extra level of the debris layers, in dB.
  float debris;
};

constexpr std::array<Heft, kWeights.size()> kHefts = {{
    {.length = 0.8f, .body = 0.75f, .debris = -4.0f},
    {.length = 1.0f, .body = 1.0f, .debris = 0.0f},
    {.length = 1.35f, .body = 1.3f, .debris = 4.0f},
}};

/// Layers shared by several materials.
class Blow {
 public:
  Blow(Arm arm, Weight weight, uint32_t seed)
      : by_(kStrikers[static_cast<std::size_t>(arm)]),
        heft_(kHefts[static_cast<std::size_t>(weight)]),
        final_(weight == Weight::kFinal),
        noise_(seed) {}

  Samples Take(monsters::Material material);

 private:
  void Bone();
  void Plate();
  void Stone();

  /// Broadband onset of a few milliseconds. `width` is in seconds, and a wider
  /// one is duller.
  void Snap(float width, float decibels);
  /// Body resonance and low thud.
  void Thud(float decibels, float decay);
  /// Edge on metal or stone, noise in the top octaves.
  void Scrape(float decibels, float decay);
  /// Modes of the weapon, with `held` times the damping in free air.
  void Ring(float decibels, float held);
  void Knock(float at, float decibels);

  const Striker& by_;
  const Heft& heft_;
  const bool final_;
  Noise noise_;
  Samples mix_;
};

void Blow::Snap(float width, float decibels) {
  const float wide = std::max(width, by_.contact);
  // The contact spectrum falls off above about 1 / width.
  const float edge = std::min(1.0f / wide, 16000.0f);
  std::array<Band, 7> bands{};
  float hertz = 250.0f;
  for (Band& band : bands) {
    const float over = std::max(hertz / edge, 1.0f);
    band = {.hertz = hertz * noise_.Between(0.9f, 1.1f),
            .level = decibels + noise_.Between(-1.5f, 1.5f) -
                     12.0f * std::log2(over) +
                     // Fracture under a blade is brighter.
                     1.6f * by_.edge * std::log2(hertz / 1000.0f),
            .decay = 0.0016f + 1.7f / hertz,
            .attack = 0.0002f + 0.25f * wide};
    hertz *= 2.0f;
  }
  AddBurst(mix_, noise_, 0.0f, bands);
}

void Blow::Thud(float decibels, float decay) {
  const float body = Level(decibels) * heft_.body * std::sqrt(by_.mass);
  const float push = by_.push * noise_.Between(0.93f, 1.07f);
  const float lasts = decay * heft_.length;
  // Fast compression, slower rebound.
  AddThump(mix_, 0.0f, 3.2f * push, push, 0.011f, lasts, body);
  const std::vector<Mode> modes =
      BodyModes(noise_, 9, 1.3f * push, 780.0f, 0.8f * lasts, 0.22f * lasts);
  AddModes(mix_, 0.0005f, ContactPulses(noise_, 0.0016f, 3, 0.006f), modes,
           0.55f * body);
}

void Blow::Ring(float decibels, float held) {
  if (by_.ring <= 0.0f) {
    return;
  }
  const std::vector<Mode> modes =
      BarModes(noise_, by_.ring * noise_.Between(0.96f, 1.04f), 13000.0f,
               by_.damping * held, 4200.0f);
  AddModes(mix_, 0.0f, ContactPulses(noise_, by_.contact, 4, 0.002f), modes,
           Level(decibels));
}

void Blow::Scrape(float decibels, float decay) {
  const float lasts = decay * heft_.length;
  const std::array<Band, 3> bands = {
      {{.hertz = 3400.0f, .level = -4.0f, .decay = lasts, .attack = 0.0006f},
       {.hertz = 6200.0f, .level = 0.0f, .decay = 0.8f * lasts},
       {.hertz = 10500.0f, .level = -2.0f, .decay = 0.5f * lasts}}};
  Samples scrape;
  AddBurst(scrape, noise_, 0.0f, bands, Level(decibels));
  Roughen(scrape, noise_, 900.0f, 0.15f);
  Mix(mix_, scrape, 0.0f);
}

void Blow::Knock(float at, float decibels) {
  if (by_.wood <= 0.0f) {
    return;
  }
  const std::vector<Mode> modes =
      BodyModes(noise_, 7, 330.0f, 2600.0f, 0.016f, 0.004f);
  AddModes(mix_, at, ContactPulses(noise_, 0.0005f, 2, 0.002f), modes,
           Level(decibels) * by_.wood);
}

void Blow::Bone() {
  Snap(0.0001f, 2.0f);
  Thud(-7.0f, 0.015f);
  // Dry bone as short, stiff, hollow bars.
  for (int bone = 0; bone < (final_ ? 9 : 5); ++bone) {
    const float at = bone == 0 ? 0.0f : 0.012f + 0.075f * noise_.Uniform();
    const float level =
        bone == 0 ? Level(-1.0f) : Level(noise_.Between(-20.0f, -9.0f));
    AddModes(mix_, at, ContactPulses(noise_, 0.00025f, 2, 0.001f),
             BarModes(noise_, noise_.Between(520.0f, 1250.0f), 9000.0f, 130.0f,
                      900.0f),
             level);
  }
  AddGrains(mix_, noise_, 0.0f,
            {.count = 70,
             .over = 0.016f * heft_.length,
             .low = 1500.0f,
             .high = 8000.0f,
             .periods = 2.5f,
             .skew = 3.5f},
            Level(-7.0f + heft_.debris));
  Ring(-15.0f, 3.5f);
  Knock(0.0f, -8.0f);
}

void Blow::Plate() {
  Snap(by_.contact, 1.0f);
  Thud(-5.0f, 0.018f);
  // Breastplate over padding, which damps most of the ring.
  AddModes(mix_, 0.0f,
           ContactPulses(noise_, std::max(by_.contact, 0.0001f), 5, 0.004f),
           PlateModes(noise_, 260.0f * noise_.Between(0.9f, 1.12f), 9000.0f,
                      1.4f, 34.0f, 1800.0f),
           Level(-10.0f));
  Scrape(-9.0f + 5.0f * by_.edge, 0.03f);
  Ring(-6.0f, 1.0f);
  // Rattle of the other armor pieces.
  for (int piece = 0; piece < (final_ ? 7 : 4); ++piece) {
    AddModes(mix_, 0.015f + 0.09f * noise_.Uniform(),
             ContactPulses(noise_, 0.0003f, 2, 0.001f),
             PlateModes(noise_, noise_.Between(700.0f, 1600.0f), 8000.0f, 1.2f,
                        80.0f, 900.0f),
             Level(noise_.Between(-34.0f, -25.0f)));
  }
  Knock(0.0f, -10.0f);
}

void Blow::Stone() {
  Snap(by_.contact, 4.0f);
  Thud(-7.0f, 0.014f);
  AddModes(mix_, 0.0f, ContactPulses(noise_, 0.0003f, 3, 0.002f),
           BodyModes(noise_, 9, 700.0f, 6500.0f, 0.007f, 0.002f), Level(-5.0f));
  AddGrains(mix_, noise_, 0.004f,
            {.count = 90,
             .over = 0.05f * heft_.length,
             .low = 1800.0f,
             .high = 9000.0f,
             .periods = 2.0f,
             .skew = 3.5f},
            Level(-13.0f + heft_.debris));
  Scrape(-11.0f + 5.0f * by_.edge, 0.018f);
  Ring(-10.0f, 1.6f);
  Knock(0.0f, -6.0f);
}

Samples Blow::Take(monsters::Material material) {
  if (material == monsters::PLATE) {
    Plate();
  } else if (material == monsters::STONE) {
    Stone();
  } else {
    Bone();
  }
  Normalize(mix_, 0.9f);
  // The material is a layer over the weight of the hit.
  Samples blow = Boom(
      noise_, {.length = heft_.length * std::sqrt(by_.mass), .echoes = final_});
  Mix(blow, mix_, 0.0f, material == monsters::BONE ? 0.85f : 0.5f);
  Saturate(blow, 1.2f);
  Normalize(blow, 0.9f);
  FadeOut(blow);
  return blow;
}

}  // namespace

Arm ArmOf(const items::Look& look) {
  // Meters. Minimum length and blade width of a two-handed sword.
  constexpr float kGreat = 1.5f;
  constexpr float kBroad = 0.1f;
  if (look.has_polearm()) {
    return Arm::kSpear;
  }
  if (look.has_axe()) {
    return Arm::kAxe;
  }
  if (look.has_mace()) {
    return Arm::kHammer;
  }
  if (look.has_staff()) {
    return Arm::kStaff;
  }
  const bool great = look.has_sword() && look.length() > kGreat &&
                     Filled(look.sword()).width() * look.length() > kBroad;
  return great ? Arm::kGreatsword : Arm::kSword;
}

bool Hard(monsters::Material material) {
  return material == monsters::BONE || material == monsters::PLATE ||
         material == monsters::STONE;
}

Samples Impact(Arm arm, monsters::Material material, Weight weight,
               uint32_t seed) {
  return Blow(arm, weight, seed).Take(material);
}

}  // namespace nanommo
