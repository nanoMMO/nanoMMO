file(GLOB shaders "${FOLDER}/*.vert" "${FOLDER}/*.frag" "${FOLDER}/*.glsl")
set(sources "")
set(names "")
foreach(shader ${shaders})
  get_filename_component(name "${shader}" NAME)
  string(MAKE_C_IDENTIFIER "${name}" id)
  file(READ "${shader}" bytes HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1, " bytes "${bytes}")
  string(APPEND sources "constexpr unsigned char ${id}[] = {${bytes}0x00};\n")
  string(APPEND names "    {\"${name}\", ${id}},\n")
endforeach()
string(CONFIGURE [=[#include "client/render/glsl.h"

#include <string_view>

namespace nanommo {
namespace {

struct Embedded {
  std::string_view name;
  const unsigned char* source;
};

@sources@
constexpr Embedded kEmbedded[] = {
@names@};

}  // namespace

const char* EmbeddedGlsl(std::string_view name) {
  for (const Embedded& embedded : kEmbedded) {
    if (embedded.name == name) {
      return reinterpret_cast<const char*>(embedded.source);
    }
  }
  return nullptr;
}

}  // namespace nanommo
]=] code @ONLY)
file(WRITE "${OUTPUT}" "${code}")
