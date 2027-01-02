#include "common/content/weapons.h"

#include <cmath>
#include <cstdint>
#include <string_view>
#include <utility>

#include "absl/strings/str_cat.h"

namespace nanommo {

namespace {

// Limits that catch typos before they produce huge meshes.
constexpr uint32_t kMostWraps = 64;
constexpr uint32_t kMostBands = 32;
constexpr uint32_t kMostPoints = 48;
constexpr uint32_t kMostStrands = 6;
constexpr uint32_t kMostKnots = 16;
constexpr uint32_t kMostProngs = 12;
constexpr uint32_t kMostShards = 24;
constexpr uint32_t kMostRoots = 12;
constexpr uint32_t kMostRibs = 12;
constexpr uint32_t kMostCracks = 24;
constexpr float kMostTwist = 24.0f;
constexpr float kMostGlow = 10.0f;

// Minimum visible shaft below the head. Meters.
constexpr float kLeastShaft = 0.1f;

std::string_view A(std::string_view weapon) {
  return weapon.starts_with('a') ? "an" : "a";
}

// The negated comparison also rejects NaN.
absl::Status Positive(std::string_view weapon, std::string_view part,
                      float value) {
  if (!(value > 0.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat(A(weapon), " ", weapon, "'s ", part, " is ", value,
                     ", where it needs more than 0"));
  }
  return absl::OkStatus();
}

absl::Status NotBelowZero(std::string_view weapon, std::string_view part,
                          float value) {
  if (!(value >= 0.0f)) {
    return absl::InvalidArgumentError(absl::StrCat(
        A(weapon), " ", weapon, "'s ", part, " is ", value, ", below 0"));
  }
  return absl::OkStatus();
}

absl::Status AtMost(std::string_view weapon, std::string_view part,
                    uint32_t count, uint32_t most) {
  if (count > most) {
    return absl::InvalidArgumentError(absl::StrCat(A(weapon), " ", weapon,
                                                   " has ", count, " ", part,
                                                   ", past the most, ", most));
  }
  return absl::OkStatus();
}

absl::Status Fits(std::string_view weapon, float taken, float length) {
  if (!(taken + kLeastShaft <= length)) {
    return absl::InvalidArgumentError(absl::StrCat(
        A(weapon), " ", weapon, "'s head takes ", taken, " m of ", length,
        " m, which leaves less than ", kLeastShaft, " m of shaft"));
  }
  return absl::OkStatus();
}

absl::Status Glows(std::string_view weapon, float glow) {
  if (!(glow >= 0.0f && glow <= kMostGlow)) {
    return absl::InvalidArgumentError(
        absl::StrCat(A(weapon), " ", weapon, "'s glow is ", glow,
                     ", where it glows from 0 to ", kMostGlow));
  }
  return absl::OkStatus();
}

absl::Status CheckCrystal(const items::Crystal& crystal) {
  if (absl::Status checked = Positive("crystal", "depth", crystal.depth());
      !checked.ok()) {
    return checked;
  }
  if (!(crystal.uneven() >= 0.0f && crystal.uneven() <= 1.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("a crystal is uneven by ", crystal.uneven(),
                     ", where it is uneven by 0 to 1"));
  }
  if (absl::Status checked =
          AtMost("crystal", "shards", crystal.shards(), kMostShards);
      !checked.ok()) {
    return checked;
  }
  return AtMost("crystal", "roots", crystal.roots(), kMostRoots);
}

absl::Status CheckSword(const items::Sword& sword) {
  if (absl::Status checked = Glows("sword", sword.glow()); !checked.ok()) {
    return checked;
  }
  if (sword.has_blade() && !(sword.blade() > 0.0f && sword.blade() < 1.0f)) {
    return absl::InvalidArgumentError(absl::StrCat(
        "a sword's blade takes ", sword.blade(),
        " of the length, where it takes more than 0 and less than 1"));
  }
  if (sword.has_point() && !(sword.point() > 0.0f && sword.point() <= 1.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("a sword's point takes ", sword.point(),
                     " of the blade, where it takes more than 0 and up to 1"));
  }
  if (sword.has_width()) {
    if (absl::Status checked = Positive("sword", "width", sword.width());
        !checked.ok()) {
      return checked;
    }
  }
  if (sword.has_guard()) {
    if (absl::Status checked = NotBelowZero("sword", "guard", sword.guard());
        !checked.ok()) {
      return checked;
    }
  }
  if (sword.has_curve() && !(sword.curve() >= -0.5f && sword.curve() <= 0.5f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("a sword's curve is ", sword.curve(),
                     ", where it bows from -0.5 to 0.5 of the length"));
  }
  if (sword.has_crystal()) {
    if (absl::Status checked = CheckCrystal(Filled(sword).crystal());
        !checked.ok()) {
      return checked;
    }
  }
  return AtMost("sword", "turns of wrapping", sword.wraps(), kMostWraps);
}

absl::Status CheckPolearm(const items::Polearm& given, float length) {
  const items::Polearm polearm = Filled(given);
  if (absl::Status checked = Glows("polearm", polearm.glow()); !checked.ok()) {
    return checked;
  }
  for (const auto& [part, value] :
       {std::pair{"head_length", polearm.head_length()},
        std::pair{"head_width", polearm.head_width()},
        std::pair{"shaft", polearm.shaft()}}) {
    if (absl::Status checked = Positive("polearm", part, value);
        !checked.ok()) {
      return checked;
    }
  }
  for (const auto& [part, value] : {std::pair{"socket", polearm.socket()},
                                    std::pair{"tassel", polearm.tassel()},
                                    std::pair{"butt", polearm.butt()}}) {
    if (absl::Status checked = NotBelowZero("polearm", part, value);
        !checked.ok()) {
      return checked;
    }
  }
  if (absl::Status checked =
          AtMost("polearm", "bands", polearm.bands(), kMostBands);
      !checked.ok()) {
    return checked;
  }
  return Fits("polearm",
              polearm.head_length() + polearm.socket() + polearm.butt(),
              length);
}

absl::Status CheckAxe(const items::Axe& given, float length) {
  const items::Axe axe = Filled(given);
  if (absl::Status checked = Glows("axe", axe.glow()); !checked.ok()) {
    return checked;
  }
  if (axe.blades() < 1 || axe.blades() > 2) {
    return absl::InvalidArgumentError(absl::StrCat(
        "an axe has ", axe.blades(), " blades, where it has 1 or 2"));
  }
  for (const auto& [part, value] :
       {std::pair{"bit", axe.bit()}, std::pair{"haft", axe.haft()}}) {
    if (absl::Status checked = Positive("axe", part, value); !checked.ok()) {
      return checked;
    }
  }
  for (const auto& [part, value] :
       {std::pair{"beard", axe.beard()}, std::pair{"spike", axe.spike()}}) {
    if (absl::Status checked = NotBelowZero("axe", part, value);
        !checked.ok()) {
      return checked;
    }
  }
  if (!(axe.reach() > axe.haft())) {
    return absl::InvalidArgumentError(absl::StrCat(
        "an axe's reach is ", axe.reach(),
        ", where the edge stands out past the haft, of ", axe.haft()));
  }
  if (!(axe.curve() >= -axe.reach() && axe.curve() <= axe.reach())) {
    return absl::InvalidArgumentError(
        absl::StrCat("an axe's curve is ", axe.curve(),
                     ", where it bows no further than the reach, either way"));
  }
  if (absl::Status checked =
          AtMost("axe", "turns of wrapping", axe.wraps(), kMostWraps);
      !checked.ok()) {
    return checked;
  }
  return Fits("axe", axe.bit() + axe.beard(), length);
}

absl::Status CheckMace(const items::Mace& given, float length) {
  const items::Mace mace = Filled(given);
  if (absl::Status checked = Glows("mace", mace.glow()); !checked.ok()) {
    return checked;
  }
  for (const auto& [part, value] :
       {std::pair{"size", mace.size()}, std::pair{"haft", mace.haft()}}) {
    if (absl::Status checked = Positive("mace", part, value); !checked.ok()) {
      return checked;
    }
  }
  if (absl::Status checked = NotBelowZero("mace", "spike", mace.spike());
      !checked.ok()) {
    return checked;
  }
  if (absl::Status checked =
          AtMost("mace", "flanges or spikes", mace.points(), kMostPoints);
      !checked.ok()) {
    return checked;
  }
  if (absl::Status checked =
          AtMost("mace", "turns of wrapping", mace.wraps(), kMostWraps);
      !checked.ok()) {
    return checked;
  }
  return Fits("mace", HeadHeight(mace), length);
}

absl::Status CheckStaff(const items::Staff& given, float length) {
  const items::Staff staff = Filled(given);
  for (const auto& [part, value] :
       {std::pair{"size", staff.size()}, std::pair{"shaft", staff.shaft()}}) {
    if (absl::Status checked = Positive("staff", part, value); !checked.ok()) {
      return checked;
    }
  }
  if (staff.strands() < 1 || staff.strands() > kMostStrands) {
    return absl::InvalidArgumentError(
        absl::StrCat("a staff has ", staff.strands(),
                     " strands, where it has 1 to ", kMostStrands));
  }
  if (!(staff.twist() >= 0.0f && staff.twist() <= kMostTwist)) {
    return absl::InvalidArgumentError(
        absl::StrCat("a staff's strands turn ", staff.twist(),
                     " times, where they turn from 0 to ", kMostTwist));
  }
  if (!(staff.glow() >= 0.0f && staff.glow() <= kMostGlow)) {
    return absl::InvalidArgumentError(
        absl::StrCat("a staff's glow is ", staff.glow(),
                     ", where it glows from 0 to ", kMostGlow));
  }
  if (absl::Status checked =
          AtMost("staff", "knots", staff.knots(), kMostKnots);
      !checked.ok()) {
    return checked;
  }
  if (absl::Status checked =
          AtMost("staff", "prongs", staff.prongs(), kMostProngs);
      !checked.ok()) {
    return checked;
  }
  return Fits("staff", HeadHeight(staff), length);
}

absl::Status CheckShield(const items::Shield& given, float length) {
  const items::Shield shield = Filled(given);
  if (absl::Status checked = Glows("shield", shield.glow()); !checked.ok()) {
    return checked;
  }
  for (const auto& [part, value] :
       {std::pair{"width", shield.width()}, std::pair{"rim", shield.rim()}}) {
    if (absl::Status checked = Positive("shield", part, value); !checked.ok()) {
      return checked;
    }
  }
  for (const auto& [part, value] :
       {std::pair{"bulge", shield.bulge()}, std::pair{"boss", shield.boss()},
        std::pair{"horns", shield.horns()}}) {
    if (absl::Status checked = NotBelowZero("shield", part, value);
        !checked.ok()) {
      return checked;
    }
  }
  if (!(2.0f * shield.rim() < shield.width())) {
    return absl::InvalidArgumentError(
        absl::StrCat("a shield's rim is ", shield.rim(),
                     ", where it's under half of the width, ", shield.width()));
  }
  if (!(shield.horns() < 0.5f * length)) {
    return absl::InvalidArgumentError(
        absl::StrCat("a shield's horns are ", shield.horns(),
                     ", where they're under half of the height, ", length));
  }
  if (absl::Status checked =
          AtMost("shield", "pairs of ribs", shield.ribs(), kMostRibs);
      !checked.ok()) {
    return checked;
  }
  return AtMost("shield", "cracks", shield.cracks(), kMostCracks);
}

}  // namespace

items::Sword Filled(const items::Sword& sword) {
  const bool grown = sword.has_crystal();
  items::Sword filled = sword;
  // The forged shape is measured on Quaternius's model.
  if (!sword.has_blade()) filled.set_blade(grown ? 0.76f : 0.718f);
  if (!sword.has_width()) filled.set_width(grown ? 0.046f : 0.112f);
  if (!sword.has_swell()) filled.set_swell(0.0f);
  if (!sword.has_point()) filled.set_point(grown ? 0.12f : 0.315f);
  if (!sword.has_guard()) filled.set_guard(grown ? 0.13f : 0.158f);
  if (!sword.has_droop()) filled.set_droop(grown ? -0.03f : 0.006f);
  if (!sword.has_wraps()) filled.set_wraps(7);
  if (!sword.has_steel()) filled.set_steel(grown ? 0x8CF2C2FF : 0x5D6375FF);
  if (!sword.has_edge()) filled.set_edge(grown ? 0xCCFFEAFF : 0x8F8E90FF);
  if (!sword.has_hilt()) filled.set_hilt(grown ? 0x5A4030FF : 0x7E7E74FF);
  if (!sword.has_wrap()) filled.set_wrap(grown ? 0xB89850FF : 0x63484BFF);
  if (grown) {
    items::Crystal& crystal = *filled.mutable_crystal();
    if (!crystal.has_depth()) crystal.set_depth(0.45f);
    if (!crystal.has_uneven()) crystal.set_uneven(0.5f);
    if (!crystal.has_shards()) crystal.set_shards(6);
    if (!crystal.has_roots()) crystal.set_roots(4);
    if (!crystal.has_tip()) crystal.set_tip(0xA4D8FFFF);
  }
  return filled;
}

items::Polearm Filled(const items::Polearm& polearm) {
  float head_length = 0.34f;
  float head_width = 0.1f;
  switch (polearm.head()) {
    case items::Polearm::HEAD_BROAD:
      head_length = 0.42f;
      head_width = 0.15f;
      break;
    case items::Polearm::HEAD_SPIKE:
      head_length = 0.42f;
      head_width = 0.036f;
      break;
    case items::Polearm::HEAD_HALBERD:
      head_length = 0.52f;
      head_width = 0.26f;
      break;
    case items::Polearm::HEAD_GLAIVE:
      head_length = 0.62f;
      head_width = 0.13f;
      break;
    default:
      break;
  }
  items::Polearm filled = polearm;
  if (!polearm.has_head_length()) filled.set_head_length(head_length);
  if (!polearm.has_head_width()) filled.set_head_width(head_width);
  if (!polearm.has_shaft()) filled.set_shaft(0.034f);
  if (!polearm.has_socket()) filled.set_socket(0.12f);
  if (!polearm.has_bands()) filled.set_bands(2);
  if (!polearm.has_tassel()) filled.set_tassel(0.0f);
  if (!polearm.has_butt()) filled.set_butt(0.05f);
  if (!polearm.has_wood()) filled.set_wood(0x7A5230FF);
  if (!polearm.has_steel()) filled.set_steel(0x6A7182FF);
  if (!polearm.has_edge()) filled.set_edge(0xB4B8C0FF);
  if (!polearm.has_band()) filled.set_band(0x45464EFF);
  if (!polearm.has_tassel_color()) filled.set_tassel_color(0xB0302CFF);
  return filled;
}

items::Axe Filled(const items::Axe& axe) {
  items::Axe filled = axe;
  if (!axe.has_blades()) filled.set_blades(1);
  if (!axe.has_bit()) filled.set_bit(0.24f);
  if (!axe.has_reach()) filled.set_reach(0.17f);
  if (!axe.has_beard()) filled.set_beard(0.05f);
  if (!axe.has_curve()) filled.set_curve(0.03f);
  if (!axe.has_spike()) filled.set_spike(0.0f);
  if (!axe.has_haft()) filled.set_haft(0.036f);
  if (!axe.has_wraps()) filled.set_wraps(6);
  if (!axe.has_wood()) filled.set_wood(0x6B4423FF);
  if (!axe.has_steel()) filled.set_steel(0x5D6375FF);
  if (!axe.has_edge()) filled.set_edge(0xB8BCC4FF);
  if (!axe.has_wrap()) filled.set_wrap(0x3E2A1EFF);
  return filled;
}

items::Pickaxe Filled(const items::Pickaxe& pickaxe) {
  items::Pickaxe filled = pickaxe;
  if (!pickaxe.has_head()) filled.set_head(0.56f);
  if (!pickaxe.has_bend()) filled.set_bend(0.09f);
  if (!pickaxe.has_haft()) filled.set_haft(0.036f);
  if (!pickaxe.has_wood()) filled.set_wood(0x6B4423FF);
  if (!pickaxe.has_steel()) filled.set_steel(0x5D6375FF);
  if (!pickaxe.has_band()) filled.set_band(0x3E2A1EFF);
  return filled;
}

items::Shield Filled(const items::Shield& shield) {
  const bool tower = shield.shape() == items::Shield::SHAPE_TOWER;
  items::Shield filled = shield;
  if (!shield.has_width()) filled.set_width(tower ? 0.66f : 0.7f);
  if (!shield.has_bulge()) filled.set_bulge(tower ? 0.14f : 0.12f);
  if (!shield.has_rim()) filled.set_rim(0.05f);
  if (!shield.has_boss()) filled.set_boss(0.0f);
  if (!shield.has_ribs()) filled.set_ribs(0);
  if (!shield.has_horns()) filled.set_horns(0.0f);
  if (!shield.has_cracks()) filled.set_cracks(0);
  if (!shield.has_face()) filled.set_face(0x6B4A30FF);
  if (!shield.has_back()) filled.set_back(0x4A3426FF);
  if (!shield.has_steel()) filled.set_steel(0x6A6E78FF);
  if (!shield.has_edge()) filled.set_edge(0x2A2430FF);
  return filled;
}

items::Mace Filled(const items::Mace& mace) {
  float size = 0.2f;
  uint32_t points = 0;
  float spike = 0.07f;
  if (mace.head() == items::Mace::HEAD_FLANGED) {
    size = 0.1f;
    points = 6;
    spike = 0.04f;
  } else if (mace.head() == items::Mace::HEAD_SPIKED) {
    size = 0.12f;
    points = 14;
    spike = 0.05f;
  }
  items::Mace filled = mace;
  if (!mace.has_size()) filled.set_size(size);
  if (!mace.has_points()) filled.set_points(points);
  if (!mace.has_spike()) filled.set_spike(spike);
  if (!mace.has_haft()) filled.set_haft(0.034f);
  if (!mace.has_wraps()) filled.set_wraps(5);
  if (!mace.has_wood()) filled.set_wood(0x5A3A22FF);
  if (!mace.has_steel()) filled.set_steel(0x6A6E78FF);
  if (!mace.has_wrap()) filled.set_wrap(0x5C2A1EFF);
  if (!mace.has_edge()) filled.set_edge(0x9EA2ACFF);
  return filled;
}

items::Staff Filled(const items::Staff& staff) {
  items::Staff filled = staff;
  if (!staff.has_size()) {
    filled.set_size(staff.gem() == items::Staff::GEM_CRYSTAL ? 0.08f : 0.11f);
  }
  if (!staff.has_strands()) filled.set_strands(1);
  if (!staff.has_twist()) filled.set_twist(0.0f);
  if (!staff.has_knots()) filled.set_knots(2);
  if (!staff.has_prongs()) filled.set_prongs(3);
  if (!staff.has_shaft()) filled.set_shaft(0.04f);
  if (!staff.has_glow()) filled.set_glow(1.5f);
  if (!staff.has_wood()) filled.set_wood(0x6E4B2EFF);
  if (!staff.has_gem_color()) filled.set_gem_color(0x66D9FFFF);
  if (!staff.has_prong()) filled.set_prong(0xB89850FF);
  return filled;
}

float HeadHeight(const items::Mace& mace) {
  switch (mace.head()) {
    case items::Mace::HEAD_FLANGED:
      return mace.size() * 1.6f;
    case items::Mace::HEAD_SPIKED:
      return mace.size() + (mace.points() > 0 ? mace.spike() : 0.0f);
    default:
      return mace.size() * 0.42f + (mace.points() > 2 ? mace.spike() : 0.0f);
  }
}

float HeadHeight(const items::Staff& staff) {
  constexpr float kCollar = 0.035f;
  return (staff.gem() == items::Staff::GEM_CRYSTAL ? staff.size() * 2.4f
                                                   : staff.size()) +
         kCollar;
}

absl::Status CheckWeaponLook(const items::Look& look) {
  absl::Status checked = absl::OkStatus();
  const bool shaped = look.has_polearm() || look.has_axe() || look.has_mace() ||
                      look.has_staff() || look.has_shield();
  if ((shaped || look.has_sword()) &&
      !(look.length() > 0.0f && look.grip() >= 0.0f && look.grip() <= 1.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("a weapon ", look.length(), " m long, held ", look.grip(),
                     " of the way up, where it's longer than 0 and held "
                     "from 0 to 1 of the way"));
  }
  if (look.has_second_grip() &&
      !(look.second_grip() >= 0.0f && look.second_grip() <= 1.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("the left hand holds it ", look.second_grip(),
                     " of the way up, where it holds it from 0 to 1"));
  }
  constexpr float kFists = 0.1f;
  if (look.has_second_grip() &&
      !(std::abs(look.second_grip() - look.grip()) * look.length() >= kFists)) {
    return absl::InvalidArgumentError(
        absl::StrCat("the hands hold it ", look.grip(), " and ",
                     look.second_grip(), " of the way up the ", look.length(),
                     " m, where they need ", kFists, " m between them"));
  }
  if (look.has_raise() && !(std::abs(look.raise()) <= 180.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("a weapon is raised ", look.raise(),
                     " degrees, where it's raised from -180 to 180"));
  }
  if (look.has_sword()) {
    checked.Update(CheckSword(look.sword()));
  }
  if (look.has_polearm()) {
    checked.Update(CheckPolearm(look.polearm(), look.length()));
  }
  if (look.has_axe()) {
    checked.Update(CheckAxe(look.axe(), look.length()));
  }
  if (look.has_mace()) {
    checked.Update(CheckMace(look.mace(), look.length()));
  }
  if (look.has_staff()) {
    checked.Update(CheckStaff(look.staff(), look.length()));
  }
  if (look.has_shield()) {
    checked.Update(CheckShield(look.shield(), look.length()));
  }
  return checked;
}

}  // namespace nanommo
