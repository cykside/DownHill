add_executable(downhill-recomp-tests test_main.cpp)
target_link_libraries(downhill-recomp-tests PRIVATE downhill_recomp_lib)
target_compile_options(downhill-recomp-tests PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  set(DOWNHILL_TEST_FIXTURE "${CMAKE_BINARY_DIR}/fixtures/test.elf")
  add_test(
    NAME generate_synthetic_fixture
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/gen_test_elf.py"
      --output "${DOWNHILL_TEST_FIXTURE}")
  add_test(
    NAME recomp_unit_tests
    COMMAND downhill-recomp-tests "${DOWNHILL_TEST_FIXTURE}")
  set_tests_properties(recomp_unit_tests PROPERTIES
    DEPENDS generate_synthetic_fixture
    LABELS "stage1;unit")
else()
  add_test(NAME recomp_unit_tests COMMAND downhill-recomp-tests)
  set_tests_properties(recomp_unit_tests PROPERTIES LABELS "stage1;unit")
endif()