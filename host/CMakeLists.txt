set(DOWNHILL_HOST_GENERATED_SOURCES "")
if(DOWNHILL_GENERATED_DIR AND NOT DOWNHILL_GENERATED_DIR STREQUAL "")
  file(GLOB DOWNHILL_HOST_GENERATED_SOURCES
    "${DOWNHILL_GENERATED_DIR}/*.c")
endif()

if(DOWNHILL_HOST_GENERATED_SOURCES)
  set(DOWNHILL_HOST_IMAGE_SOURCES ${DOWNHILL_HOST_GENERATED_SOURCES})
else()
  set(DOWNHILL_HOST_IMAGE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/generated_stub.c")
endif()

add_executable(downhill-host
  main.cpp
  ${DOWNHILL_HOST_IMAGE_SOURCES})

target_link_libraries(downhill-host PRIVATE downhill_runtime)
target_include_directories(downhill-host PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${CMAKE_SOURCE_DIR}/runtime/include")

target_compile_options(downhill-host PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

# Generated code is compiled with warnings disabled: compiler diagnostics can
# quote source lines, and generated sources are game-derived.
set_source_files_properties(${DOWNHILL_HOST_IMAGE_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-w")