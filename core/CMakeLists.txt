file(GLOB_RECURSE VSX8_CORE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/jp/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/assign/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/panel/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/files/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_library(vsx8_core STATIC ${VSX8_CORE_SOURCES})
target_include_directories(vsx8_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(vsx8_core PUBLIC vsx8_flags)
target_compile_features(vsx8_core PUBLIC cxx_std_17)

# Test builds expose the test-only interface of SPEC §9.4.
add_library(vsx8_core_test STATIC ${VSX8_CORE_SOURCES})
target_include_directories(vsx8_core_test PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(vsx8_core_test PUBLIC vsx8_flags)
target_compile_definitions(vsx8_core_test PUBLIC VSX8_TEST_BUILD=1)
target_compile_features(vsx8_core_test PUBLIC cxx_std_17)
target_compile_definitions(vsx8_core PRIVATE VSX8_VERSION_STRING="${PROJECT_VERSION}")
target_compile_definitions(vsx8_core_test PRIVATE VSX8_VERSION_STRING="${PROJECT_VERSION}")
