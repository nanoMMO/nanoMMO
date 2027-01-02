#include "client/render/cube_batch.h"

#include <cstddef>
#include <functional>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

namespace nanommo {

CubeBatch::CubeBatch()
    : models_{LoadModelFromMesh(Block().Upload()),
              LoadModelFromMesh(Disc().Upload()),
              LoadModelFromMesh(Spire().Upload()),
              LoadModelFromMesh(GenMeshSphere(0.5f, 5, 7)),
              LoadModelFromMesh(Crystal().Upload()),
              LoadModelFromMesh(RingStone().Upload()),
              LoadModelFromMesh(Horn().Upload()),
              LoadModelFromMesh(HornTip().Upload()),
              LoadModelFromMesh(Swallowtail().Upload())} {}

CubeBatch::~CubeBatch() {
  for (const Model& model : models_) {
    UnloadModel(model);
  }
}

void CubeBatch::set_surface(const Uniforms& surface) {
  surface_ = &surface;
  for (const Model& model : models_) {
    model.materials[0].shader = surface.shader();
  }
}

const Model& CubeBatch::ModelOf(const Cube& cube) const {
  return models_.at(static_cast<std::size_t>(cube.shape));
}

void CubeBatch::Add(const Cube& cube, const Matrix& place, float dissolve,
                    Instances& into) const {
  into.Add(ModelOf(cube).meshes[0], place,
           {.color = cube.color,
            .emission = cube.glow,
            .dissolve = dissolve,
            .stone = cube.stone});
}

void CubeBatch::Gather(std::span<const std::vector<Cube>* const> cubes,
                       float seconds) {
  seconds_ = seconds;
  plain_.Clear();
  added_.clear();
  textured_.clear();
  for (const std::vector<Cube>* some : cubes) {
    for (const Cube& cube : *some) {
      if (cube.texture.id != 0) {
        textured_.push_back(&cube);
        continue;
      }
      plain_.Group();
      added_.push_back(&cube);
      Add(cube, PlaceOf(cube, seconds), 0.0f, plain_);
    }
  }
  plain_.Send();
}

int CubeBatch::Draw(
    Shader shader,
    const std::function<bool(Vector3 at, float reach)>& shown) const {
  int drawn = 0;
  const auto counts = [&](const Cube& cube) {
    const bool counted = shown(cube.position, Vector3Length(cube.size));
    drawn += counted ? 1 : 0;
    return counted;
  };
  plain_.Draw(shader, [&](int group) { return counts(*added_[group]); });
  for (const Cube* cube : textured_) {
    if (counts(*cube)) {
      DrawAlone(*surface_, *cube, seconds_);
    }
  }
  return drawn;
}

void CubeBatch::DrawAlone(const Uniforms& surface, const Cube& cube,
                          float seconds) const {
  const Model& model = ModelOf(cube);
  Material& material = model.materials[0];
  material.maps[MATERIAL_MAP_DIFFUSE].color = cube.color;
  Texture2D& diffuse = material.maps[MATERIAL_MAP_DIFFUSE].texture;
  const Texture2D plain = diffuse;
  const Shader usual = material.shader;
  material.shader = surface.shader();
  if (cube.texture.id != 0) {
    diffuse = cube.texture;
  }
  surface.Set("tile", cube.tile);
  surface.Set("stone", cube.stone);
  surface.Set("emission", cube.glow);
  DrawMesh(model.meshes[0], material, PlaceOf(cube, seconds));
  for (const char* name : {"tile", "stone", "emission"}) {
    surface.Set(name, 0.0f);
  }
  material.shader = usual;
  diffuse = plain;
}

}  // namespace nanommo
