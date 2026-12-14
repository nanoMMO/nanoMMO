// The spider's world, which MuJoCo simulates and raylib draws, each foot
// green while it's down and red in the air. W A S D Q E command a policy.
//   nanommo_spider_view [policy.json]

#include <mujoco/mujoco.h>
#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

#include "common/spider/body.h"
#include "common/spider/walker.h"

namespace nanommo {
namespace {

constexpr Color kGround = {118, 128, 96, 255};
constexpr Color kDown = {64, 216, 90, 255};
constexpr Color kUp = {242, 64, 51, 255};

// MuJoCo's z is up and raylib's y is, so a point (x, y, z) in the spider's
// world is (x, z, -y) in the window's, which is a turn about x and keeps
// both right-handed.
Vector3 ToScreen(const double* p) {
  return {static_cast<float>(p[0]), static_cast<float>(p[2]),
          static_cast<float>(-p[1])};
}

// A light from above and to the side, with enough of it everywhere that the
// side in shadow still shows its shape.
constexpr const char* kVertex = R"(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matNormal;
out vec3 normal;
void main() {
  normal = normalize((matNormal * vec4(vertexNormal, 0.0)).xyz);
  gl_Position = mvp * vec4(vertexPosition, 1.0);
})";
constexpr const char* kFragment = R"(#version 330
in vec3 normal;
uniform vec4 colDiffuse;
out vec4 color;
void main() {
  float light = max(dot(normalize(normal), normalize(vec3(0.4, 1.0, 0.3))), 0.0);
  color = vec4(colDiffuse.rgb * (0.45 + 0.55 * light), colDiffuse.a);
})";

class Painter {
 public:
  Painter()
      : sphere_(GenMeshSphere(1, 16, 16)),
        cylinder_(GenMeshCylinder(1, 1, 16)) {
    material_ = LoadMaterialDefault();
    material_.shader = LoadShaderFromMemory(kVertex, kFragment);
  }
  ~Painter() {
    UnloadMesh(sphere_);
    UnloadMesh(cylinder_);
    UnloadShader(material_.shader);
  }

  // A sphere scaled along the geom's own axes, which makes an ellipsoid.
  void Ellipsoid(const double* p, const double* r, const double* size,
                 Color color) {
    Matrix m = Rotation(r);
    m = MatrixMultiply(MatrixScale(size[0], size[1], size[2]), m);
    Draw(sphere_, Place(m, ToScreen(p)), color);
  }

  // A cylinder from a to b, with a sphere at each end.
  void Capsule(Vector3 a, Vector3 b, float radius, Color color) {
    const Vector3 axis = Vector3Subtract(b, a);
    const float length = Vector3Length(axis);
    const Vector3 y = Vector3Scale(axis, 1 / length);
    const Vector3 side =
        std::abs(y.y) < 0.9f ? Vector3{0, 1, 0} : Vector3{1, 0, 0};
    const Vector3 x = Vector3Normalize(Vector3CrossProduct(side, y));
    const Vector3 z = Vector3CrossProduct(x, y);
    Matrix m = {x.x * radius,
                y.x * length,
                z.x * radius,
                a.x,
                x.y * radius,
                y.y * length,
                z.y * radius,
                a.y,
                x.z * radius,
                y.z * length,
                z.z * radius,
                a.z,
                0,
                0,
                0,
                1};
    Draw(cylinder_, m, color);
    Ball(a, radius, color);
    Ball(b, radius, color);
  }

  void Ball(Vector3 p, float radius, Color color) {
    Draw(sphere_,
         MatrixMultiply(MatrixScale(radius, radius, radius),
                        MatrixTranslate(p.x, p.y, p.z)),
         color);
  }

 private:
  // The geom's rotation, rows in MuJoCo's frame, turned into the window's.
  static Matrix Rotation(const double* r) {
    const Vector3 cx = ToScreen(std::array<double, 3>{r[0], r[3], r[6]}.data());
    const Vector3 cy = ToScreen(std::array<double, 3>{r[1], r[4], r[7]}.data());
    const Vector3 cz = ToScreen(std::array<double, 3>{r[2], r[5], r[8]}.data());
    return {cx.x, cy.x, cz.x, 0, cx.y, cy.y, cz.y, 0,
            cx.z, cy.z, cz.z, 0, 0,    0,    0,    1};
  }
  static Matrix Place(Matrix m, Vector3 p) {
    return MatrixMultiply(m, MatrixTranslate(p.x, p.y, p.z));
  }
  void Draw(const Mesh& mesh, const Matrix& m, Color color) {
    material_.maps[MATERIAL_MAP_DIFFUSE].color = color;
    DrawMesh(mesh, material_, m);
  }

  Mesh sphere_;
  Mesh cylinder_;
  Material material_;
};

Color ColorOf(const float* rgba) {
  return {static_cast<unsigned char>(rgba[0] * 255),
          static_cast<unsigned char>(rgba[1] * 255),
          static_cast<unsigned char>(rgba[2] * 255), 255};
}

void DrawSpider(Painter& painter, const SpiderBody& spider) {
  const mjModel& m = spider.model();
  const mjData& d = spider.data();
  for (int g = 0; g < m.ngeom; g++) {
    const double* p = d.geom_xpos + 3 * g;
    const double* r = d.geom_xmat + 9 * g;
    const double* size = m.geom_size + 3 * g;
    const Color color = ColorOf(m.geom_rgba + 4 * g);
    switch (m.geom_type[g]) {
      case mjGEOM_SPHERE:
        painter.Ball(ToScreen(p), static_cast<float>(size[0]), color);
        break;
      case mjGEOM_ELLIPSOID:
        painter.Ellipsoid(p, r, size, color);
        break;
      case mjGEOM_CAPSULE: {
        // A capsule lies along its own z, half its length each way.
        const std::array<double, 3> a = {p[0] - r[2] * size[1],
                                         p[1] - r[5] * size[1],
                                         p[2] - r[8] * size[1]};
        const std::array<double, 3> b = {p[0] + r[2] * size[1],
                                         p[1] + r[5] * size[1],
                                         p[2] + r[8] * size[1]};
        painter.Capsule(ToScreen(a.data()), ToScreen(b.data()),
                        static_cast<float>(size[0]), color);
        break;
      }
      default:  // the ground, which the window draws itself
        break;
    }
  }
  const auto feet = spider.Feet();
  const auto down = spider.FeetDown();
  for (int i = 0; i < 8; i++) {
    painter.Ball(ToScreen(feet[i].data()), 0.014f, down[i] ? kDown : kUp);
  }
}

// The command from the keys held down: 0.4 m/s ahead, 0.15 back, 0.25 to
// the side, and 0.8 radians a second of turn.
SpiderCommand FromKeys() {
  SpiderCommand c;
  if (IsKeyDown(KEY_W)) c.forward += 0.4;
  if (IsKeyDown(KEY_S)) c.forward -= 0.15;
  if (IsKeyDown(KEY_A)) c.left += 0.25;
  if (IsKeyDown(KEY_D)) c.left -= 0.25;
  if (IsKeyDown(KEY_Q)) c.turn += 0.8;
  if (IsKeyDown(KEY_E)) c.turn -= 0.8;
  return c;
}

}  // namespace
}  // namespace nanommo

int main(int argc, char** argv) {
  using nanommo::SpiderBody;
  std::unique_ptr<nanommo::SpiderWalker> walker;
  if (argc > 1) {
    std::ifstream file(argv[1]);
    std::stringstream json;
    json << file.rdbuf();
    walker = std::make_unique<nanommo::SpiderWalker>(json.str());
    walker->Reset(0, 0, 0);
  }
  SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI);
  InitWindow(1280, 720, "Spider");
  SetTargetFPS(60);
  {
    nanommo::Painter painter;
    SpiderBody standing;
    standing.Reset(0, 0, 0, 0);
    std::array<float, nanommo::kSpiderJoints> still{};
    Camera3D camera = {};
    camera.up = {0, 1, 0};
    camera.fovy = 40;
    camera.projection = CAMERA_PERSPECTIVE;
    double ahead = 0;
    while (!WindowShouldClose()) {
      if (IsKeyPressed(KEY_R)) {
        standing.Reset(0, 0, 0, 0);
        if (walker) walker->Reset(0, 0, 0);
      }
      const nanommo::SpiderCommand command = nanommo::FromKeys();
      // The world moves on 50 times a second, whatever the window's rate.
      ahead += GetFrameTime();
      for (int k = 0; ahead >= SpiderBody::kControlStep && k < 5; k++) {
        if (walker) {
          walker->Step(command);
        } else {
          standing.Step(still);
        }
        ahead -= SpiderBody::kControlStep;
      }
      ahead = std::min(ahead, SpiderBody::kControlStep);
      const SpiderBody& spider = walker ? walker->body() : standing;

      const Vector3 body = nanommo::ToScreen(spider.data().qpos);
      camera.target = {body.x, 0.08f, body.z};
      camera.position = {body.x + 0.9f, 0.55f, body.z + 0.9f};
      int down = 0;
      for (bool foot : spider.FeetDown()) down += foot;

      BeginDrawing();
      ClearBackground({150, 172, 190, 255});
      BeginMode3D(camera);
      DrawPlane({body.x, 0, body.z}, {40, 40}, nanommo::kGround);
      DrawGrid(80, 0.25f);
      nanommo::DrawSpider(painter, spider);
      EndMode3D();
      DrawText(std::format("feet down {} of 8", down).c_str(), 20, 20, 24,
               RAYWHITE);
      EndDrawing();
    }
  }
  CloseWindow();
}
