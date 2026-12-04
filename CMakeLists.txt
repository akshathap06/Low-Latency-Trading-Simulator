cmake_minimum_required(VERSION 3.20)
project(low_latency_trading_simulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(LLT_NATIVE "Tune for the build machine (-march=native)" OFF)
option(LLT_SANITIZE "Sanitizer to enable: thread | address | undefined | (empty)" "")

find_package(Threads REQUIRED)

# Header-only engine library.
add_library(llt INTERFACE)
target_include_directories(llt INTERFACE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(llt INTERFACE Threads::Threads)
target_compile_options(llt INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
if(LLT_NATIVE)
  target_compile_options(llt INTERFACE -march=native)
endif()
if(LLT_SANITIZE)
  target_compile_options(llt INTERFACE -fsanitize=${LLT_SANITIZE} -fno-omit-frame-pointer -g)
  target_link_options(llt INTERFACE -fsanitize=${LLT_SANITIZE})
endif()

# ---- Apps --------------------------------------------------------------------
foreach(app llt_bench llt_sweep ring_bench)
  add_executable(${app} apps/${app}.cpp)
  target_link_libraries(${app} PRIVATE llt)
endforeach()

# ---- Tests -------------------------------------------------------------------
enable_testing()
foreach(t test_spsc_ring test_histogram test_strategy test_pnl test_pipeline)
  add_executable(${t} tests/${t}.cpp)
  target_link_libraries(${t} PRIVATE llt)
  add_test(NAME ${t} COMMAND ${t})
  set_tests_properties(${t} PROPERTIES TIMEOUT 300)
endforeach()

# End-to-end smoke test of the benchmark binary itself.
add_test(NAME llt_bench_smoke COMMAND llt_bench --events 200k)
