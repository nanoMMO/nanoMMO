#include "client/render/body_batch.h"

#include <algorithm>

namespace nanommo {

namespace {

// Whether the figure or a detached limb is partly dissolved.
bool Crumbles(const Figure& figure) {
  return figure.dissolve > 0.0f ||
         std::ranges::any_of(figure.loose, [](const Loose& loose) {
           return loose.dissolve > 0.0f && loose.dissolve < 1.0f;
         });
}

// As it was before it crumbled, with the crumbling limbs lowered instead.
Figure WholeAgain(const Figure& figure, float tall) {
  Figure whole = figure;
  whole.dissolve = 0.0f;
  for (Loose& loose : whole.loose) {
    if (loose.dissolve < 1.0f) {
      loose.where.at.y -= tall * loose.dissolve;
      loose.dissolve = 0.0f;
    }
  }
  return whole;
}

}  // namespace

void BodyBatch::Clear() {
  groups_.clear();
  bodies_.Clear();
  cells_.Clear();
}

void BodyBatch::Begin(const Body& body) {
  groups_.push_back(body);
  bodies_.Group();
  cells_.Group();
}

void BodyBatch::Add(const Figure& figure, Kind kind, const Pose& pose) {
  if (figure.dissolve >= 1.0f) {
    return;
  }
  const bool crumbles = Crumbles(figure);
  Begin({.figure = &figure, .kind = kind, .casts = !crumbles});
  pose(figure, bodies_, cells_);
  if (!crumbles) {
    return;
  }
  const float tall = HeightOf(figure);
  Begin({.figure = &figure, .kind = kind, .seen = false});
  const float lowered = 1.2f * tall * figure.dissolve;
  bodies_.set_lowered(lowered);
  cells_.set_lowered(lowered);
  pose(WholeAgain(figure, tall), bodies_, cells_);
  bodies_.set_lowered(0.0f);
  cells_.set_lowered(0.0f);
}

void BodyBatch::AddShadow(const Figure& figure, Kind kind, const Pose& pose) {
  Begin({.figure = &figure, .kind = kind, .seen = false});
  pose(figure, bodies_, cells_);
}

void BodyBatch::Send() {
  bodies_.Send();
  cells_.Send();
}

int BodyBatch::Draw(Shader shader, Shader cells, Pass pass,
                    const Shown& shown) const {
  const auto in_pass = [&](int group) {
    const Body& body = groups_[group];
    return (pass == Pass::kShadow ? body.casts : body.seen) &&
           shown(*body.figure);
  };
  int drawn = 0;
  cells_.Draw(cells, in_pass);
  bodies_.Draw(shader, [&](int group) {
    const bool counted = in_pass(group);
    drawn += counted && groups_[group].kind == Kind::kFigure ? 1 : 0;
    return counted;
  });
  return drawn;
}

void BodyBatch::DrawBlended(Shader shader, const Shown& shown) const {
  bodies_.Draw(
      shader,
      [&](int group) {
        const Body& body = groups_[group];
        return body.seen && shown(*body.figure);
      },
      Instances::Blending::kCallers);
}

}  // namespace nanommo
