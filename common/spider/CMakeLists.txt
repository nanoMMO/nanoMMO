add_library(nanommo_spider model.cc body.cc gait.cc observation.cc walker.cc)
target_include_directories(nanommo_spider PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_spider PUBLIC
  mujoco::mujoco hne_core nlohmann_json::nlohmann_json absl::check
)

add_executable(nanommo_spider_tests body_test.cc gait_test.cc)
target_link_libraries(nanommo_spider_tests PRIVATE nanommo_spider GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(nanommo_spider_tests)
