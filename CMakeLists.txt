cmake_minimum_required(VERSION 3.28)
project(nanommo VERSION 0.118.80 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# C++20 modules aren't used, so skip Clang's scan for them.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# MSVC needs /utf-8 for UTF-8 sources and /bigobj for protobuf's generated code.
if(MSVC)
  add_compile_options(/utf-8 /bigobj)
else()
  # No fused multiply-add. It rounds once and made client prediction differ from the server by up to
  # a millimeter. MSVC doesn't fuse by default.
  add_compile_options(-fno-omit-frame-pointer -ffp-contract=off)
endif()

if(EMSCRIPTEN OR ANDROID)
  set(NANOMMO_CLIENT_ONLY ON)
endif()

# Strips local paths from the binaries of a release.
option(NANOMMO_PACKAGE "Build the client for a release's download" OFF)
if(ANDROID OR (NANOMMO_PACKAGE AND NOT MSVC))
  add_compile_options(
    -ffile-prefix-map=${CMAKE_SOURCE_DIR}/=
    -ffile-prefix-map=${CMAKE_BINARY_DIR}/=build/
  )
endif()
if(ANDROID)
  add_compile_options(-ffile-prefix-map=${ANDROID_NDK}/=ndk/)
endif()

# address,undefined or thread. The two can't be combined.
set(NANOMMO_SANITIZE "" CACHE STRING "Sanitizers to build with")
if(NANOMMO_SANITIZE)
  add_compile_options(-fsanitize=${NANOMMO_SANITIZE} -fno-sanitize-recover=all)
  add_link_options(-fsanitize=${NANOMMO_SANITIZE})
endif()

include(FetchContent)
# tools/patches/README.md describes the patches. On Windows patch comes from Git, since the runners'
# patch 2.5.9 rejects them.
if(WIN32)
  find_package(Git REQUIRED)
  # git is in cmd, bin or mingw64/bin of Git's folder.
  get_filename_component(git_dir "${GIT_EXECUTABLE}" DIRECTORY)
  find_program(NANOMMO_PATCH patch
    HINTS "${git_dir}/../usr/bin" "${git_dir}/../../usr/bin"
    NO_DEFAULT_PATH REQUIRED)
  find_program(NANOMMO_SH sh HINTS "${git_dir}/../bin" "${git_dir}/../../bin"
    NO_DEFAULT_PATH REQUIRED)
else()
  set(NANOMMO_PATCH patch)
  set(NANOMMO_SH sh)
endif()
set(NANOMMO_APPLY ${CMAKE_COMMAND} -DPATCH=${NANOMMO_PATCH}
  -P ${PROJECT_SOURCE_DIR}/tools/patches/apply.cmake)
set(ABSL_PROPAGATE_CXX_STD ON)
FetchContent_Declare(
  abseil
  URL https://github.com/abseil/abseil-cpp/archive/refs/tags/20260817.0.tar.gz
  URL_HASH SHA256=f7e05179df39c45434cad433f5783840bb3788ef322976f9138bc6b72b3a107d
  SYSTEM
  EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(abseil)

set(protobuf_INSTALL OFF)
# Cross-compiled for the web or Android, protoc couldn't run on the host.
if(NANOMMO_CLIENT_ONLY)
  set(protobuf_BUILD_PROTOC_BINARIES OFF)
  set(protobuf_BUILD_LIBUPB OFF)
  set(protobuf_BUILD_TESTS OFF)
endif()
set(protobuf_WITH_ZLIB OFF)
# protobuf defaults to the static C runtime with MSVC.
set(protobuf_MSVC_STATIC_RUNTIME OFF)
FetchContent_Declare(
  protobuf
  URL https://github.com/protocolbuffers/protobuf/archive/refs/tags/v37.1.tar.gz
  URL_HASH SHA256=8925a1372fbf57fdacf5968eb957f8f0812b25bbe4a683021cee06ce1073fad7
  SYSTEM
)
FetchContent_MakeAvailable(protobuf)
include(${protobuf_SOURCE_DIR}/cmake/protobuf-generate.cmake)
# A dependency of what protobuf_generate() makes, for a new protoc to make it again.
set(protobuf_PROTOC_EXE protobuf::protoc)
# The web and Android builds need a protoc for the host.
option(NANOMMO_PROTOC_ONLY "Build protoc alone, for this machine" OFF)
if(NANOMMO_PROTOC_ONLY)
  return()
endif()
if(NANOMMO_CLIENT_ONLY)
  set(NANOMMO_HOST_PROTOC "" CACHE FILEPATH "protoc, built for this machine")
  if(NOT EXISTS "${NANOMMO_HOST_PROTOC}")
    message(FATAL_ERROR "This build runs protoc from NANOMMO_HOST_PROTOC, "
      "\"${NANOMMO_HOST_PROTOC}\", so build the protoc preset first")
  endif()
  add_executable(protobuf::protoc IMPORTED)
  set_target_properties(protobuf::protoc PROPERTIES
    IMPORTED_LOCATION ${NANOMMO_HOST_PROTOC})
endif()

FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz
  URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
)
FetchContent_MakeAvailable(googletest)
enable_testing()

FetchContent_Declare(
  raylib
  URL https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz
  URL_HASH SHA256=df7a13129b1bec9e73a6962efff170beba310ee6eab8f94cd000b7316b4db5ee
  PATCH_COMMAND ${NANOMMO_APPLY}
    # raylib 6.2 doesn't transpose bone matrices for WebGL, which distorts skinned models.
    raylib-webgl-bone-matrices.patch
    # raylib 6.2 draws into a quarter of the canvas of a page with FLAG_WINDOW_HIGHDPI.
    raylib-web-density.patch
    # GLFW draws a pixel of a cursor per point on macOS, which is coarse on Retina screens.
    raylib-cursor-points.patch
    # raylib 6.2 takes the next vertex buffer after an empty batch too, which uses up the ring of Window.
    raylib-empty-batches.patch
  SYSTEM
)
FetchContent_Declare(
  imgui
  URL https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz
  URL_HASH SHA256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
)
FetchContent_Declare(
  rlimgui
  URL https://github.com/raylib-extras/rlImGui/archive/5c17e70e98ae9f50ca94bdcad0e3b3536b46a203.tar.gz
  URL_HASH SHA256=008e1f8012549c561ae00fce52a5b2c81e3d52604f270cd8ade9ee6d299a166d
  PATCH_COMMAND ${NANOMMO_APPLY}
    # raylib reports a 0x0 monitor on Android, which rlImGui uses for the display size.
    rlimgui-android-display.patch
    # rlImGui has one pixel per point in a browser, without FLAG_WINDOW_HIGHDPI there.
    rlimgui-web-density.patch
)
# WebGL 2 corresponds to OpenGL ES 3.0. raylib defaults to ES 2.0 on Android.
if(EMSCRIPTEN)
  set(PLATFORM Web CACHE STRING "raylib's platform" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "raylib's OpenGL" FORCE)
elseif(ANDROID)
  set(PLATFORM Android CACHE STRING "raylib's platform" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "raylib's OpenGL" FORCE)
endif()
FetchContent_MakeAvailable(raylib imgui rlimgui)
# GPU skinning in our vertex shader. raylib defaults to the CPU.
target_compile_definitions(raylib PRIVATE SUPPORT_GPU_SKINNING=1)
# OpenGL ES guarantees readback in RGBA8 alone.
if(EMSCRIPTEN OR ANDROID)
  target_compile_definitions(raylib PRIVATE FBO_READ_TEXTURE_AS_RGBA)
endif()
# raylib adds offsets to null pointers, casts the NaN of a ray that misses,
# shifts too far for half floats of zero, a result it multiplies by 0, and calls
# GLFW's loader of OpenGL functions through a pointer of another type.
if(NANOMMO_SANITIZE MATCHES "undefined")
  target_compile_options(raylib PRIVATE
    -fno-sanitize=pointer-overflow,float-cast-overflow,shift,function)
endif()

FetchContent_Declare(
  asio
  URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-40-0.tar.gz
  URL_HASH SHA256=804a4650416f63be74d429ce1ce72d39df9409ed8af4ab23346193561ff5bb97
)
FetchContent_MakeAvailable(asio)
add_library(asio INTERFACE)
# asio/include is a symlink, which Windows creates in developer mode alone.
target_include_directories(asio SYSTEM INTERFACE ${asio_SOURCE_DIR}/include)
# Stops windows.h from defining min, max and names that raylib uses, such as Rectangle.
if(WIN32)
  target_compile_definitions(asio INTERFACE
    NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER _WIN32_WINNT=0x0A00)
endif()

# Records once a profiler connects.
set(TRACY_ON_DEMAND ON)
FetchContent_Declare(
  tracy
  URL https://github.com/wolfpld/tracy/archive/refs/tags/v0.15.1.tar.gz
  URL_HASH SHA256=a76f40ad734dcbf1f0fcb9b010b20be7aa61799ccd1f0cfd9204d741055625a4
  SYSTEM
)
FetchContent_MakeAvailable(tracy)

FetchContent_Declare(
  entt
  URL https://github.com/skypjack/entt/archive/refs/tags/v4.0.0.tar.gz
  URL_HASH SHA256=32a2ff2c72cb047dfd57306006ef238820b70da7c6ce4e7e8a507ac63365212e
  SYSTEM
)
FetchContent_MakeAvailable(entt)

FetchContent_Declare(
  json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
  SYSTEM
)
FetchContent_MakeAvailable(json)

option(NANOMMO_TRAINING "Build the trainer of machine-learning/, with LibTorch" OFF)
option(NANOMMO_MACHINE_LEARNING "Build machine-learning/, with MuJoCo and Hades Neural Engine" ${NANOMMO_TRAINING})
if(NANOMMO_MACHINE_LEARNING)

set(MUJOCO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(MUJOCO_BUILD_SIMULATE OFF CACHE BOOL "" FORCE)
set(MUJOCO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MUJOCO_TEST_PYTHON_UTIL OFF CACHE BOOL "" FORCE)
# With LTO the static library is LLVM bitcode, which the sanitizer builds can't link.
set(MUJOCO_ENABLE_LTO OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  mujoco
  URL https://github.com/google-deepmind/mujoco/archive/refs/tags/4.2.0.tar.gz
  URL_HASH SHA256=b0cb9ba06c00a66ae0b58b86d1ac5558b2b0973f6e84dacba130266da8dbd695
  PATCH_COMMAND ${NANOMMO_APPLY} mujoco-static.patch
  SYSTEM
)
FetchContent_MakeAvailable(mujoco)
# The header assumes a shared library otherwise.
target_compile_definitions(mujoco PUBLIC MJ_STATIC)

set(HNE_BUILD_TRAINING ${NANOMMO_TRAINING} CACHE BOOL "" FORCE)
FetchContent_Declare(
  hne
  URL https://github.com/nenuadrian/hades-neural-engine/archive/43f6819aee8d73f3c08a1d81b90853cb2a52b888.tar.gz
  URL_HASH SHA256=aa035b1197ee645626b48ee98d0d0f4fb4294732eb3def723642e4ccf783ba9c
  SYSTEM
)
FetchContent_MakeAvailable(hne)

endif()

# Rigid bodies for monster debris in the client. RTTI is on because our classes derive from Jolt's.
# Jolt's -m flags reach the files that include it, and with SSE4.2 absl::Hash
# differs from the one in protobuf's library, which loses the keys of the maps.
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)
set(CPP_EXCEPTIONS_ENABLED ON CACHE BOOL "" FORCE)
foreach(option
    ENABLE_ALL_WARNINGS ENABLE_INSTALL ENABLE_OBJECT_STREAM GENERATE_DEBUG_SYMBOLS OVERRIDE_CXX_FLAGS
    INTERPROCEDURAL_OPTIMIZATION FLOATING_POINT_EXCEPTIONS_ENABLED USE_STATIC_MSVC_RUNTIME_LIBRARY
    DEBUG_RENDERER_IN_DEBUG_AND_RELEASE PROFILER_IN_DEBUG_AND_RELEASE
    USE_SSE4_1 USE_SSE4_2 USE_AVX USE_AVX2 USE_LZCNT USE_TZCNT USE_F16C USE_FMADD
    JPH_USE_DX12 JPH_USE_VK JPH_USE_MTL JPH_USE_WGPU JPH_USE_CPU_COMPUTE)
  set(${option} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(
  jolt
  URL https://github.com/jrouwe/JoltPhysics/archive/refs/tags/v5.7.0.tar.gz
  URL_HASH SHA256=9a0a405f2375dc4bd9f72486c56e1cbc7794c6a62e42fc48fadea45dfc93dacc
  SOURCE_SUBDIR Build
  SYSTEM
)
FetchContent_MakeAvailable(jolt)

FetchContent_Declare(
  meshoptimizer
  URL https://github.com/zeux/meshoptimizer/archive/refs/tags/v1.3.tar.gz
  URL_HASH SHA256=ca4f47d451201593904b9e3067fa54b65db94bc34ab5173864950862b748a145
  SYSTEM
)
FetchContent_MakeAvailable(meshoptimizer)

if(NOT NANOMMO_CLIENT_ONLY)

set(ENABLE_PUSH OFF)
set(ENABLE_COMPRESSION OFF)
set(ENABLE_TESTING OFF)
FetchContent_Declare(
  prometheus-cpp
  URL https://github.com/jupp0r/prometheus-cpp/releases/download/v1.3.0/prometheus-cpp-with-submodules.tar.gz
  URL_HASH SHA256=62bc2cc9772db2314dbaae506ae2a75c8ee897dab053d8729e86a637b018fdb6
  PATCH_COMMAND ${NANOMMO_APPLY} civetweb-stop-flag.patch
  SYSTEM
)
FetchContent_MakeAvailable(prometheus-cpp)
# civetweb's stop flag is a plain int unless this is set.
target_compile_definitions(civetweb PRIVATE STOP_FLAG_NEEDS_LOCK)

set(BUILD_SHARED_LIBS OFF)
set(DISABLE_TESTS ON)
FetchContent_Declare(
  hiredis
  URL https://github.com/redis/hiredis/archive/refs/tags/v1.5.1.tar.gz
  URL_HASH SHA256=f5ec19151c0f4f15ca018c22b17b6f6739a672a4fc0c085b692aef69a154ebef
  SYSTEM
)
FetchContent_MakeAvailable(hiredis)

# Consul is reached over plain HTTP inside Docker's network.
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF)
set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF)
set(HTTPLIB_NO_EXCEPTIONS ON)
set(HTTPLIB_INSTALL OFF)
# glibc resolves names for httplib on a thread that ThreadSanitizer can't see.
if(NANOMMO_SANITIZE MATCHES "thread")
  set(HTTPLIB_USE_NON_BLOCKING_GETADDRINFO OFF)
endif()
FetchContent_Declare(
  httplib
  URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.72.0.tar.gz
  URL_HASH SHA256=9de44ef21c61ed0ab09d2f3d3ee31fb3d51b7c2926c6da4623f409df8ba2f510
  SYSTEM
)
FetchContent_MakeAvailable(httplib)

# Content checks as a graph (common/content/graph.h). Builds with our Abseil and httplib.
FetchContent_Declare(
  smollergraph
  URL https://github.com/smollerGraph/smollerGraph/archive/refs/tags/v0.21.0.tar.gz
  URL_HASH SHA256=fa5fbb8d72b38ca40a487baacb06ce182e3a4374c43147ad01cef0152ac2d975
  SYSTEM
  EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(smollergraph)
# cl misreads the GCC and Clang warning flags of smollerGraph.
if(MSVC)
  get_target_property(options smollergraph COMPILE_OPTIONS)
  list(REMOVE_ITEM options -Wall -Wextra -Wpedantic)
  set_target_properties(smollergraph PROPERTIES COMPILE_OPTIONS "${options}")
endif()

# From vcpkg on Windows, without pkg-config.
add_library(nanommo_mysqlclient INTERFACE)
add_library(nanommo_sodium INTERFACE)
if(WIN32)
  find_package(unofficial-libmysql CONFIG REQUIRED)
  find_package(unofficial-sodium CONFIG REQUIRED)
  # The target lacks include/mysql, which has the headers.
  get_target_property(include unofficial::libmysql::libmysql
    INTERFACE_INCLUDE_DIRECTORIES)
  find_path(mysql_include mysql.h HINTS ${include} PATH_SUFFIXES mysql
    NO_DEFAULT_PATH REQUIRED)
  target_include_directories(nanommo_mysqlclient SYSTEM INTERFACE
    ${mysql_include})
  target_link_libraries(nanommo_mysqlclient INTERFACE
    unofficial::libmysql::libmysql)
  target_link_libraries(nanommo_sodium INTERFACE unofficial-sodium::sodium)
else()
  # Homebrew keeps these out of the search paths of pkg-config and CMake.
  if(APPLE)
    foreach(package mysql-client openssl@3)
      execute_process(
        COMMAND brew --prefix ${package}
        OUTPUT_VARIABLE prefix
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
      )
      list(APPEND CMAKE_PREFIX_PATH ${prefix})
    endforeach()
  endif()
  # For the servers alone, which the packaged app lacks. On Intel, Homebrew
  # compiles MySQL's library from source.
  if(NOT (NANOMMO_PACKAGE AND APPLE))
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(mysqlclient REQUIRED IMPORTED_TARGET mysqlclient)
    pkg_check_modules(sodium REQUIRED IMPORTED_TARGET libsodium)
    target_link_libraries(nanommo_mysqlclient INTERFACE PkgConfig::mysqlclient)
    target_link_libraries(nanommo_sodium INTERFACE PkgConfig::sodium)
  endif()
endif()
# macOS has no OpenSSL, so the Mac app links it statically.
if(NANOMMO_PACKAGE AND APPLE)
  set(OPENSSL_USE_STATIC_LIBS ON)
endif()
find_package(OpenSSL 3 REQUIRED)
endif()
# The NDK has no OpenSSL.
if(ANDROID)
  include(cmake/openssl-android.cmake)
endif()

add_library(imgui
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_demo.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${rlimgui_SOURCE_DIR}/rlImGui.cpp
)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${rlimgui_SOURCE_DIR})
target_link_libraries(imgui PUBLIC raylib)
target_compile_options(imgui PRIVATE -w)

if(MSVC)
  add_compile_options(/W3)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
  # Designated initializers omit fields on purpose.
  add_compile_options(-Wno-missing-field-initializers)
  # An error with GCC, where Clang only warns.
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Werror=reorder-init-list>)
  endif()
endif()

option(NANOMMO_COVERAGE "Count the lines the tests run, with Clang" OFF)
if(NANOMMO_COVERAGE)
  add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
  add_link_options(-fprofile-instr-generate)
endif()

option(NANOMMO_FUZZ "Build the fuzzers in tools/fuzz/, with Clang" OFF)
if(NANOMMO_FUZZ)
  add_compile_options(-fsanitize=fuzzer-no-link)
endif()

add_subdirectory(common/protocol)
add_subdirectory(common/content)
add_subdirectory(common/terrain)
add_subdirectory(server)
add_subdirectory(client)
if(NOT NANOMMO_CLIENT_ONLY)
  add_subdirectory(gateway)
  add_subdirectory(tools/bot)
  add_subdirectory(tools/cheat)
  add_subdirectory(tools/cinema)
  add_subdirectory(tools/sounds)
  add_subdirectory(tools/bench/client)
  add_subdirectory(tools/bench/network)
  add_subdirectory(tools/bench/spiders)
endif()
if(NANOMMO_MACHINE_LEARNING)
  add_subdirectory(machine-learning)
endif()
if(NANOMMO_FUZZ)
  add_subdirectory(tools/fuzz)
endif()

