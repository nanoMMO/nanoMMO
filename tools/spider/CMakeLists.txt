# The spider's training environment, which needs HNE's core alone.
add_library(nanommo_spider_environment environment.cc)
target_link_libraries(nanommo_spider_environment PUBLIC nanommo_spider)

add_executable(nanommo_spider_view view.cc)
target_link_libraries(nanommo_spider_view PRIVATE nanommo_spider nanommo_glsl raylib)

add_executable(nanommo_spider_walk walk.cc)
target_link_libraries(nanommo_spider_walk PRIVATE nanommo_spider_environment)

# What the game's spiders cost a frame, as the client walks them.
add_executable(nanommo_spider_bench bench.cc)
target_link_libraries(nanommo_spider_bench PRIVATE nanommo_client_core)

# Training needs LibTorch: cmake --preset spider.
if(NANOMMO_SPIDER_TRAINING)
  add_executable(nanommo_spider_train train.cc)
  target_link_libraries(nanommo_spider_train PRIVATE
    nanommo_spider_environment hne_training
  )
endif()
