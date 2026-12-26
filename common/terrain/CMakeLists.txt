add_library(nanommo_terrain noise.cc blight.cc terrain.cc lands.cc paths.cc
  rock_shape.cc height_field.cc storeys.cc storey_paths.cc bridges.cc
  house_rooms.cc sky_islands.cc tiles.cc)
target_include_directories(nanommo_terrain PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_terrain PUBLIC absl::check absl::no_destructor)
# The top-level CMakeLists.txt disables FMA, which keeps heights identical across machines.

add_executable(nanommo_terrain_tests terrain_test.cc paths_test.cc coordinate_test.cc storeys_test.cc
  bridges_test.cc house_rooms_test.cc sky_islands_test.cc middle_test.cc tiles_test.cc
  ${PROJECT_SOURCE_DIR}/common/content/world_for_tests.cc)
target_link_libraries(nanommo_terrain_tests PRIVATE
  nanommo_terrain nanommo_content GTest::gtest_main
)
target_compile_definitions(nanommo_terrain_tests PRIVATE
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)

include(GoogleTest)
gtest_discover_tests(nanommo_terrain_tests)
