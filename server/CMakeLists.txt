# The bag's rules, which the client runs too, to show a move before the
# server's done it.
add_library(nanommo_inventory world/inventory.cc)
target_include_directories(nanommo_inventory PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_inventory PUBLIC
  nanommo_protocol nanommo_content absl::status absl::strings
)

# How a player walks, which the client runs too, to walk you before the
# server's answer comes. Like the rest of the build, it keeps a multiply and an
# add apart, while its steps land on whole millimetres, which makes a step come
# out the same on the client and the server.
add_library(nanommo_walking world/walking.cc)
target_include_directories(nanommo_walking PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_walking PUBLIC nanommo_terrain)

# The world's rules, from players, monsters and NPCs to trades, duels, wars,
# interest and the Campus Martius field, whose units are EnTT entities. They
# need neither database nor network, which lets the client run them too.
add_library(nanommo_world
  world/world.cc world/trades.cc world/duels.cc world/history.cc world/monsters.cc world/npcs.cc world/levels.cc net/interest.cc world/inputs.cc net/shown.cc
  world/weather.cc world/field.cc
)
target_include_directories(nanommo_world PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_world PUBLIC
  nanommo_inventory nanommo_walking nanommo_protocol nanommo_content nanommo_terrain
  absl::status absl::strings absl::flat_hash_map EnTT::EnTT
)

# The rest are the servers, which a browser and a phone don't run. Tracy's
# zones compile to nothing without TRACY_ENABLE, so there, the world takes its
# header alone.
if(NANOMMO_CLIENT_ONLY)
  target_include_directories(nanommo_world SYSTEM PUBLIC ${tracy_SOURCE_DIR}/public)
  return()
endif()
target_link_libraries(nanommo_world PUBLIC Tracy::TracyClient)

# The spans of the servers' work, which go to an OpenTelemetry collector as
# traces.
add_library(nanommo_tracing telemetry/tracing.cc)
target_include_directories(nanommo_tracing PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_tracing
  PUBLIC prometheus-cpp::core absl::status absl::statusor absl::time
  PRIVATE httplib::httplib nlohmann_json::nlohmann_json absl::random_random
    absl::strings
)

add_library(nanommo_server_core
  world/tick.cc net/listen.cc world/copies.cc net/session.cc
  net/server.cc telemetry/metrics.cc login/password.cc storage/database.cc telemetry/events.cc
  login/accounts.cc login/characters.cc world/guilds.cc world/parties.cc storage/players.cc storage/redis.cc login/tokens.cc
  login/login_server.cc login/consul.cc net/token_bucket.cc world/stories.cc world/storyteller.cc telemetry/recorder.cc
  world/battles.cc storage/chat_log.cc net/remembered.cc net/budget.cc storage/deliveries.cc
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
  world/tick_test.cc world/inventory_test.cc world/walking_test.cc world/world_test.cc world/boss_test.cc world/field_test.cc world/trades_test.cc world/duels_test.cc world/wars_test.cc world/crafting_test.cc world/fishing_test.cc world/history_test.cc world/copies_test.cc world/monsters_test.cc net/interest_test.cc
  world/levels_test.cc world/inputs_test.cc net/shown_test.cc world/weather_test.cc telemetry/metrics_test.cc login/password_test.cc
  storage/database_test.cc login/accounts_test.cc world/guilds_test.cc storage/players_test.cc storage/redis_test.cc login/tokens_test.cc
  login/login_server_test.cc login/consul_test.cc net/token_bucket_test.cc world/id_map_test.cc world/stories_test.cc
  telemetry/events_test.cc telemetry/recorder_test.cc telemetry/tracing_test.cc world/battles_test.cc storage/chat_log_test.cc net/remembered_test.cc net/budget_test.cc
  net/listen_test.cc net/server_test.cc
)
target_link_libraries(nanommo_server_tests PRIVATE nanommo_server_core GTest::gtest_main)
# The server's test talks TLS with the certificates the protocol tests made.
add_dependencies(nanommo_server_tests nanommo_test_certificates)
target_compile_definitions(nanommo_server_tests PRIVATE
  NANOMMO_TEST_TLS="${PROJECT_BINARY_DIR}/common/protocol/tls"
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
)

include(GoogleTest)
gtest_discover_tests(nanommo_server_tests)

# In a debug build, with gdb there, gdb runs a test of the world to a blow and
# checks what scripts/gdb's printers say about the player and the monster.
find_program(GDB gdb)
if(GDB AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_test(NAME GdbPrinters.Server
    COMMAND ${GDB} -batch -nx -x ${PROJECT_SOURCE_DIR}/scripts/gdb/check.py
      --args $<TARGET_FILE:nanommo_server_tests>
      --gtest_filter=World.KillsMonstersForTheirExperienceAndTheyComeBack)
endif()
