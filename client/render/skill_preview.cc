#include "client/render/skill_preview.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"

namespace nanommo {

namespace {

// By id in monsters.txtpb.
constexpr uint32_t kSkeleton = 1;

// Meters between the two, at most.
constexpr float kApart = 3.5f;

// Seconds between two casts.
constexpr float kRests = 0.7f;

// From the side, with the player on the left, and with room for a leap over the
// heads. The skeleton is northwest.
constexpr Camera3D kCamera = {.position = {5.0f, 3.1f, -7.6f},
                              .target = {-1.5f, 1.75f, -1.2f},
                              .up = {0.0f, 1.0f, 0.0f},
                              .fovy = 30.0f,
                              .projection = CAMERA_PERSPECTIVE};

/// Sets what Interpolation does, which a world stepped in each frame can do
/// without.
template <typename Unit>
void Settle(Unit& unit) {
  unit.set_drawn_x(Metres(unit.x_cm()));
  unit.set_drawn_z(Metres(unit.z_cm()));
}

}  // namespace

SkillPreview::SkillPreview(const Content& content)
    : rehearsal_(content, ground_, 0), animator_(content), fx_(content.skills) {
  Begin();
}

void SkillPreview::Begin() {
  rested_ = 0.0f;
  // Without the skill they stand, as they do for 0.
  rehearsal_
      .Begin({}, kSkeleton,
             skill_ != 0 ? protocol::MOTION_SKILL : protocol::MOTION_IDLE,
             skill_, kApart)
      .IgnoreError();
}

void SkillPreview::Show(uint32_t skill) {
  if (skill != skill_) {
    skill_ = skill;
    Begin();
  }
}

void SkillPreview::Render(const Renderer& renderer, float seconds, int width) {
  if (!sheet_ || sheet_->texture().width != width) {
    sheet_.reset();
    sheet_.emplace(width, static_cast<int>(static_cast<float>(width) / kShape));
    SetTextureFilter(sheet_->texture(), TEXTURE_FILTER_BILINEAR);
  }
  rehearsal_.Step(seconds, false);
  protocol::World world;
  world.set_you(Rehearsal::kId);
  rehearsal_.Show(world);
  for (protocol::Player& player : *world.mutable_players()) {
    Settle(player);
  }
  for (protocol::Monster& monster : *world.mutable_monsters()) {
    Settle(monster);
  }
  const WorldGround ground(ground_);
  std::vector<Figure> figures = animator_.Update(world, seconds, &ground);
  const auto you = std::ranges::find_if(renderer.figures(), &Figure::you);
  const auto caster = std::ranges::find_if(figures, &Figure::you);
  playing_.reset();
  if (skill_ != 0 && caster != figures.end() && caster->to_skill == skill_ &&
      caster->to == protocol::MOTION_SKILL) {
    playing_ = caster->to_time;
  }
  if (you != renderer.figures().end() && caster != figures.end()) {
    caster->color = you->color;
    caster->features = you->features;
    caster->weapon = you->weapon;
    caster->wearing = you->wearing;
  }
  fx_.Update(figures, seconds);
  fx_.Hold(figures);
  fx_.TakeShocks();
  fx_.TakeContacts();
  sheet_->RenderPreview(renderer, figures, fx_, ground_, kCamera);
  if (rehearsal_.done() && fx_.casts() == 0) {
    rested_ += seconds;
  }
  if (rested_ > kRests) {
    Begin();
  }
}

}  // namespace nanommo
