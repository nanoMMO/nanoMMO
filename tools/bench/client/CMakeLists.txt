# Frame time of the client and cost of the lands, see docs/benchmarking.md and
# docs/island.md.
add_executable(nanommo_client_bench main.cc lands.cc memory.cc)
target_link_libraries(nanommo_client_bench PRIVATE nanommo_client_core)
add_dependencies(nanommo_client_bench nanommo_client_assets)
