# Frame cost of the spiders in the client, see docs/ai/spiders.md.
add_executable(nanommo_spiders_bench main.cc)
target_link_libraries(nanommo_spiders_bench PRIVATE nanommo_client_core)
