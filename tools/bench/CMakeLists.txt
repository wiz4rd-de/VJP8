add_executable(vsx8_bench bench.cpp)
target_link_libraries(vsx8_bench PRIVATE vsx8_core)

# AC-N1.1 through ctest (label `benchmark`): reports only; CI enforces the limit on its Ubuntu runner
# with tools/bench/run_native.sh --enforce, the same program (SPEC §13 "Where criteria run").
if(VSX8_BUILD_TESTS)
  add_test(NAME AC-N1.1_benchmark COMMAND vsx8_bench)
  set_tests_properties(AC-N1.1_benchmark PROPERTIES LABELS benchmark RUN_SERIAL TRUE TIMEOUT 600)
endif()
