#ifndef NANOMMO_CLIENT_FIGURES_SOLIDS_H_
#define NANOMMO_CLIENT_FIGURES_SOLIDS_H_

#include <utility>
#include <vector>

#include <raylib.h>

#include "common/content/figures.pb.h"

namespace nanommo {

struct Solid {
  bool ball = false;
  Vector3 start{};
  Vector3 end{};
  Vector3 size{};
  float flatten = 1.0f;
  Color color{};
  int bone = 0;
};

int BoneNamed(const Model& model, const char* name);

std::vector<Solid> SolidsOf(const Model& model,
                            const std::vector<figures::Part>& parts,
                            float metre);

std::pair<Vector3, Vector3> Across(Vector3 axis);

float Thickness(const Solid& solid);

float Distance(const Solid& solid, Vector3 p);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SOLIDS_H_
