add_library(downhill_recomp_lib STATIC
  src/elf_loader.cpp
  src/mips_decoder.cpp
  src/function_analyzer.cpp
  src/c_emitter.cpp)

target_include_directories(downhill_recomp_lib
  PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_compile_options(downhill_recomp_lib PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

add_executable(downhill-recomp src/main.cpp)
target_link_libraries(downhill-recomp PRIVATE downhill_recomp_lib)
target_compile_options(downhill-recomp PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)