add_library(nanommo_terrain noise.cc terrain.cc lands.cc paths.cc)
target_include_directories(nanommo_terrain PUBLIC ${PROJECT_SOURCE_DIR})
# Grid checks its indexes with abseil's CHECK.
target_link_libraries(nanommo_terrain PUBLIC absl::check absl::no_destructor)
# The build turns off fusing a multiply and an add (CMakeLists.txt at the top),
# which would make the heights come out a little different on each machine.

add_executable(nanommo_terrain_tests terrain_test.cc paths_test.cc coordinate_test.cc
  ${PROJECT_SOURCE_DIR}/common/content/world_for_tests.cc)
# The tests build the lands' islands from the content's world file.
target_link_libraries(nanommo_terrain_tests PRIVATE
  nanommo_terrain nanommo_content GTest::gtest_main
)
target_compile_definitions(nanommo_terrain_tests PRIVATE
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)

include(GoogleTest)
gtest_discover_tests(nanommo_terrain_tests)
