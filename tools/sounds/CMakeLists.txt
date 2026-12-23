# Soundboard for the game's sounds, or an export to WAV files.
add_executable(nanommo_sounds main.cc reels.cc stage.cc)
target_link_libraries(nanommo_sounds PRIVATE nanommo_client_core)
add_dependencies(nanommo_sounds nanommo_client_assets)
