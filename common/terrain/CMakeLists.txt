add_library(nanommo_terrain
  blight.cc
  box_grid.cc
  bridges.cc
  dais.cc
  dunes.cc
  fort.cc
  ground.cc
  groves.cc
  height_field.cc
  house_rooms.cc
  lands.cc
  noise.cc
  paths.cc
  rock_shape.cc
  sky_islands.cc
  storey_paths.cc
  storeys.cc
  terrain.cc
  tiles.cc
)
target_include_directories(nanommo_terrain PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_terrain PUBLIC absl::check absl::log
                                              absl::no_destructor)
# The top-level CMakeLists.txt disables FMA, which keeps heights identical across machines.

add_executable(nanommo_terrain_tests
  ${PROJECT_SOURCE_DIR}/common/content/world_for_tests.cc
  box_grid_test.cc
  bridges_test.cc
  coordinate_test.cc
  dais_test.cc
  fort_test.cc
  ground_test.cc
  hexagon_test.cc
  house_rooms_test.cc
  middle_test.cc
  paths_test.cc
  sky_islands_test.cc
  storeys_test.cc
  terrain_test.cc
  tiles_test.cc
)
target_link_libraries(nanommo_terrain_tests PRIVATE
  nanommo_terrain nanommo_content GTest::gtest_main
)
target_compile_definitions(nanommo_terrain_tests PRIVATE
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)

include(GoogleTest)
gtest_discover_tests(nanommo_terrain_tests)
