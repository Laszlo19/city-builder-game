cmake_minimum_required(VERSION 3.20)
project(SimCore CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

add_library(simcore STATIC
  src/simulation.cpp
  src/traffic.cpp
  src/json.cpp
  src/modules.cpp
  src/save.cpp
  src/spatial.cpp
)
target_include_directories(simcore PUBLIC include)
target_link_libraries(simcore PUBLIC Threads::Threads)
if(MSVC)
  target_compile_options(simcore PRIVATE /W4 /permissive-)
else()
  target_compile_options(simcore PRIVATE -Wall -Wextra)
endif()

add_executable(simcore_bench bench/bench.cpp)
target_link_libraries(simcore_bench PRIVATE simcore)

add_executable(simcore_tests tests/tests.cpp)
target_link_libraries(simcore_tests PRIVATE simcore)

enable_testing()
add_test(NAME simcore_tests COMMAND simcore_tests)
