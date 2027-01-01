#include <array>
#include <cstdlib>
#include <format>
#include <string>
#include <string_view>

#include "absl/base/no_destructor.h"
#include "machine-learning/creature.h"

namespace nanommo {
namespace {

constexpr std::string_view kBone = R"(rgba=".86 .83 .72 1")";
constexpr std::string_view kDark = R"(rgba=".66 .62 .53 1")";
constexpr std::string_view kEye = R"(rgba=".28 .9 1 1")";
/// Without contacts and without mass.
constexpr std::string_view kLook = R"(contype="0" conaffinity="0" mass="0")";

/// Points of a leg in its plane, forward and up from the body's origin, in
/// the pose of the game's rig ("hound-rig" in data/monsters.txtpb).
struct Side {
  std::array<double, 2> hip;
  std::array<double, 2> knee;
  std::array<double, 2> ankle;
  std::array<double, 2> paw;
  std::array<double, 2> toe;
};

/// The origin is 46 cm above the ground, halfway between the hips.
constexpr double kHeight = 0.46;
constexpr Side kHind = {{-0.205, 0.02},
                        {-0.125, -0.16},
                        {-0.255, -0.34},
                        {-0.215, -0.435},
                        {-0.165, -0.448}};
constexpr Side kFront = {{0.205, -0.02},
                         {0.095, -0.21},
                         {0.185, -0.40},
                         {0.215, -0.435},
                         {0.265, -0.448}};

std::string Leg(std::string_view name, const Side& at, double side) {
  const auto from = [](const std::array<double, 2>& a,
                       const std::array<double, 2>& b) {
    return std::format("{:.3f} 0 {:.3f}", b[0] - a[0], b[1] - a[1]);
  };
  const std::string knee = from(at.hip, at.knee);
  const std::string ankle = from(at.knee, at.ankle);
  const std::string paw = from(at.knee, at.paw);
  const std::string toe = from(at.knee, at.toe);
  // The first joint moves the leg outward on both sides.
  return std::format(R"(
      <body name="{0}_shoulder" pos="{1:.3f} {2:.3f} {3:.3f}">
        <joint name="{0}_out" axis="{4} 0 0" range="-30 30"/>
        <geom type="sphere" size="0.028" mass="0.2" {9}/>
        <body name="{0}_thigh">
          <joint name="{0}_hip" axis="0 1 0" range="-60 60"/>
          <geom type="capsule" fromto="0 0 0 {5}" size="0.017" mass="0.45" {10}/>
          <body name="{0}_shank" pos="{5}">
            <joint name="{0}_knee" axis="0 1 0" range="-55 55"/>
            <geom type="sphere" size="0.023" mass="0.05" {9}/>
            <geom type="capsule" fromto="0 0 0 {6}" size="0.013" mass="0.15" {10}/>
            <geom type="capsule" fromto="{6} {7}" size="0.012" mass="0.05" {10}/>
            <geom type="sphere" size="0.025" pos="{7}" mass="0.05" {9}/>
            <geom type="capsule" fromto="{7} {8}" size="0.012" {11} {10}/>
            <site name="{0}_tip" pos="{7}" size="0.035"/>
          </body>
        </body>
      </body>)",
                     name, at.hip[0], 0.09 * side, at.hip[1], side, knee, ankle,
                     paw, toe, kDark, kBone, kLook);
}

/// Pairs of ribs that hang from the spine and meet the breastbone.
std::string Ribs() {
  std::string ribs;
  for (int i = 0; i < 5; i++) {
    const double x = 0.02 + 0.045 * i;
    const double wide = 0.075 - 0.006 * std::abs(i - 2);
    for (int side : {-1, 1}) {
      ribs += std::format(
          R"(
      <geom type="capsule" fromto="{0:.3f} 0 0.06 {1:.3f} {2:.3f} -0.02" size="0.008" {3} {4}/>
      <geom type="capsule" fromto="{1:.3f} {2:.3f} -0.02 {5:.3f} 0 -0.095" size="0.007" {3} {4}/>)",
          x, x - 0.015, side * wide, kLook, kBone, x + 0.005);
    }
  }
  return ribs;
}

Creature Build() {
  Creature c;
  c.name = "bone-hound";
  // A trot, in which the diagonal pairs trade.
  c.legs = {{"HL", 0}, {"HR", 0.5}, {"FL", 0.5}, {"FR", 0}};
  const std::string legs = Leg("HL", kHind, 1) + Leg("HR", kHind, -1) +
                           Leg("FL", kFront, 1) + Leg("FR", kFront, -1);
  c.xml = ModelXml(
      {.name = c.name,
       .joints = R"(damping="0.5" armature="0.02")",
       .actuators =
           R"(kp="80" kv="2.5" forcerange="-40 40" ctrlrange="-1.2 1.2")",
       .leg_joints = {"out", "hip", "knee"},
       .body = std::format(
           R"(    <body name="body" pos="0 0 0.5">
      <freejoint name="root"/>
      <geom name="spine" type="capsule" fromto="-0.205 0 0.04 0.205 0 0.07" size="0.022" mass="2.5" {0}/>
      <geom name="pelvis" type="ellipsoid" size="0.06 0.085 0.035" pos="-0.205 0 0.03" mass="1.5" {1}/>
      <geom name="shoulders" type="ellipsoid" size="0.05 0.085 0.04" pos="0.205 0 0.02" mass="1.5" {1}/>
      <geom name="breastbone" type="capsule" fromto="0.02 0 -0.09 0.205 0 -0.07" size="0.012" mass="1.0" {0}/>
      <geom name="neck" type="capsule" fromto="0.205 0 0.07 0.37 0 0.19" size="0.02" mass="0.3" {0}/>
      <geom name="skull" type="ellipsoid" size="0.075 0.05 0.05" pos="0.40 0 0.21" mass="0.6" {0}/>
      <geom name="snout" type="capsule" fromto="0.44 0 0.195 0.53 0 0.18" size="0.026" mass="0.1" {0}/>
      <geom type="capsule" fromto="0.40 0 0.155 0.50 0 0.135" size="0.014" {2} {1}/>
      <geom type="sphere" size="0.013" pos="0.445 0.032 0.23" {2} {3}/>
      <geom type="sphere" size="0.013" pos="0.445 -0.032 0.23" {2} {3}/>
      <geom type="capsule" fromto="0.37 0.034 0.25 0.355 0.044 0.275" size="0.013" {2} {1}/>
      <geom type="capsule" fromto="0.37 -0.034 0.25 0.355 -0.044 0.275" size="0.013" {2} {1}/>
      <geom type="capsule" fromto="-0.205 0 0.04 -0.305 0 0.06" size="0.014" {2} {0}/>
      <geom type="capsule" fromto="-0.305 0 0.06 -0.425 0 0.02" size="0.012" {2} {0}/>
      <geom type="capsule" fromto="-0.425 0 0.02 -0.535 0 -0.04" size="0.010" {2} {0}/>
      <geom type="capsule" fromto="-0.535 0 -0.04 -0.615 0 -0.11" size="0.008" {2} {0}/>{4}{5}
    </body>)",
           kBone, kDark, kLook, kEye, Ribs(), legs)},
      c.legs);
  c.standing_height = kHeight;
  c.low_height = 0.36;
  c.fallen_height = 0.2;
  c.foot_radius = 0.025;
  c.strength = 40;
  c.swing_height = 0.07;
  c.fastest = {.forward = 1.2, .left = 0.4, .turn = 1.0};
  c.fastest_back = 0.4;
  c.easy = {.forward = 0.8, .left = 0.3, .turn = 0.8};
  c.easy_back = 0.3;
  c.arc = {.forward = 0.6, .turn = 0.5};
  c.speed_tolerance = 0.12;
  c.view_distance = 2;
  c.view_height = 0.35;
  return c;
}

}  // namespace

const Creature& BoneHound() {
  static const absl::NoDestructor<Creature> creature(Build());
  return *creature;
}

}  // namespace nanommo
