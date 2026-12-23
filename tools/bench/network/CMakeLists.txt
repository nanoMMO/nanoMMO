# Bandwidth and smoothness with a crowd, see docs/benchmarking.md.
add_executable(nanommo_network_bench main.cc ${PROJECT_SOURCE_DIR}/client/net/interpolation.cc
               ${PROJECT_SOURCE_DIR}/client/net/strolls.cc)
target_link_libraries(nanommo_network_bench PRIVATE nanommo_server_core nanommo_bot_core)
