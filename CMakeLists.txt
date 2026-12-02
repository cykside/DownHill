cmake_minimum_required(VERSION 3.20)

project(DownHill
  VERSION 0.1.0
  DESCRIPTION "Clean-room static recompilation runtime for Downhill Domination (PS2)"
  LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(DOWNHILL_BUILD_TESTS "Build unit and integration tests" ON)
option(DOWNHILL_BUILD_HOST "Build the host harness" ON)
option(DOWNHILL_BUILD_RECOMPILER "Build the static recompiler" ON)

# Directory containing recompiler output (downhill_generated.c). Empty means
# the build uses the empty stub image. Generated sources are never committed.
set(DOWNHILL_GENERATED_DIR "" CACHE PATH "Directory with generated recompiler output")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

add_subdirectory(runtime)
add_subdirectory(hle)

if(DOWNHILL_BUILD_RECOMPILER)
  add_subdirectory(recomp)
endif()

if(DOWNHILL_BUILD_HOST)
  add_subdirectory(host)
endif()

if(DOWNHILL_BUILD_TESTS)
  enable_testing()
  add_subdirectory(recomp/tests)
endif()

# Convenience target: run the stage-1 synthetic fixture end to end.
if(DOWNHILL_BUILD_TESTS AND DOWNHILL_BUILD_RECOMPILER AND DOWNHILL_BUILD_HOST)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_test(
      NAME stage1_synthetic_fixture
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_stage1_test.py"
        --recompiler "$<TARGET_FILE:downhill-recomp>"
        --work-dir "${CMAKE_BINARY_DIR}/stage1-fixture"
        --cc "${CMAKE_C_COMPILER}"
        --cxx "${CMAKE_CXX_COMPILER}")
    set_tests_properties(stage1_synthetic_fixture PROPERTIES
      LABELS "stage1;integration"
      TIMEOUT 120)
  endif()
endif()