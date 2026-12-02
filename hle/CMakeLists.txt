add_library(downhill_hle STATIC
  src/hle.cpp)

target_include_directories(downhill_hle
  PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries(downhill_hle PUBLIC downhill_runtime)

target_compile_options(downhill_hle PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

set_target_properties(downhill_hle PROPERTIES
  POSITION_INDEPENDENT_CODE ON)