// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
// What every test file shares: the CHECK macro, a fake playhead, helpers for parameters and components, and the environment the tests run in.
#pragma once

#include <optional>
#include <bitset>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>

#include <juce_audio_processors/juce_audio_processors.h>

#include "LicenseManager.h"
#include "MakeBanks.h"
#include "MacroStrip.h"
#include "MorphPage.h"
#include "ModuleSummary.h"
#include "ModuleTree.h"
#include "Mutator.h"
#include "LevelMeter.h"
#include "BankNamePage.h"
#include "BankInfoPage.h"
#include "ChannelChain.h"
#include "DebugReport.h"
#include "GateSequencer.h"
#include "HelpContent.h"
#include "HelpImages.h"
#include "HelpViewer.h"
#include "MainLayout.h"
#include "MeterAnalyser.h"
#include "MetersPage.h"
#include "ParamControls.h"
#include "ParameterSpec.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "PresetLibrary.h"
#include "PresetsPage.h"
#include "RandomizerPage.h"
#include "GenerateBank.h"
#include "GenerateBankPage.h"
#include "SavePresetPage.h"
#include "Settings.h"
#include "SettingsPage.h"
#include "SidePanel.h"
#include "StepGridComponent.h"
#include "TimingAttention.h"
#include "TimingStrip.h"
#include "TransportBar.h"

namespace ugtest
{
inline int failures = 0;
inline bool quietChecks = false;   // while `eventually` is still waiting for a state to show, a failed CHECK is not reported

#define CHECK(cond)                                                                                    \
    do {                                                                                               \
        if (! (cond)) { ++ugtest::failures; if (! ugtest::quietChecks) std::cout << "FAIL  " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; } \
    } while (false)

struct FakePlayHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        if (! available)
            return {};

        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setIsPlaying (true);

        if (numerator > 0)
            info.setTimeSignature (juce::AudioPlayHead::TimeSignature { numerator, denominator });

        if (sendBarStart)
            info.setPpqPositionOfLastBarStart (barStart);

        return info;
    }

    double ppq = 0.0, bpm = 120.0;
    bool available = true;
    int numerator = 0, denominator = 4;   // numerator 0: the host sends no time signature
    bool sendBarStart = false;
    double barStart = 0.0;
};

inline void setParam (UltraGateAudioProcessor& p, int index, float value)
{
    p.apvts.getParameter (ug::paramId (index))->setValueNotifyingHost (value);
}

inline float getParam (UltraGateAudioProcessor& p, int index)
{
    return p.apvts.getParameter (ug::paramId (index))->getValue();
}

inline void allFxOff (UltraGateAudioProcessor& p)
{
    for (int c = 0; c < 2; ++c)
        for (int fx = 0; fx < 4; ++fx)
            setParam (p, ug::idx::fxOn (c, fx), 0.0f);
}

inline void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

/** One refresh of the editor (it runs every 100 ms) has happened. */
inline void settle() { pump (130); }

/** An editor of the design size for `processor`, once it has had its first refresh. */
inline std::unique_ptr<juce::AudioProcessorEditor> openEditor (UltraGateAudioProcessor& processor)
{
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (UltraGateAudioProcessorEditor::kDesignWidth, UltraGateAudioProcessorEditor::kDesignHeight);
    settle();
    return editor;
}
/** Runs `checks` (CHECKs and nothing else: it is run more than once) until they all hold, letting the message loop and the timers run in between, for at most
    `timeoutMs`. What shows on the screen follows the processor a timer tick or an async call later, so this waits for exactly that and no longer. Only the last
    run is reported: if the state never shows, the CHECKs that fail are the ones that print. */
template <class Checks>
void eventually (Checks&& checks, int timeoutMs = 3000)
{
    const auto deadline = juce::Time::getMillisecondCounter() + static_cast<juce::uint32> (timeoutMs);
    const int before = failures;

    quietChecks = true;

    while (true)
    {
        checks();

        if (failures == before || juce::Time::getMillisecondCounter() >= deadline)
            break;

        failures = before;
        pump (10);
    }

    quietChecks = false;

    if (failures != before)
    {
        failures = before;
        checks();   // it did not come true in time: report what fails
    }
}

inline constexpr double kSampleRate = 48000.0;
inline constexpr int kBlock = 512;

/** Makes a temporary file or folder name unique (two runs in the same millisecond must not share one). */
inline juce::String uniqueSuffix() { return juce::Uuid().toString().substring (0, 12); }

/** Process `beats` quarter notes starting at `startPpq` at 120 BPM; returns the peak per step (by block end step). */
struct RunResult
{
    float peakPerStep[17] {};
    bool visited[17] {};
    float maxAbs = 0.0f;
    bool allFinite = true;
};

RunResult run (UltraGateAudioProcessor& proc, FakePlayHead& playHead, double startPpq, double beats,
               juce::MidiBuffer* firstBlockMidi = nullptr);

/** The button with this accessible title anywhere below a component. */
ug::StateButton* findButton (juce::Component& root, const juce::String& title);

/** Any button (a slot's circle or lock as well as a StateButton) with this title. */
juce::Button* findAnyButton (juce::Component& root, const juce::String& title);

/** Puts the ten presets of Tests/fixtures/Starter.ugbank (the original preset format) into the preset library as the bank "Starter". */
bool installFixtureStarter();

#if ULTRAGATE_REQUIRE_LICENSE
void writeValidKey (const juce::File& keyFile);
// Unlicensed build behaviour: no valid key => exact dry passthrough and idle step indicator.
void runUnlicensedTests (const juce::File& keyFile);
#endif

template <class T>
T* findComponent (juce::Component& root)
{
    for (auto* child : root.getChildren())
    {
        if (auto* wanted = dynamic_cast<T*> (child))
            return wanted;

        if (auto* found = findComponent<T> (*child))
            return found;
    }

    return nullptr;
}

/** The temporary files and the library the tests run in (never the user's real ones). */
struct TestEnv
{
    juce::File settingsFile, presetFolder, keyFile;
    decltype (ug::PresetLibrary::scanBank (juce::String())) pristineStarter;   // the bank as the tests start with it, before any test changes it
};

// Each file of Tests/ runs its tests in the order they had when they were one function.
void runGoldenTests (const TestEnv& env);
void runCoreTests (const TestEnv& env);
void runPresetLibraryTests (const TestEnv& env);
void runLayoutTests (const TestEnv& env);
void runMeterTests (const TestEnv& env);
void runDspTests (const TestEnv& env);
void runRandomizerTests (const TestEnv& env);
void runMacroTests (const TestEnv& env);
void runHelpTests (const TestEnv& env);
void runPanelTests (const TestEnv& env);
void runBankGenerationTests (const TestEnv& env);
void runTransportTests (const TestEnv& env);
void runPatternTimingTests (const TestEnv& env);
void runEditorTests (const TestEnv& env);

/** The commands that make pictures and reports instead of testing (--snapshot, --help-images, ...); empty when argv holds none. */
std::optional<int> runGeneratorCommand (int argc, char** argv);
} // namespace ugtest
