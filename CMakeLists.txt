cmake_minimum_required(VERSION 3.20)
project(low_latency_project LANGUAGES CXX)

include(CTest)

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

if(BUILD_TESTING)
    add_executable(core_tests
        tests/core_tests.cpp
    )

    target_include_directories(core_tests PRIVATE
        ${PROJECT_SOURCE_DIR}/include
    )

    target_compile_options(core_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

    add_test(NAME core_tests COMMAND core_tests)
endif()
