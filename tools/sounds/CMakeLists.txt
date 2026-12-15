# nanommo_sounds: each sound the game makes, in a window of its own, to listen to one at a time,
# from the client's library (client/sound).
add_executable(nanommo_sounds main.cc)
target_link_libraries(nanommo_sounds PRIVATE nanommo_client_core)
add_dependencies(nanommo_sounds nanommo_client_assets)
