file(GLOB_RECURSE VJP8_CORE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/jp/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/assign/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/panel/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/files/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_library(vjp8_core STATIC ${VJP8_CORE_SOURCES})
target_include_directories(vjp8_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(vjp8_core PUBLIC vjp8_flags)
target_compile_features(vjp8_core PUBLIC cxx_std_17)

# Test builds expose the test-only interface of SPEC §9.4.
add_library(vjp8_core_test STATIC ${VJP8_CORE_SOURCES})
target_include_directories(vjp8_core_test PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(vjp8_core_test PUBLIC vjp8_flags)
target_compile_definitions(vjp8_core_test PUBLIC VJP8_TEST_BUILD=1)
target_compile_features(vjp8_core_test PUBLIC cxx_std_17)
target_compile_definitions(vjp8_core PRIVATE VJP8_VERSION_STRING="${PROJECT_VERSION}")
target_compile_definitions(vjp8_core_test PRIVATE VJP8_VERSION_STRING="${PROJECT_VERSION}")
