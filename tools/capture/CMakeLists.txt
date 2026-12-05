# vjp8_capture (SPEC §14 tools/capture): model renders and measurements for tools/capture/analyze.py,
# using the analysis code of the engine tests.
add_executable(vjp8_capture capture.cpp "${PROJECT_SOURCE_DIR}/tests/support/dsp.cpp")
target_include_directories(vjp8_capture PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(vjp8_capture PRIVATE vjp8_core)
