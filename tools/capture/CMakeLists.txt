# vsx8_capture (SPEC §14 tools/capture): model renders and measurements for tools/capture/analyze.py,
# using the analysis code of the engine tests.
add_executable(vsx8_capture capture.cpp "${PROJECT_SOURCE_DIR}/tests/support/dsp.cpp")
target_include_directories(vsx8_capture PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(vsx8_capture PRIVATE vsx8_core)
