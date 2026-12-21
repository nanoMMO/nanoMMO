# What the spiders cost the client a frame, which docs/spiders.md runs.
add_executable(nanommo_spiders_bench main.cc)
target_link_libraries(nanommo_spiders_bench PRIVATE nanommo_client_core)
