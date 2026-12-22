cmake_minimum_required(VERSION 3.28)
project(nanommo VERSION 0.118.62 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# With Clang, CMake looks for C++20 modules, which we don't use.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# MSVC reads UTF-8 when told, and protobuf's code outgrows an object file's sections.
if(MSVC)
  add_compile_options(/utf-8 /bigobj)
else()
  # A fused multiply and add rounds once, which would put the client's prediction a millimeter off
  # the server. MSVC keeps them apart unless asked.
  add_compile_options(-fno-omit-frame-pointer -ffp-contract=off)
endif()

if(EMSCRIPTEN OR ANDROID)
  set(NANOMMO_CLIENT_ONLY ON)
endif()

# A package is handed out, which leaves this machine's paths out of its traces.
option(NANOMMO_PACKAGE "Build the client for a release's download" OFF)
if(ANDROID OR NANOMMO_PACKAGE)
  add_compile_options(
    -ffile-prefix-map=${CMAKE_SOURCE_DIR}/=
    -ffile-prefix-map=${CMAKE_BINARY_DIR}/=build/
  )
endif()
if(ANDROID)
  add_compile_options(-ffile-prefix-map=${ANDROID_NDK}/=ndk/)
endif()

# address,undefined, or thread, which can't go with address.
set(NANOMMO_SANITIZE "" CACHE STRING "Sanitizers to build with")
if(NANOMMO_SANITIZE)
  add_compile_options(-fsanitize=${NANOMMO_SANITIZE} -fno-sanitize-recover=all)
  add_link_options(-fsanitize=${NANOMMO_SANITIZE})
endif()

include(FetchContent)
# tools/patches/README.md says what each patch fixes. Windows takes patch and sh from Git, as the
# runners' own patch 2.5.9 fails on ours.
if(WIN32)
  find_package(Git REQUIRED)
  # git is in Git's cmd or bin, or in its mingw64/bin.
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
# Built for a browser or a phone, protoc couldn't run on this machine.
if(NANOMMO_CLIENT_ONLY)
  set(protobuf_BUILD_PROTOC_BINARIES OFF)
  set(protobuf_BUILD_LIBUPB OFF)
  set(protobuf_BUILD_TESTS OFF)
endif()
set(protobuf_WITH_ZLIB OFF)
# With MSVC, protobuf links the C runtime statically unless told.
set(protobuf_MSVC_STATIC_RUNTIME OFF)
FetchContent_Declare(
  protobuf
  URL https://github.com/protocolbuffers/protobuf/archive/refs/tags/v36.2.tar.gz
  URL_HASH SHA256=7e7eaf580ec77f1a392ff1ab1013c13d3b04a6716f002f697f67f3c1113f0530
  SYSTEM
)
FetchContent_MakeAvailable(protobuf)
include(${protobuf_SOURCE_DIR}/cmake/protobuf-generate.cmake)
# The web and Android builds need a protoc that runs on this machine.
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
  # raylib 6.2 leaves the bone matrices untransposed for WebGL, and people grow spindles.
  PATCH_COMMAND ${NANOMMO_PATCH} -p1 -i ${PROJECT_SOURCE_DIR}/tools/patches/raylib-webgl-bone-matrices.patch
  SYSTEM
)
FetchContent_Declare(
  imgui
  URL https://github.com/ocornut/imgui/archive/refs/tags/v1.93.0.tar.gz
  URL_HASH SHA256=f7bf6bc76e5d79d40d751096663e6c5d18daf08129dd52e7f7b09e4251c8eeee
)
FetchContent_Declare(
  rlimgui
  URL https://github.com/raylib-extras/rlImGui/archive/5c17e70e98ae9f50ca94bdcad0e3b3536b46a203.tar.gz
  URL_HASH SHA256=008e1f8012549c561ae00fce52a5b2c81e3d52604f270cd8ade9ee6d299a166d
  # raylib reports a monitor of 0 by 0 on Android, which rlImGui sizes its display by.
  PATCH_COMMAND ${NANOMMO_PATCH} -p1 -i ${PROJECT_SOURCE_DIR}/tools/patches/rlimgui-android-display.patch
)
# WebGL 2 is OpenGL ES 3.0. On a phone raylib would pick ES 2.0.
if(EMSCRIPTEN)
  set(PLATFORM Web CACHE STRING "raylib's platform" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "raylib's OpenGL" FORCE)
elseif(ANDROID)
  set(PLATFORM Android CACHE STRING "raylib's platform" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "raylib's OpenGL" FORCE)
endif()
FetchContent_MakeAvailable(raylib imgui rlimgui)
# By default, raylib skins on the CPU. This leaves it to our vertex shader.
target_compile_definitions(raylib PRIVATE SUPPORT_GPU_SKINNING=1)
# RGBA bytes are the one format OpenGL ES promises to read a texture back in.
if(EMSCRIPTEN OR ANDROID)
  target_compile_definitions(raylib PRIVATE FBO_READ_TEXTURE_AS_RGBA)
endif()

FetchContent_Declare(
  asio
  URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-39-0.tar.gz
  URL_HASH SHA256=cc27087fad4b6d85c6b8e4c896c57144b417cfc5a5eab9e204565f51adaec1de
)
FetchContent_MakeAvailable(asio)
add_library(asio INTERFACE)
# asio/include is a symbolic link, which Windows makes in developer mode alone.
target_include_directories(asio SYSTEM INTERFACE ${asio_SOURCE_DIR}/include)
# windows.h would define min, max and names raylib has, such as Rectangle.
if(WIN32)
  target_compile_definitions(asio INTERFACE
    NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER _WIN32_WINNT=0x0A00)
endif()

# On demand, Tracy records once a profiler connects.
set(TRACY_ON_DEMAND ON)
FetchContent_Declare(
  tracy
  URL https://github.com/wolfpld/tracy/archive/refs/tags/v0.15.0.tar.gz
  URL_HASH SHA256=3d57da54aa67d7875da1e8fecd0bd5957675cef73c27dd52bffb6ab8d290a5e6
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

# Its threads in a browser need headers that GitHub Pages can't send.
set(MUJOCO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(MUJOCO_BUILD_SIMULATE OFF CACHE BOOL "" FORCE)
set(MUJOCO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MUJOCO_BUILD_TESTS_WASM OFF CACHE BOOL "" FORCE)
set(MUJOCO_TEST_PYTHON_UTIL OFF CACHE BOOL "" FORCE)
set(MUJOCO_WASM_THREADS OFF CACHE BOOL "" FORCE)
# With LTO the static library is LLVM bitcode, which the sanitizers' builds can't link.
set(MUJOCO_ENABLE_LTO OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  mujoco
  URL https://github.com/google-deepmind/mujoco/archive/refs/tags/4.1.0.tar.gz
  URL_HASH SHA256=9d99e3066fa5901b6cdaf98efd768779b1f6fff18d2f4765ee30f8e2f374b59e
  PATCH_COMMAND ${NANOMMO_PATCH} -p1 -i ${PROJECT_SOURCE_DIR}/tools/patches/mujoco-static.patch
  SYSTEM
)
FetchContent_MakeAvailable(mujoco)
# The header takes MuJoCo for a shared library unless told.
target_compile_definitions(mujoco PUBLIC MJ_STATIC)

FetchContent_Declare(
  json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
  SYSTEM
)
FetchContent_MakeAvailable(json)

# Training needs LibTorch, and is built when asked for.
option(NANOMMO_RL_TRAINING "Build the reinforcement learning trainer, with LibTorch" OFF)
set(HNE_BUILD_TRAINING ${NANOMMO_RL_TRAINING} CACHE BOOL "" FORCE)
FetchContent_Declare(
  hne
  URL https://github.com/nenuadrian/hades-neural-engine/archive/4109a65f874a823680456fa25172195c7c631da7.tar.gz
  URL_HASH SHA256=823e28c4c172ba2c70f9781b28739bfa6a47a72c0759f5b0864e30b46b6dad96
  SYSTEM
)
FetchContent_MakeAvailable(hne)

# Rigid bodies on the client, for the pieces that fall off monsters. Our own code derives from its
# classes with RTTI on, and AVX2 would leave out computers from before 2013.
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)
set(CPP_EXCEPTIONS_ENABLED ON CACHE BOOL "" FORCE)
foreach(option
    ENABLE_ALL_WARNINGS ENABLE_INSTALL ENABLE_OBJECT_STREAM GENERATE_DEBUG_SYMBOLS OVERRIDE_CXX_FLAGS
    INTERPROCEDURAL_OPTIMIZATION FLOATING_POINT_EXCEPTIONS_ENABLED USE_STATIC_MSVC_RUNTIME_LIBRARY
    DEBUG_RENDERER_IN_DEBUG_AND_RELEASE PROFILER_IN_DEBUG_AND_RELEASE
    USE_AVX USE_AVX2 USE_LZCNT USE_TZCNT USE_F16C USE_FMADD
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
  URL https://github.com/zeux/meshoptimizer/archive/refs/tags/v0.22.tar.gz
  URL_HASH SHA256=e296cf0685b6421f84bd8a44d0a3cca82a219500f11c793dfbb6087ec86bb1a3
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
  PATCH_COMMAND ${NANOMMO_PATCH} -p1 -i ${PROJECT_SOURCE_DIR}/tools/patches/civetweb-stop-flag.patch
  SYSTEM
)
FetchContent_MakeAvailable(prometheus-cpp)
# civetweb stops its threads with a plain int unless we ask for atomics.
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

# Consul speaks plain HTTP inside Docker's network.
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF)
set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF)
set(HTTPLIB_NO_EXCEPTIONS ON)
set(HTTPLIB_INSTALL OFF)
# glibc looks names up for httplib on a thread ThreadSanitizer can't see.
if(NANOMMO_SANITIZE MATCHES "thread")
  set(HTTPLIB_USE_NON_BLOCKING_GETADDRINFO OFF)
endif()
FetchContent_Declare(
  httplib
  URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.67.0.tar.gz
  URL_HASH SHA256=be711ddaf7a3655d8f23aa5655709250b24d247aedd4b2629989d18b6164e5be
  SYSTEM
)
FetchContent_MakeAvailable(httplib)

# For checking content as a graph (common/content/graph.h). It builds with our Abseil and httplib.
FetchContent_Declare(
  smollergraph
  URL https://github.com/nenuadrian/smollerGraph/archive/refs/tags/v0.20.2.tar.gz
  URL_HASH SHA256=224f3c41da983a5849c177188e5bed450704f6d34a4143b4e3acd50b000ebeb5
  SYSTEM
  EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(smollergraph)
# smollerGraph asks for GCC's and Clang's warnings, which cl takes for others.
if(MSVC)
  get_target_property(options smollergraph COMPILE_OPTIONS)
  list(REMOVE_ITEM options -Wall -Wextra -Wpedantic)
  set_target_properties(smollergraph PROPERTIES COMPILE_OPTIONS "${options}")
endif()

# On Windows they're vcpkg's, without pkg-config.
add_library(nanommo_mysqlclient INTERFACE)
add_library(nanommo_sodium INTERFACE)
if(WIN32)
  find_package(unofficial-libmysql CONFIG REQUIRED)
  find_package(unofficial-sodium CONFIG REQUIRED)
  # The headers are in include/mysql, which the target leaves out.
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
  find_package(PkgConfig REQUIRED)
  # Homebrew keeps these out of the places pkg-config and CMake look in.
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
  pkg_check_modules(mysqlclient REQUIRED IMPORTED_TARGET mysqlclient)
  pkg_check_modules(sodium REQUIRED IMPORTED_TARGET libsodium)
  target_link_libraries(nanommo_mysqlclient INTERFACE PkgConfig::mysqlclient)
  target_link_libraries(nanommo_sodium INTERFACE PkgConfig::sodium)
endif()
find_package(OpenSSL 3 REQUIRED)
endif()
# Android has no OpenSSL for apps.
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
  # Designated initializers leave fields out on purpose.
  add_compile_options(-Wno-missing-field-initializers)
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
add_subdirectory(common/reinforcement-learning)
add_subdirectory(server)
add_subdirectory(client)
if(NOT NANOMMO_CLIENT_ONLY)
  add_subdirectory(gateway)
  add_subdirectory(tools/bot)
  add_subdirectory(tools/cheat)
  add_subdirectory(tools/cinema)
  add_subdirectory(tools/reinforcement-learning)
  add_subdirectory(tools/sounds)
  add_subdirectory(tools/bench/client)
  add_subdirectory(tools/bench/network)
  add_subdirectory(tools/bench/spiders)
endif()
if(NANOMMO_FUZZ)
  add_subdirectory(tools/fuzz)
endif()

