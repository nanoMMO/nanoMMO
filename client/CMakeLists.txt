file(GLOB shaders CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag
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
  platform/window.cc sound/audio.cc sound/jukebox.cc sound/sound.cc sound/synth.cc sound/foley.cc sound/soundscape.cc sound/soundboard.cc
  sound/ambience.cc scenery/atmosphere.cc scenery/daylight.cc scenery/weather.cc
  ui/settings.cc ui/gui.cc ui/menu.cc ui/help_window.cc i18n/names.cc i18n/messages.cc render/renderer.cc
  render/offscreen.cc figures/item_previews.cc render/postprocess.cc
  platform/args.cc platform/files.cc platform/main_loop_queue.cc net/server_address.cc
  render/camera.cc render/scene.cc platform/input.cc platform/device.cc platform/touch.cc ui/layout.cc ui/safe_area.cc platform/text_field.cc platform/text_bar.cc net/local_connection.cc net/inbox.cc
  ui/login_screen.cc figures/nameplates.cc figures/combat_text.cc figures/bubbles.cc ui/player_frame.cc ui/boss_bar.cc ui/battle_board.cc ui/hotbar.cc
  ui/bag_window.cc ui/guild_window.cc ui/trade_window.cc ui/duel_window.cc ui/party_window.cc ui/craft_window.cc ui/skills_window.cc net/round_trip.cc net/prediction.cc
  net/interpolation.cc
  ui/character_screen.cc
  ui/chat_window.cc ui/events_window.cc ui/talk_window.cc ui/trainer_window.cc ui/merchant_window.cc ui/design_window.cc ui/quest_window.cc ui/herald_window.cc render/picking.cc
  figures/animator.cc figures/characters.cc figures/rig.cc figures/moves.cc figures/fx.cc figures/reactions.cc figures/telegraphs.cc figures/figures.cc figures/solids.cc figures/skin.cc figures/hair.cc figures/cloaks.cc render/spread.cc render/triangles.cc scenery/ground.cc scenery/trees.cc scenery/rocks.cc figures/swords.cc figures/weapons.cc scenery/chunks.cc
  scenery/sea.cc scenery/wake.cc scenery/falls.cc scenery/fish.cc scenery/sky.cc render/shadows.cc
  scenery/gate.cc scenery/standards.cc scenery/towers.cc figures/spiders.cc scenery/campfires.cc scenery/palisade.cc scenery/stone_wall.cc
  scenery/buildings.cc scenery/shapes.cc scenery/firs.cc
  scenery/lobby.cc
  render/loading.cc ui/death_screen.cc ui/logo.cc ui/proclamation.cc ui/tips.cc render/cube.cc render/cursor.cc ui/map.cc
  ui/theme.cc i18n/translations.cc ui/compass.cc net/predicted_bag.cc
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
  absl::any_invocable absl::memory absl::no_destructor absl::status absl::statusor absl::strings
)
# The servers are over sockets on a computer, and through the gateway over a
# WebSocket in a browser, which gives a page no sockets.
if(EMSCRIPTEN)
  target_sources(nanommo_client_core PRIVATE net/servers_web.cc net/websocket_link.cc)
else()
  target_sources(nanommo_client_core PRIVATE net/authorities.cc net/connection.cc net/servers.cc)
endif()
# What's Android's own, behind ports/android/. Its activity is the NDK's glue's,
# which raylib compiles in and whose header is in the NDK.
if(ANDROID)
  target_sources(nanommo_client_core PRIVATE
    ports/android/activity.cc ports/android/insets.cc ports/android/intent.cc
    ports/android/keyboard.cc ports/android/log.cc
  )
  target_include_directories(nanommo_client_core PRIVATE
    ${ANDROID_NDK}/sources/android/native_app_glue)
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

# The client as it runs, a frame at a time (app/app.h), which main.cc makes
# once the content is read and the window is up.
add_library(nanommo_client_app
  app/app.cc app/hot_reload.cc app/hud.cc app/session.cc app/sounds.cc
  app/windows.cc app/world.cc
)
target_link_libraries(nanommo_client_app PUBLIC nanommo_client_core)

# On Android the client is libmain.so, which NativeActivity loads. The linker
# keeps its entry point, ANativeActivity_onCreate in the NDK glue, which our
# code doesn't call, and raylib's android_main calls our main.
if(ANDROID)
  add_library(nanommo_client SHARED main.cc)
  set_target_properties(nanommo_client PROPERTIES OUTPUT_NAME main)
  target_link_options(nanommo_client PRIVATE -u ANativeActivity_onCreate)
  # raylib links OpenGL ES 2.0's library, and the 3.0 calls it makes for us
  # are in GLESv3.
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

# In a browser, a page on WebGL 2 with the client files preloaded, the music
# left out for its size. SHELL: keeps CMake from dropping a repeated --preload-file,
# and Asyncify lets raylib's wait for the next frame hand back to the browser.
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
  # The page around the canvas is the game's own (ports/web/shell.html), with its
  # side of the text fields (ports/web/library_nanommo.js).
  set_property(TARGET nanommo_client APPEND PROPERTY
    LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ports/web/shell.html
    ${CMAKE_CURRENT_SOURCE_DIR}/ports/web/library_nanommo.js)
  # The sound player, the benchmark and the tests run on this machine.
  return()
endif()

# On Android the APK comes next, and the rest runs on this machine too.
if(ANDROID)
  add_subdirectory(ports/android)
  return()
endif()

# A download brings its own C++ runtime, as the system's may be older than the
# compiler's, and takes the C library, OpenGL, X11 and OpenSSL from the system.
if(NANOMMO_PACKAGE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_link_options(nanommo_client PRIVATE -static-libstdc++ -static-libgcc)
endif()

# The client as a download, which cmake --install lays out and CPack packs as
# nanommo-<version>-<system>.tar.gz. The folders are named one by one to leave
# out the weather sound effects, which are licensed.
install(TARGETS nanommo_client RUNTIME DESTINATION . COMPONENT client)
foreach(folder ${shipped} music)
  install(DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${folder}
    DESTINATION . COMPONENT client)
endforeach()
if(NANOMMO_PACK_CONTENT)
  install(FILES ${content_pack} DESTINATION . COMPONENT client)
endif()
install(FILES ${PROJECT_SOURCE_DIR}/deploy/client-README.md
  DESTINATION . RENAME README.md COMPONENT client)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION . COMPONENT client)
# The system and the processor end the name, as linux-x86_64, unless it's
# given one, as the release names them as Docker does, linux-amd64.
if(NOT CPACK_SYSTEM_NAME)
  string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}"
    CPACK_SYSTEM_NAME)
endif()
set(CPACK_PACKAGE_NAME nanommo)
set(CPACK_GENERATOR TGZ)
# The client's component alone, in a folder of its name, which leaves out the
# install rules of the libraries we fetch.
set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_ALL client)
set(CPACK_COMPONENTS_GROUPING ALL_COMPONENTS_IN_ONE)
set(CPACK_COMPONENT_INCLUDE_TOPLEVEL_DIRECTORY ON)
include(CPack)

add_executable(nanommo_client_tests
  ${PROJECT_SOURCE_DIR}/common/content/world_for_tests.cc
  render/glsl_test.cc render/renderer_test.cc scenery/sea_test.cc figures/animator_test.cc figures/characters_test.cc
  figures/moves_test.cc figures/rig_test.cc figures/fx_test.cc figures/telegraphs_test.cc
  figures/figures_test.cc render/picking_test.cc render/shadows_test.cc
  sound/jukebox_test.cc sound/sound_test.cc ui/settings_test.cc ui/bag_window_test.cc
  ui/quest_window_test.cc figures/cloaks_test.cc figures/combat_text_test.cc figures/nameplates_test.cc ui/boss_bar_test.cc
  ui/login_screen_test.cc
  ui/tips_test.cc ui/merchant_window_test.cc
  render/loading_test.cc ui/death_screen_test.cc scenery/gate_test.cc scenery/standards_test.cc scenery/towers_test.cc figures/spiders_test.cc ui/map_test.cc
  ui/theme_test.cc i18n/translations_test.cc ui/compass_test.cc net/predicted_bag_test.cc ui/chat_window_test.cc ui/hotbar_test.cc
  ui/guild_window_test.cc ui/trade_window_test.cc ui/duel_window_test.cc ui/craft_window_test.cc net/inbox_test.cc
  net/round_trip_test.cc net/prediction_test.cc net/interpolation_test.cc i18n/messages_test.cc
  scenery/daylight_test.cc sound/ambience_test.cc ui/herald_window_test.cc ui/battle_board_test.cc
  platform/touch_test.cc ui/layout_test.cc platform/text_field_test.cc
  platform/args_test.cc platform/files_test.cc platform/text_bar_test.cc platform/main_loop_queue_test.cc
  net/server_address_test.cc net/authorities_test.cc scenery/trees_test.cc scenery/rocks_test.cc figures/swords_test.cc figures/weapons_test.cc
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

# The printers' check of the client's interpolation, in a debug build, with
# the gdb the server's CMakeLists.txt found.
if(GDB AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_test(NAME GdbPrinters.Client
    COMMAND ${GDB} -batch -nx -x ${PROJECT_SOURCE_DIR}/scripts/gdb/check.py
      --args $<TARGET_FILE:nanommo_client_tests>
      --gtest_filter=Interpolation.DrawsOthersBetweenTheWorldsAMomentAgo)
endif()
