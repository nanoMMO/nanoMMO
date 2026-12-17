add_library(nanommo_rl model.cc body.cc gait.cc observation.cc walker.cc)
target_include_directories(nanommo_rl PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_rl PUBLIC
  mujoco::mujoco hne_core nlohmann_json::nlohmann_json absl::check
)

add_executable(nanommo_rl_tests body_test.cc gait_test.cc)
target_link_libraries(nanommo_rl_tests PRIVATE nanommo_rl GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(nanommo_rl_tests)
