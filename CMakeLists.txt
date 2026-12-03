cmake_minimum_required(VERSION 3.20)
project(low_latency_project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(ping_pong
    apps/ping_pong.cpp
)

target_include_directories(ping_pong PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(ping_pong PRIVATE
    -O3
    -DNDEBUG
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(market_data_sim
    apps/market_data_sim.cpp
    src/market/json_writer.cpp
    src/market/market_simulator.cpp
)

target_include_directories(market_data_sim PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(market_data_sim PRIVATE
    -O3
    -DNDEBUG
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(sweep_sim
    apps/sweep_sim.cpp
    src/market/json_writer.cpp
    src/market/market_simulator.cpp
    src/market/sweep_runner.cpp
)

target_include_directories(sweep_sim PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(sweep_sim PRIVATE
    -O3
    -DNDEBUG
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(strategy_pipeline_sim
    apps/strategy_pipeline_sim.cpp
)

target_include_directories(strategy_pipeline_sim PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(strategy_pipeline_sim PRIVATE
    -O3
    -DNDEBUG
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(full_pipeline_sim
    apps/full_pipeline_sim.cpp
    src/execution/full_pipeline_json_writer.cpp
)

target_include_directories(full_pipeline_sim PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(full_pipeline_sim PRIVATE
    -O3
    -DNDEBUG
    -Wall
    -Wextra
    -Wpedantic
)

# ---- Tests -----------------------------------------------------------------
enable_testing()

# Lock-free ring correctness: 1M values must arrive exactly once, in order.
add_test(NAME spsc_ring_ordering COMMAND ping_pong)
set_tests_properties(spsc_ring_ordering PROPERTIES TIMEOUT 60)

# Smoke tests: each simulator must run end to end and exit cleanly.
add_test(NAME market_data_sim_smoke COMMAND market_data_sim 20000)
add_test(NAME full_pipeline_sim_smoke COMMAND full_pipeline_sim 20000)
set_tests_properties(market_data_sim_smoke full_pipeline_sim_smoke PROPERTIES TIMEOUT 120)
