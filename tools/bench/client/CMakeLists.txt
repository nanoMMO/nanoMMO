# How long the client takes to draw a frame, which docs/island.md runs.
add_executable(nanommo_client_bench main.cc)
target_link_libraries(nanommo_client_bench PRIVATE nanommo_client_core)
add_dependencies(nanommo_client_bench nanommo_client_assets)
