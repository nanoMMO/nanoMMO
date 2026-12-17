# The spider's training environment, which needs HNE's core alone.
add_library(nanommo_rl_environment environment.cc)
target_link_libraries(nanommo_rl_environment PUBLIC nanommo_rl)

add_executable(nanommo_rl_view view.cc)
target_link_libraries(nanommo_rl_view PRIVATE nanommo_rl nanommo_glsl raylib)

add_executable(nanommo_rl_walk walk.cc)
target_link_libraries(nanommo_rl_walk PRIVATE nanommo_rl_environment)

# Training needs LibTorch: cmake --preset rl.
if(NANOMMO_RL_TRAINING)
  add_executable(nanommo_rl_train train.cc)
  target_link_libraries(nanommo_rl_train PRIVATE
    nanommo_rl_environment hne_training
  )
endif()
