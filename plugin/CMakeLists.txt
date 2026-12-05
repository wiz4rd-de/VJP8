# The plugin and standalone app (SPEC §9.2, §9.3): JUCE 9 AudioProcessor with a WebBrowserComponent
# editor showing the UI bundle (ui/dist, built by `npm --prefix ui run build`).
set(VJP8_UI_DIST "${PROJECT_SOURCE_DIR}/ui/dist")
if(NOT EXISTS "${VJP8_UI_DIST}/index.html")
  message(FATAL_ERROR "The UI bundle is missing: run `npm --prefix ui ci && npm --prefix ui run build` first (ui/dist).")
endif()
file(GLOB_RECURSE VJP8_UI_FILES CONFIGURE_DEPENDS "${VJP8_UI_DIST}/*")
list(FILTER VJP8_UI_FILES EXCLUDE REGEX "vjp8\\.(js|wasm)$")  # the web core is not part of the editor
juce_add_binary_data(vjp8_ui_data NAMESPACE vjp8ui HEADER_NAME VJP8UiData.h SOURCES ${VJP8_UI_FILES})

juce_add_plugin(VJP8
    PRODUCT_NAME "VJP8"  PLUGIN_NAME "VJP8"  VERSION 0.1.0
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
