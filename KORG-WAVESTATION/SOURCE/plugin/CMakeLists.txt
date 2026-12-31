include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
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
    FORMATS VST3
    VST3_CATEGORIES Instrument Synth
)
target_sources(KorgWavestation PRIVATE Processor.cpp Panel.cpp)
target_compile_definitions(KorgWavestation PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(KorgWavestation PRIVATE wscore juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The same processor without a host, for tests
juce_add_console_app(ws_plugin_tests PRODUCT_NAME "ws_plugin_tests")
target_sources(ws_plugin_tests PRIVATE Processor.cpp Panel.cpp ../../TESTS/plugin_tests.cpp)
target_include_directories(ws_plugin_tests PRIVATE .)
target_compile_definitions(ws_plugin_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="KORG WAVESTATION" WS_PLUGIN_TEST=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ws_plugin_tests PRIVATE wscore juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME plugin COMMAND ws_plugin_tests)
