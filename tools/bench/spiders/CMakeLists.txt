# nanommo_spiders_bench: what the game's spiders cost the client a frame, as the client walks them
# with the controller in client/figures/spiders.cc, which docs/spiders.md runs.
add_executable(nanommo_spiders_bench main.cc)
target_link_libraries(nanommo_spiders_bench PRIVATE nanommo_client_core)
