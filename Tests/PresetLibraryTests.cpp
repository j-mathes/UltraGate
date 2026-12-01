// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- preset library: banks, the JSON format, older XML presets, bundles ------------------------------------------------------
void testPresetLibraryFormats (const TestEnv&)
{
    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();

    const auto namesIn = [] (const juce::String& bank)
    {
        juce::StringArray names;
        if (const auto info = Lib::scanBank (bank))
            for (const auto& preset : info->presets)
                names.add (preset.ref.name);
        return names;
    };

    CHECK (Lib::sanitiseName ("  My:Bass/1? ") == "MyBass1");
    CHECK (Lib::sanitiseName ("CON").isEmpty() && Lib::sanitiseName ("  ").isEmpty() && Lib::sanitiseName ("?*").isEmpty());
    CHECK (Lib::sanitiseName (juce::String::repeatedString ("x", 80)).length() == Lib::kMaxNameLength);
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }));      // only the built-in bank so far

    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);
    values[ug::idx::gateGain] = 0.33f;

    // banks are folders; presets outside any folder belong to Uncategorized; names are made safe
    CHECK (Lib::save ({ "Drums", "Alpha" }, values) && Lib::save ({ "Drums", "beta" }, values) && Lib::save ({ "Bass", "Gamma" }, values));
    CHECK (Lib::save ({ "", "Loose" }, values));
    CHECK (! Lib::save ({ "Drums", "???" }, values) && ! Lib::save ({ "Drums", "" }, values));
    CHECK (Lib::listBanks() == juce::StringArray ({ "Bass", "Drums", "Starter", "Uncategorized" }));   // sorted, catch-all last
    CHECK (root.getChildFile ("Loose.ugpreset").existsAsFile());
    CHECK (Lib::exists ({ "Uncategorized", "Loose" }) && Lib::exists ({ "uncategorized", "loose" }));
    CHECK (! Lib::exists ({ "Bass", "Alpha" }));                         // a preset belongs to its bank
    CHECK (namesIn ("Drums") == juce::StringArray ({ "Alpha", "beta" }));

    // the file is JSON in the documented shape
    const auto json = juce::JSON::parse (root.getChildFile ("Drums").getChildFile ("Alpha.ugpreset").loadFileAsString());
    CHECK (json["format"] == "ultragate-preset" && static_cast<int> (json["version"]) == 2);
    CHECK (json["name"] == "Alpha" && json["id"].toString().isNotEmpty() && json["params"].getDynamicObject() != nullptr);
    int written = 0;
    for (int i = 0; i < ug::kNumParams; ++i)
        written += ug::isLegacyPatternParameter (i) || ug::isMacroParameter (i) || ug::isPuckParameter (i) || ug::isAnimatorParameter (i) ? 0 : 1;   // (a macro, the puck or the animator at 0 is not written)
    CHECK (json["params"].getDynamicObject()->getProperties().size() == written && ! json["params"].getDynamicObject()->hasProperty ("p001"));   // the original's pattern parameters are not written
    CHECK (std::abs (static_cast<double> (json["params"]["p045"]) - 0.33) < 1.0e-6);

    // loading, and updating a preset keeps its id
    ug::PresetInfo info;
    CHECK (Lib::load ({ "Drums", "Alpha" }, info));
    CHECK (info.ref == (ug::PresetRef { "Drums", "Alpha" }) && info.meta.id.isNotEmpty() && info.meta.createdAt.isNotEmpty());
    CHECK (std::abs (info.values[ug::idx::gateGain] - 0.33f) < 1.0e-5f && std::abs (info.values[60] - ug::defaultValue (60)) < 1.0e-5f);
    const auto id = info.meta.id;
    values[ug::idx::gateGain] = 0.44f;
    CHECK (Lib::save ({ "Drums", "Alpha" }, values));
    CHECK (Lib::load ({ "Drums", "Alpha" }, info) && info.meta.id == id && std::abs (info.values[ug::idx::gateGain] - 0.44f) < 1.0e-5f);
    CHECK (! Lib::load ({ "Drums", "Missing" }, info));

    // play order: numbers sort naturally, and bank.json can list presets first
    for (const char* name : { "Take 10", "take 2", "Take 1" })
        CHECK (Lib::save ({ "Order", name }, values));
    CHECK (namesIn ("Order") == juce::StringArray ({ "Take 1", "take 2", "Take 10" }));
    root.getChildFile ("Order").getChildFile ("bank.json")
        .replaceWithText ("{ \"format\": \"ultragate-bank-info\", \"version\": 1, \"order\": [\"Take 10\", \"TAKE 1\"] }");
    CHECK (namesIn ("Order") == juce::StringArray ({ "Take 10", "Take 1", "take 2" }));   // listed ones first, matched without case

    // renaming keeps a preset in its bank and its place in the order
    CHECK (Lib::rename ({ "Order", "Take 1" }, "First take") && namesIn ("Order") == juce::StringArray ({ "Take 10", "First take", "take 2" }));
    CHECK (! Lib::rename ({ "Drums", "Alpha" }, "beta"));                // name already taken
    CHECK (! Lib::rename ({ "Drums", "Nothing" }, "Whatever"));
    CHECK (Lib::rename ({ "Bass", "Gamma" }, "gamma") && Lib::exists ({ "Bass", "gamma" }));    // only the case changes
    CHECK (Lib::rename ({ "Drums", "beta" }, "Delta") && Lib::exists ({ "Drums", "Delta" }) && ! Lib::exists ({ "Drums", "beta" }));
    CHECK (Lib::remove ({ "Drums", "Delta" }) && ! Lib::exists ({ "Drums", "Delta" }) && ! Lib::remove ({ "Drums", "Delta" }));

    // XML presets written by 0.10 to 0.12 still load; values out of range or missing are fixed up
    const auto odd = root.getChildFile ("Odd.ugpreset");
    const auto oddRef = ug::PresetRef { "Uncategorized", "Odd" };
    odd.replaceWithText ("<UltraGatePreset version=\"1\"><Param id=\"p045\" value=\"7\"/><Param id=\"p001\" value=\"0.7\"/>"
                         "<Param id=\"nonsense\" value=\"1\"/></UltraGatePreset>");
    CHECK (Lib::load (oddRef, info) && info.values[45] == 1.0f && info.values[ug::idx::patternStep (1, 1)] == 1.0f && info.values[1] == 0.0f
           && std::abs (info.values[60] - ug::defaultValue (60)) < 1.0e-5f);

    // JSON with odd content: bad values are ignored, switches snap to on or off, what is not a preset is skipped
    const auto write = [&odd] (const juce::String& text) { odd.replaceWithText (text); };
    write ("{ \"format\": \"ultragate-preset\", \"version\": 1, \"params\": { \"p045\": 7, \"p001\": 0.2, \"p002\": \"x\", \"p999\": 1, \"q\": 1 } }");
    CHECK (Lib::load (oddRef, info) && info.values[45] == 1.0f && info.values[ug::idx::patternStep (1, 1)] == 0.0f
           && info.values[ug::idx::patternStep (1, 2)] == 1.0f);       // p001 = 0.2 is off; p002 is not a number, so it has the original's default (on)
    CHECK (info.meta.id.isEmpty() && Lib::scanBank ("Uncategorized")->presets.size() == 2);      // Loose and Odd
    write ("{ \"format\": \"ultragate-preset\", \"version\": 3, \"params\": {} }");              // from a newer UltraGate
    CHECK (! Lib::load (oddRef, info));
    write ("{ \"format\": \"something-else\", \"version\": 1, \"params\": {} }");
    CHECK (! Lib::load (oddRef, info));
    write ("{ \"format\": \"ultragate-preset\", \"version\": 1 }");                              // no params at all
    CHECK (! Lib::load (oddRef, info));
    write ("{ broken");
    CHECK (! Lib::load (oddRef, info));
    write ("this is not a preset");
    CHECK (! Lib::load (oddRef, info) && Lib::scanBank ("Uncategorized")->presets.size() == 1);
    odd.deleteFile();

    // a preset is found by its id after it was renamed or moved
    const auto movedFrom = root.getChildFile ("Drums").getChildFile ("Alpha.ugpreset");
    const auto movedTo = root.getChildFile ("Bass").getChildFile ("Moved.ugpreset");
    CHECK (movedFrom.moveFileTo (movedTo));
    const auto found = Lib::findById (id);
    CHECK (found.has_value() && *found == (ug::PresetRef { "Bass", "Moved" }));
    CHECK (! Lib::findById ("no-such-id").has_value() && ! Lib::findById ({}).has_value());
    CHECK (movedTo.moveFileTo (movedFrom));

    // a name longer than the plugin accepts (made in Explorer) still loads, renames and deletes
    const auto longName = juce::String::repeatedString ("L", 60);
    CHECK (movedFrom.copyFileTo (root.getChildFile ("Drums").getChildFile (longName + ".ugpreset")));
    CHECK (namesIn ("Drums").contains (longName) && Lib::load ({ "Drums", longName }, info));
    CHECK (Lib::rename ({ "Drums", longName }, "Shortened") && Lib::exists ({ "Drums", "Shortened" }) && ! Lib::exists ({ "Drums", longName }));
    CHECK (Lib::remove ({ "Drums", "Shortened" }) && ! Lib::exists ({ "Drums", "Shortened" }));
    CHECK (! Lib::exists ({ "Drums", ".." }) && ! Lib::exists ({ "..", "Alpha" }) && ! Lib::exists ({ "Drums", "a/b" }));

    // bundles (.ugbank): parse, install into a bank, keep what is already there
    const juce::String bundleText =
        "{ \"format\": \"ultragate-bank\", \"version\": 1, "
        "\"bankMetadata\": { \"name\": \"Imported\", \"author\": \"Someone\", \"revision\": 3 }, "
        "\"presets\": [ { \"id\": \"id-two\", \"name\": \"Two\", \"params\": { \"p045\": 0.5 } }, "
        "{ \"name\": \"One\", \"metadata\": { \"tags\": [\"a\", \"b\"], \"category\": \"Test\" }, \"params\": { \"p045\": 0.25 } }, "
        "{ \"name\": \"\", \"params\": {} } ] }";
    Lib::Bundle bundle;
    CHECK (Lib::parseBundle (bundleText, bundle) && bundle.name == "Imported" && bundle.author == "Someone" && bundle.revision == 3);
    CHECK (bundle.presets.size() == 2);                                  // the unnamed one is dropped
    CHECK (! Lib::parseBundle ("{ \"format\": \"ultragate-preset\", \"version\": 1 }", bundle) && ! Lib::parseBundle ("not json", bundle));

    CHECK (Lib::installBundle (bundle) == 2 && namesIn ("Imported") == juce::StringArray ({ "Two", "One" }));   // the bundle's order
    CHECK (Lib::load ({ "Imported", "Two" }, info) && info.meta.id == "id-two" && std::abs (info.values[45] - 0.5f) < 1.0e-5f);
    CHECK (Lib::load ({ "Imported", "One" }, info) && info.meta.id.isNotEmpty() && info.meta.category == "Test"
           && info.meta.tags == juce::StringArray ({ "a", "b" }));
    values[ug::idx::gateGain] = 0.9f;
    CHECK (Lib::save ({ "Imported", "One" }, values));
    CHECK (Lib::installBundle (bundle) == 0);                            // nothing is overwritten ...
    CHECK (Lib::load ({ "Imported", "One" }, info) && std::abs (info.values[45] - 0.9f) < 1.0e-5f);
    CHECK (Lib::installBundle (bundle, {}, true) == 2);                  // ... unless asked to
    CHECK (Lib::load ({ "Imported", "One" }, info) && std::abs (info.values[45] - 0.25f) < 1.0e-5f);

    // built-in banks: installed once; a deleted preset stays deleted until a newer revision, which adds what is missing.
    // (The tests' own Starter bank is the old one with ten presets; the plug-in's built-in bank adds a single Init to it.)
    const auto starterFolder = root.getChildFile ("Starter");
    const auto initFile = starterFolder.getChildFile ("Init.ugpreset");
    CHECK (ug::Settings::seededBankRevision ("Starter") == 99 && Lib::installEmbeddedBanks() == 0 && ! initFile.existsAsFile());
    ug::Settings::setSeededBankRevision ("Starter", 1);                  // as an installation of the old Starter bank has it
    CHECK (Lib::save ({ "Starter", "Tight Chop" }, values));             // an edited old preset
    const auto edited = starterFolder.getChildFile ("Tight Chop.ugpreset").loadFileAsString();
    CHECK (Lib::installEmbeddedBanks() == 1 && initFile.existsAsFile() && ug::Settings::seededBankRevision ("Starter") == 2);
    CHECK (starterFolder.getChildFile ("Tight Chop.ugpreset").loadFileAsString() == edited);   // existing presets are left alone

    // the built-in Init preset is in the new format and is the default settings
    CHECK (Lib::load ({ "Starter", "Init" }, info) && ! info.legacy && info.meta.category == "Gates" && info.meta.id.isNotEmpty());
    bool allDefault = true;
    for (int i = 0; i < ug::kNumParams; ++i)
        allDefault = allDefault && std::abs (info.values[static_cast<size_t> (i)] - ug::defaultValue (i)) < 1.0e-6f;
    CHECK (allDefault);

    CHECK (initFile.deleteFile() && Lib::installEmbeddedBanks() == 0 && ! initFile.existsAsFile());   // deleted: it stays deleted ...
    CHECK (Lib::restoreEmbeddedBanks (false) == 1 && initFile.existsAsFile());                           // ... until restored
    CHECK (initFile.deleteFile());
    ug::Settings::setSeededBankRevision ("Starter", 99);

    // leave only the built-in bank for the tests that follow
    for (const auto& folder : root.findChildFiles (juce::File::findDirectories, false))
        if (folder.getFileName() != "Starter")
            folder.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }));
}

// ---- processor: saving, loading, banks as programs, the modified marker, undo and session state ---------------------------
void testProcessorPresetsAndPrograms (const TestEnv&)
{
    using Lib = ug::PresetLibrary;

    UltraGateAudioProcessor proc;
    setParam (proc, ug::idx::gateGain, 0.3f);
    CHECK (! proc.savePreset ({ "Mine", "" }));
    CHECK (proc.savePreset ({ "Mine", "My Preset" }));
    CHECK (proc.getActivePreset() == (ug::PresetRef { "Mine", "My Preset" }) && proc.getActivePresetName() == "My Preset");
    CHECK (! proc.isProgramModified());
    CHECK (proc.getProgramBank() == "Mine" && proc.getProgramName (0) == "My Preset" && proc.getProgramName (1) == "(empty)");   // its bank is the programs

    setParam (proc, ug::idx::gateGain, 0.9f);
    CHECK (proc.isProgramModified());
    CHECK (proc.loadPreset ({ "Mine", "My Preset" }) && std::abs (getParam (proc, ug::idx::gateGain) - 0.3f) < 1.0e-5f);
    CHECK (! proc.isProgramModified());
    CHECK (proc.undoHistory.getUndoNames()[0] == "Load preset My Preset");
    CHECK (proc.undoHistory.undo() && std::abs (getParam (proc, ug::idx::gateGain) - 0.9f) < 1.0e-5f);
    CHECK (proc.getActivePreset().name == "My Preset");                  // the preset came back with the values
    CHECK (proc.undoHistory.redo() && ! proc.isProgramModified());

    // loading a preset from another bank makes that bank the programs; undo goes back to the first
    CHECK (proc.loadPreset ({ "Starter", "Echo Gate" }));
    CHECK (proc.getProgramBank() == "Starter" && proc.getProgramName (9) == "Random 02" && proc.getProgramName (10) == "(empty)");
    CHECK (proc.getCurrentProgram() == 3);                                   // the 4th in its bank
    CHECK (proc.undoHistory.undo() && proc.getActivePreset() == (ug::PresetRef { "Mine", "My Preset" }) && proc.getProgramBank() == "Mine");
    CHECK (proc.undoHistory.redo() && proc.getProgramBank() == "Starter" && proc.getActivePresetName() == "Echo Gate");

    // stepping moves through the program bank and wraps
    CHECK (proc.stepProgram (1) && proc.getActivePresetName() == "Filter Sweep");
    CHECK (proc.stepProgram (-2) && proc.getActivePresetName() == "Swing Stutter");
    proc.setCurrentProgram (9);
    CHECK (proc.stepProgram (1) && proc.getActivePresetName() == "Tight Chop");
    CHECK (proc.stepProgram (-1) && proc.getActivePresetName() == "Random 02");

    // stepping reads the preset's file again, so an edit made outside the plugin is picked up
    ug::PresetValues edited {};
    for (int i = 0; i < ug::kNumParams; ++i)
        edited[static_cast<size_t> (i)] = ug::defaultValue (i);
    edited[ug::idx::gateGain] = 0.123f;
    proc.setCurrentProgram (0);
    CHECK (Lib::save ({ "Starter", "Smooth Pulse" }, edited));       // behind the plugin's back
    CHECK (proc.stepProgram (1) && proc.getActivePresetName() == "Smooth Pulse");
    CHECK (std::abs (getParam (proc, ug::idx::gateGain) - 0.123f) < 1.0e-4f && ! proc.isProgramModified());

    // a preset whose file is gone: stepping reports it and the bank is read again
    CHECK (Lib::save ({ "Tmp", "One" }, edited) && Lib::save ({ "Tmp", "Two" }, edited));
    UltraGateAudioProcessor temp;
    CHECK (temp.loadPreset ({ "Tmp", "One" }) && temp.getProgramName (1) == "Two");
    CHECK (Lib::remove ({ "Tmp", "Two" }));
    CHECK (! temp.stepProgram (1) && temp.getProgramName (1) == "(empty)" && temp.getActivePresetName() == "One");
    CHECK (temp.stepProgram (1) && temp.getActivePresetName() == "One");   // the only one left

    // a session remembers the preset and its bank, and is not modified
    CHECK (proc.loadPreset ({ "Mine", "My Preset" }));
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    UltraGateAudioProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (restored.getActivePreset() == (ug::PresetRef { "Mine", "My Preset" }) && ! restored.isProgramModified());
    CHECK (restored.getProgramBank() == "Mine");

    // renamed since the session was saved: found again by its id
    CHECK (Lib::rename ({ "Mine", "My Preset" }, "Renamed"));
    UltraGateAudioProcessor renamed;
    renamed.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (renamed.getActivePreset() == (ug::PresetRef { "Mine", "Renamed" }) && ! renamed.isProgramModified());
    CHECK (Lib::rename ({ "Mine", "Renamed" }, "My Preset"));

    // renaming and deleting through the processor keep the loaded preset in step
    CHECK (proc.renamePreset ({ "Mine", "My Preset" }, "Renamed") && proc.getActivePreset().name == "Renamed");
    CHECK (proc.getProgramName (0) == "Renamed");
    CHECK (proc.deletePreset ({ "Mine", "Renamed" }) && ! proc.getActivePreset().isValid() && proc.getActivePresetName() == "Init");
    CHECK (proc.isProgramModified());                                    // the settings no longer belong to a preset: compared with Init
    CHECK (! proc.loadPreset ({ "Mine", "Renamed" }));
    UltraGateAudioProcessor orphan;                                      // the session names a preset that is gone
    orphan.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (! orphan.getActivePreset().isValid());

    // a session saved by 0.10 to 0.12 names a user preset, which then lived outside any bank
    CHECK (Lib::save ({ "", "Legacy One" }, ug::PresetValues {}));
    juce::MemoryBlock plain, legacy;
    UltraGateAudioProcessor source;
    source.getStateInformation (plain);
    auto xml = juce::AudioProcessor::getXmlFromBinary (plain.getData(), static_cast<int> (plain.getSize()));
    CHECK (xml != nullptr);
    xml->setAttribute ("userPreset", "Legacy One");
    juce::AudioProcessor::copyXmlToBinary (*xml, legacy);
    UltraGateAudioProcessor older;
    older.setStateInformation (legacy.getData(), static_cast<int> (legacy.getSize()));
    CHECK (older.getActivePreset() == (ug::PresetRef { "Uncategorized", "Legacy One" }));

    for (const auto& folder : Lib::getFolder().findChildFiles (juce::File::findDirectories, false))
        if (folder.getFileName() != "Starter")
            folder.deleteRecursively();
    for (const auto& file : Lib::getFolder().findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
}

// ---- saving, Init and preset information (phase B) -----------------------------------------------------------------------
void testSavingInitAndPresetInfo (const TestEnv&)
{
    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();

    // tags and the length of every field
    CHECK (Lib::parseTags (" a, b ,,A,c\nd ") == juce::StringArray ({ "a", "b", "c d" }));   // trimmed, no empty or repeated ones
    CHECK (Lib::parseTags ({}).isEmpty());
    CHECK (Lib::parseTags (juce::String::repeatedString ("x,", 30)).size() == 1);               // repeated
    CHECK (Lib::parseTags ("1,2,3,4,5,6,7,8,9,10,11,12,13,14").size() == 12);                    // at most twelve
    CHECK (Lib::parseTags (juce::String::repeatedString ("y", 40))[0].length() == 24);
    ug::PresetMeta wild;
    wild.author = juce::String::repeatedString ("a", 100);
    wild.description = juce::String::repeatedString ("d", 900);
    wild.category = " Gates\n";
    wild.tags = juce::StringArray ({ "one, two", "Two", " three " });
    const auto tidy = Lib::cleanInfo (wild);
    CHECK (tidy.author.length() == 64 && tidy.description.length() == 500 && tidy.category == "Gates");
    CHECK (tidy.tags == juce::StringArray ({ "one", "two", "three" }));
    CHECK (Lib::categories().contains ("Gates") && Lib::categories().contains ("Other"));

    // saving with information replaces it; saving without keeps it; the id and creation time never change
    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);

    ug::PresetMeta info;
    info.author = "Ann";
    info.category = "Bass";
    info.tags = juce::StringArray ({ "Dark", "Sparse" });
    info.description = "A test.";
    CHECK (Lib::save ({ "Info", "First" }, values, &info));

    ug::PresetInfo stored;
    CHECK (Lib::load ({ "Info", "First" }, stored) && stored.meta.author == "Ann" && stored.meta.category == "Bass"
           && stored.meta.tags == info.tags && stored.meta.description == "A test.");
    const auto firstId = stored.meta.id, firstCreated = stored.meta.createdAt;

    values[ug::idx::gateGain] = 0.61f;
    CHECK (Lib::save ({ "Info", "First" }, values));                                // no information given: it stays
    CHECK (Lib::load ({ "Info", "First" }, stored) && stored.meta.author == "Ann" && stored.meta.id == firstId
           && std::abs (stored.values[ug::idx::gateGain] - 0.61f) < 1.0e-5f);

    // updating the information keeps the values and the id, and turns an XML preset into JSON
    ug::PresetMeta changed;
    changed.author = "Bo";
    changed.tags = juce::StringArray ({ "Wide" });
    CHECK (Lib::updateInfo ({ "Info", "First" }, changed));
    CHECK (Lib::load ({ "Info", "First" }, stored) && stored.meta.author == "Bo" && stored.meta.category.isEmpty()
           && stored.meta.tags == changed.tags && stored.meta.id == firstId && stored.meta.createdAt == firstCreated
           && std::abs (stored.values[ug::idx::gateGain] - 0.61f) < 1.0e-5f);
    CHECK (! Lib::updateInfo ({ "Info", "Nothing" }, changed) && ! Lib::updateInfo ({ "Info", "../First" }, changed));

    const auto legacy = root.getChildFile ("Info").getChildFile ("Old.ugpreset");
    legacy.replaceWithText ("<UltraGatePreset version=\"1\"><Param id=\"p045\" value=\"0.4\"/></UltraGatePreset>");
    CHECK (Lib::updateInfo ({ "Info", "Old" }, info));
    CHECK (juce::String (legacy.loadFileAsString()).trimStart().startsWithChar ('{'));
    CHECK (Lib::load ({ "Info", "Old" }, stored) && stored.meta.id.isNotEmpty() && stored.meta.author == "Ann"
           && std::abs (stored.values[ug::idx::gateGain] - 0.4f) < 1.0e-5f);

    // the saved author name is remembered
    CHECK (ug::Settings::defaultAuthor().isEmpty());
    ug::Settings::setDefaultAuthor ("  Cy  ");
    CHECK (ug::Settings::defaultAuthor() == "Cy");

    // processor: SAVE updates the loaded preset, Init is one undo step, information can be changed
    UltraGateAudioProcessor proc;
    CHECK (! proc.saveActivePreset());                                              // nothing loaded: nothing to update
    CHECK (proc.loadPreset ({ "Info", "First" }) && ! proc.isProgramModified());
    setParam (proc, ug::idx::gateGain, 0.2f);
    CHECK (proc.isProgramModified() && proc.saveActivePreset() && ! proc.isProgramModified());
    CHECK (Lib::load ({ "Info", "First" }, stored) && std::abs (stored.values[ug::idx::gateGain] - 0.2f) < 1.0e-4f
           && stored.meta.author == "Bo" && stored.meta.id == firstId);              // the information stayed

    CHECK (proc.savePreset ({ "Info", "Second" }, &info) && proc.getActivePreset() == (ug::PresetRef { "Info", "Second" }));
    CHECK (Lib::load ({ "Info", "Second" }, stored) && stored.meta.author == "Ann" && stored.meta.category == "Bass");
    CHECK (proc.updatePresetInfo ({ "Info", "Second" }, changed) && Lib::load ({ "Info", "Second" }, stored) && stored.meta.author == "Bo");
    CHECK (! proc.updatePresetInfo ({ "Info", "Missing" }, changed));

    proc.undoHistory.clear();
    proc.initPreset();
    CHECK (! proc.getActivePreset().isValid() && proc.getActivePresetName() == "Init" && ! proc.isProgramModified());
    CHECK (std::abs (getParam (proc, ug::idx::gateGain) - ug::defaultValue (ug::idx::gateGain)) < 1.0e-5f);
    CHECK (proc.undoHistory.getUndoNames()[0] == "Load Init");
    CHECK (! proc.saveActivePreset());
    CHECK (proc.undoHistory.undo() && proc.getActivePreset() == (ug::PresetRef { "Info", "Second" }) && ! proc.isProgramModified());
    CHECK (proc.undoHistory.redo() && ! proc.getActivePreset().isValid());

    // the SAVE AS / INFO form
    {
        ug::PresetRef savedTo;
        ug::PresetMeta savedInfo;
        int saves = 0, done = 0, cancelled = 0, asked = 0;

        ug::SavePresetPage::Actions actions;
        actions.current = [&proc] { return proc.getActivePreset(); };
        actions.confirm = [&asked] (const juce::String&, std::function<void()>) { ++asked; };   // never confirmed here
        actions.save = [&] (const ug::PresetRef& ref, const ug::PresetMeta& meta)
        {
            ++saves;
            savedTo = ref;
            savedInfo = meta;
            return proc.savePreset (ref, &meta);
        };
        actions.done = [&] { ++done; };
        actions.cancel = [&] { ++cancelled; };

        ug::SavePresetPage::Request request;
        request.target = { "Info", "" };
        request.info.category = "Mystery";                          // not in the list: still selectable
        ug::SavePresetPage form (request, actions);
        form.setSize (496, 440);

        CHECK (! form.saveClicked() && saves == 0);                 // no name yet
        CHECK (form.getInfo().category == "Mystery");

        form.setName ("From Form");
        form.setBank ("Brand New");                                 // a bank that does not exist yet
        form.setCategory ("Drums");
        form.setAuthor (" Dee ");
        form.setTags ("x, y ,x");
        form.setDescription ("Notes\nover two lines");
        CHECK (form.getTarget() == (ug::PresetRef { "Brand New", "From Form" }));
        CHECK (form.saveClicked() && saves == 1 && done == 1);
        CHECK (savedTo == (ug::PresetRef { "Brand New", "From Form" }) && savedInfo.author == "Dee" && savedInfo.category == "Drums"
               && savedInfo.tags == juce::StringArray ({ "x", "y" }) && savedInfo.description == "Notes\nover two lines");
        CHECK (Lib::exists ({ "Brand New", "From Form" }) && proc.getActivePreset() == savedTo);
        CHECK (ug::Settings::defaultAuthor() == "Dee");

        form.setBank ("   ");                                       // an empty bank means Uncategorized
        CHECK (form.getTarget().bank == "Uncategorized");
        form.setName ("a/b:c");
        CHECK (form.getTarget().name == "abc");

        // saving over another preset asks first and writes nothing until it is confirmed; over the loaded one it does not ask
        form.setBank ("Info");
        form.setName ("First");
        CHECK (! form.saveClicked() && saves == 1 && asked == 1);
        form.setBank ("Brand New");
        form.setName ("From Form");
        CHECK (form.saveClicked() && saves == 2 && asked == 1);

        // INFO: the name and bank are fixed, and only the information is stored
        ug::SavePresetPage::Request edit;
        edit.mode = ug::SavePresetPage::Mode::editInfo;
        edit.target = { "Info", "First" };
        CHECK (Lib::load (edit.target, stored));
        edit.info = stored.meta;
        const auto before = stored.values;
        ug::SavePresetPage::Actions editActions;
        editActions.save = [&] (const ug::PresetRef& ref, const ug::PresetMeta& meta) { return Lib::updateInfo (ref, meta); };
        editActions.done = [&] { ++done; };
        ug::SavePresetPage infoForm (edit, editActions);
        infoForm.setSize (496, 440);
        infoForm.setName ("ignored");
        infoForm.setBank ("ignored");
        infoForm.setTags ("edited");
        CHECK (infoForm.getTarget() == edit.target && infoForm.getInfo().author == "Bo");
        CHECK (infoForm.saveClicked() && Lib::load (edit.target, stored) && stored.meta.tags == juce::StringArray ({ "edited" })
               && stored.values == before);
        CHECK (ug::Settings::defaultAuthor() == "Dee");              // editing information does not change the default
        CHECK (cancelled == 0);
    }

    // the toolbar: SAVE updates the loaded preset, or opens the SAVE AS form
    {
        UltraGateAudioProcessor host;
        host.prepareToPlay (kSampleRate, kBlock);
        auto editor = openEditor (host);

        auto* save = findButton (*editor, "SAVE");
        CHECK (save != nullptr);

        if (save != nullptr)
        {
            save->trigger();                                         // Init: nothing to update, so the form opens
            eventually ([&]
            {
                CHECK (findButton (*editor, "CANCEL") != nullptr);       // the form's button
            });

            if (auto* cancel = findButton (*editor, "CANCEL"))
                cancel->trigger();
            eventually ([&]
            {
                CHECK (findButton (*editor, "CANCEL") == nullptr);       // and closes again
            });

            CHECK (host.loadPreset ({ "Info", "First" }));
            setParam (host, ug::idx::gateGain, 0.77f);
            pump (200);
            save->trigger();
            CHECK (! host.isProgramModified());
            CHECK (Lib::load ({ "Info", "First" }, stored) && std::abs (stored.values[ug::idx::gateGain] - 0.77f) < 1.0e-4f);
        }
    }

    root.getChildFile ("Info").deleteRecursively();
    root.getChildFile ("Brand New").deleteRecursively();
    ug::Settings::setDefaultAuthor ({});
}

// ---- banks: create, rename, move and delete (phase C) ---------------------------------------------------------------------
void testBankOperations (const TestEnv&)
{
    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();
    const auto names = [] (const juce::String& bank)
    {
        juce::StringArray list;
        if (const auto info = Lib::scanBank (bank))
            for (const auto& preset : info->presets)
                list.add (preset.ref.name);
        return list;
    };

    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);

    // creating: a folder; names that are unusable or taken (in any case) are refused
    CHECK (Lib::createBank ("Alpha Bank") && root.getChildFile ("Alpha Bank").isDirectory());
    CHECK (! Lib::createBank ("Alpha Bank") && ! Lib::createBank ("ALPHA bank") && ! Lib::createBank ("Starter"));
    CHECK (! Lib::createBank ("Uncategorized") && ! Lib::createBank ("  ") && ! Lib::createBank ("CON") && ! Lib::createBank ({}));
    CHECK (Lib::listBanks().contains ("Alpha Bank") && names ("Alpha Bank").isEmpty());          // an empty bank is listed

    CHECK (Lib::save ({ "Alpha Bank", "One" }, values) && Lib::save ({ "Alpha Bank", "Two" }, values));
    root.getChildFile ("Alpha Bank").getChildFile ("bank.json")
        .replaceWithText ("{ \"format\": \"ultragate-bank-info\", \"version\": 1, \"bankMetadata\": { \"author\": \"Eve\" }, \"order\": [\"Two\", \"One\"] }");
    ug::PresetInfo before;
    CHECK (Lib::load ({ "Alpha Bank", "One" }, before));

    // renaming: the folder moves with its presets, notes and order; taken or reserved names are refused
    CHECK (Lib::renameBank ("Alpha Bank", "Beta Bank") && ! root.getChildFile ("Alpha Bank").exists());
    CHECK (names ("Beta Bank") == juce::StringArray ({ "Two", "One" }) && Lib::scanBank ("Beta Bank")->author == "Eve");
    ug::PresetInfo after;
    CHECK (Lib::load ({ "Beta Bank", "One" }, after) && after.meta.id == before.meta.id);
    CHECK (! Lib::renameBank ("Beta Bank", "Starter") && ! Lib::renameBank ("Beta Bank", "uncategorized")
           && ! Lib::renameBank ("Beta Bank", "  ") && ! Lib::renameBank ("Nope", "Whatever") && ! Lib::renameBank ("..", "Whatever"));
    CHECK (Lib::renameBank ("Beta Bank", "BETA BANK") && Lib::listBanks().contains ("BETA BANK"));   // only the case changes
    CHECK (Lib::renameBank ("BETA BANK", "Beta Bank") && names ("Beta Bank").size() == 2);

    // the home of loose presets is the presets folder itself: it cannot be renamed or deleted
    CHECK (Lib::save ({ "", "Loose" }, values));
    CHECK (! Lib::renameBank ("Uncategorized", "Elsewhere") && ! Lib::deleteBank ("Uncategorized") && ! Lib::deleteBank (".."));
    CHECK (root.getChildFile ("Loose.ugpreset").existsAsFile() && root.getChildFile ("Beta Bank").isDirectory());

    // moving: the file and id go along; the play order of both banks is kept up to date
    CHECK (Lib::save ({ "Beta Bank", "Mv" }, values));
    root.getChildFile ("Beta Bank").getChildFile ("bank.json")
        .replaceWithText ("{ \"format\": \"ultragate-bank-info\", \"version\": 1, \"order\": [\"Two\", \"One\", \"Mv\"] }");
    ug::PresetInfo mover;
    CHECK (Lib::load ({ "Beta Bank", "Mv" }, mover));
    const auto moved = Lib::movePreset ({ "Beta Bank", "Mv" }, "Starter");
    CHECK (moved.has_value() && *moved == (ug::PresetRef { "Starter", "Mv" }));
    CHECK (! Lib::exists ({ "Beta Bank", "Mv" }) && Lib::exists ({ "Starter", "Mv" }));
    CHECK (Lib::load ({ "Starter", "Mv" }, after) && after.meta.id == mover.meta.id);
    CHECK (names ("Starter").size() == 11 && names ("Starter")[10] == "Mv");                  // last, where the bank keeps an order
    CHECK (! root.getChildFile ("Beta Bank").getChildFile ("bank.json").loadFileAsString().contains ("Mv"));
    CHECK (names ("Beta Bank") == juce::StringArray ({ "Two", "One" }));

    CHECK (Lib::save ({ "Beta Bank", "Echo Gate" }, values));                                   // a name the target has already
    CHECK (! Lib::movePreset ({ "Beta Bank", "Echo Gate" }, "Starter").has_value() && Lib::exists ({ "Beta Bank", "Echo Gate" }));
    CHECK (! Lib::movePreset ({ "Beta Bank", "One" }, "Beta Bank").has_value());               // the same bank
    CHECK (! Lib::movePreset ({ "Beta Bank", "One" }, "Nowhere").has_value());                 // a bank that does not exist
    CHECK (! Lib::movePreset ({ "Beta Bank", "Missing" }, "Starter").has_value());
    CHECK (! Lib::movePreset ({ "Beta Bank", "One" }, "../x").has_value());
    const auto toLoose = Lib::movePreset ({ "Beta Bank", "Echo Gate" }, "Uncategorized");      // out of any folder
    CHECK (toLoose.has_value() && *toLoose == (ug::PresetRef { "Uncategorized", "Echo Gate" }) && root.getChildFile ("Echo Gate.ugpreset").existsAsFile());
    CHECK (Lib::remove ({ "Starter", "Mv" }) && Lib::remove (*toLoose) && Lib::remove ({ "Uncategorized", "Loose" }));

    // the processor keeps the loaded preset, the program bank and the session in step
    {
        UltraGateAudioProcessor proc;
        setParam (proc, ug::idx::gateGain, 0.35f);
        CHECK (proc.savePreset ({ "Beta Bank", "P1" }) && proc.savePreset ({ "Beta Bank", "P2" }));
        CHECK (proc.getProgramBank() == "Beta Bank" && proc.getActivePreset() == (ug::PresetRef { "Beta Bank", "P2" }));

        CHECK (proc.renameBank ("Beta Bank", "Gamma Bank"));
        CHECK (proc.getActivePreset() == (ug::PresetRef { "Gamma Bank", "P2" }) && proc.getProgramBank() == "Gamma Bank");
        CHECK (proc.getProgramName (0) == "Two" && ! proc.isProgramModified());                // the bank's order: Two, One, then P1, P2
        CHECK (! proc.renameBank ("Gamma Bank", "Starter") && proc.getProgramBank() == "Gamma Bank");

        CHECK (proc.movePreset ({ "Gamma Bank", "P2" }, "Starter") && proc.getActivePreset() == (ug::PresetRef { "Starter", "P2" }));
        CHECK (! proc.isProgramModified() && proc.getProgramBank() == "Gamma Bank");           // still loaded, same settings
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        CHECK (proc.movePreset ({ "Starter", "P2" }, "Gamma Bank"));
        UltraGateAudioProcessor restored;                                                     // the session names where it was: found by its id
        restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        CHECK (restored.getActivePreset() == (ug::PresetRef { "Gamma Bank", "P2" }) && ! restored.isProgramModified());
        CHECK (! proc.movePreset ({ "Gamma Bank", "P2" }, "Gamma Bank"));

        CHECK (proc.deleteBank ("Gamma Bank") && ! root.getChildFile ("Gamma Bank").exists());
        CHECK (! proc.getActivePreset().isValid() && proc.getProgramBank() == "Starter" && proc.getProgramName (0) == "Tight Chop");
        CHECK (! proc.deleteBank ("Gamma Bank"));
    }

    // the forms
    {
        std::vector<juce::String> tried;
        juce::String accepted;
        ug::BankNamePage::Actions actions;
        actions.apply = [&] (const juce::String& name) { tried.push_back (name); return name == "taken" ? juce::String ("Already there.") : juce::String(); };
        actions.done = [&] (const juce::String& name) { accepted = name; };
        ug::BankNamePage page ({}, false, actions);
        page.setSize (496, 200);

        CHECK (! page.okClicked() && tried.empty() && page.getMessage().isNotEmpty());          // no name yet
        page.setName ("taken");
        CHECK (! page.okClicked() && page.getMessage() == "Already there." && accepted.isEmpty());
        page.setName ("a/b");
        CHECK (page.okClicked() && accepted == "ab" && tried.back() == "ab" && page.getMessage().isEmpty());

        UltraGateAudioProcessor proc;
        ug::PresetsPage::Actions browse;
        browse.current = [&proc] { return proc.getActivePreset(); };
        browse.newBank = [] {};
        browse.renameBank = [] (const juce::String&) {};
        browse.deleteBank = [&proc] (const juce::String& bank) { return proc.deleteBank (bank); };
        browse.movePreset = [&proc] (const ug::PresetRef& ref, const juce::String& bank) { return proc.movePreset (ref, bank); };
        browse.initialBank = "Starter";
        ug::PresetsPage browser (browse);                                                      // opens on the bank it is given
        browser.setSize (520, 480);
        browser.refresh (true);
    }

    for (const auto& folder : root.findChildFiles (juce::File::findDirectories, false))
        if (folder.getFileName() != "Starter")
            folder.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }) && names ("Starter").size() == 10);
}

// ---- sharing: import, export and restoring the built-in presets (phase D) -----------------------------------------------
void testSharingImportExport (const TestEnv& env)
{
    const auto& presetFolder = env.presetFolder;
    const auto& pristineStarter = env.pristineStarter;

    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();
    const auto share = presetFolder.getSiblingFile (presetFolder.getFileName() + "_share");
    share.createDirectory();

    const auto names = [] (const juce::String& bank)
    {
        juce::StringArray list;
        if (const auto info = Lib::scanBank (bank))
            for (const auto& preset : info->presets)
                list.add (preset.ref.name);
        return list;
    };

    // exporting a bank: one file with the notes and the presets in play order
    const auto bankFile = share.getChildFile ("Starter.ugbank");
    CHECK (Lib::exportBank ("Starter", bankFile) && ! Lib::exportBank ("Nowhere", share.getChildFile ("none.ugbank")));
    Lib::Bundle exported;
    CHECK (Lib::parseBundle (bankFile.loadFileAsString(), exported) && exported.name == "Starter" && exported.author == "UltraGate");
    const auto starter = Lib::scanBank ("Starter");
    CHECK (starter.has_value() && exported.presets.size() == starter->presets.size() && exported.presets.size() == 10);
    bool same = true;
    for (size_t i = 0; i < exported.presets.size(); ++i)
        same = same && exported.presets[i].ref.name == starter->presets[i].ref.name
                    && exported.presets[i].values == starter->presets[i].values
                    && exported.presets[i].meta.id == starter->presets[i].meta.id
                    && exported.presets[i].meta.tags == starter->presets[i].meta.tags;
    CHECK (same);

    // importing it: a new bank next to the original, with new ids, nothing overwritten
    auto imported = Lib::importFile (bankFile, "ignored for banks");
    CHECK (imported.ok && imported.presets == 10 && imported.bank == "Starter (2)" && imported.error.isEmpty());
    CHECK (names ("Starter (2)") == names ("Starter") && Lib::scanBank ("Starter (2)")->author == "UltraGate");
    const auto copy = Lib::scanBank ("Starter (2)");
    bool freshIds = copy.has_value() && copy->presets.size() == 10;
    for (size_t i = 0; freshIds && i < copy->presets.size(); ++i)
        freshIds = copy->presets[i].meta.id.isNotEmpty() && copy->presets[i].meta.id != starter->presets[i].meta.id
                    && copy->presets[i].values == starter->presets[i].values && copy->presets[i].meta.category == starter->presets[i].meta.category;
    CHECK (freshIds);
    CHECK (Lib::importFile (bankFile, {}).bank == "Starter (3)");
    CHECK (names ("Starter").size() == 10 && Lib::scanBank ("Starter")->presets[0].meta.id == starter->presets[0].meta.id);

    // odd bundles: repeated and unusable names, no presets, a bank named like the home of loose presets
    const auto odd = share.getChildFile ("odd.ugbank");
    odd.replaceWithText ("{ \"format\": \"ultragate-bank\", \"version\": 1, \"bankMetadata\": { \"name\": \"Uncategorized\" }, \"presets\": ["
                         "{ \"name\": \"Same\", \"params\": { \"p045\": 0.1 } }, { \"name\": \"same\", \"params\": { \"p045\": 0.2 } },"
                         "{ \"name\": \"A/B\", \"params\": {} }, { \"name\": \"\", \"params\": {} } ] }");
    imported = Lib::importFile (odd, {});
    CHECK (imported.ok && imported.presets == 3 && imported.bank == "Uncategorized (2)");
    CHECK (names ("Uncategorized (2)") == juce::StringArray ({ "Same", "same (2)", "AB" }));
    odd.replaceWithText ("{ \"format\": \"ultragate-bank\", \"version\": 1, \"bankMetadata\": { \"name\": \"Empty\" }, \"presets\": [] }");
    imported = Lib::importFile (odd, {});
    CHECK (! imported.ok && imported.error.isNotEmpty() && ! root.getChildFile ("Empty").exists());

    // exporting and importing a single preset
    const auto presetFile = share.getChildFile ("Echo.ugpreset");
    CHECK (Lib::exportPreset ({ "Starter", "Echo Gate" }, presetFile) && ! Lib::exportPreset ({ "Starter", "Missing" }, share.getChildFile ("x.ugpreset")));
    const auto json = juce::JSON::parse (presetFile.loadFileAsString());
    CHECK (json["format"] == "ultragate-preset" && json["name"] == "Echo Gate" && json["params"].getDynamicObject()->getProperties().size() == ug::kNumParams - 41 - ug::kNumMacros - 3);   // all but the original's 41 pattern parameters (and the macros, the puck and the animator, which are at 0)

    ug::PresetInfo original, copyOfOne;
    CHECK (Lib::load ({ "Starter", "Echo Gate" }, original));
    imported = Lib::importFile (presetFile, "Imp");                                         // into a bank that does not exist yet
    CHECK (imported.ok && imported.presets == 1 && imported.bank == "Imp");
    CHECK (Lib::load ({ "Imp", "Echo" }, copyOfOne) && copyOfOne.values == original.values && copyOfOne.meta.id.isNotEmpty()
           && copyOfOne.meta.id != original.meta.id && copyOfOne.meta.category == original.meta.category && copyOfOne.meta.tags == original.meta.tags);
    CHECK (Lib::importFile (presetFile, "Imp").ok && Lib::exists ({ "Imp", "Echo (2)" }));  // a taken name is numbered
    CHECK (Lib::importFile (presetFile, {}).bank == "Uncategorized" && Lib::exists ({ "Uncategorized", "Echo" }));

    const auto xmlFile = share.getChildFile ("Old Style.ugpreset");
    xmlFile.replaceWithText ("<UltraGatePreset version=\"1\"><Param id=\"p045\" value=\"0.25\"/></UltraGatePreset>");
    CHECK (Lib::importFile (xmlFile, "Imp").ok && Lib::load ({ "Imp", "Old Style" }, copyOfOne) && std::abs (copyOfOne.values[ug::idx::gateGain] - 0.25f) < 1.0e-5f);

    // what is not a preset or a bank is refused with a reason, and nothing is written
    const auto bad = share.getChildFile ("bad.ugpreset");
    const auto countBefore = Lib::scan().size();
    for (const char* text : { "this is not a preset", "{ \"format\": \"ultragate-preset\", \"version\": 9, \"params\": {} }", "{ \"format\": \"x\" }", "" })
    {
        bad.replaceWithText (text);
        imported = Lib::importFile (bad, "Imp");
        CHECK (! imported.ok && imported.error.isNotEmpty());
    }
    CHECK (! Lib::importFile (share.getChildFile ("missing.ugbank"), {}).ok && Lib::scan().size() == countBefore);

    // restoring the built-in presets: missing ones come back, changed ones only on request (the built-in bank is a single Init)
    CHECK (pristineStarter.has_value() && pristineStarter->presets.size() == 10);
    const auto initRef = ug::PresetRef { "Starter", "Init" };
    CHECK (! Lib::exists (initRef));
    CHECK (Lib::restoreEmbeddedBanks (false) == 1 && Lib::exists (initRef));
    ug::PresetInfo check;
    CHECK (Lib::load (initRef, check));
    const auto original1 = check.values;
    const auto originalId = check.meta.id;
    ug::PresetValues edited = original1;
    edited[ug::idx::gateGain] = 0.123f;
    CHECK (std::abs (original1[ug::idx::gateGain] - 0.123f) > 0.01f);
    CHECK (Lib::save (initRef, edited));
    CHECK (Lib::restoreEmbeddedBanks (false) == 0);
    CHECK (Lib::load (initRef, check) && std::abs (check.values[ug::idx::gateGain] - 0.123f) < 1.0e-5f);   // left alone
    CHECK (Lib::restoreEmbeddedBanks (true) == 1);
    CHECK (Lib::load (initRef, check) && check.values == original1 && check.meta.id == originalId);
    CHECK (Lib::restoreEmbeddedBanks (false) == 0);

    // the processor re-reads the stored values of the loaded preset
    {
        UltraGateAudioProcessor proc;
        CHECK (proc.loadPreset (initRef) && ! proc.isProgramModified());
        CHECK (Lib::save (initRef, edited));                                                  // changed on disk, behind its back
        CHECK (! proc.isProgramModified());                                                   // it still compares with the old values
        proc.refreshLibrary();
        CHECK (proc.isProgramModified() && proc.getActivePreset() == initRef);
        CHECK (Lib::restoreEmbeddedBanks (true) == 1);
        proc.refreshLibrary();
        CHECK (! proc.isProgramModified());
    }

    CHECK (Lib::remove (initRef));                                                            // the tests that follow work on the ten old presets

    // the folder the file dialogs start in is remembered
    CHECK (ug::Settings::lastFolder().isEmpty());
    ug::Settings::setLastFolder (share.getFullPathName());
    CHECK (ug::Settings::lastFolder() == share.getFullPathName());
    ug::Settings::setLastFolder ({});

    share.deleteRecursively();
    for (const auto& folder : root.findChildFiles (juce::File::findDirectories, false))
        if (folder.getFileName() != "Starter")
            folder.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }) && names ("Starter").size() == 10);
}

// ---- favourites, filters and id repair (phase E) ----------------------------------------------------------------------------
void testFavouritesFiltersIdRepair (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;

    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();

    // favourites are kept by preset id in the user settings
    CHECK (ug::Settings::favourites().isEmpty() && ! ug::Settings::isFavourite ("a"));
    ug::Settings::setFavourite ("a", true);
    ug::Settings::setFavourite ("b", true);
    ug::Settings::setFavourite ("a", true);                                                   // no repeats
    ug::Settings::setFavourite ({}, true);                                                    // no id: ignored
    CHECK (ug::Settings::favourites() == juce::StringArray ({ "a", "b" }) && ug::Settings::isFavourite ("b"));
    ug::Settings::setFavourite ("a", false);
    CHECK (ug::Settings::favourites() == juce::StringArray ({ "b" }));
    {
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                              .getChildFile ("ultragate_fav_" + uniqueSuffix() + ".xml");
        ug::Settings::setFileOverride (file);
        ug::Settings::setFavourite ("x", true);
        ug::Settings::setFavourite ("y", true);
        ug::Settings::setFileOverride (file);                                                 // forget the cache: read back from the file
        CHECK (ug::Settings::favourites() == juce::StringArray ({ "x", "y" }));
        file.deleteFile();
        ug::Settings::setFileOverride (settingsFile);
        ug::Settings::setFavourite ("b", false);
    }

    // repairing ids: a preset without one (JSON or XML) gets one, a copy gets a new one, the original keeps its own
    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);

    CHECK (Lib::repairIds() == 0);                                                            // nothing wrong yet
    CHECK (Lib::save ({ "Rep", "A" }, values) && Lib::save ({ "Rep", "B" }, values));
    ug::PresetInfo a;
    CHECK (Lib::load ({ "Rep", "A" }, a) && a.meta.id.isNotEmpty());
    const auto folder = root.getChildFile ("Rep");
    folder.getChildFile ("C.ugpreset").replaceWithText ("<UltraGatePreset version=\"1\"><Param id=\"p045\" value=\"0.4\"/></UltraGatePreset>");
    folder.getChildFile ("D.ugpreset").replaceWithText ("{ \"format\": \"ultragate-preset\", \"version\": 1, \"params\": { \"p045\": 0.6 } }");
    CHECK (folder.getChildFile ("A.ugpreset").copyFileTo (folder.getChildFile ("A copy.ugpreset")));
    CHECK (Lib::repairIds() == 3);

    juce::StringArray ids;
    for (const auto& bank : Lib::scan())
        for (const auto& preset : bank.presets)
            ids.add (preset.meta.id);
    ids.sort (false);
    const int total = ids.size();
    ids.removeDuplicates (false);
    CHECK (total >= 14 && ids.size() == total && ! ids.contains (juce::String()));            // all present, all different
    ug::PresetInfo after;
    CHECK (Lib::load ({ "Rep", "A" }, after) && after.meta.id == a.meta.id);                  // the original kept its id
    CHECK (Lib::load ({ "Rep", "A copy" }, after) && after.meta.id != a.meta.id);
    CHECK (Lib::load ({ "Rep", "C" }, after) && std::abs (after.values[ug::idx::gateGain] - 0.4f) < 1.0e-5f
           && juce::String (folder.getChildFile ("C.ugpreset").loadFileAsString()).trimStart().startsWithChar ('{'));
    CHECK (Lib::load ({ "Rep", "D" }, after) && std::abs (after.values[ug::idx::gateGain] - 0.6f) < 1.0e-5f && after.meta.createdAt.isNotEmpty());
    CHECK (Lib::repairIds() == 0);                                                            // and it stays repaired

    // the browser: filters by category and tag, combined with the search and the favourites
    ug::PresetsPage::Actions browse;
    browse.current = [] { return ug::PresetRef(); };
    ug::PresetsPage page (browse);
    page.setSize (520, 480);

    const auto visible = [&page] { return page.getVisiblePresetNames(); };
    CHECK (page.getCategoryChoices().contains ("Gates") && page.getCategoryChoices().contains ("Random") && page.getCategoryChoices().size() == 6);
    CHECK (page.getTagChoices().contains ("Staccato") && page.getTagChoices().contains ("Echo"));
    CHECK (visible().size() == 15 && visible().contains ("Tight Chop") && visible().contains ("A copy"));   // 10 Starter + A, A copy, B, C, D

    page.setCategoryFilter ("gates");                                                         // without regard to case
    CHECK (visible() == juce::StringArray ({ "Tight Chop", "Smooth Pulse", "Swing Stutter", "Sparse Hits" }));
    page.setTagFilter ("Staccato");
    CHECK (visible() == juce::StringArray ({ "Tight Chop" }));
    page.setTagFilter ({});
    page.setCategoryFilter ("Delay");
    page.setSearchText ("chop");
    pump (60);                                                                                 // the text box reports changes a moment later
    CHECK (visible().isEmpty());                                                              // both must match
    page.setCategoryFilter ({});
    CHECK (visible() == juce::StringArray ({ "Tight Chop" }));
    page.setSearchText ({});
    pump (60);
    page.setCategoryFilter ("No such category");                                              // unknown: no filter
    CHECK (visible().size() == 15);

    page.showBank ("Rep");
    CHECK (visible() == juce::StringArray ({ "A", "A copy", "B", "C", "D" }));

    // favourites: starring, the Favourites list, un-starring, and screen reader names
    ug::PresetInfo chop, sweep;
    CHECK (Lib::load ({ "Starter", "Tight Chop" }, chop) && Lib::load ({ "Starter", "Filter Sweep" }, sweep));
    page.showFavourites();
    CHECK (visible().isEmpty());
    page.toggleFavourite ({ "Starter", "Tight Chop" });
    page.toggleFavourite ({ "Starter", "Filter Sweep" });
    CHECK (ug::Settings::isFavourite (chop.meta.id) && ug::Settings::isFavourite (sweep.meta.id));
    CHECK (visible() == juce::StringArray ({ "Tight Chop", "Filter Sweep" }));                // grouped by bank, in play order
    page.setCategoryFilter ("Filter");
    CHECK (visible() == juce::StringArray ({ "Filter Sweep" }));                              // filters apply to favourites too
    page.setCategoryFilter ({});
    page.toggleFavourite ({ "Starter", "Tight Chop" });
    CHECK (! ug::Settings::isFavourite (chop.meta.id) && visible() == juce::StringArray ({ "Filter Sweep" }));
    page.toggleFavourite ({ "Rep", "Missing" });                                              // not a preset: nothing happens
    CHECK (ug::Settings::favourites() == juce::StringArray ({ sweep.meta.id }));

    // a favourite survives renaming and moving: it is the id that counts
    ug::PresetInfo bee;
    CHECK (Lib::load ({ "Rep", "B" }, bee));
    page.toggleFavourite ({ "Rep", "B" });
    CHECK (Lib::createBank ("Rep2") && Lib::rename ({ "Rep", "B" }, "B2") && Lib::movePreset ({ "Rep", "B2" }, "Rep2").has_value());
    page.libraryChanged ("changed", false);
    page.showFavourites();
    CHECK (visible() == juce::StringArray ({ "B2", "Filter Sweep" }) || visible() == juce::StringArray ({ "Filter Sweep", "B2" }));
    CHECK (ug::Settings::isFavourite (bee.meta.id));
    ug::Settings::setFavourite (bee.meta.id, false);
    ug::Settings::setFavourite (sweep.meta.id, false);

    // the filter choices follow the library
    CHECK (Lib::remove ({ "Starter", "Pattern Chain" }));
    page.libraryChanged ("changed", false);
    CHECK (! page.getCategoryChoices().contains ("Chains"));
    installFixtureStarter();                                                                    // brings "Pattern Chain" back for the tests that follow

    for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
        if (dir.getFileName() != "Starter")
            dir.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
}

// ---- order of presets and banks, and bank notes (2.6) ----------------------------------------------------------------------
void testOrderAndBankNotes (const TestEnv& env)
{
    const auto& presetFolder = env.presetFolder;

    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();
    const auto names = [] (const juce::String& bank)
    {
        juce::StringArray list;
        if (const auto info = Lib::scanBank (bank))
            for (const auto& preset : info->presets)
                list.add (preset.ref.name);
        return list;
    };

    const auto lastBank = [] { const auto banks = Lib::listBanks(); return banks[banks.size() - 1]; };

    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);

    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }));
    CHECK (Lib::createBank ("Ord1") && Lib::createBank ("Ord2") && Lib::createBank ("Ord3"));
    CHECK (Lib::save ({ "Ord1", "P1" }, values) && Lib::save ({ "Ord1", "P2" }, values) && Lib::save ({ "Ord1", "P10" }, values));
    CHECK (names ("Ord1") == juce::StringArray ({ "P1", "P2", "P10" }));                          // natural order to begin with

    // presets: up and down by places, stopping at the ends; the order is written to bank.json
    CHECK (Lib::updateBankInfo ("Ord1", "Eve", "Notes"));
    CHECK (Lib::movePresetInOrder ({ "Ord1", "P10" }, -1) && names ("Ord1") == juce::StringArray ({ "P1", "P10", "P2" }));
    CHECK (Lib::movePresetInOrder ({ "ord1", "p10" }, -5) && names ("Ord1") == juce::StringArray ({ "P10", "P1", "P2" }));   // clamped, any case
    CHECK (! Lib::movePresetInOrder ({ "Ord1", "P10" }, -1) && ! Lib::movePresetInOrder ({ "Ord1", "P2" }, 1));       // already at an end
    CHECK (! Lib::movePresetInOrder ({ "Ord1", "P1" }, 0) && ! Lib::movePresetInOrder ({ "Ord1", "Nope" }, 1)
           && ! Lib::movePresetInOrder ({ "Nowhere", "P1" }, 1) && ! Lib::movePresetInOrder ({ "Ord1", "../P1" }, 1));
    CHECK (Lib::movePresetInOrder ({ "Ord1", "P10" }, 1) && names ("Ord1") == juce::StringArray ({ "P1", "P10", "P2" }));
    const auto kept = Lib::scanBank ("Ord1");
    CHECK (kept.has_value() && kept->author == "Eve" && kept->description == "Notes");              // the notes stay
    CHECK (Lib::save ({ "Ord1", "P3" }, values) && names ("Ord1") == juce::StringArray ({ "P1", "P10", "P2", "P3" }));   // a new preset comes last
    CHECK (Lib::rename ({ "Ord1", "P10" }, "P11") && names ("Ord1") == juce::StringArray ({ "P1", "P11", "P2", "P3" })); // and renaming keeps its place
    CHECK (Lib::remove ({ "Ord1", "P1" }) && Lib::movePresetInOrder ({ "Ord1", "P3" }, -1)
           && names ("Ord1") == juce::StringArray ({ "P11", "P3", "P2" }));                          // a stale name in the list does no harm
    CHECK (Lib::movePresetInOrder ({ "Ord2", "None" }, 1) == false);                              // an empty bank

    // banks: the order is kept in banks.json; the others follow by name and "Uncategorized" stays last
    CHECK (Lib::listBanks() == juce::StringArray ({ "Ord1", "Ord2", "Ord3", "Starter" }));
    CHECK (Lib::moveBankInOrder ("Starter", -3) && Lib::listBanks() == juce::StringArray ({ "Starter", "Ord1", "Ord2", "Ord3" }));
    CHECK (Lib::moveBankInOrder ("ord3", -1) && Lib::listBanks() == juce::StringArray ({ "Starter", "Ord1", "Ord3", "Ord2" }));
    CHECK (! Lib::moveBankInOrder ("Starter", -1) && ! Lib::moveBankInOrder ("Ord2", 1) && ! Lib::moveBankInOrder ("Nope", 1)
           && ! Lib::moveBankInOrder ("Ord1", 0) && ! Lib::moveBankInOrder ("..", 1));
    CHECK (Lib::createBank ("Ord0"));                                                              // a new bank follows the placed ones
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter", "Ord1", "Ord3", "Ord2", "Ord0" }));
    CHECK (Lib::save ({ "", "Loose" }, values) && lastBank() == "Uncategorized");
    CHECK (! Lib::moveBankInOrder ("Uncategorized", -1) && lastBank() == "Uncategorized");
    CHECK (Lib::moveBankInOrder ("Ord0", -4) && Lib::listBanks() == juce::StringArray ({ "Ord0", "Starter", "Ord1", "Ord3", "Ord2", "Uncategorized" }));

    CHECK (Lib::renameBank ("Ord3", "Ord9") && Lib::listBanks() == juce::StringArray ({ "Ord0", "Starter", "Ord1", "Ord9", "Ord2", "Uncategorized" }));
    CHECK (Lib::deleteBank ("Ord9") && Lib::createBank ("Ord9"));                                  // the new bank does not inherit the place
    CHECK (Lib::listBanks() == juce::StringArray ({ "Ord0", "Starter", "Ord1", "Ord2", "Ord9", "Uncategorized" }));
    root.getChildFile ("banks.json").replaceWithText ("{ \"format\": \"ultragate-bank-list\", \"order\": [\"Ghost\", \"Ord2\", 7, \"\"] }");
    CHECK (Lib::listBanks() == juce::StringArray ({ "Ord2", "Ord0", "Ord1", "Ord9", "Starter", "Uncategorized" }));   // unknown names are ignored
    root.getChildFile ("banks.json").replaceWithText ("not json at all");
    CHECK (Lib::listBanks() == juce::StringArray ({ "Ord0", "Ord1", "Ord2", "Ord9", "Starter", "Uncategorized" }));   // so is a damaged file
    root.getChildFile ("banks.json").deleteFile();

    // bank notes: author and description, limited in length; they travel in the .ugbank file
    CHECK (! Lib::updateBankInfo ("Nope", "a", "b") && ! Lib::updateBankInfo ("../x", "a", "b") && ! Lib::updateBankInfo ({}, "a", "b"));
    CHECK (Lib::updateBankInfo ("Ord2", " Ann\r\nLee ", juce::String::repeatedString ("x", 600)));
    const auto notes = Lib::scanBank ("Ord2");
    CHECK (notes.has_value() && notes->author == "Ann  Lee" && notes->description.length() == 500);
    CHECK (Lib::updateBankInfo ("Ord2", {}, {}) && Lib::scanBank ("Ord2")->author.isEmpty());
    CHECK (Lib::updateBankInfo ("Uncategorized", "Loose author", "The loose ones") && Lib::scanBank ("Uncategorized")->author == "Loose author");
    {
        const auto share = presetFolder.getSiblingFile (presetFolder.getFileName() + "_order");
        share.createDirectory();
        const auto file = share.getChildFile ("Ord1.ugbank");
        CHECK (Lib::exportBank ("Ord1", file));
        Lib::Bundle bundle;
        CHECK (Lib::parseBundle (file.loadFileAsString(), bundle) && bundle.author == "Eve" && bundle.description == "Notes");
        juce::StringArray exported;
        for (const auto& preset : bundle.presets)
            exported.add (preset.ref.name);
        CHECK (exported == names ("Ord1"));                                                        // in the changed play order
        share.deleteRecursively();
    }

    // the processor: the host's program numbers follow the order
    {
        UltraGateAudioProcessor proc;
        CHECK (proc.loadPreset ({ "Ord1", "P2" }) && proc.getProgramBank() == "Ord1");
        CHECK (proc.getProgramName (0) == "P11" && proc.getProgramName (2) == "P2" && proc.getCurrentProgram() == 2);
        CHECK (proc.movePresetInOrder ({ "Ord1", "P2" }, -2));
        CHECK (proc.getProgramName (0) == "P2" && proc.getProgramName (1) == "P11" && proc.getCurrentProgram() == 0);
        CHECK (proc.getActivePreset() == (ug::PresetRef { "Ord1", "P2" }) && ! proc.isProgramModified());
        CHECK (! proc.movePresetInOrder ({ "Ord1", "P2" }, -1));                                   // already first
    }

    // the browser: Alt+Up / Alt+Down and MOVE do what these calls do; a narrowed list cannot be reordered
    {
        UltraGateAudioProcessor proc;
        ug::PresetsPage::Actions browse;
        browse.current = [&proc] { return proc.getActivePreset(); };
        browse.movePresetInOrder = [&proc] (const ug::PresetRef& ref, int delta) { return proc.movePresetInOrder (ref, delta); };
        browse.moveBankInOrder = [] (const juce::String& bank, int delta) { return Lib::moveBankInOrder (bank, delta); };
        browse.initialBank = "Ord1";
        ug::PresetsPage page (browse);
        page.setSize (520, 480);

        CHECK (page.getVisiblePresetNames() == juce::StringArray ({ "P2", "P11", "P3" }));
        CHECK (! page.moveSelectedPreset (1));                                                     // nothing selected yet
        page.selectPreset ({ "Ord1", "P11" });
        CHECK (page.moveSelectedPreset (1) && page.getVisiblePresetNames() == juce::StringArray ({ "P2", "P3", "P11" }));
        CHECK (! page.moveSelectedPreset (1) && page.getVisiblePresetNames() == juce::StringArray ({ "P2", "P3", "P11" }));   // last already
        CHECK (names ("Ord1") == juce::StringArray ({ "P2", "P3", "P11" }));

        page.setSearchText ("P");
        pump (60);
        CHECK (! page.moveSelectedPreset (-1) && names ("Ord1") == juce::StringArray ({ "P2", "P3", "P11" }));     // narrowed by the search
        page.setSearchText ({});
        pump (60);
        page.setCategoryFilter ("Gates");
        CHECK (! page.moveSelectedPreset (-1));                                                    // ... or a filter
        page.setCategoryFilter ({});
        CHECK (page.moveSelectedPreset (-1) && names ("Ord1") == juce::StringArray ({ "P2", "P11", "P3" }));

        CHECK (! page.moveBank ({}, 1) && ! page.moveBank ("Uncategorized", -1) && ! page.moveBank ("Nope", 1));
        CHECK (page.moveBank ("Ord1", -1) && Lib::listBanks()[0] == "Ord1");
        CHECK (! page.moveBank ("Ord1", -1));                                                      // first already
    }

    // the notes form
    {
        juce::String author, description;
        bool done = false, cancelled = false, allow = true;
        ug::BankInfoPage::Actions actions;
        actions.save = [&] (const juce::String& a, const juce::String& d) { author = a; description = d; return allow; };
        actions.done = [&] { done = true; };
        actions.cancel = [&] { cancelled = true; };
        ug::BankInfoPage form ("Ord2", 1, "Ann", "Old notes", actions);
        form.setSize (496, 300);

        form.setAuthor ("Bo");
        form.setDescription ("New notes");
        allow = false;
        CHECK (! form.saveClicked() && ! done && form.getMessage().isNotEmpty());                  // a failure keeps the form open
        allow = true;
        CHECK (form.saveClicked() && done && author == "Bo" && description == "New notes" && form.getMessage().isEmpty());
        CHECK (! cancelled);
    }

    for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
        if (dir.getFileName() != "Starter")
            dir.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }) && names ("Starter").size() == 10);
}

// ---- dragging rows, undo after renames, and presets past the host's program list (2.6) ---------------------------------------
void testDraggingRowsAndUndo (const TestEnv&)
{
    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();
    const auto names = [] (const juce::String& bank)
    {
        juce::StringArray list;
        if (const auto info = Lib::scanBank (bank))
            for (const auto& preset : info->presets)
                list.add (preset.ref.name);
        return list;
    };

    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);

    // dropping rows: the insertion row is where the row is let go, in the list's own row numbers
    CHECK (Lib::createBank ("Dg1") && Lib::createBank ("Dg2"));
    for (const char* name : { "A", "B", "C", "D" })
        CHECK (Lib::save ({ "Dg1", name }, values));
    CHECK (Lib::save ({ "Dg2", "X" }, values));

    {
        UltraGateAudioProcessor proc;
        ug::PresetsPage::Actions browse;
        browse.current = [&proc] { return proc.getActivePreset(); };
        browse.movePreset = [&proc] (const ug::PresetRef& ref, const juce::String& bank) { return proc.movePreset (ref, bank); };
        browse.movePresetInOrder = [&proc] (const ug::PresetRef& ref, int delta) { return proc.movePresetInOrder (ref, delta); };
        browse.moveBankInOrder = [] (const juce::String& bank, int delta) { return Lib::moveBankInOrder (bank, delta); };
        browse.initialBank = "Dg1";
        ug::PresetsPage page (browse);
        page.setSize (520, 480);

        const auto order = [&] { return names ("Dg1"); };
        const auto list = [] (std::initializer_list<const char*> items) { juce::StringArray a; for (auto* i : items) a.add (i); return a; };

        CHECK (page.movePresetToRow ({ "Dg1", "A" }, 3) && order() == list ({ "B", "C", "A", "D" }));   // before D
        CHECK (page.movePresetToRow ({ "Dg1", "A" }, 4) && order() == list ({ "B", "C", "D", "A" }));   // below the last
        CHECK (! page.movePresetToRow ({ "Dg1", "A" }, 3) && ! page.movePresetToRow ({ "Dg1", "A" }, 4));   // where it already is
        CHECK (page.movePresetToRow ({ "Dg1", "A" }, 0) && order() == list ({ "A", "B", "C", "D" }));
        CHECK (page.movePresetToRow ({ "Dg1", "D" }, -5) && order() == list ({ "D", "A", "B", "C" }));    // beyond the ends: first or last
        CHECK (page.movePresetToRow ({ "Dg1", "D" }, 99) && order() == list ({ "A", "B", "C", "D" }));
        CHECK (! page.movePresetToRow ({ "Dg1", "Nope" }, 1) && ! page.movePresetToRow ({ "Dg2", "X" }, 0));   // not in this list

        // a real drop, through the page's own geometry: the lists start 30 pixels down, rows are 22 pixels high
        const auto source = [] (const juce::String& description, int x, int y)
        {
            return juce::DragAndDropTarget::SourceDetails (description, nullptr, juce::Point<int> (x, y));
        };
        const auto rowY = [] (int row) { return 31 + 22 * row; };   // the top edge of a row

        CHECK (page.isInterestedInDragSource (source ("ugpreset|Dg1|A", 0, 0)) && page.isInterestedInDragSource (source ("ugbank|Dg1", 0, 0)));
        CHECK (! page.isInterestedInDragSource (source ("something else", 0, 0)) && ! page.isInterestedInDragSource (source ({}, 0, 0)));
        page.itemDropped (source ("ugpreset|Dg1|A", 300, rowY (3)));                                  // between C and D
        CHECK (order() == list ({ "B", "C", "A", "D" }));
        page.itemDropped (source ("ugpreset|Dg1|A", 300, rowY (0)));                                  // above the first
        CHECK (order() == list ({ "A", "B", "C", "D" }));
        page.itemDropped (source ("ugpreset|Dg1|D", 5, rowY (0)));                                    // outside the preset list: nothing
        CHECK (order() == list ({ "A", "B", "C", "D" }));

        // on a bank: the preset moves there, and the browser stays on the bank it shows
        page.itemDropped (source ("ugpreset|Dg1|B", 60, rowY (3) + 11));                              // row 3 of the bank list is Dg2
        CHECK (order() == list ({ "A", "C", "D" }) && names ("Dg2") == list ({ "B", "X" }));
        CHECK (page.getVisiblePresetNames() == list ({ "A", "C", "D" }));
        page.itemDropped (source ("ugpreset|Dg1|C", 60, rowY (2) + 11));                              // its own bank: nothing
        CHECK (order() == list ({ "A", "C", "D" }));
        CHECK (! page.movePresetToBank ({ "Dg1", "A" }, "Dg1", false) && ! page.movePresetToBank ({ "Dg1", "Nope" }, "Dg2", false));

        // banks: dropped between rows of the bank list (0 All presets, 1 Favourites, then the banks)
        CHECK (Lib::listBanks() == list ({ "Dg1", "Dg2", "Starter" }));
        page.itemDropped (source ("ugbank|Starter", 60, rowY (2)));                                   // above Dg1
        CHECK (Lib::listBanks() == list ({ "Starter", "Dg1", "Dg2" }));
        CHECK (page.moveBankToRow ("Starter", 99) && Lib::listBanks() == list ({ "Dg1", "Dg2", "Starter" }));
        CHECK (! page.moveBankToRow ("Starter", 4) && ! page.moveBankToRow ("Nope", 2));             // already there
        page.itemDropped (source ("ugbank|Dg2", 60, rowY (0)));                                       // above All presets: still behind the two fixed rows
        CHECK (Lib::listBanks() == list ({ "Dg2", "Dg1", "Starter" }));
    }

    // undo and redo find a preset again after it was renamed, moved or deleted
    {
        UltraGateAudioProcessor proc;
        setParam (proc, ug::idx::gateGain, 0.45f);
        const float gainBefore = getParam (proc, ug::idx::gateGain);   // as stored in the preset made from it
        CHECK (Lib::createBank ("UndoA") && proc.savePreset ({ "UndoA", "U1" }));
        CHECK (proc.loadPreset ({ "Starter", "Tight Chop" }));
        CHECK (proc.loadPreset ({ "UndoA", "U1" }));
        CHECK (proc.loadPreset ({ "Starter", "Echo Gate" }));

        CHECK (proc.renameBank ("UndoA", "UndoB") && proc.renamePreset ({ "UndoB", "U1" }, "U2"));
        CHECK (proc.undoHistory.undo() && proc.getActivePreset() == (ug::PresetRef { "UndoB", "U2" }));        // back to it, under its new name
        CHECK (! proc.isProgramModified() && proc.getProgramBank() == "UndoB");
        CHECK (Lib::createBank ("UndoC") && proc.movePreset ({ "UndoB", "U2" }, "UndoC"));
        CHECK (proc.undoHistory.undo() && proc.getActivePreset() == (ug::PresetRef { "Starter", "Tight Chop" }));
        CHECK (proc.undoHistory.redo() && proc.getActivePreset() == (ug::PresetRef { "UndoC", "U2" }));        // and forward again
        CHECK (proc.undoHistory.redo() && proc.getActivePreset() == (ug::PresetRef { "Starter", "Echo Gate" }));

        CHECK (proc.deletePreset ({ "UndoC", "U2" }));
        CHECK (proc.undoHistory.undo() && ! proc.getActivePreset().isValid());                                  // deleted: the settings come back, no preset
        CHECK (std::abs (getParam (proc, ug::idx::gateGain) - gainBefore) < 1.0e-4f);
    }

    // presets past the host's program list: found, marked, and still loadable
    {
        CHECK (Lib::createBank ("Big"));
        for (int i = 1; i <= 130; ++i)
            CHECK (Lib::save ({ "Big", "B" + juce::String (i).paddedLeft ('0', 3) }, values));

        CHECK (Lib::positionInBank ({ "Big", "B001" }) == 1 && Lib::positionInBank ({ "Big", "b130" }) == 130
               && Lib::positionInBank ({ "Big", "Nope" }) == 0 && Lib::positionInBank ({ "Nowhere", "B001" }) == 0);
        CHECK (Lib::hostLimitNote ({ "Big", "B128" }).isEmpty() && Lib::hostLimitNote ({ "Big", "Nope" }).isEmpty());
        CHECK (Lib::hostLimitNote ({ "Big", "B129" }) == "Number 129: past the 128 host programs.");
        CHECK (Lib::hostLimitNote ({ "Starter", "Tight Chop" }).isEmpty());

        UltraGateAudioProcessor proc;
        CHECK (proc.loadPreset ({ "Big", "B003" }) && proc.getCurrentProgram() == 2);
        CHECK (proc.loadPreset ({ "Big", "B128" }) && proc.getCurrentProgram() == 127 && proc.getProgramName (127) == "B128");
        CHECK (proc.loadPreset ({ "Big", "B130" }) && proc.getCurrentProgram() == 127);               // kept in range for the host
        CHECK (proc.getActivePreset() == (ug::PresetRef { "Big", "B130" }) && ! proc.isProgramModified());
        CHECK (proc.stepProgram (1) && proc.getActivePresetName() == "B001" && proc.getCurrentProgram() == 0);   // the buttons reach every preset
        CHECK (proc.stepProgram (-1) && proc.getActivePresetName() == "B130");
        CHECK (proc.getNumPrograms() == 128 && proc.getProgramName (128).isEmpty());
    }

    for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
        if (dir.getFileName() != "Starter")
            dir.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }) && names ("Starter").size() == 10);
}

// ---- keep my patterns, the author SAVE AS starts with, and the scan cache (2.6) -------------------------------------------------
void testKeepMyPatternsAndScanCache (const TestEnv&)
{
    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();

    // keep my patterns: a preset loads everything but the steps, ties, the patterns' timing and which pattern is active
    {
        UltraGateAudioProcessor proc;
        const float step9AtSave = getParam (proc, ug::idx::patternStep (1, 9));
        const float sizeAtSave = getParam (proc, ug::idx::stepSize);
        setParam (proc, ug::idx::patternStep (1, 2), 1.0f);
        setParam (proc, ug::idx::patternStep (1, 5), 1.0f);
        setParam (proc, ug::idx::patternStep (2, 4), 1.0f);                                         // pattern 2's step 4 is off in the factory pattern
        setParam (proc, ug::idx::gateGain, 0.30f);
        const float patternAtSave = getParam (proc, ug::idx::patternStep (2, 4));
        CHECK (proc.savePreset ({ "Keep", "P" }));

        setParam (proc, ug::idx::patternStep (1, 2), 0.0f);
        setParam (proc, ug::idx::patternStep (1, 5), 0.0f);
        setParam (proc, ug::idx::patternStep (1, 9), 1.0f);
        setParam (proc, ug::idx::patternStep (2, 4), 0.0f);
        setParam (proc, ug::idx::stepSize, ug::encodeStepSize (ug::StepSize::thirtySecond));
        setParam (proc, ug::idx::gateGain, 0.80f);
        const float patternMine = getParam (proc, ug::idx::patternStep (2, 4));
        CHECK (std::abs (patternMine - patternAtSave) > 0.5f);

        CHECK (! proc.getKeepPatternsOnLoad());                                                    // off by default: the preset brings its own
        CHECK (proc.loadPreset ({ "Keep", "P" }));
        CHECK (getParam (proc, ug::idx::patternStep (1, 2)) == 1.0f && getParam (proc, ug::idx::patternStep (1, 5)) == 1.0f
               && getParam (proc, ug::idx::patternStep (1, 9)) == step9AtSave && getParam (proc, ug::idx::patternStep (2, 4)) == patternAtSave);
        CHECK (getParam (proc, ug::idx::stepSize) == sizeAtSave);

        // back to my pattern and gain, and turn the option on
        setParam (proc, ug::idx::patternStep (1, 2), 0.0f);
        setParam (proc, ug::idx::patternStep (1, 5), 0.0f);
        setParam (proc, ug::idx::patternStep (1, 9), 1.0f);
        setParam (proc, ug::idx::patternStep (2, 4), 0.0f);
        setParam (proc, ug::idx::stepSize, ug::encodeStepSize (ug::StepSize::thirtySecond));
        setParam (proc, ug::idx::gateGain, 0.80f);
        proc.setKeepPatternsOnLoad (true);
        CHECK (proc.getKeepPatternsOnLoad() && ug::Settings::keepPatternsOnLoad());
        {
            UltraGateAudioProcessor other;                                                         // the setting is shared and remembered
            CHECK (other.getKeepPatternsOnLoad());
        }

        CHECK (proc.loadPreset ({ "Keep", "P" }));
        CHECK (getParam (proc, ug::idx::patternStep (1, 2)) == 0.0f && getParam (proc, ug::idx::patternStep (1, 5)) == 0.0f
               && getParam (proc, ug::idx::patternStep (1, 9)) == 1.0f);
        CHECK (getParam (proc, ug::idx::patternStep (2, 4)) == patternMine);                      // my patterns stayed
        CHECK (std::abs (getParam (proc, ug::idx::stepSize) - ug::encodeStepSize (ug::StepSize::thirtySecond)) < 1.0e-6f);   // and so did their step size
        CHECK (std::abs (getParam (proc, ug::idx::gateGain) - 0.30f) < 1.0e-3f);                   // the rest came from the preset
        CHECK (proc.getActivePreset() == (ug::PresetRef { "Keep", "P" }) && ! proc.isProgramModified());   // and it is not shown as changed

        CHECK (proc.undoHistory.undo() && std::abs (getParam (proc, ug::idx::gateGain) - 0.80f) < 1.0e-3f && getParam (proc, ug::idx::patternStep (1, 9)) == 1.0f);
        CHECK (proc.undoHistory.redo() && std::abs (getParam (proc, ug::idx::gateGain) - 0.30f) < 1.0e-3f && getParam (proc, ug::idx::patternStep (1, 2)) == 0.0f);

        CHECK (Lib::createBank ("Keep2") && proc.savePreset ({ "Keep2", "Q" }) && proc.loadPreset ({ "Keep", "P" }));
        setParam (proc, ug::idx::gateGain, 0.80f);
        proc.setCurrentProgram (0);                                                                 // a host program change keeps them too
        CHECK (std::abs (getParam (proc, ug::idx::gateGain) - 0.30f) < 1.0e-3f && getParam (proc, ug::idx::patternStep (1, 9)) == 1.0f);

        proc.initPreset();                                                                          // INIT resets everything, patterns included
        CHECK (getParam (proc, ug::idx::patternStep (1, 9)) == ug::defaultValue (ug::idx::patternStep (1, 9)) && ! proc.isProgramModified());

        proc.setKeepPatternsOnLoad (false);
        CHECK (! ug::Settings::keepPatternsOnLoad());
    }

    // SAVE AS starts from the loaded preset's information, with the author you used last in place of its author
    {
        ug::PresetMeta loaded;
        loaded.id = "abc";
        loaded.author = "Someone Else";
        loaded.category = "Gates";
        loaded.description = "Notes";
        loaded.tags = juce::StringArray ({ "Tight", "Dark" });

        const auto mine = ug::SavePresetPage::startingInfo (loaded, "Me");
        CHECK (mine.author == "Me" && mine.id.isEmpty() && mine.category == "Gates" && mine.description == "Notes" && mine.tags == loaded.tags);
        CHECK (ug::SavePresetPage::startingInfo (loaded, {}).author.isEmpty());                    // nobody's name is claimed
    }

    // the scan cache: unchanged files are not read again; edits, removals and damaged files are noticed
    {
        ug::PresetValues values {};
        for (int i = 0; i < ug::kNumParams; ++i)
            values[static_cast<size_t> (i)] = ug::defaultValue (i);

        const int count = 300;
        CHECK (Lib::createBank ("Cache"));
        for (int i = 0; i < count; ++i)
            CHECK (Lib::save ({ "Cache", "C" + juce::String (i).paddedLeft ('0', 3) }, values));

        const auto folder = root.getChildFile ("Cache");
        const auto longAgo = juce::Time::getCurrentTime() - juce::RelativeTime::hours (2);
        const auto age = [&] (const juce::File& file, int hours) { return file.setLastModificationTime (longAgo - juce::RelativeTime::hours (hours)); };
        for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.ugpreset"))
            CHECK (age (file, 0));

        Lib::clearScanCache();
        const int start = Lib::filesRead();
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto first = Lib::scanBank ("Cache");
        const auto t1 = juce::Time::getMillisecondCounterHiRes();
        const auto second = Lib::scanBank ("Cache");
        const auto t2 = juce::Time::getMillisecondCounterHiRes();
        std::cout << "scan of " << count << " presets: first " << juce::String (t1 - t0, 1) << " ms, again " << juce::String (t2 - t1, 1) << " ms\n";

        CHECK (first.has_value() && second.has_value() && first->presets.size() == static_cast<size_t> (count));
        CHECK (Lib::filesRead() - start == count);                                                 // the second scan read nothing
        bool same = second->presets.size() == first->presets.size();
        for (size_t i = 0; same && i < first->presets.size(); ++i)
            same = first->presets[i].ref == second->presets[i].ref && first->presets[i].values == second->presets[i].values
                    && first->presets[i].meta.id == second->presets[i].meta.id;
        CHECK (same);

        // a preset rewritten with other values and the same size: seen (its time changed), and only that file is read
        auto changed = values;
        changed[static_cast<size_t> (ug::idx::gateGain)] = 0.123f;
        CHECK (Lib::save ({ "Cache", "C007" }, changed) && age (folder.getChildFile ("C007.ugpreset"), 5));
        int before = Lib::filesRead();
        auto scanned = Lib::scanBank ("Cache");
        CHECK (Lib::filesRead() - before == 1 && scanned.has_value());
        bool seen = false;
        for (const auto& preset : scanned->presets)
            if (preset.ref.name == "C007")
                seen = std::abs (preset.values[static_cast<size_t> (ug::idx::gateGain)] - 0.123f) < 1.0e-4f;
        CHECK (seen);
        before = Lib::filesRead();
        Lib::scanBank ("Cache");
        CHECK (Lib::filesRead() == before);                                                        // and now it is cached again

        // a file written just now is read on every scan (two writes in one clock tick would look the same)
        CHECK (Lib::save ({ "Cache", "C008" }, changed));
        before = Lib::filesRead();
        Lib::scanBank ("Cache");
        Lib::scanBank ("Cache");
        CHECK (Lib::filesRead() - before == 2);

        // removing, adding and damaged files
        CHECK (age (folder.getChildFile ("C008.ugpreset"), 1));
        Lib::scanBank ("Cache");
        before = Lib::filesRead();
        CHECK (Lib::remove ({ "Cache", "C009" }));
        scanned = Lib::scanBank ("Cache");
        CHECK (Lib::filesRead() == before && scanned->presets.size() == static_cast<size_t> (count - 1));
        const auto junk = folder.getChildFile ("Junk.ugpreset");
        CHECK (junk.replaceWithText ("not a preset") && age (junk, 0));
        before = Lib::filesRead();
        scanned = Lib::scanBank ("Cache");
        CHECK (Lib::filesRead() - before == 1 && scanned->presets.size() == static_cast<size_t> (count - 1));   // read once, skipped
        before = Lib::filesRead();
        Lib::scanBank ("Cache");
        CHECK (Lib::filesRead() == before);

        // ids are found from the cache too
        ug::PresetInfo target;
        CHECK (Lib::load ({ "Cache", "C100" }, target));
        const auto found = Lib::findById (target.meta.id);
        CHECK (found.has_value() && found->name == "C100");
        Lib::clearScanCache();
        before = Lib::filesRead();
        Lib::scanBank ("Cache");
        CHECK (Lib::filesRead() - before == count);                                                // forgotten: everything is read again
    }

    for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
        if (dir.getFileName() != "Starter")
            dir.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }));
}

// ---- favourites of presets that are gone, and the order keys (2.6) -----------------------------------------------------------
void testFavouritesOfGonePresets (const TestEnv&)
{
    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();

    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);

    const auto idOf = [] (const ug::PresetRef& ref) { ug::PresetInfo info; Lib::load (ref, info); return info.meta.id; };

    // deleting a preset in the plugin takes its star with it, unless a copy with the same id is left
    {
        UltraGateAudioProcessor proc;
        CHECK (Lib::createBank ("Fav"));
        CHECK (proc.savePreset ({ "Fav", "F1" }) && proc.savePreset ({ "Fav", "F2" }));
        const auto f1 = idOf ({ "Fav", "F1" }), f2 = idOf ({ "Fav", "F2" });
        CHECK (f1.isNotEmpty() && f2.isNotEmpty() && f1 != f2);
        ug::Settings::setFavourite (f1, true);
        ug::Settings::setFavourite (f2, true);

        CHECK (proc.deletePreset ({ "Fav", "F1" }));
        CHECK (! ug::Settings::isFavourite (f1) && ug::Settings::isFavourite (f2));

        CHECK (root.getChildFile ("Fav").getChildFile ("F2.ugpreset").copyFileTo (root.getChildFile ("Fav").getChildFile ("F2 copy.ugpreset")));
        CHECK (proc.deletePreset ({ "Fav", "F2 copy" }) && ug::Settings::isFavourite (f2));         // the original still has the id
        CHECK (proc.deletePreset ({ "Fav", "F2" }) && ! ug::Settings::isFavourite (f2));
        CHECK (! proc.deletePreset ({ "Fav", "F2" }));                                              // already gone: nothing changes
        CHECK (proc.deleteBank ("Fav"));

        // a deleted bank goes to the Recycle Bin and can come back with its stars, so they stay until cleaned up
        CHECK (Lib::createBank ("Fav2") && proc.savePreset ({ "Fav2", "G1" }));
        const auto g1 = idOf ({ "Fav2", "G1" });
        ug::Settings::setFavourite (g1, true);
        CHECK (proc.deleteBank ("Fav2") && ug::Settings::isFavourite (g1));

        // the browser counts and removes the stars of presets that are not in the library
        ug::PresetsPage::Actions browse;
        browse.current = [&proc] { return proc.getActivePreset(); };
        ug::PresetsPage page (browse);
        page.setSize (520, 480);

        const auto chop = idOf ({ "Starter", "Tight Chop" });
        ug::Settings::setFavourite (chop, true);
        ug::Settings::setFavourite ("gone-id", true);
        CHECK (page.missingFavouriteCount() == 2);                                                  // g1 and gone-id
        CHECK (page.removeMissingFavourites() == 2 && page.missingFavouriteCount() == 0);
        CHECK (ug::Settings::favourites() == juce::StringArray ({ chop }));
        CHECK (page.removeMissingFavourites() == 0);
        ug::Settings::setFavourite (chop, false);

        CHECK (ug::Settings::removeFavourites ({ "x", "y" }) == 0);
        ug::Settings::setFavourite ("x", true);
        ug::Settings::setFavourite ("y", true);
        ug::Settings::setFavourite ("z", true);
        CHECK (ug::Settings::removeFavourites ({ "x", "z", "nope" }) == 2 && ug::Settings::favourites() == juce::StringArray ({ "y" }));
        ug::Settings::setFavourite ("y", false);
    }

    // Alt+Up and Alt+Down in the lists, as the page receives them
    {
        UltraGateAudioProcessor proc;
        CHECK (Lib::createBank ("Kb"));
        for (const char* name : { "K1", "K2", "K3" })
            CHECK (Lib::save ({ "Kb", name }, values));

        ug::PresetsPage::Actions browse;
        browse.current = [&proc] { return proc.getActivePreset(); };
        browse.movePresetInOrder = [&proc] (const ug::PresetRef& ref, int delta) { return proc.movePresetInOrder (ref, delta); };
        browse.moveBankInOrder = [] (const juce::String& bank, int delta) { return Lib::moveBankInOrder (bank, delta); };
        browse.initialBank = "Kb";
        ug::PresetsPage page (browse);
        page.setSize (520, 480);

        const auto names = [] (const juce::String& bank)
        {
            juce::StringArray list;
            if (const auto info = Lib::scanBank (bank))
                for (const auto& preset : info->presets)
                    list.add (preset.ref.name);
            return list;
        };
        const juce::KeyPress altUp (juce::KeyPress::upKey, juce::ModifierKeys::altModifier, 0);
        const juce::KeyPress altDown (juce::KeyPress::downKey, juce::ModifierKeys::altModifier, 0);

        page.selectPreset ({ "Kb", "K2" });
        CHECK (page.orderKeyPressed (altUp, true, false) && names ("Kb") == juce::StringArray ({ "K2", "K1", "K3" }));
        CHECK (page.orderKeyPressed (altDown, true, false) && names ("Kb") == juce::StringArray ({ "K1", "K2", "K3" }));
        CHECK (page.orderKeyPressed (altUp, true, false) && page.orderKeyPressed (altUp, true, false));   // at the top: consumed, nothing moves
        CHECK (names ("Kb") == juce::StringArray ({ "K2", "K1", "K3" }));

        CHECK (! page.orderKeyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys::noModifiers, 0), true, false));   // a plain arrow is the list's
        CHECK (! page.orderKeyPressed (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::altModifier | juce::ModifierKeys::ctrlModifier, 0), true, false));
        CHECK (! page.orderKeyPressed (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier, 0), true, false));
        CHECK (! page.orderKeyPressed (juce::KeyPress ('a', juce::ModifierKeys::altModifier, 'a'), true, false));
        CHECK (! page.orderKeyPressed (altUp, false, false));                                       // neither list has the focus
        CHECK (names ("Kb") == juce::StringArray ({ "K2", "K1", "K3" }));

        CHECK (Lib::listBanks() == juce::StringArray ({ "Kb", "Starter" }));
        page.showBank ("Kb");
        CHECK (page.orderKeyPressed (altDown, false, true) && Lib::listBanks() == juce::StringArray ({ "Starter", "Kb" }));   // the selected bank
        CHECK (page.orderKeyPressed (altDown, false, true) && Lib::listBanks() == juce::StringArray ({ "Starter", "Kb" }));   // last already
        page.showBank ({});
        CHECK (page.orderKeyPressed (altUp, false, true) && Lib::listBanks() == juce::StringArray ({ "Starter", "Kb" }));     // All presets: no bank
    }

    for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
        if (dir.getFileName() != "Starter")
            dir.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }) && ug::Settings::favourites().isEmpty());
}

// ---- a failed write is reported, and a failed rename leaves the preset as it was (refactoring pass, phase 2) ----------------------
void testPersistenceFailures (const TestEnv& env)
{
    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();
    const auto names = [] (const juce::String& bank)
    {
        juce::StringArray list;
        if (const auto info = Lib::scanBank (bank))
            for (const auto& preset : info->presets)
                list.add (preset.ref.name);
        return list;
    };

    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);

    CHECK (Lib::createBank ("Txn"));
    CHECK (Lib::save ({ "Txn", "A" }, values) && Lib::save ({ "Txn", "B" }, values) && Lib::save ({ "Txn", "C" }, values));
    CHECK (Lib::movePresetInOrder ({ "Txn", "C" }, -2) && names ("Txn") == juce::StringArray ({ "C", "A", "B" }));   // the order is in bank.json now

    const auto folder = root.getChildFile ("Txn");
    const auto bankFile = folder.getChildFile ("bank.json"), fileA = folder.getChildFile ("A.ugpreset"), fileA2 = folder.getChildFile ("A2.ugpreset");
    CHECK (bankFile.existsAsFile());
    const auto bankBefore = bankFile.loadFileAsString(), presetBefore = fileA.loadFileAsString();

    // the order cannot be written: nothing changes
    CHECK (bankFile.setReadOnly (true));
    CHECK (! Lib::rename ({ "Txn", "A" }, "A2"));
    CHECK (fileA.existsAsFile() && ! fileA2.exists() && fileA.loadFileAsString() == presetBefore && names ("Txn") == juce::StringArray ({ "C", "A", "B" }));
    CHECK (bankFile.setReadOnly (false) && bankFile.loadFileAsString() == bankBefore);

    // the preset cannot be rewritten under its new name: the file name goes back, and so does the order
    CHECK (fileA.setReadOnly (true));
    CHECK (! Lib::rename ({ "Txn", "A" }, "A2"));
    CHECK (fileA.existsAsFile() && ! fileA2.exists() && names ("Txn") == juce::StringArray ({ "C", "A", "B" }) && bankFile.loadFileAsString() == bankBefore);
    CHECK (fileA.setReadOnly (false) && fileA.loadFileAsString() == presetBefore);

    // with nothing in the way it works, and the preset keeps its place
    CHECK (Lib::rename ({ "Txn", "A" }, "A2") && names ("Txn") == juce::StringArray ({ "C", "A2", "B" }));

    // installing presets when the bank's order cannot be written: the presets are there, and the caller is told
    ug::PresetLibrary::Bundle bundle;
    bundle.name = "Txn";
    bundle.revision = 1;
    ug::PresetInfo extra;
    extra.ref = { "Txn", "D" };
    extra.values = values;
    bundle.presets.push_back (extra);

    bool orderSaved = true;
    CHECK (bankFile.setReadOnly (true));
    CHECK (Lib::installBundle (bundle, "Txn", false, &orderSaved) == 1 && ! orderSaved && Lib::exists ({ "Txn", "D" }));
    CHECK (bankFile.setReadOnly (false));

    bundle.presets.front().ref.name = "E";
    CHECK (Lib::installBundle (bundle, "Txn", false, &orderSaved) == 1 && orderSaved && names ("Txn").indexOf ("E") == 3);

    // the settings file cannot be written (its folder is a file): the setting is used all the same, the failure is known, and the report says so
    {
        const auto blocker = env.settingsFile.getSiblingFile ("ug_blocker_" + uniqueSuffix());
        CHECK (blocker.replaceWithText ("x"));
        ug::Settings::setFileOverride (blocker.getChildFile ("settings.xml"));
        CHECK (! ug::Settings::lastSaveFailed());

        UltraGateAudioProcessor proc;
        CHECK (! ug::report::build (proc)["options"]["user"].hasProperty ("settingsSaveFailed"));

        ug::Settings::setHighContrast (true);
        CHECK (ug::Settings::lastSaveFailed() && ug::Settings::highContrast());
        CHECK (static_cast<bool> (ug::report::build (proc)["options"]["user"]["settingsSaveFailed"]));

        ug::Settings::setFileOverride (env.settingsFile);   // the real (temporary) file again; the cache is forgotten
        CHECK (! ug::Settings::lastSaveFailed());
        ug::Settings::setBeatDividers (ug::Settings::beatDividers());   // a save that works
        CHECK (! ug::Settings::lastSaveFailed());
        blocker.deleteFile();
    }

    folder.deleteRecursively();
    CHECK (Lib::listBanks() == juce::StringArray ({ "Starter" }));
}

} // namespace

void runPresetLibraryTests (const TestEnv& env)
{
    testPresetLibraryFormats (env);
    testProcessorPresetsAndPrograms (env);
    testSavingInitAndPresetInfo (env);
    testBankOperations (env);
    testSharingImportExport (env);
    testFavouritesFiltersIdRepair (env);
    testOrderAndBankNotes (env);
    testDraggingRowsAndUndo (env);
    testKeepMyPatternsAndScanCache (env);
    testFavouritesOfGonePresets (env);
    testPersistenceFailures (env);
}
} // namespace ugtest
