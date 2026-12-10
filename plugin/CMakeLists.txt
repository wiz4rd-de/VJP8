# The plugin and standalone app (SPEC §9.2, §9.3): JUCE 9 AudioProcessor with a WebBrowserComponent
# editor showing the UI bundle (ui/dist, built by `npm --prefix ui run build`).
set(VJP8_UI_DIST "${PROJECT_SOURCE_DIR}/ui/dist")
if(NOT EXISTS "${VJP8_UI_DIST}/index.html")
  message(FATAL_ERROR "The UI bundle is missing: run `npm --prefix ui ci && npm --prefix ui run build` first (ui/dist).")
endif()
file(GLOB_RECURSE VJP8_UI_FILES CONFIGURE_DEPENDS "${VJP8_UI_DIST}/*")
list(FILTER VJP8_UI_FILES EXCLUDE REGEX "vjp8\\.(js|wasm)$")  # the web core is not part of the editor
juce_add_binary_data(vjp8_ui_data NAMESPACE vjp8ui HEADER_NAME VJP8UiData.h SOURCES ${VJP8_UI_FILES})

# Windows: JUCE links the WebView2 loader statically (JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING) and
# looks for it in a Microsoft.Web.WebView2 NuGet package, by default in the user's NuGet folder. Unless
# JUCE_WEBVIEW2_PACKAGE_LOCATION names a folder holding one, the first configure downloads the version
# JUCE 9.0.6 asks for from nuget.org into the build directory and checks its SHA-256 (DECISIONS D-041).
if(WIN32 AND NOT JUCE_WEBVIEW2_PACKAGE_LOCATION)
  set(VJP8_WEBVIEW2_VERSION "1.0.3485.44")
  set(VJP8_WEBVIEW2_DIR "${PROJECT_BINARY_DIR}/webview2")
  set(VJP8_WEBVIEW2_PACKAGE "${VJP8_WEBVIEW2_DIR}/Microsoft.Web.WebView2.${VJP8_WEBVIEW2_VERSION}")
  if(NOT EXISTS "${VJP8_WEBVIEW2_PACKAGE}/build/native/include/WebView2.h")
    message(STATUS "Downloading the WebView2 SDK ${VJP8_WEBVIEW2_VERSION} from nuget.org")
    file(DOWNLOAD "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${VJP8_WEBVIEW2_VERSION}"
         "${VJP8_WEBVIEW2_DIR}/webview2.nupkg"
         EXPECTED_HASH SHA256=bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e
         TLS_VERIFY ON STATUS VJP8_WEBVIEW2_STATUS)
    list(GET VJP8_WEBVIEW2_STATUS 0 VJP8_WEBVIEW2_CODE)
    if(NOT VJP8_WEBVIEW2_CODE EQUAL 0)
      list(GET VJP8_WEBVIEW2_STATUS 1 VJP8_WEBVIEW2_ERROR)
      message(FATAL_ERROR "Could not download the WebView2 SDK (${VJP8_WEBVIEW2_ERROR}). Without network "
                          "access, set JUCE_WEBVIEW2_PACKAGE_LOCATION to a folder holding a "
                          "Microsoft.Web.WebView2 package.")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${VJP8_WEBVIEW2_DIR}/webview2.nupkg" DESTINATION "${VJP8_WEBVIEW2_PACKAGE}")
    file(REMOVE "${VJP8_WEBVIEW2_DIR}/webview2.nupkg")
  endif()
  set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${VJP8_WEBVIEW2_DIR}")
endif()

juce_add_plugin(VJP8
    PRODUCT_NAME "VJP8"  PLUGIN_NAME "VJP8"  VERSION 0.2.1
    COMPANY_NAME "Marco Funk"  COMPANY_COPYRIGHT "© 2026 Marco Funk"
    BUNDLE_ID com.marcofunk.vjp8
    PLUGIN_MANUFACTURER_CODE Mfnk  PLUGIN_CODE Vjp8
    DESCRIPTION "8-voice virtual-analog synthesizer"
    FORMATS Standalone VST3 AU  IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE  NEEDS_MIDI_OUTPUT FALSE  IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth  AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEBVIEW2 TRUE  NEEDS_WEB_BROWSER TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE  HARDENED_RUNTIME_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(VJP8 PRIVATE
    Processor.cpp Editor.cpp Params.cpp StateStore.cpp)
target_include_directories(VJP8 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(VJP8 PUBLIC
    JUCE_WEB_BROWSER=1  JUCE_USE_CURL=0  JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0  JUCE_REPORT_APP_USAGE=0
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
target_link_libraries(VJP8
    PRIVATE vjp8_ui_data
    PUBLIC vjp8_core
           juce::juce_audio_utils juce::juce_gui_extra juce::juce_audio_processors
           juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# AC-PL1 through ctest (label `pluginval`): tools/pluginval.sh validates the build's VST3 (and on macOS
# the AU that JUCE copied into ~/Library) at strictness 5. It downloads pluginval on first use.
if(VJP8_BUILD_TESTS)
  if(WIN32)
    # Git for Windows' bash rather than System32\bash.exe (WSL), if Git is in the usual place
    file(TO_CMAKE_PATH "$ENV{ProgramFiles}" VJP8_PROGRAM_FILES)
    find_program(VJP8_BASH bash HINTS "${VJP8_PROGRAM_FILES}/Git/bin" NO_DEFAULT_PATH)
  endif()
  find_program(VJP8_BASH bash REQUIRED)
  set(VJP8_PLUGINVAL_FORMATS VST3)
  if(APPLE)
    list(APPEND VJP8_PLUGINVAL_FORMATS AU)
  endif()
  foreach(format IN LISTS VJP8_PLUGINVAL_FORMATS)
    add_test(NAME AC-PL1_pluginval_${format}
             COMMAND "${VJP8_BASH}" "${PROJECT_SOURCE_DIR}/tools/pluginval.sh" "${PROJECT_BINARY_DIR}" ${format})
    set_tests_properties(AC-PL1_pluginval_${format} PROPERTIES LABELS pluginval TIMEOUT 1800)
  endforeach()
endif()
