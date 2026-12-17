#include "common/reinforcement-learning/model.h"

#include <format>
#include <string>

namespace nanommo {
namespace {

/// Where each leg's hip sits on the front of the body, and the angle it
/// points at, in degrees from straight ahead, to the left for the left legs.
struct Mount {
  std::string_view x;
  std::string_view y;
  int angle;
};

constexpr std::array<Mount, 8> kMounts = {{
    {"0.0460", "0.0321", 40},
    {"0.0155", "0.0483", 75},
    {"-0.0155", "0.0483", 105},
    {"-0.0460", "0.0321", 140},
    {"0.0460", "-0.0321", -40},
    {"0.0155", "-0.0483", -75},
    {"-0.0155", "-0.0483", -105},
    {"-0.0460", "-0.0321", -140},
}};

/// A leg is a hip, then a femur 16 cm long rising at 40 degrees, then a tibia
/// 24 cm long falling at 70, with the foot at its end.
std::string Leg(std::string_view name, const Mount& mount) {
  return std::format(R"(
      <body name="{0}_coxa" pos="{1} {2} 0" euler="0 0 {3}">
        <joint name="{0}_yaw" axis="0 0 1" range="-35 35"/>
        <geom type="sphere" size="0.014" mass="0.01" rgba=".25 .2 .17 1"/>
        <body name="{0}_femur">
          <joint name="{0}_lift" axis="0 -1 0" range="-45 50"/>
          <geom type="capsule" fromto="0 0 0 0.1226 0 0.1028" size="0.011" mass="0.03" rgba=".3 .24 .2 1"/>
          <body name="{0}_tibia" pos="0.1226 0 0.1028">
            <joint name="{0}_knee" axis="0 -1 0" range="-50 50"/>
            <geom type="capsule" fromto="0 0 0 0.0821 0 -0.2255" size="0.008" mass="0.02" rgba=".22 .18 .15 1"/>
            <site name="{0}_tip" pos="0.0821 0 -0.2255" size="0.012"/>
          </body>
        </body>
      </body>)",
                     name, mount.x, mount.y, mount.angle);
}

}  // namespace

std::string SpiderXml() {
  std::string legs;
  std::string actuators;
  std::string sensors;
  for (size_t i = 0; i < kSpiderLegs.size(); i++) {
    const std::string_view leg = kSpiderLegs[i];
    legs += Leg(leg, kMounts[i]);
    // A position actuator pulls its joint towards the angle it's given, as a
    // spring of 15 newton metres a radian with a damper, up to 3 newton
    // metres.
    for (std::string_view joint : {"yaw", "lift", "knee"}) {
      actuators += std::format(
          R"(<position joint="{}_{}" kp="15" kv="0.3" forcerange="-3 3" ctrlrange="-1.2 1.2"/>)",
          leg, joint);
    }
    sensors += std::format(R"(<touch name="{0}_touch" site="{0}_tip"/>)", leg);
  }
  return std::format(R"(<mujoco model="spider">
  <compiler angle="degree"/>
  <option timestep="0.005" integrator="implicitfast"/>
  <default>
    <joint damping="0.05" armature="0.01" limited="true"/>
    <geom contype="0" conaffinity="1" friction="1.0 0.02 0.01" condim="3"/>
  </default>
  <asset>
    <hfield name="terrain" nrow="{0}" ncol="{0}" size="{1:.1f} {1:.1f} 0.1 0.05"/>
  </asset>
  <worldbody>
    <geom name="terrain" type="hfield" hfield="terrain" contype="1" conaffinity="0"/>
    <body name="body" pos="0 0 0.2">
      <freejoint name="root"/>
      <geom name="thorax" type="ellipsoid" size="0.08 0.07 0.04" mass="0.6" rgba=".28 .22 .18 1"/>
      <geom name="abdomen" type="ellipsoid" size="0.11 0.09 0.075" pos="-0.17 0 0.03" mass="0.8" rgba=".33 .26 .2 1"/>
      <geom type="sphere" size="0.012" pos="0.07 0.025 0.02" mass="0" rgba=".05 .05 .05 1"/>
      <geom type="sphere" size="0.012" pos="0.07 -0.025 0.02" mass="0" rgba=".05 .05 .05 1"/>{2}
    </body>
  </worldbody>
  <actuator>{3}</actuator>
  <sensor>{4}</sensor>
</mujoco>
)",
                     kSpiderGroundSamples, kSpiderGroundSize, legs, actuators,
                     sensors);
}

}  // namespace nanommo
