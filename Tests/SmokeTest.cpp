// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
// Headless smoke test for UltraGate: parameter model, gate timing, pattern switching, MIDI switching,
// state round-trip and signal sanity. Build with -DULTRAGATE_BUILD_TESTS=ON and run UltraGateSmokeTest.
#include "TestSupport.h"

using namespace ugtest;

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::cout << std::unitbuf;   // a crash must not lose what was printed before it

    if (const auto handled = runGeneratorCommand (argc, argv))
        return *handled;

    // Settings go to a temporary file as well, so the tests never touch the user's real settings.
    const auto settingsFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("ultragate_test_settings_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (settingsFile);

    // Presets also go to a throw-away folder instead of %APPDATA%\UltraGate\Presets.
    const auto presetFolder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("ultragate_test_presets_" + uniqueSuffix());
    ug::PresetLibrary::setFolderOverride (presetFolder);
    ug::PresetLibrary::setUseRecycleBin (false);   // deleting a bank must not fill the user's Recycle Bin with test folders

    // The tests work on ten presets of the ORIGINAL format (Tests/fixtures/Starter.ugbank, which also tests reading that format). They
    // take the place of the built-in bank: the plug-in's own single Init preset is checked on its own, in a library of its own.
    if (! installFixtureStarter())
    {
        std::cout << "FAIL  the fixture Tests/fixtures/Starter.ugbank could not be installed\n";
        return 1;
    }

    const auto pristineStarter = ug::PresetLibrary::scanBank ("Starter");   // the bank as the tests start with it, before any test changes it

    // The test uses a temporary key file (via the override hook), never the real AppData location.
    const auto keyFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("ultragate_test_" + uniqueSuffix() + ".key");
    ug::LicenseManager::setLicenseFileOverride (keyFile);

   #if ULTRAGATE_REQUIRE_LICENSE
    writeValidKey (keyFile);   // run the functional tests as a licensed user first
   #endif

    TestEnv env;
    env.settingsFile = settingsFile;
    env.presetFolder = presetFolder;
    env.keyFile = keyFile;
    env.pristineStarter = pristineStarter;

    runGoldenTests (env);
    runCoreTests (env);
    runPresetLibraryTests (env);
    runLayoutTests (env);
    runMeterTests (env);
    runDspTests (env);
    runRandomizerTests (env);
    runMacroTests (env);
    runHelpTests (env);
    runPanelTests (env);
    runBankGenerationTests (env);
    runTransportTests (env);
    runPatternTimingTests (env);
    runEditorTests (env);

   #if ULTRAGATE_REQUIRE_LICENSE
    runUnlicensedTests (keyFile);
   #endif

    keyFile.deleteFile();
    settingsFile.deleteFile();
    presetFolder.deleteRecursively();
    ug::LicenseManager::setLicenseFileOverride ({});

    std::cout << "license check compiled in: " << (ULTRAGATE_REQUIRE_LICENSE ? "ON" : "OFF") << "\n";
    std::cout << (failures == 0 ? "ALL TESTS PASSED\n" : "TESTS FAILED\n");
    return failures == 0 ? 0 : 1;
}
