cmake_minimum_required(VERSION 3.22.1)

project(downhill_native LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(DOWNHILL_REPO_ROOT
  "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../.." ABSOLUTE)

set(DOWNHILL_GENERATED_DIR "" CACHE PATH
  "Directory containing recompiler output (runner-local only)")

set(DOWNHILL_IMAGE_SOURCES "")
if(NOT DOWNHILL_GENERATED_DIR STREQUAL "")
  file(GLOB DOWNHILL_IMAGE_SOURCES "${DOWNHILL_GENERATED_DIR}/*.c")
endif()
if(DOWNHILL_IMAGE_SOURCES STREQUAL "")
  set(DOWNHILL_IMAGE_SOURCES
    "${DOWNHILL_REPO_ROOT}/host/generated_stub.c")
endif()

add_library(native_app_glue STATIC
  "${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c")
target_include_directories(native_app_glue PUBLIC
  "${ANDROID_NDK}/sources/android/native_app_glue")

add_library(downhill_native SHARED
  android_main.cpp
  "${DOWNHILL_REPO_ROOT}/runtime/src/memory.cpp"
  "${DOWNHILL_REPO_ROOT}/runtime/src/runtime.cpp"
  "${DOWNHILL_REPO_ROOT}/runtime/src/syscalls.cpp"
  "${DOWNHILL_REPO_ROOT}/runtime/src/interpreter.cpp"
  "${DOWNHILL_REPO_ROOT}/hle/src/hle.cpp"
  ${DOWNHILL_IMAGE_SOURCES})

target_include_directories(downhill_native PRIVATE
  "${DOWNHILL_REPO_ROOT}/runtime/include"
  "${DOWNHILL_REPO_ROOT}/hle/include")

target_compile_options(downhill_native PRIVATE
  -Wall -Wextra -Wpedantic)

# Generated code is game-derived. Suppress diagnostics so compiler output
# cannot quote it into CI logs.
set_source_files_properties(${DOWNHILL_IMAGE_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-w")

target_link_options(downhill_native PRIVATE
  "-Wl,--undefined=ANativeActivity_onCreate")

target_link_libraries(downhill_native PRIVATE
  native_app_glue
  android
  log
  m)