add_library(vsx8_catch2 STATIC "${PROJECT_SOURCE_DIR}/third_party/catch2/catch_amalgamated.cpp")
target_include_directories(vsx8_catch2 PUBLIC "${PROJECT_SOURCE_DIR}/third_party/catch2")
target_compile_features(vsx8_catch2 PUBLIC cxx_std_17)

file(GLOB_RECURSE VSX8_TEST_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/assign/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/panel/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/golden/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/support/*.cpp")

add_executable(vsx8_tests ${VSX8_TEST_SOURCES})
target_link_libraries(vsx8_tests PRIVATE vsx8_core_test vsx8_catch2)
target_include_directories(vsx8_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(vsx8_tests PRIVATE VSX8_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

if(EMSCRIPTEN)
  # The same test binary under WASM in Node (SPEC §13): real file system access for goldens.
  target_link_options(vsx8_tests PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=4MB -sEXIT_RUNTIME=1)
  target_compile_definitions(vsx8_tests PRIVATE VSX8_WASM=1)
endif()

# VSX8_TEST_SHARDS > 1 registers the core suite as that many ctest entries (core_1 ... core_N), each
# one Catch2 shard of the same test cases, so `ctest -j` runs them side by side (tools/gate.sh).
# Every test case runs exactly once either way. The default, one entry named core, is what CI runs.
set(VSX8_TEST_SHARDS 1 CACHE STRING "Number of ctest entries the core Catch2 suite is split into")
if(VSX8_TEST_SHARDS GREATER 1)
  math(EXPR _vsx8_last_shard "${VSX8_TEST_SHARDS} - 1")
  foreach(_i RANGE 0 ${_vsx8_last_shard})
    math(EXPR _n "${_i} + 1")
    add_test(NAME core_${_n}
      COMMAND vsx8_tests --order decl --shard-count ${VSX8_TEST_SHARDS} --shard-index ${_i})
    set_tests_properties(core_${_n} PROPERTIES TIMEOUT 3600)
  endforeach()
else()
  add_test(NAME core COMMAND vsx8_tests --order decl)
  set_tests_properties(core PROPERTIES TIMEOUT 3600)
endif()

if(NOT EMSCRIPTEN)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_test(NAME licence
    COMMAND "${Python3_EXECUTABLE}" -m unittest discover -s "${PROJECT_SOURCE_DIR}/tests/licence" -v
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
  set_tests_properties(licence PROPERTIES ENVIRONMENT "VSX8_BUILD_DIR=${PROJECT_BINARY_DIR}")
endif()

# Plugin-side tests with the real AudioProcessor (AC-PL2, AC-PL3, AC-S1.1, AC-S2.1, AC-S3.1, ...).
if(VSX8_BUILD_PLUGIN AND NOT EMSCRIPTEN)
  add_library(vsx8_catch2_nomain STATIC "${PROJECT_SOURCE_DIR}/third_party/catch2/catch_amalgamated.cpp")
  target_include_directories(vsx8_catch2_nomain PUBLIC "${PROJECT_SOURCE_DIR}/third_party/catch2")
  target_compile_definitions(vsx8_catch2_nomain PUBLIC CATCH_AMALGAMATED_CUSTOM_MAIN)
  target_compile_features(vsx8_catch2_nomain PUBLIC cxx_std_17)
  add_executable(vsx8_plugin_tests "${CMAKE_CURRENT_SOURCE_DIR}/plugin/test_plugin.cpp"
                                   "${CMAKE_CURRENT_SOURCE_DIR}/plugin/main.cpp")
  target_link_libraries(vsx8_plugin_tests PRIVATE VSX8 vsx8_catch2_nomain)
  # The JUCE modules reach this test through VSX8's PUBLIC link, so it compiles their sources too,
  # with the compile definitions JUCE re-exports from VSX8 (JUCE_WEB_BROWSER=1, and on Linux
  # JUCE_USE_EXTERNAL_TEMPORARY_SUBPROCESS=1). The include directories those need (GTK and WebKitGTK
  # on Linux, the embedded web-view helper's header, WebView2 on Windows) are VSX8's private ones;
  # JUCE's own format targets (VSX8_Standalone, VSX8_VST3, ...) take them over the same way.
  target_include_directories(vsx8_plugin_tests PRIVATE $<TARGET_PROPERTY:VSX8,INCLUDE_DIRECTORIES>)
  target_compile_definitions(vsx8_plugin_tests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 VSX8_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME plugin COMMAND vsx8_plugin_tests)
  set_tests_properties(plugin PROPERTIES TIMEOUT 900)
endif()
