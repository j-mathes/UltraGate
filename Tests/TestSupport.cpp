// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
#if ULTRAGATE_REQUIRE_LICENSE
// Placeholder key scheme: find a checksum group that validates (no key-generator API is exposed).
juce::String findValidKey()
{
    for (int c = 0; c < 0x10000; ++c)
    {
        const auto key = "UG-1A2B-3C4D-" + juce::String::toHexString (c).paddedLeft ('0', 4).toUpperCase();
        if (ug::LicenseManager::isKeyValid (key))
            return key;
    }
    return {};
}

void writeValidKey (const juce::File& keyFile)
{
    keyFile.getParentDirectory().createDirectory();
    keyFile.replaceWithText (findValidKey() + "\n");
}
#endif

RunResult run (UltraGateAudioProcessor& proc, FakePlayHead& playHead, double startPpq, double beats,
               juce::MidiBuffer* firstBlockMidi)
{
    RunResult r;
    juce::AudioBuffer<float> buffer (2, kBlock);
    juce::MidiBuffer midi;
    playHead.ppq = startPpq;
    const double ppqPerBlock = kBlock / kSampleRate * 2.0;   // 120 BPM = 2 beats / s
    const int blocks = static_cast<int> (beats / ppqPerBlock);
    double phase = 0.0;

    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < kBlock; ++i)
        {
            const float s = 0.5f * static_cast<float> (std::sin (phase));
            phase += 2.0 * 3.14159265358979 * 440.0 / kSampleRate;
            buffer.setSample (0, i, s);
            buffer.setSample (1, i, s);
        }

        midi.clear();
        if (b == 0 && firstBlockMidi != nullptr)
            midi = *firstBlockMidi;

        proc.processBlock (buffer, midi);

        float peak = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < kBlock; ++i)
            {
                const float v = buffer.getSample (ch, i);
                if (! std::isfinite (v)) r.allFinite = false;
                peak = std::max (peak, std::abs (v));
            }

        r.maxAbs = std::max (r.maxAbs, peak);
        const int step = proc.currentStep.load();
        if (step >= 1 && step <= 16)
        {
            r.peakPerStep[step] = std::max (r.peakPerStep[step], peak);
            r.visited[step] = true;
        }

        playHead.ppq += ppqPerBlock;
    }
    return r;
}

/** Puts the ten presets of Tests/fixtures/Starter.ugbank (the original preset format) into the preset library as the bank "Starter",
    and marks the built-in bank as installed so that the plug-in does not add its own Init to it. */
bool installFixtureStarter()
{
    ug::Settings::setSeededBankRevision ("Starter", 99);

    ug::PresetLibrary::Bundle fixture;
    const auto file = juce::File (__FILE__).getParentDirectory().getChildFile ("fixtures").getChildFile ("Starter.ugbank");
    return ug::PresetLibrary::parseBundle (file.loadFileAsString(), fixture) && ug::PresetLibrary::installBundle (fixture, "Starter", false) == 10;
}


// Finds the button with the given accessible title anywhere below a component.
ug::StateButton* findButton (juce::Component& root, const juce::String& title)
{
    for (auto* child : root.getChildren())
    {
        if (auto* button = dynamic_cast<ug::StateButton*> (child))
            if (button->getTitle() == title)
                return button;

        if (auto* found = findButton (*child, title))
            return found;
    }

    return nullptr;
}

/** Any button (a slot's circle or lock as well as a StateButton) with this title. */
juce::Button* findAnyButton (juce::Component& root, const juce::String& title)
{
    for (auto* child : root.getChildren())
    {
        if (auto* button = dynamic_cast<juce::Button*> (child))
            if (button->getTitle() == title)
                return button;

        if (auto* found = findAnyButton (*child, title))
            return found;
    }

    return nullptr;
}
} // namespace ugtest
