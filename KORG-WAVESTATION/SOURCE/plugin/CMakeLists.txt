include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_binary_data(WsAssets SOURCES fonts/ArchivoNarrow-SemiBold.ttf)
juce_add_plugin(KorgWavestation
    COMPANY_NAME "Independent Audio Research"
    BUNDLE_ID "audio.independent.korgwavestation"
    PLUGIN_MANUFACTURER_CODE InAR
    PLUGIN_CODE KgWs
    PRODUCT_NAME "KORG WAVESTATION"
    DESCRIPTION "Unofficial, independent emulation of the KORG WAVESTATION. Not affiliated with or endorsed by KORG Inc."
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS VST3 Standalone
    MICROPHONE_PERMISSION_ENABLED FALSE
    VST3_CATEGORIES Instrument Synth
)
target_sources(KorgWavestation PRIVATE Processor.cpp Panel.cpp Gui.cpp)
target_compile_definitions(KorgWavestation PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(KorgWavestation PRIVATE wscore WsAssets juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The same processor without a host, for tests
juce_add_console_app(ws_plugin_tests PRODUCT_NAME "ws_plugin_tests")
target_sources(ws_plugin_tests PRIVATE Processor.cpp Panel.cpp Gui.cpp ../../TESTS/plugin_tests.cpp)
target_include_directories(ws_plugin_tests PRIVATE .)
target_compile_definitions(ws_plugin_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="KORG WAVESTATION" WS_PLUGIN_TEST=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ws_plugin_tests PRIVATE wscore WsAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME plugin COMMAND ws_plugin_tests)

# Loads the finished VST3 file the way a DAW does (approach taken over from the K2000 project, see REUSE_MANIFEST.md)
juce_add_console_app(ws_host_tests PRODUCT_NAME "ws_host_tests")
target_sources(ws_host_tests PRIVATE ../../TESTS/host_tests.cpp)
target_compile_definitions(ws_host_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1
    WS_VST3_PATH="$<GENEX_EVAL:$<TARGET_PROPERTY:KorgWavestation_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
add_dependencies(ws_host_tests KorgWavestation_VST3)
target_link_libraries(ws_host_tests PRIVATE wstools juce::juce_audio_processors juce::juce_recommended_config_flags)
add_test(NAME vst3-host COMMAND ws_host_tests)

# Records any WAVESTATION plug-in on the owner's computer, for ws_ab (AB_TESTING.md)
juce_add_console_app(ws_ab_record PRODUCT_NAME "ws_ab_record")
target_sources(ws_ab_record PRIVATE ab_record.cpp)
target_compile_definitions(ws_ab_record PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ws_ab_record PRIVATE wstools juce::juce_audio_processors juce::juce_recommended_config_flags)

# Plays the finished VST3 and measures it; also run on the installed plug-in
juce_add_console_app(ws_render_check PRODUCT_NAME "ws_render_check")
target_sources(ws_render_check PRIVATE render_check.cpp)
target_compile_definitions(ws_render_check PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ws_render_check PRIVATE juce::juce_audio_processors juce::juce_dsp juce::juce_recommended_config_flags)
