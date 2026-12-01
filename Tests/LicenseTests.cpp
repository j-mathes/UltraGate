// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

#if ULTRAGATE_REQUIRE_LICENSE
namespace ugtest
{
// Unlicensed build behaviour: no valid key => exact dry passthrough and idle step indicator.
void runUnlicensedTests (const juce::File& keyFile)
{
    keyFile.deleteFile();
    CHECK (! ug::LicenseManager::isActivated());

    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);
    CHECK (! proc.isActivated());

    juce::AudioBuffer<float> original (2, kBlock), processed (2, kBlock);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < kBlock; ++i)
            original.setSample (ch, i, 0.4f * static_cast<float> (std::sin (0.05 * i + ch)));
    processed.makeCopyOf (original);

    juce::MidiBuffer midi;
    proc.processBlock (processed, midi);

    bool identical = true;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < kBlock; ++i)
            identical = identical && processed.getSample (ch, i) == original.getSample (ch, i);

    CHECK (identical);
    CHECK (proc.currentStep.load() == 0);
    std::cout << "unlicensed passthrough identical: " << (identical ? "yes" : "NO") << "\n";
}
} // namespace ugtest
#endif
