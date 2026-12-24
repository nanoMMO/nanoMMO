add_library(nanommo_bot_core backoff.cc bag.cc bot.cc bot_metrics.cc campus.cc crowd.cc escort.cc factions.cc follow.cc gather.cc outing.cc quests.cc wander.cc war.cc)
target_include_directories(nanommo_bot_core PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_bot_core PUBLIC
  nanommo_protocol nanommo_content nanommo_terrain asio prometheus-cpp::core
)

add_executable(nanommo_bot main.cc)
target_link_libraries(nanommo_bot PRIVATE nanommo_bot_core prometheus-cpp::pull)

add_executable(nanommo_bot_tests ${PROJECT_SOURCE_DIR}/common/content/world_for_tests.cc backoff_test.cc bag_test.cc campus_test.cc crowd_test.cc escort_test.cc factions_test.cc follow_test.cc gather_test.cc outing_test.cc quests_test.cc town_commands_test.cc wander_test.cc war_test.cc)
target_link_libraries(nanommo_bot_tests PRIVATE nanommo_bot_core nanommo_walking GTest::gtest_main)
target_compile_definitions(nanommo_bot_tests PRIVATE
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)

include(GoogleTest)
gtest_discover_tests(nanommo_bot_tests)
