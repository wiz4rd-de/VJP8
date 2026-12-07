add_library(vjp8_catch2 STATIC "${PROJECT_SOURCE_DIR}/third_party/catch2/catch_amalgamated.cpp")
target_include_directories(vjp8_catch2 PUBLIC "${PROJECT_SOURCE_DIR}/third_party/catch2")
target_compile_features(vjp8_catch2 PUBLIC cxx_std_17)

file(GLOB_RECURSE VJP8_TEST_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/assign/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/panel/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/golden/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/support/*.cpp")

add_executable(vjp8_tests ${VJP8_TEST_SOURCES})
target_link_libraries(vjp8_tests PRIVATE vjp8_core_test vjp8_catch2)
target_include_directories(vjp8_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(vjp8_tests PRIVATE VJP8_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

if(EMSCRIPTEN)
  # The same test binary under WASM in Node (SPEC §13): real file system access for goldens.
  target_link_options(vjp8_tests PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=4MB -sEXIT_RUNTIME=1)
  target_compile_definitions(vjp8_tests PRIVATE VJP8_WASM=1)
endif()

# VJP8_TEST_SHARDS > 1 registers the core suite as that many ctest entries (core_1 ... core_N), each
# one Catch2 shard of the same test cases, so `ctest -j` runs them side by side (tools/gate.sh).
# Every test case runs exactly once either way. The default, one entry named core, is what CI runs.
set(VJP8_TEST_SHARDS 1 CACHE STRING "Number of ctest entries the core Catch2 suite is split into")
if(VJP8_TEST_SHARDS GREATER 1)
  math(EXPR _vjp8_last_shard "${VJP8_TEST_SHARDS} - 1")
  foreach(_i RANGE 0 ${_vjp8_last_shard})
    math(EXPR _n "${_i} + 1")
    add_test(NAME core_${_n}
      COMMAND vjp8_tests --order decl --shard-count ${VJP8_TEST_SHARDS} --shard-index ${_i})
    set_tests_properties(core_${_n} PROPERTIES TIMEOUT 3600)
  endforeach()
else()
  add_test(NAME core COMMAND vjp8_tests --order decl)
  set_tests_properties(core PROPERTIES TIMEOUT 3600)
endif()

if(NOT EMSCRIPTEN)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_test(NAME licence
    COMMAND "${Python3_EXECUTABLE}" -m unittest discover -s "${PROJECT_SOURCE_DIR}/tests/licence" -v
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
  set_tests_properties(licence PROPERTIES ENVIRONMENT "VJP8_BUILD_DIR=${PROJECT_BINARY_DIR}")
endif()

# Plugin-side tests with the real AudioProcessor (AC-PL2, AC-PL3, AC-S1.1, AC-S2.1, AC-S3.1, ...).
if(VJP8_BUILD_PLUGIN AND NOT EMSCRIPTEN)
  add_library(vjp8_catch2_nomain STATIC "${PROJECT_SOURCE_DIR}/third_party/catch2/catch_amalgamated.cpp")
  target_include_directories(vjp8_catch2_nomain PUBLIC "${PROJECT_SOURCE_DIR}/third_party/catch2")
  target_compile_definitions(vjp8_catch2_nomain PUBLIC CATCH_AMALGAMATED_CUSTOM_MAIN)
  target_compile_features(vjp8_catch2_nomain PUBLIC cxx_std_17)
  add_executable(vjp8_plugin_tests "${CMAKE_CURRENT_SOURCE_DIR}/plugin/test_plugin.cpp"
                                   "${CMAKE_CURRENT_SOURCE_DIR}/plugin/main.cpp")
  target_link_libraries(vjp8_plugin_tests PRIVATE VJP8 vjp8_catch2_nomain)
  # The JUCE modules reach this test through VJP8's PUBLIC link, so it compiles their sources too,
  # with the compile definitions JUCE re-exports from VJP8 (JUCE_WEB_BROWSER=1, and on Linux
  # JUCE_USE_EXTERNAL_TEMPORARY_SUBPROCESS=1). The include directories those need (GTK and WebKitGTK
  # on Linux, the embedded web-view helper's header, WebView2 on Windows) are VJP8's private ones;
  # JUCE's own format targets (VJP8_Standalone, VJP8_VST3, ...) take them over the same way.
  target_include_directories(vjp8_plugin_tests PRIVATE $<TARGET_PROPERTY:VJP8,INCLUDE_DIRECTORIES>)
  target_compile_definitions(vjp8_plugin_tests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 VJP8_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME plugin COMMAND vjp8_plugin_tests)
  set_tests_properties(plugin PROPERTIES TIMEOUT 900)
endif()
