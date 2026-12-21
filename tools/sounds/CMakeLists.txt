# A window to listen to the game's sounds one at a time.
add_executable(nanommo_sounds main.cc)
target_link_libraries(nanommo_sounds PRIVATE nanommo_client_core)
add_dependencies(nanommo_sounds nanommo_client_assets)
