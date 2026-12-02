add_library(downhill_runtime STATIC
  src/memory.cpp
  src/runtime.cpp
  src/syscalls.cpp
  src/interpreter.cpp)

target_include_directories(downhill_runtime
  PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_compile_options(downhill_runtime PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

if(UNIX)
  target_link_libraries(downhill_runtime PUBLIC m)
endif()

set_target_properties(downhill_runtime PROPERTIES
  POSITION_INDEPENDENT_CODE ON)