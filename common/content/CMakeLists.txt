add_library(nanommo_content
  automatons.proto castle.proto figures.proto items.proto monsters.proto npcs.proto quests.proto rig.proto
  skills.proto recipes.proto factions.proto campus.proto corruption.proto fireworks.proto world.proto
  text.cc automatons.cc figures.cc glyphs.cc items.cc monsters.cc npcs.cc quests.cc rig.cc
  skills.cc
  recipes.cc factions.cc campus.cc corruption.cc fireworks.cc world.cc continent.cc buildings.cc castle.cc crossing.cc roads.cc sky_islands.cc trees.cc plants.cc content.cc weapons.cc
)
protobuf_generate(TARGET nanommo_content
  IMPORT_DIRS ${PROJECT_SOURCE_DIR} PROTOC_OUT_DIR ${PROJECT_BINARY_DIR}
)
set_source_files_properties(
  ${CMAKE_CURRENT_BINARY_DIR}/automatons.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/campus.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/castle.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/corruption.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/factions.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/figures.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/fireworks.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/items.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/monsters.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/npcs.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/quests.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/recipes.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/rig.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/skills.pb.cc
  ${CMAKE_CURRENT_BINARY_DIR}/world.pb.cc
  PROPERTIES COMPILE_OPTIONS -w
)
target_include_directories(nanommo_content PUBLIC ${PROJECT_SOURCE_DIR} ${PROJECT_BINARY_DIR})
target_link_libraries(nanommo_content PUBLIC
  nanommo_terrain protobuf::libprotobuf absl::no_destructor absl::status absl::statusor absl::strings
)

set(NANOMMO_CONTENT_KEY "" CACHE STRING
  "The content pack's key, in 64 hex digits")
if(NOT NANOMMO_CONTENT_KEY)
  string(RANDOM LENGTH 64 ALPHABET 0123456789abcdef key)
  set(NANOMMO_CONTENT_KEY ${key} CACHE STRING
    "The content pack's key, in 64 hex digits" FORCE)
endif()
string(LENGTH "${NANOMMO_CONTENT_KEY}" key_length)
if(NOT key_length EQUAL 64 OR NOT NANOMMO_CONTENT_KEY MATCHES "^[0-9a-f]+$")
  message(FATAL_ERROR "NANOMMO_CONTENT_KEY takes 64 hex digits, "
    "as openssl rand -hex 32 gives")
endif()
file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/content.key
  CONTENT "${NANOMMO_CONTENT_KEY}\n")

add_library(nanommo_content_pack pack.proto pack.cc)
protobuf_generate(TARGET nanommo_content_pack
  IMPORT_DIRS ${PROJECT_SOURCE_DIR} PROTOC_OUT_DIR ${PROJECT_BINARY_DIR}
)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/pack.pb.cc
  PROPERTIES COMPILE_OPTIONS -w
)
target_link_libraries(nanommo_content_pack PUBLIC nanommo_content)
if(EMSCRIPTEN)
  target_sources(nanommo_content_pack PRIVATE seal_web.cc)
  target_link_options(nanommo_content_pack INTERFACE -sASYNCIFY)
else()
  target_sources(nanommo_content_pack PRIVATE seal.cc)
  target_link_libraries(nanommo_content_pack PRIVATE OpenSSL::Crypto)
endif()

if(NOT ANDROID)
  add_executable(nanommo_pack pack_main.cc)
  target_link_libraries(nanommo_pack PRIVATE nanommo_content_pack)
endif()
if(EMSCRIPTEN)
  target_link_options(nanommo_pack PRIVATE
    -sENVIRONMENT=node -sNODERAWFS=1 -sEXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=1048576 -sASYNCIFY_STACK_SIZE=65536
  )
endif()

add_executable(nanommo_content_tests automatons_test.cc fireworks_test.cc content_test.cc campus_test.cc
  world_test.cc skills_test.cc quests_test.cc buildings_test.cc castle_test.cc crossing_test.cc sky_islands_test.cc trees_test.cc
  plants_test.cc continent_test.cc
)
target_link_libraries(nanommo_content_tests PRIVATE nanommo_content GTest::gtest_main)
target_compile_definitions(nanommo_content_tests PRIVATE
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)

include(GoogleTest)
gtest_discover_tests(nanommo_content_tests)

# A separate target, since the content tests build without OpenSSL.
add_executable(nanommo_content_pack_tests pack_test.cc)
target_link_libraries(nanommo_content_pack_tests PRIVATE
  nanommo_content_pack GTest::gtest_main
)
target_compile_definitions(nanommo_content_pack_tests PRIVATE
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)
gtest_discover_tests(nanommo_content_pack_tests)

# smollerGraph needs POSIX pread and pwrite, which Windows lacks.
if(NOT NANOMMO_CLIENT_ONLY AND NOT WIN32)
add_library(nanommo_content_graph graph.cc)
target_link_libraries(nanommo_content_graph PUBLIC
  nanommo_content smollergraph::smollergraph absl::status absl::statusor
  absl::strings
)

add_executable(nanommo_content_graph_tests graph_test.cc)
target_link_libraries(nanommo_content_graph_tests PRIVATE
  nanommo_content_graph GTest::gtest_main
)
target_compile_definitions(nanommo_content_graph_tests PRIVATE
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)
gtest_discover_tests(nanommo_content_graph_tests)

add_executable(nanommo_graph graph_main.cc)
target_link_libraries(nanommo_graph PRIVATE nanommo_content_graph)
endif()
