#include "client/render/pending_shader.h"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>

#include <raylib.h>
#include <rlgl.h>

#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
#include <GLES3/gl3.h>
#else
// OpenGL's functions as raylib loads them with the window.
#include "external/glad.h"
#endif

namespace nanommo {
namespace {

struct Attribute {
  ShaderLocationIndex index;
  GLuint at;
  const char* name;
};

// The places that raylib's meshes and batches send their vertices to, and the
// names that it knows.
constexpr std::array kAttributes = {
    Attribute{SHADER_LOC_VERTEX_POSITION,
              RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, "vertexPosition"},
    Attribute{SHADER_LOC_VERTEX_TEXCOORD01,
              RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, "vertexTexCoord"},
    Attribute{SHADER_LOC_VERTEX_NORMAL,
              RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, "vertexNormal"},
    Attribute{SHADER_LOC_VERTEX_COLOR, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR,
              "vertexColor"},
    Attribute{SHADER_LOC_VERTEX_TANGENT,
              RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT, "vertexTangent"},
    Attribute{SHADER_LOC_VERTEX_TEXCOORD02,
              RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD2, "vertexTexCoord2"},
    Attribute{SHADER_LOC_VERTEX_BONEIDS,
              RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES,
              "vertexBoneIndices"},
    Attribute{SHADER_LOC_VERTEX_BONEWEIGHTS,
              RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEWEIGHTS,
              "vertexBoneWeights"},
    Attribute{SHADER_LOC_VERTEX_INSTANCETRANSFORM,
              RL_DEFAULT_SHADER_ATTRIB_LOCATION_INSTANCETRANSFORM,
              "instanceTransform"},
};

constexpr std::array<std::pair<ShaderLocationIndex, const char*>, 10>
    kUniforms = {{{SHADER_LOC_MATRIX_MVP, "mvp"},
                  {SHADER_LOC_MATRIX_VIEW, "matView"},
                  {SHADER_LOC_MATRIX_PROJECTION, "matProjection"},
                  {SHADER_LOC_MATRIX_MODEL, "matModel"},
                  {SHADER_LOC_MATRIX_NORMAL, "matNormal"},
                  {SHADER_LOC_MATRIX_BONETRANSFORMS, "boneMatrices"},
                  {SHADER_LOC_COLOR_DIFFUSE, "colDiffuse"},
                  {SHADER_LOC_MAP_DIFFUSE, "texture0"},
                  {SHADER_LOC_MAP_SPECULAR, "texture1"},
                  {SHADER_LOC_MAP_NORMAL, "texture2"}}};

GLuint Compile(GLenum stage, const std::string& glsl) {
  const GLuint part = glCreateShader(stage);
  const char* text = glsl.c_str();
  glShaderSource(part, 1, &text, nullptr);
  glCompileShader(part);
  return part;
}

void Log(GLuint program, const char* errors) {
  if (*errors != '\0') {
    TraceLog(LOG_WARNING, "SHADER: [ID %u] %s", program, errors);
  }
}

void LogErrors(GLuint program, std::span<const GLuint> parts) {
  std::array<char, 1024> errors{};
  constexpr auto kSize = static_cast<GLsizei>(errors.size());
  for (const GLuint part : parts) {
    glGetShaderInfoLog(part, kSize, nullptr, errors.data());
    Log(program, errors.data());
  }
  glGetProgramInfoLog(program, kSize, nullptr, errors.data());
  Log(program, errors.data());
}

// Where the shader has what raylib sets, which UnloadShader() frees.
int* LocationsOf(GLuint program) {
  auto* const found =
      static_cast<int*>(MemAlloc(RL_MAX_SHADER_LOCATIONS * sizeof(int)));
  const std::span<int> locations(found, RL_MAX_SHADER_LOCATIONS);
  std::ranges::fill(locations, -1);
  for (const Attribute& attribute : kAttributes) {
    locations[attribute.index] = glGetAttribLocation(program, attribute.name);
  }
  for (const auto& [index, name] : kUniforms) {
    locations[index] = glGetUniformLocation(program, name);
  }
  return found;
}

}  // namespace

PendingShader::PendingShader(const std::string& vertex,
                             const std::string& fragment)
    : shader_{.id = glCreateProgram(), .locs = nullptr},
      parts_{Compile(GL_VERTEX_SHADER, vertex),
             Compile(GL_FRAGMENT_SHADER, fragment)} {
  for (const GLuint part : parts_) {
    glAttachShader(shader_.id, part);
  }
  for (const Attribute& attribute : kAttributes) {
    glBindAttribLocation(shader_.id, attribute.at, attribute.name);
  }
  glLinkProgram(shader_.id);
  // A browser would collect the calls until the next frame.
  glFlush();
}

const Shader& PendingShader::Wait() {
  if (shader_.locs != nullptr) {
    return shader_;
  }
  GLint linked = GL_FALSE;
  glGetProgramiv(shader_.id, GL_LINK_STATUS, &linked);
  if (linked == GL_FALSE) {
    LogErrors(shader_.id, parts_);
  }
  for (const GLuint part : parts_) {
    glDetachShader(shader_.id, part);
    glDeleteShader(part);
  }
  if (linked == GL_TRUE) {
    shader_.locs = LocationsOf(shader_.id);
  } else {
    glDeleteProgram(shader_.id);
    shader_ = {.id = rlGetShaderIdDefault(), .locs = rlGetShaderLocsDefault()};
  }
  return shader_;
}

}  // namespace nanommo
