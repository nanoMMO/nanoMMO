# nanommo_client_bench: how long the client takes to draw its frames on a walk round the island,
# from the client's library, which docs/island.md runs.
add_executable(nanommo_client_bench main.cc)
target_link_libraries(nanommo_client_bench PRIVATE nanommo_client_core)
add_dependencies(nanommo_client_bench nanommo_client_assets)
