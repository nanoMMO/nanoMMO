# Bag rules. Shared with the client, which predicts moves in the bag.
add_library(nanommo_inventory world/inventory.cc)
target_include_directories(nanommo_inventory PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_inventory PUBLIC
  nanommo_protocol nanommo_content absl::status absl::strings
)

# Player movement. Shared with the client's prediction.
add_library(nanommo_walking world/air.cc world/dash.cc world/walking.cc)
target_include_directories(nanommo_walking PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_walking PUBLIC nanommo_terrain)

# World simulation, without database or network code. The offline client runs it too.
add_library(nanommo_world
  world/world.cc world/world_combat.cc world/world_masters.cc world/world_monsters.cc world/world_movement.cc
  world/units.cc world/scene.cc world/trading.cc world/dueling.cc world/guild_wars.cc world/bags.cc world/professions.cc world/townsfolk.cc world/quests.cc world/battlefield.cc
  world/drops.cc world/trades.cc world/duels.cc world/history.cc world/monsters.cc world/npcs.cc world/strolls.cc world/levels.cc net/interest.cc world/inputs.cc net/shown.cc net/drop_news.cc
  world/weather.cc world/field.cc world/blights.cc
)
target_include_directories(nanommo_world PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_world PUBLIC
  nanommo_inventory nanommo_walking nanommo_protocol nanommo_content nanommo_terrain
  absl::log absl::status absl::strings absl::flat_hash_map EnTT::EnTT
)

# No servers in the browser and phone builds. The world needs Tracy's header there.
if(NANOMMO_CLIENT_ONLY)
  target_include_directories(nanommo_world SYSTEM PUBLIC ${tracy_SOURCE_DIR}/public)
  return()
endif()
target_link_libraries(nanommo_world PUBLIC Tracy::TracyClient)

add_library(nanommo_tracing telemetry/tracing.cc telemetry/logging.cc)
target_include_directories(nanommo_tracing PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_tracing
  PUBLIC prometheus-cpp::core absl::log absl::log_entry absl::log_sink absl::status absl::statusor absl::time
  PRIVATE httplib::httplib nlohmann_json::nlohmann_json absl::random_random
    absl::log_globals absl::log_initialize absl::log_severity absl::log_sink_registry absl::no_destructor
    absl::strings
)

add_library(nanommo_server_core
  world/tick.cc net/listen.cc world/copies.cc net/session.cc net/heartbeat.cc
  net/server.cc net/clients.cc net/held_players.cc net/guild_service.cc net/chat_service.cc net/party_service.cc
  net/campus_martius.cc net/game_masters.cc net/player_actions.cc net/updates.cc net/snapshots.cc
  telemetry/metrics.cc login/password.cc storage/database.cc telemetry/events.cc
  login/accounts.cc login/characters.cc world/guilds.cc world/parties.cc storage/players.cc storage/redis.cc login/tokens.cc
  login/login_server.cc login/consul.cc net/token_bucket.cc world/stories.cc world/storyteller.cc telemetry/recorder.cc
  world/battles.cc storage/chat_log.cc net/remembered.cc net/serialized.cc net/budget.cc storage/deliveries.cc storage/storage_thread.cc
)
target_include_directories(nanommo_server_core PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_server_core PUBLIC
  nanommo_world nanommo_inventory nanommo_walking nanommo_protocol nanommo_content nanommo_terrain nanommo_tracing asio prometheus-cpp::core Tracy::TracyClient
  nanommo_sodium nanommo_mysqlclient hiredis
  httplib::httplib nlohmann_json::nlohmann_json
  absl::memory absl::status absl::statusor absl::strings absl::time absl::absl_check
  absl::flat_hash_map absl::flat_hash_set
)

add_executable(nanommo_server main.cc)
target_link_libraries(nanommo_server PRIVATE nanommo_server_core absl::time prometheus-cpp::pull)

add_executable(nanommo_login login_main.cc)
target_link_libraries(nanommo_login PRIVATE nanommo_server_core prometheus-cpp::pull)

add_executable(nanommo_saver saver_main.cc)
target_link_libraries(nanommo_saver PRIVATE nanommo_server_core absl::time prometheus-cpp::pull)

add_executable(nanommo_recorder recorder_main.cc)
target_link_libraries(nanommo_recorder PRIVATE nanommo_server_core)

add_executable(nanommo_server_tests
  ${PROJECT_SOURCE_DIR}/common/content/world_for_tests.cc
  world/tick_test.cc world/inventory_test.cc world/walking_test.cc world/swimming_test.cc world/petting_test.cc world/air_test.cc world/jump_test.cc world/flight_test.cc world/dash_test.cc world/castle_test.cc world/houses_test.cc world/world_test.cc world/drops_test.cc world/boss_test.cc world/corruption_test.cc world/field_test.cc world/trades_test.cc world/duels_test.cc world/wars_test.cc world/crafting_test.cc world/fishing_test.cc world/history_test.cc world/copies_test.cc world/middle_test.cc world/monsters_test.cc world/strolls_test.cc net/interest_test.cc
  world/levels_test.cc world/inputs_test.cc net/shown_test.cc net/drop_news_test.cc world/weather_test.cc telemetry/metrics_test.cc login/password_test.cc
  storage/database_test.cc login/accounts_test.cc world/guilds_test.cc storage/players_test.cc storage/redis_test.cc login/tokens_test.cc
  login/login_server_test.cc login/consul_test.cc net/token_bucket_test.cc world/id_map_test.cc world/stories_test.cc
  telemetry/events_test.cc telemetry/recorder_test.cc telemetry/tracing_test.cc telemetry/logging_test.cc world/battles_test.cc world/parties_test.cc storage/chat_log_test.cc net/remembered_test.cc net/budget_test.cc
  net/listen_test.cc net/server_test.cc
)
target_link_libraries(nanommo_server_tests PRIVATE nanommo_server_core GTest::gmock GTest::gtest_main)
# The TLS test uses the certificates generated for the protocol tests.
add_dependencies(nanommo_server_tests nanommo_test_certificates)
target_compile_definitions(nanommo_server_tests PRIVATE
  NANOMMO_TEST_TLS="${PROJECT_BINARY_DIR}/common/protocol/tls"
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)

include(GoogleTest)
gtest_discover_tests(nanommo_server_tests)

# Runs a world test in gdb to check the printers in scripts/gdb.
find_program(GDB gdb)
if(GDB AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_test(NAME GdbPrinters.Server
    COMMAND ${GDB} -batch -nx -x ${PROJECT_SOURCE_DIR}/scripts/gdb/check.py
      --args $<TARGET_FILE:nanommo_server_tests>
      --gtest_filter=World.KillsMonstersForTheirExperienceAndTheyComeBack)
endif()
