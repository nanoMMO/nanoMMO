#include "client/render/live_mesh.h"

#include <array>

#include <raylib.h>
#include "gtest/gtest.h"

namespace {

using nanommo::LiveMesh;

constexpr std::array<Vector3, 3> kFace = {
    {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}}};

TEST(LiveMesh, IsFilledWithoutAWindow) {
  LiveMesh mesh(4, Shader{});
  EXPECT_EQ(mesh.triangles(), 0);

  mesh.Add(kFace[0], kFace[1], kFace[2], RED);
  mesh.Add(kFace[0], kFace[2], kFace[1], RED);
  EXPECT_EQ(mesh.triangles(), 2);

  mesh.Clear();
  EXPECT_EQ(mesh.triangles(), 0);
}

TEST(LiveMesh, LeavesOutWhatItHasNoRoomFor) {
  LiveMesh mesh(2, Shader{});
  for (int k = 0; k < 5; ++k) {
    mesh.Add(kFace[0], kFace[1], kFace[2], RED);
  }
  EXPECT_EQ(mesh.triangles(), 2);
}

TEST(LiveMesh, HasNothingToUploadWithoutTriangles) {
  LiveMesh mesh(0, Shader{});
  mesh.Add(kFace[0], kFace[1], kFace[2], RED);
  mesh.Upload();
  mesh.Draw();
  EXPECT_EQ(mesh.triangles(), 0);
}

}  // namespace
