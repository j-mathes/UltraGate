# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Jared Mathes
cmake_minimum_required(VERSION 3.22)

project(UltraGate VERSION 0.47.5 LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "UltraGate must be built as a 64-bit target. "
                        "Use e.g.: cmake -G \"Visual Studio 17 2022\" -A x64 -B build")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ----------------------------------------------------------------------------
# Options
# ----------------------------------------------------------------------------
option(ULTRAGATE_ENABLE_LICENSE_CHECK
       "Require a local license key file; when unactivated the plugin is a dry passthrough" OFF)
option(ULTRAGATE_BUILD_TESTS
       "Build the headless smoke-test executable (UltraGateSmokeTest)" OFF)

if(ULTRAGATE_ENABLE_LICENSE_CHECK)
    set(ULTRAGATE_REQUIRE_LICENSE_VALUE 1)
else()
    set(ULTRAGATE_REQUIRE_LICENSE_VALUE 0)
endif()

# ----------------------------------------------------------------------------
# JUCE
# ----------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

# ----------------------------------------------------------------------------
# Plugin (VST3 + Standalone)
# ----------------------------------------------------------------------------
# The project's address is written once, in Source/ProjectInfo.h; the vendor URL below and the installer read it from there.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/Source/ProjectInfo.h" UG_REPOSITORY_LINE REGEX "kRepositoryUrl")
string(REGEX MATCH "\"([^\"]+)\"" UG_REPOSITORY_MATCH "${UG_REPOSITORY_LINE}")
set(UG_REPOSITORY_URL "${CMAKE_MATCH_1}")
if(NOT UG_REPOSITORY_URL)
    message(FATAL_ERROR "No kRepositoryUrl found in Source/ProjectInfo.h.")
endif()

juce_add_plugin(UltraGate
    COMPANY_NAME                  "Jmathes"
    COMPANY_WEBSITE               "${UG_REPOSITORY_URL}"
    COMPANY_COPYRIGHT             "Copyright (C) 2026 Jared Mathes"
    BUNDLE_ID                     "com.jmathes.ultragate"
    PRODUCT_NAME                  "UltraGate"
    PLUGIN_MANUFACTURER_CODE      Jmth
    PLUGIN_CODE                   Ugat
    FORMATS                       VST3 Standalone
    VST3_CATEGORIES               Fx
    IS_SYNTH                      FALSE
    NEEDS_MIDI_INPUT              TRUE
    NEEDS_MIDI_OUTPUT             FALSE
    IS_MIDI_EFFECT                FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS   TRUE
    COPY_PLUGIN_AFTER_BUILD       FALSE
)

# Built-in banks (resources/banks/*.ugbank), embedded as BinaryData and installed into the user's presets folder
# by Source/PresetLibrary.cpp. Add a bank by adding its file here.
# The pictures of the help (resources/help/*.png) are embedded the same way; UltraGateSmokeTest --help-images <folder> makes them
# (see Source/HelpImages.h), so a new picture is a new file in that folder.
file(GLOB UG_HELP_IMAGES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/help/*.png")
juce_add_binary_data(UltraGateData
    HEADER_NAME BinaryData.h
    NAMESPACE   BinaryData
    SOURCES     resources/banks/Starter.ugbank
                ${UG_HELP_IMAGES}
)

target_sources(UltraGate
    PRIVATE
        Source/BankNamePage.cpp
        Source/BankNamePage.h
        Source/BankInfoPage.cpp
        Source/BankInfoPage.h
        Source/ChannelChain.cpp
        Source/ChannelChain.h
        Source/Dsp.h
        Source/GateSequencer.cpp
        Source/GateSequencer.h
        Source/GenerateBank.cpp
        Source/GenerateBank.h
        Source/GenerateBankPage.cpp
        Source/GenerateBankPage.h
        Source/Mutator.cpp
        Source/Mutator.h
        Source/NudgeSlider.cpp
        Source/NudgeSlider.h
        Source/Macros.cpp
        Source/Macros.h
        Source/MacroStrip.cpp
        Source/MacroStrip.h
        Source/MorphPage.cpp
        Source/MorphPage.h
        Source/Animator.cpp
        Source/Animator.h
        Source/DebugReport.cpp
        Source/DebugReportHtml.cpp
        Source/DebugReport.h
        Source/HelpContent.cpp
        Source/HelpContent.h
        Source/HelpGuide.cpp
        Source/HelpImages.cpp
        Source/HelpImages.h
        Source/HelpTutorial.cpp
        Source/HelpPresenter.cpp
        Source/HelpPresenter.h
        Source/HelpViewer.cpp
        Source/HelpViewer.h
        Source/LibraryFiles.cpp
        Source/LibraryFiles.h
        Source/MacroAssigner.cpp
        Source/MacroAssigner.h
        Source/PanelForms.cpp
        Source/PanelForms.h
        Source/ProjectInfo.h
        Source/ModuleSummary.cpp
        Source/ModuleSummary.h
        Source/ModuleTree.cpp
        Source/ModuleTree.h
        Source/LevelMeter.cpp
        Source/LevelMeter.h
        Source/LicenseManager.cpp
        Source/LicenseManager.h
        Source/MeterAnalyser.cpp
        Source/MeterAnalyser.h
        Source/MetersPage.cpp
        Source/MetersPage.h
        Source/PatternLayout.h
        Source/ParamControls.cpp
        Source/ParamControls.h
        Source/ParameterLayout.cpp
        Source/ParameterLayout.h
        Source/ParameterSpec.cpp
        Source/ParameterSpec.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PresetLibrary.cpp
        Source/PresetLibrary.h
        Source/PresetLibraryInternal.h
        Source/PresetBundles.cpp
        Source/PresetFormat.cpp
        Source/PresetScanCache.cpp
        Source/PresetsPage.cpp
        Source/PresetsPage.h
        Source/Randomizer.cpp
        Source/Randomizer.h
        Source/RandomizerPage.cpp
        Source/RandomizerPage.h
        Source/SavePresetPage.cpp
        Source/SavePresetPage.h
        Source/Settings.cpp
        Source/Settings.h
        Source/SettingsPage.cpp
        Source/SettingsPage.h
        Source/SidePanel.cpp
        Source/SidePanel.h
        Source/StepGridComponent.cpp
        Source/StepGridComponent.h
        Source/Timing.h
        Source/TimingAttention.h
        Source/TimingStrip.cpp
        Source/TimingStrip.h
        Source/TransportBar.cpp
        Source/TransportBar.h
        Source/TransportClock.h
        Source/UltraGateLookAndFeel.cpp
        Source/UltraGateLookAndFeel.h
        Source/UndoHistory.cpp
        Source/UndoHistory.h
        Source/UndoWording.cpp
        Source/UndoWording.h
)

target_include_directories(UltraGate PUBLIC Source)

target_compile_definitions(UltraGate
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        ULTRAGATE_REQUIRE_LICENSE=${ULTRAGATE_REQUIRE_LICENSE_VALUE}
)

if(MSVC)
    target_compile_options(UltraGate PUBLIC /utf-8)
endif()

target_link_libraries(UltraGate
    PRIVATE
        UltraGateData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# ----------------------------------------------------------------------------
# Optional: headless smoke test (processor + sequencer + FX, no GUI rendering)
# ----------------------------------------------------------------------------
if(ULTRAGATE_BUILD_TESTS)
    juce_add_console_app(UltraGateSmokeTest PRODUCT_NAME "UltraGateSmokeTest")

    target_sources(UltraGateSmokeTest PRIVATE
        Tests/SmokeTest.cpp
        Tests/TestSupport.cpp
        Tests/TestSupport.h
        Tests/Generators.cpp
        Tests/GoldenTests.cpp
        Tests/LicenseTests.cpp
        Tests/CoreTests.cpp
        Tests/PresetLibraryTests.cpp
        Tests/LayoutTests.cpp
        Tests/MeterTests.cpp
        Tests/DspTests.cpp
        Tests/RandomizerTests.cpp
        Tests/MacroTests.cpp
        Tests/HelpTests.cpp
        Tests/PanelTests.cpp
        Tests/BankGenerationTests.cpp
        Tests/TransportTests.cpp
        Tests/PatternTimingTests.cpp
        Tests/EditorTests.cpp
        Tests/MakeBanks.cpp
        Tests/MakeBanks.h)

    # `ctest -C Release` runs the whole suite (the other commands of the executable make pictures and banks and are run by hand)
    enable_testing()
    add_test(NAME UltraGateSmokeTest COMMAND UltraGateSmokeTest)

    target_compile_definitions(UltraGateSmokeTest
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_MODAL_LOOPS_PERMITTED=1   # the test pumps the message loop to let timers run
    )

    target_link_libraries(UltraGateSmokeTest
        PRIVATE
            UltraGate
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    # main() keeps a processor in nearly every test block, and a processor is large; give the test a stack to match.
    if(MSVC)
        target_link_options(UltraGateSmokeTest PRIVATE /STACK:16777216)
    endif()
endif()
