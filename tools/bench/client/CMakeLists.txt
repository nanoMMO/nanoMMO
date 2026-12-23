# Frame time of the client, see docs/island.md.
add_executable(nanommo_client_bench main.cc)
target_link_libraries(nanommo_client_bench PRIVATE nanommo_client_core)
add_dependencies(nanommo_client_bench nanommo_client_assets)
