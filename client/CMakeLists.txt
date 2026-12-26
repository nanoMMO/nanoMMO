file(GLOB shaders CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.glsl
)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/shaders.cc
  COMMAND ${CMAKE_COMMAND} -DFOLDER=${CMAKE_CURRENT_SOURCE_DIR}/shaders
    -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/shaders.cc
    -P ${PROJECT_SOURCE_DIR}/cmake/embed_shaders.cmake
  DEPENDS ${shaders} ${PROJECT_SOURCE_DIR}/cmake/embed_shaders.cmake
  COMMENT "Embedding the shaders in shaders.cc"
  VERBATIM
)
add_library(nanommo_glsl render/glsl.cc ${CMAKE_CURRENT_BINARY_DIR}/shaders.cc)
target_include_directories(nanommo_glsl PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(nanommo_glsl PUBLIC raylib absl::no_destructor)

add_library(nanommo_client_core
  settings.proto
  platform/window.cc platform/frame_clock.cc sound/audio.cc sound/jukebox.cc sound/sound.cc sound/synth.cc sound/layers.cc sound/foley.cc sound/matter.cc sound/boom.cc sound/impacts.cc sound/quake.cc sound/pyrotechnics.cc sound/swings.cc sound/strikes.cc sound/takes.cc sound/mixer.cc sound/soundscape.cc sound/soundboard.cc
  sound/ambience.cc sound/bowing.cc sound/loops.cc sound/lute.cc sound/tune.cc sound/violin.cc scenery/atmosphere.cc scenery/daylight.cc scenery/weather.cc
  ui/settings.cc ui/gui.cc ui/gui_renderer.cc ui/menu.cc ui/help.cc i18n/names.cc i18n/messages.cc render/renderer.cc
  render/offscreen.cc render/skill_preview.cc figures/item_previews.cc render/postprocess.cc
  platform/args.cc platform/files.cc platform/main_loop_queue.cc net/server_address.cc
  render/camera.cc render/parting.cc render/house_cut.cc render/rock_cut.cc render/render_frame.cc render/land_scene.cc render/scene.cc platform/input.cc platform/device.cc platform/touch.cc platform/double_tap.cc ui/layout.cc ui/safe_area.cc platform/text_field.cc platform/text_bar.cc net/local_connection.cc net/rehearsal.cc net/viewer.cc net/inbox.cc
  ui/login_screen.cc ui/drop_names.cc figures/nameplates.cc figures/combat_text.cc figures/bubbles.cc ui/player_frame.cc ui/boss_bar.cc ui/battle_board.cc ui/hotbar.cc
  ui/bag_window.cc ui/guild_window.cc ui/trade_window.cc ui/duel_window.cc ui/party_window.cc ui/nerd_window.cc ui/viewer_window.cc ui/craft_window.cc ui/skills_window.cc net/round_trip.cc net/prediction.cc
  net/interpolation.cc
  net/strolls.cc
  ui/character_screen.cc
  ui/chat_window.cc ui/events_window.cc ui/talk_window.cc ui/trainer_window.cc ui/merchant_window.cc ui/design_window.cc ui/quest_window.cc ui/herald_window.cc render/picking.cc
  figures/animator.cc figures/emblems.cc figures/drop_models.cc figures/lying_drops.cc figures/held_poses.cc figures/footing.cc figures/characters.cc figures/rig.cc figures/moves.cc figures/legs.cc figures/rigged.cc figures/idles.cc figures/fx.cc figures/blows.cc figures/arts.cc figures/showpieces.cc figures/blasts.cc figures/geode.cc figures/billows.cc figures/growth.cc figures/pieces.cc figures/strides.cc figures/streaks.cc figures/strokes.cc figures/vertex_stream.cc figures/reactions.cc figures/telegraphs.cc figures/figures.cc figures/sheets.cc figures/plumes.cc figures/wings.cc figures/solids.cc figures/contour.cc figures/skin.cc figures/skull.cc figures/shells.cc figures/hair.cc figures/head.cc figures/outfits.cc figures/cloaks.cc figures/corruption.cc render/spread.cc render/cells.cc render/triangles.cc render/live_mesh.cc scenery/ground.cc scenery/roots.cc scenery/trees.cc scenery/rocks.cc figures/swords.cc figures/crystals.cc figures/weapons.cc figures/slings.cc scenery/chunks.cc
  scenery/territory.cc scenery/sea.cc scenery/wake.cc scenery/splashes.cc scenery/underwater.cc scenery/blaze.cc scenery/brooks.cc scenery/falls.cc scenery/fish.cc scenery/lilies.cc scenery/meadow.cc scenery/tread.cc scenery/blight.cc scenery/terminals.cc scenery/grass.cc scenery/roads.cc scenery/footbridge.cc scenery/survey.cc scenery/plants.cc scenery/undergrowth.cc scenery/ground_paint.cc scenery/flocks.cc scenery/landmarks.cc scenery/sky.cc scenery/sky_land.cc scenery/far_land.cc scenery/low_clouds.cc render/shared_mesh.cc render/shadows.cc render/depth_layer.cc render/reflections.cc render/plan.cc render/glow.cc scenery/ground_map.cc
  physics/physics.cc figures/limbs.cc
  scenery/gate.cc scenery/standards.cc scenery/towers.cc scenery/tower_magic.cc figures/spiders.cc scenery/campfires.cc scenery/fireworks.cc scenery/palisade.cc scenery/wall_line.cc scenery/bark.cc scenery/creepers.cc scenery/stone_wall.cc
  scenery/buildings.cc scenery/shapes.cc scenery/firs.cc
  scenery/castle/castle.cc scenery/castle/court_trees.cc scenery/castle/courts.cc scenery/castle/fittings.cc scenery/castle/gargoyle.cc scenery/castle/ivy.cc scenery/castle/masonry.cc scenery/castle/model.cc
  scenery/castle/openings.cc scenery/castle/rooms.cc scenery/castle/rotunda.cc scenery/castle/towers.cc scenery/castle/walls.cc
  scenery/carpentry.cc scenery/room_walls.cc scenery/doors.cc scenery/fountain.cc scenery/spills.cc scenery/automatons.cc scenery/houses.cc scenery/street.cc scenery/paving.cc scenery/crossing.cc scenery/knots.cc scenery/lamplight.cc
  scenery/lobby.cc
  render/loading.cc render/login_scene.cc scenery/arch.cc scenery/basalt.cc scenery/canyon_fires.cc
  scenery/canyons.cc ui/death_screen.cc ui/key_prompt.cc ui/threshold.cc ui/logo.cc ui/proclamation.cc ui/announcements.cc ui/tips.cc render/cube.cc render/wires.cc render/standing_glass.cc render/tally.cc render/cursor.cc ui/map.cc
  render/style.cc render/graphics.cc render/instances.cc
  ui/looks/carve.cc ui/looks/castle_print.cc ui/looks/chart.cc ui/looks/crystal.cc ui/looks/dark.cc ui/looks/fight.cc ui/looks/grounds.cc ui/looks/hand.cc ui/looks/town_print.cc ui/looks/woodblock.cc
  ui/looks/headpiece.cc ui/looks/icons.cc ui/looks/pages.cc ui/looks/parts.cc ui/looks/plates.cc ui/looks/pointers.cc ui/looks/sight.cc
  ui/looks/strips.cc
  ui/game_menu.cc ui/craft_page.cc ui/quest_page.cc ui/settings_page.cc ui/social_page.cc ui/worth.cc
  ui/text_box.cc ui/theme.cc ui/ui_state.cc ui/gilded.cc i18n/translations.cc ui/compass.cc net/predicted_bag.cc
)
protobuf_generate(TARGET nanommo_client_core
  IMPORT_DIRS ${PROJECT_SOURCE_DIR} PROTOC_OUT_DIR ${PROJECT_BINARY_DIR}
)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/settings.pb.cc
  PROPERTIES COMPILE_OPTIONS -w
)
target_include_directories(nanommo_client_core PUBLIC
  ${PROJECT_SOURCE_DIR} ${PROJECT_BINARY_DIR}
)
target_link_libraries(nanommo_client_core PUBLIC
  nanommo_glsl raylib imgui meshoptimizer nanommo_protocol nanommo_content nanommo_inventory nanommo_walking nanommo_terrain
  nanommo_world asio
  absl::any_invocable absl::hash absl::memory absl::no_destructor absl::status absl::statusor absl::strings
)
# PRIVATE keeps Jolt's compile flags from the dependents.
target_link_libraries(nanommo_client_core PRIVATE Jolt)
# The web build uses WebSocket, since browsers have no raw sockets.
if(EMSCRIPTEN)
  target_sources(nanommo_client_core PRIVATE net/servers_web.cc net/websocket_link.cc)
  set(NANOMMO_GATEWAY "wss://79.72.78.254" CACHE STRING
    "The gateway a page logs in through, unless its URL has ?gateway=")
  set_source_files_properties(net/servers_web.cc
    PROPERTIES COMPILE_DEFINITIONS "NANOMMO_GATEWAY=\"${NANOMMO_GATEWAY}\"")
else()
  target_sources(nanommo_client_core PRIVATE net/authorities.cc net/connection.cc net/datagrams.cc net/servers.cc)
endif()
# raylib has no call for a cursor of our own, and compiles GLFW in.
if(NOT EMSCRIPTEN AND NOT ANDROID)
  target_include_directories(nanommo_client_core SYSTEM PRIVATE
    $<TARGET_PROPERTY:raylib,SOURCE_DIR>/external/glfw/include)
endif()
# raylib compiles the native app glue. This adds its header from the NDK.
if(ANDROID)
  target_sources(nanommo_client_core PRIVATE
    ports/android/activity.cc ports/android/insets.cc ports/android/intent.cc
    ports/android/keyboard.cc ports/android/log.cc
  )
  target_include_directories(nanommo_client_core PRIVATE
    ${ANDROID_NDK}/sources/android/native_app_glue)
endif()

if(EMSCRIPTEN)
  file(GLOB songs CONFIGURE_DEPENDS
    RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/assets/music assets/music/*.ogg)
  list(JOIN songs "," songs)
  set_source_files_properties(sound/audio.cc
    PROPERTIES COMPILE_DEFINITIONS "NANOMMO_SONGS=\"${songs}\"")
endif()

file(GLOB content_files CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/data/*.txtpb)
add_custom_target(nanommo_client_assets ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/music
    ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/music
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sounds
    ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/sounds
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts
    ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/fonts
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/images
    ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/images
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/po
    ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/po
  COMMAND ${CMAKE_COMMAND} -E make_directory
    ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/content
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${content_files} ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/content
  COMMENT "Copying the client's files to bin"
)

if(NANOMMO_PACKAGE OR EMSCRIPTEN OR ANDROID)
  set(pack_content ON)
else()
  set(pack_content OFF)
endif()
option(NANOMMO_PACK_CONTENT "Ship the content sealed in content.pack"
  ${pack_content})
set(content_pack ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/content.pack)
set(shipped fonts images po)
if(NANOMMO_PACK_CONTENT)
  if(ANDROID)
    set(NANOMMO_HOST_PACKER "" CACHE FILEPATH
      "nanommo_pack, built for this machine")
    if(NOT EXISTS "${NANOMMO_HOST_PACKER}")
      message(FATAL_ERROR "This build seals its content with "
        "NANOMMO_HOST_PACKER, \"${NANOMMO_HOST_PACKER}\", so build "
        "nanommo_pack with the release preset first, or turn "
        "NANOMMO_PACK_CONTENT off")
    endif()
    set(packer ${NANOMMO_HOST_PACKER})
  else()
    set(packer nanommo_pack)
  endif()
  add_custom_command(OUTPUT ${content_pack}
    COMMAND ${packer} ${PROJECT_SOURCE_DIR}/data
      ${PROJECT_BINARY_DIR}/content.key ${content_pack}
    DEPENDS ${packer} ${content_files} ${PROJECT_BINARY_DIR}/content.key
    COMMENT "Sealing the content in bin/content.pack"
    VERBATIM
  )
  add_custom_target(nanommo_client_pack DEPENDS ${content_pack})
else()
  list(PREPEND shipped content)
endif()

add_library(nanommo_client_app
  app/app.cc app/hot_reload.cc app/hud.cc app/session.cc app/sounds.cc
  app/windows.cc app/world.cc
)
target_link_libraries(nanommo_client_app PUBLIC nanommo_client_core)

# NativeActivity loads libmain.so. -u keeps its entry point,
# which nothing references.
if(ANDROID)
  add_library(nanommo_client SHARED main.cc)
  set_target_properties(nanommo_client PROPERTIES OUTPUT_NAME main)
  target_link_options(nanommo_client PRIVATE -u ANativeActivity_onCreate)
  # raylib links only GLESv2, but uses GLES 3.0 functions.
  target_link_libraries(nanommo_client PRIVATE GLESv3)
else()
  add_executable(nanommo_client main.cc)
endif()
target_link_libraries(nanommo_client PRIVATE
  nanommo_client_app nanommo_content_pack
)
target_compile_definitions(nanommo_client PRIVATE
  NANOMMO_CONTENT_KEY="${NANOMMO_CONTENT_KEY}"
  NANOMMO_PACK_CONTENT=$<BOOL:${NANOMMO_PACK_CONTENT}>
)
add_dependencies(nanommo_client nanommo_client_assets)
if(NANOMMO_PACK_CONTENT)
  add_dependencies(nanommo_client nanommo_client_pack)
endif()

# The page downloads its songs one by one from music/ beside it, since they
# are larger than the game. SHELL: stops CMake from deduplicating
# --preload-file. Asyncify lets raylib's blocking wait yield to the browser.
if(EMSCRIPTEN)
  set_target_properties(nanommo_client PROPERTIES SUFFIX ".html")
  set(preloads "")
  foreach(folder ${shipped})
    list(APPEND preloads
      "SHELL:--preload-file ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${folder}@/${folder}")
  endforeach()
  if(NANOMMO_PACK_CONTENT)
    list(APPEND preloads "SHELL:--preload-file ${content_pack}@/content.pack")
    set_property(TARGET nanommo_client APPEND PROPERTY
      LINK_DEPENDS ${content_pack})
  endif()
  target_link_options(nanommo_client PRIVATE
    -sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFULL_ES3=1
    -sASYNCIFY -sASYNCIFY_STACK_SIZE=65536 -lwebsocket.js
    -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576 ${preloads}
    --shell-file ${CMAKE_CURRENT_SOURCE_DIR}/ports/web/shell.html
    --js-library ${CMAKE_CURRENT_SOURCE_DIR}/ports/web/library_nanommo.js
  )
  set_property(TARGET nanommo_client APPEND PROPERTY
    LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ports/web/shell.html
    ${CMAKE_CURRENT_SOURCE_DIR}/ports/web/library_nanommo.js)
  return()
endif()

if(ANDROID)
  add_subdirectory(ports/android)
  return()
endif()

# The target's libstdc++ may be older than the compiler's.
if(NANOMMO_PACKAGE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_link_options(nanommo_client PRIVATE -static-libstdc++ -static-libgcc)
endif()

# Windows would open a console window beside the game.
if(NANOMMO_PACKAGE AND MSVC)
  target_sources(nanommo_client PRIVATE ports/windows/nanommo.rc)
  target_link_options(nanommo_client PRIVATE
    /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
endif()

# nanoMMO.app/Contents on macOS, and one folder elsewhere.
set(programs .)
set(files .)
set(readme client-README.md)
if(APPLE)
  set(programs nanoMMO.app/Contents/MacOS)
  set(files nanoMMO.app/Contents/Resources)
  set(readme client-macos-README.md)
elseif(WIN32)
  set(readme client-windows-README.md)
endif()
# Listed by name to leave out the licensed weather recordings.
install(TARGETS nanommo_client RUNTIME_DEPENDENCY_SET nanommo_client_libraries
  RUNTIME DESTINATION ${programs} COMPONENT client)
foreach(folder ${shipped} music)
  install(DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${folder}
    DESTINATION ${files} COMPONENT client)
endforeach()
if(NANOMMO_PACK_CONTENT)
  install(FILES ${content_pack} DESTINATION ${files} COMPONENT client)
endif()
install(FILES ${PROJECT_SOURCE_DIR}/deploy/${readme}
  DESTINATION . RENAME README.md COMPONENT client)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION . COMPONENT client)
if(APPLE)
  configure_file(ports/macos/Info.plist.in Info.plist @ONLY)
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/Info.plist
    DESTINATION nanoMMO.app/Contents COMPONENT client)
  install(FILES ports/macos/nanoMMO.icns
    DESTINATION ${files} COMPONENT client)
  # Ad hoc, since macOS on Apple silicon refuses an app without a signature.
  install(CODE [[execute_process(
    COMMAND codesign --force --sign - "${CMAKE_INSTALL_PREFIX}/nanoMMO.app"
    COMMAND_ERROR_IS_FATAL ANY)]] COMPONENT client)
elseif(WIN32)
  # OpenSSL from vcpkg, and Microsoft's C++ runtime.
  install(RUNTIME_DEPENDENCY_SET nanommo_client_libraries
    PRE_EXCLUDE_REGEXES "api-ms-" "ext-ms-"
    POST_EXCLUDE_REGEXES "[Ss]ystem32"
    DIRECTORIES $<TARGET_FILE_DIR:nanommo_client>
    RUNTIME DESTINATION . COMPONENT client)
  set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
  set(CMAKE_INSTALL_SYSTEM_RUNTIME_COMPONENT client)
  include(InstallRequiredSystemLibraries)
endif()
# Default "linux-x86_64". Releases set "linux-amd64".
if(NOT CPACK_SYSTEM_NAME)
  string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}"
    CPACK_SYSTEM_NAME)
endif()
set(CPACK_PACKAGE_NAME nanommo)
if(APPLE OR WIN32)
  set(CPACK_GENERATOR ZIP)
else()
  set(CPACK_GENERATOR TGZ)
endif()
set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_ALL client)
set(CPACK_COMPONENTS_GROUPING ALL_COMPONENTS_IN_ONE)
set(CPACK_COMPONENT_INCLUDE_TOPLEVEL_DIRECTORY ON)
include(CPack)

add_executable(nanommo_client_tests
  ${PROJECT_SOURCE_DIR}/common/content/world_for_tests.cc
  render/glsl_test.cc render/wires_test.cc render/standing_glass_test.cc ui/nerd_window_test.cc ui/announcements_test.cc render/renderer_test.cc render/land_scene_test.cc scenery/territory_test.cc scenery/sea_test.cc scenery/splashes_test.cc scenery/underwater_test.cc scenery/blaze_test.cc scenery/fireworks_test.cc scenery/lilies_test.cc figures/animator_test.cc figures/strides_test.cc figures/drop_models_test.cc figures/lying_drops_test.cc ui/drop_names_test.cc figures/footing_test.cc figures/characters_test.cc
  physics/physics_test.cc figures/limbs_test.cc figures/moves_test.cc figures/idles_test.cc figures/rigged_test.cc figures/rig_test.cc figures/wings_test.cc figures/plumes_test.cc figures/skull_test.cc figures/fx_test.cc figures/blows_test.cc figures/blasts_test.cc figures/telegraphs_test.cc figures/growth_test.cc
  render/triangles_test.cc render/style_test.cc
  figures/figures_test.cc figures/shells_test.cc figures/outfits_test.cc render/camera_test.cc render/parting_test.cc render/house_cut_test.cc render/rock_cut_test.cc render/picking_test.cc render/shadows_test.cc render/reflections_test.cc
  sound/jukebox_test.cc sound/sound_test.cc sound/strikes_test.cc sound/impacts_test.cc sound/pyrotechnics_test.cc sound/takes_test.cc sound/mixer_test.cc sound/soundboard_test.cc ui/settings_test.cc ui/bag_window_test.cc
  scenery/castle/castle_test.cc scenery/castle/court_trees_test.cc scenery/castle/ivy_test.cc scenery/castle/rotunda_test.cc figures/emblems_test.cc
  ui/quest_window_test.cc figures/cloaks_test.cc figures/held_poses_test.cc figures/head_test.cc figures/combat_text_test.cc figures/nameplates_test.cc ui/boss_bar_test.cc
  ui/login_screen_test.cc render/login_scene_test.cc
  ui/tips_test.cc ui/merchant_window_test.cc ui/talk_window_test.cc ui/game_menu_test.cc ui/worth_test.cc figures/item_previews_test.cc
  render/loading_test.cc render/skill_preview_test.cc ui/death_screen_test.cc ui/threshold_test.cc scenery/arch_test.cc scenery/basalt_test.cc scenery/canyon_fires_test.cc
  scenery/canyons_test.cc scenery/gate_test.cc scenery/standards_test.cc scenery/towers_test.cc scenery/tower_magic_test.cc figures/spiders_test.cc
  ui/gui_renderer_test.cc ui/looks/castle_print_test.cc ui/looks/chart_test.cc ui/looks/crystal_test.cc ui/looks/dark_test.cc ui/looks/grounds_test.cc ui/looks/headpiece_test.cc ui/looks/plates_test.cc ui/looks/pointers_test.cc ui/looks/strips_test.cc ui/looks/sight_test.cc
  ui/theme_test.cc ui/ui_state_test.cc i18n/translations_test.cc ui/compass_test.cc net/predicted_bag_test.cc ui/chat_window_test.cc ui/hotbar_test.cc
  ui/guild_window_test.cc ui/trade_window_test.cc ui/duel_window_test.cc ui/craft_window_test.cc ui/design_window_test.cc net/inbox_test.cc
  net/round_trip_test.cc net/datagrams_test.cc net/prediction_test.cc net/interpolation_test.cc net/strolls_test.cc net/viewer_test.cc net/rehearsal_test.cc ui/viewer_window_test.cc i18n/messages_test.cc
  scenery/daylight_test.cc sound/ambience_test.cc sound/loops_test.cc sound/lute_test.cc sound/violin_test.cc scenery/automatons_test.cc scenery/brooks_test.cc scenery/falls_test.cc scenery/fountain_test.cc ui/herald_window_test.cc ui/battle_board_test.cc
  platform/touch_test.cc platform/double_tap_test.cc ui/layout_test.cc platform/text_field_test.cc
  platform/args_test.cc platform/files_test.cc platform/frame_clock_test.cc platform/text_bar_test.cc platform/main_loop_queue_test.cc platform/window_test.cc
  net/server_address_test.cc net/authorities_test.cc scenery/middle_test.cc scenery/meadow_test.cc scenery/houses_test.cc scenery/doors_test.cc scenery/paving_test.cc scenery/crossing_test.cc scenery/knots_test.cc scenery/tread_test.cc scenery/grass_test.cc scenery/ground_map_test.cc render/glow_test.cc render/instances_test.cc render/postprocess_test.cc scenery/roads_test.cc scenery/footbridge_test.cc scenery/undergrowth_test.cc scenery/sky_land_test.cc scenery/flocks_test.cc scenery/landmarks_test.cc scenery/terminals_test.cc scenery/blight_test.cc figures/corruption_test.cc scenery/roots_test.cc scenery/stone_wall_test.cc scenery/trees_test.cc scenery/rocks_test.cc figures/swords_test.cc figures/weapons_test.cc figures/slings_test.cc
)
target_link_libraries(nanommo_client_tests PRIVATE nanommo_client_core GTest::gtest_main)
add_dependencies(nanommo_client_tests nanommo_client_assets)
target_compile_definitions(nanommo_client_tests PRIVATE
  NANOMMO_CONTENT="${PROJECT_SOURCE_DIR}/data"
  NANOMMO_PO="${CMAKE_CURRENT_SOURCE_DIR}/assets/po"
  NANOMMO_SHADERS="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
)

include(GoogleTest)
gtest_discover_tests(nanommo_client_tests)

if(GDB AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_test(NAME GdbPrinters.Client
    COMMAND ${GDB} -batch -nx -x ${PROJECT_SOURCE_DIR}/scripts/gdb/check.py
      --args $<TARGET_FILE:nanommo_client_tests>
      --gtest_filter=Interpolation.DrawsOthersBetweenTheWorldsAMomentAgo)
endif()
