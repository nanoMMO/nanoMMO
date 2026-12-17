#include "common/reinforcement-learning/body.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>

#include "absl/log/check.h"

namespace nanommo {

SpiderBody::SpiderBody() {
  const std::string xml = SpiderXml();
  // MuJoCo reads its models from files, or from a virtual file system it
  // keeps in memory, where we put the XML under a name of its own.
  mjVFS vfs;
  mj_defaultVFS(&vfs);
  CHECK_EQ(mj_addBufferVFS(&vfs, "spider.xml", xml.data(), xml.size()), 0);
  std::array<char, 1000> error{};
  model_ = mj_loadXML("spider.xml", &vfs, error.data(), error.size());
  mj_deleteVFS(&vfs);
  CHECK(model_ != nullptr) << "the spider's model: " << error.data();
  CHECK_EQ(model_->nu, kSpiderJoints);
  CHECK_EQ(model_->nsensordata, 8);
  data_ = mj_makeData(model_);
  for (size_t i = 0; i < kSpiderLegs.size(); i++) {
    const std::string site = std::format("{}_tip", kSpiderLegs[i]);
    feet_[i] = mj_name2id(model_, mjOBJ_SITE, site.c_str());
    CHECK_GE(feet_[i], 0) << site;
  }
}

SpiderBody::~SpiderBody() {
  mj_deleteData(data_);
  mj_deleteModel(model_);
}

void SpiderBody::Reset(double x, double y, double z, double yaw) {
  mj_resetData(model_, data_);
  // The free joint's position, then its orientation as a quaternion, turned
  // about z.
  data_->qpos[0] = x;
  data_->qpos[1] = y;
  data_->qpos[2] = z + kStandingHeight + 0.03;
  data_->qpos[3] = std::cos(yaw / 2);
  data_->qpos[6] = std::sin(yaw / 2);
  mj_forward(model_, data_);
}

void SpiderBody::Step(std::span<const float, kSpiderJoints> action) {
  for (int i = 0; i < kSpiderJoints; i++) {
    data_->ctrl[i] =
        kActionScale * std::clamp(static_cast<double>(action[i]), -1.0, 1.0);
  }
  for (int k = 0; k < kSubsteps; k++) mj_step(model_, data_);
}

SpiderSense SpiderBody::Sense() const {
  // The body's rotation, row by row, which takes its own frame to the
  // world's, so its transpose takes the world's to its own.
  const mjtNum* r = data_->xmat + 9 * 1;
  SpiderSense sense;
  for (int i = 0; i < 3; i++) {
    sense.velocity[i] = r[0 + i] * data_->qvel[0] + r[3 + i] * data_->qvel[1] +
                        r[6 + i] * data_->qvel[2];
    sense.down[i] = -r[6 + i];
    // A free joint's angular velocity is in the body's frame already.
    sense.spin[i] = data_->qvel[3 + i];
  }
  return sense;
}

std::array<bool, 8> SpiderBody::FeetDown() const {
  std::array<bool, 8> down{};
  for (int i = 0; i < 8; i++) down[i] = data_->sensordata[i] > 0.01;
  return down;
}

std::array<std::array<double, 3>, 8> SpiderBody::Feet() const {
  std::array<std::array<double, 3>, 8> feet{};
  for (int i = 0; i < 8; i++) {
    for (int k = 0; k < 3; k++) feet[i][k] = data_->site_xpos[3 * feet_[i] + k];
  }
  return feet;
}

}  // namespace nanommo
