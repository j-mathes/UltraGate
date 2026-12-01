// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- Macros (0.41.0): the layer, the parameters, the audio, presets, sessions and undo ---------------------------------------------------
void testMacrosEngineAndState (const TestEnv&)
{
    namespace M = ug::macros;
    const auto stored = [] { std::array<float, ug::kNumParams> v {}; for (int i = 0; i < ug::kNumParams; ++i) v[static_cast<size_t> (i)] = ug::defaultValue (i); return v; };

    // which controls a macro can drive
    CHECK (M::isTarget (ug::idx::attack) && M::isTarget (ug::idx::decay) && M::isTarget (ug::idx::shuffle) && M::isTarget (ug::idx::gateGain));
    CHECK (M::isTarget (ug::idx::chain (0, ug::idx::filterCutoff)) && M::isTarget (ug::idx::chain (1, ug::idx::eqDrive)) && M::isTarget (ug::idx::chain (1, ug::idx::chanPan)));
    CHECK (! M::isTarget (ug::idx::chain (0, ug::idx::delayTime)) && ! M::isTarget (ug::idx::chain (1, ug::idx::chanLfoRate)) && ! M::isTarget (ug::idx::chain (0, ug::idx::filterType)));
    CHECK (! M::isTarget (ug::idx::fxOn (0, ug::idx::fxDelay)) && ! M::isTarget (ug::idx::patternStep (1, 1)) && ! M::isTarget (ug::idx::macro (1)) && ! M::isTarget (ug::idx::stepSize)
           && ! M::isTarget (-1) && ! M::isTarget (ug::kNumParams));

    // the arithmetic: stored + amount * macro, kept in 0..1; a macro at 0 changes nothing
    CHECK (std::abs (M::effective (0.3f, 0.5f, 1.0f) - 0.8f) < 1.0e-6f && std::abs (M::effective (0.3f, 0.5f, 0.5f) - 0.55f) < 1.0e-6f);
    CHECK (M::effective (0.9f, 0.5f, 1.0f) == 1.0f && M::effective (0.2f, -0.5f, 1.0f) == 0.0f && M::effective (0.37f, -0.9f, 0.0f) == 0.37f);
    CHECK (std::abs (M::defaultAmount (0.3f) - 0.7f) < 1.0e-6f && std::abs (M::defaultAmount (0.5f) - 0.5f) < 1.0e-6f && std::abs (M::defaultAmount (0.8f) + 0.8f) < 1.0e-6f);
    CHECK (M::effective (0.3f, M::defaultAmount (0.3f), 1.0f) == 1.0f && M::effective (0.8f, M::defaultAmount (0.8f), 1.0f) == 0.0f);   // the far end of the travel

    // assigning: one macro for a control, a new assignment replaces, what is not a control or a macro is refused, the amount is limited
    {
        ug::MacroLayer layer;
        CHECK (layer.isEmpty() && layer.find (ug::idx::decay) == nullptr);
        CHECK (M::assign (layer, ug::idx::decay, 2, 0.4f) && layer.assignments.size() == 1 && layer.find (ug::idx::decay)->macro == 2 && layer.countFor (2) == 1);
        CHECK (M::assign (layer, ug::idx::decay, 5, -0.25f) && layer.assignments.size() == 1 && layer.find (ug::idx::decay)->macro == 5 && layer.find (ug::idx::decay)->amount == -0.25f);
        CHECK (M::assign (layer, ug::idx::shuffle, 5, 3.0f) && layer.find (ug::idx::shuffle)->amount == 1.0f && layer.countFor (5) == 2);
        CHECK (! M::assign (layer, ug::idx::stepSize, 0, 0.5f) && ! M::assign (layer, ug::idx::decay, 8, 0.5f) && ! M::assign (layer, ug::idx::decay, -1, 0.5f) && layer.assignments.size() == 2);
        CHECK (M::unassign (layer, ug::idx::decay) && ! M::unassign (layer, ug::idx::decay) && layer.assignments.size() == 1);
        CHECK (M::assign (layer, ug::idx::attack, 5, 0.1f) && M::clearMacro (layer, 5) && layer.assignments.empty() && ! M::clearMacro (layer, 5));

        // names: the default, a name of one's own, trimmed and limited
        CHECK (M::displayName (layer, 2) == "Macro 3" && M::defaultName (0) == "Macro 1" && M::displayName (layer, 9).isEmpty());
        layer.names[2] = "Wobble";
        CHECK (M::displayName (layer, 2) == "Wobble" && ! layer.isEmpty());
        CHECK (M::cleanName ("  Wobble  ") == "Wobble" && M::cleanName (juce::String::repeatedString ("x", 40)).length() == M::kMaxNameLength);
    }

    // the default set: eight macros, each with one control, the amounts that take the control to the far end of its travel
    {
        const auto values = stored();
        const auto layer = M::defaultLayer (values);
        bool ok = layer.assignments.size() == static_cast<size_t> (ug::kNumMacros);
        for (int m = 0; m < ug::kNumMacros; ++m)
        {
            const auto* a = layer.find (M::defaultTargets()[static_cast<size_t> (m)]);
            ok = ok && a != nullptr && a->macro == m && layer.countFor (m) == 1 && layer.names[static_cast<size_t> (m)].isNotEmpty()
                 && M::isTarget (a->param) && a->amount == M::defaultAmount (values[static_cast<size_t> (a->param)]);
        }
        CHECK (ok && layer.names[0] == "Decay" && layer.names[7] == "Gain" && M::describeTargets (layer, 2) == "Ch1 Filter Cutoff");
        CHECK (M::describeTargets (ug::MacroLayer(), 0) == "nothing yet");

        auto many = layer;
        for (const int p : { ug::idx::attack, ug::idx::chain (0, ug::idx::modRate), ug::idx::chain (0, ug::idx::modDepth), ug::idx::chain (0, ug::idx::eqMid), ug::idx::chain (0, ug::idx::eqBass) })
            M::assign (many, p, 0, 0.2f);
        CHECK (M::describeTargets (many, 0, 3).endsWith ("and 3 more") && M::describeTargets (many, 0, 3).startsWith ("Gate Decay, "));
    }

    // what the preset file keeps: nothing for an empty layer, and what is valid of the rest
    {
        CHECK (M::toVar (ug::MacroLayer()).isVoid());

        auto layer = M::defaultLayer (stored());
        layer.names[3] = "Bite";
        const auto text = juce::JSON::toString (M::toVar (layer), true);
        ug::MacroLayer back;
        CHECK (M::fromVar (juce::JSON::parse (text), back) && back == layer && back.names[3] == "Bite");

        ug::MacroLayer onlyNames;
        onlyNames.names[1] = "Only";
        ug::MacroLayer namesBack;
        CHECK (M::fromVar (M::toVar (onlyNames), namesBack) && namesBack == onlyNames);

        // a damaged block gives what is valid: unknown controls, controls that are not targets, macros out of range, a second assignment of a control, a bad amount
        ug::MacroLayer repaired;
        CHECK (M::fromVar (juce::JSON::parse ("{\"names\":[\"A\", 5, \"" + juce::String::repeatedString ("y", 30) + "\"],\"assignments\":["
                                               "{\"param\":\"p043\",\"macro\":2,\"amount\":0.5},{\"param\":\"p043\",\"macro\":3,\"amount\":0.1},"
                                               "{\"param\":\"p113\",\"macro\":1,\"amount\":0.5},{\"param\":\"pxyz\",\"macro\":1,\"amount\":0.5},"
                                               "{\"param\":\"p044\",\"macro\":10,\"amount\":0.5},{\"param\":\"p044\",\"macro\":1,\"amount\":9},"
                                               "{\"param\":\"p045\",\"macro\":1},{\"macro\":1,\"amount\":0.5}]}"), repaired));
        CHECK (repaired.assignments.size() == 2 && repaired.find (ug::idx::decay)->macro == 1 && repaired.find (ug::idx::decay)->amount == 0.5f
               && repaired.find (ug::idx::shuffle)->macro == 0 && repaired.find (ug::idx::shuffle)->amount == 1.0f);
        CHECK (repaired.names[0] == "A" && repaired.names[1].isEmpty() && repaired.names[2].length() == M::kMaxNameLength);
        CHECK (! M::fromVar (juce::var ("text"), repaired) && repaired.isEmpty());
    }
}

void testMacrosInPlugin (const TestEnv& env)
{
    const auto& presetFolder = env.presetFolder;

    // the macros in the plug-in, in their own preset library so that nothing else is touched
    const auto previousFolder = ug::PresetLibrary::getFolder();
    const auto folder = presetFolder.getSiblingFile (presetFolder.getFileName() + "_macros");
    folder.deleteRecursively();
    ug::PresetLibrary::setFolderOverride (folder);
    ug::PresetLibrary::ensureFolder();

    namespace M = ug::macros;
    const int gain = ug::idx::gateGain, cutoff = ug::idx::chain (0, ug::idx::filterCutoff), delayTime = ug::idx::chain (0, ug::idx::delayTime);

    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);

    CHECK (proc.getMacroLayer().isEmpty() && proc.getMacroOf (gain) == -1 && ! proc.isProgramModified());
    CHECK (proc.getEffectiveValue (gain) == getParam (proc, gain));

    // assigning: the default amount goes to the far end, the control and the layer follow, one undo step, and the preset is modified
    const float storedGain = getParam (proc, gain);
    const auto steps = proc.undoHistory.getUndoNames().size();
    CHECK (proc.assignMacro (gain, 0) && proc.getMacroOf (gain) == 0 && proc.getMacroLayer().find (gain)->amount == M::defaultAmount (storedGain));
    CHECK (proc.undoHistory.getUndoNames().size() == steps + 1 && proc.undoHistory.getUndoNames()[0].startsWith ("Assign Gate Gain") && proc.isProgramModified());
    CHECK (! proc.assignMacro (delayTime, 0) && ! proc.assignMacro (ug::idx::stepSize, 0) && ! proc.assignMacro (gain, 8) && proc.undoHistory.getUndoNames().size() == steps + 1);
    const auto afterAssign = proc.undoHistory.getUndoNames().size();   // assigning the same again changes nothing and records nothing
    CHECK (! proc.assignMacro (gain, 0) && proc.undoHistory.getUndoNames().size() == afterAssign);

    // the macro at 0 changes nothing; at 1 the control is where the amount takes it; the stored value does not move
    CHECK (proc.getEffectiveValue (gain) == storedGain);
    setParam (proc, ug::idx::macro (1), 0.5f);
    CHECK (std::abs (proc.getEffectiveValue (gain) - M::effective (storedGain, proc.getMacroLayer().find (gain)->amount, 0.5f)) < 1.0e-5f && getParam (proc, gain) == storedGain);
    setParam (proc, ug::idx::macro (1), 1.0f);
    CHECK (proc.getEffectiveValue (gain) == M::effective (storedGain, proc.getMacroLayer().find (gain)->amount, 1.0f) && proc.getEffectiveValue (cutoff) == getParam (proc, cutoff));

    // undo and redo of the layer
    setParam (proc, ug::idx::macro (1), 0.0f);
    CHECK (proc.undoHistory.undo() && proc.getMacroLayer().isEmpty() && proc.getMacroOf (gain) == -1 && ! proc.isProgramModified());
    CHECK (proc.undoHistory.redo() && proc.getMacroOf (gain) == 0 && proc.isProgramModified());
    CHECK (proc.getMacroLayer().find (gain)->amount == M::defaultAmount (storedGain));

    // the range, the name, removing, the default set and clearing: each one undo step, and no change is recorded for what is not a change
    {
        const float range = 0.3f;
        CHECK (proc.setMacroAmount (gain, range) && proc.getMacroLayer().find (gain)->amount == range && ! proc.setMacroAmount (gain, range) && ! proc.setMacroAmount (cutoff, 0.3f));
        CHECK (proc.renameMacro (0, "  Level  ") && proc.getMacroLayer().names[0] == "Level" && ! proc.renameMacro (0, "Level") && ! proc.renameMacro (9, "x"));
        CHECK (proc.renameMacro (0, "Macro 1") && proc.getMacroLayer().names[0].isEmpty());   // the default name is not stored
        CHECK (proc.unassignMacro (gain) && proc.getMacroOf (gain) == -1 && ! proc.unassignMacro (gain) && proc.getMacroLayer().isEmpty());
        CHECK (proc.applyDefaultMacros() && proc.getMacroLayer().assignments.size() == static_cast<size_t> (ug::kNumMacros) && proc.getMacroOf (ug::idx::decay) == 0 && proc.getMacroOf (gain) == 7);
        CHECK (! proc.applyDefaultMacros() && proc.clearMacros() && proc.getMacroLayer().isEmpty() && proc.getMacroOf (ug::idx::decay) == -1 && ! proc.clearMacros());
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer().assignments.size() == static_cast<size_t> (ug::kNumMacros));
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer().isEmpty());   // back to before the default set (the gain's macro was removed before it)
    }

    // the sound: a macro that drives the gate gain is silent at 1 when its amount takes the gain to 0, and a macro at 0 sounds as if there were none
    {
        allFxOff (proc);   // only the gate is heard
        const auto level = [&] { run (proc, playHead, 0.0, 8.0); return run (proc, playHead, 0.0, 8.0).maxAbs; };   // the second run: the smoothing is over
        const float plain = level();
        CHECK (plain > 0.05f);

        CHECK (proc.assignMacro (gain, 0));
        proc.setMacroAmount (gain, -getParam (proc, gain));   // (a no-op when the default amount already is this)
        CHECK (proc.getMacroLayer().find (gain)->amount == -getParam (proc, gain));
        setParam (proc, ug::idx::macro (1), 0.0f);
        CHECK (std::abs (level() - plain) < 1.0e-4f);
        setParam (proc, ug::idx::macro (1), 1.0f);
        CHECK (level() < 1.0e-3f);
        setParam (proc, ug::idx::macro (1), 0.5f);
        const float half = level();
        CHECK (half > 0.3f * plain && half < 0.7f * plain);

        CHECK (proc.unassignMacro (gain));   // without the macro the control is the stored value again, whatever the macro is
        CHECK (std::abs (level() - plain) < 1.0e-4f);
        setParam (proc, ug::idx::macro (1), 0.0f);
    }

    // a preset keeps the layer and the macro values; a preset without them clears them; the file has a block only when there is something to keep
    {
        CHECK (proc.applyDefaultMacros());
        proc.renameMacro (1, "Chop");
        setParam (proc, ug::idx::macro (3), 0.75f);
        const auto layer = proc.getMacroLayer();

        CHECK (proc.savePreset ({ "Macros", "Layered" }) && proc.getActivePreset().name == "Layered" && ! proc.isProgramModified());
        ug::PresetInfo info;
        CHECK (ug::PresetLibrary::load ({ "Macros", "Layered" }, info) && info.macroLayer == layer && std::abs (info.values[static_cast<size_t> (ug::idx::macro (3))] - 0.75f) < 1.0e-5f);

        const auto json = juce::JSON::parse (folder.getChildFile ("Macros").getChildFile ("Layered.ugpreset").loadFileAsString());
        CHECK (json.hasProperty ("macros") && static_cast<int> (json["version"]) == 2 && json["macros"]["assignments"].size() == ug::kNumMacros && json["macros"]["names"][1].toString() == "Chop");
        CHECK (json["params"].getDynamicObject()->hasProperty ("p376") && ! json["params"].getDynamicObject()->hasProperty ("p374"));   // only a macro that is not 0 is written

        // modified: a macro value, a name and an assignment each count
        CHECK (! proc.isProgramModified());
        setParam (proc, ug::idx::macro (3), 0.5f);
        CHECK (proc.isProgramModified());
        setParam (proc, ug::idx::macro (3), 0.75f);
        CHECK (! proc.isProgramModified() && proc.renameMacro (1, "Chip") && proc.isProgramModified() && proc.renameMacro (1, "Chop") && ! proc.isProgramModified());

        // another preset, with no macros: loading it clears the layer, and undoing the load brings it back
        proc.clearMacros();
        for (int m = 1; m <= ug::kNumMacros; ++m)
            setParam (proc, ug::idx::macro (m), 0.0f);
        CHECK (proc.savePreset ({ "Macros", "Plain" }));
        const auto plainJson = juce::JSON::parse (folder.getChildFile ("Macros").getChildFile ("Plain.ugpreset").loadFileAsString());
        CHECK (! plainJson.hasProperty ("macros") && ! plainJson["params"].getDynamicObject()->hasProperty ("p376"));

        CHECK (proc.loadPreset ({ "Macros", "Layered" }) && proc.getMacroLayer() == layer && getParam (proc, ug::idx::macro (3)) == 0.75f && ! proc.isProgramModified());
        CHECK (proc.getMacroOf (ug::idx::decay) == 0 && proc.getMacroOf (gain) == 7);
        CHECK (proc.loadPreset ({ "Macros", "Plain" }) && proc.getMacroLayer().isEmpty() && proc.getMacroOf (ug::idx::decay) == -1 && getParam (proc, ug::idx::macro (3)) == 0.0f);
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer() == layer && proc.getMacroOf (gain) == 7 && proc.getActivePreset().name == "Layered");
        CHECK (proc.undoHistory.redo() && proc.getMacroLayer().isEmpty());
        CHECK (proc.undoHistory.undo());

        // the undo list names the layer
        proc.clearMacros();
        const auto preview = proc.undoHistory.preview (true, 1);
        CHECK (preview.macroChanges && ug::describePreview (preview, true, 1, [] (int, float) { return juce::String ("x"); }).contains ("Macro names and assignments"));
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer() == layer);

        // INIT clears the layer (and the preset that was loaded)
        proc.initPreset();
        CHECK (proc.getMacroLayer().isEmpty() && getParam (proc, ug::idx::macro (3)) == 0.0f && ! proc.isProgramModified());
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer() == layer);
    }

    // a session keeps the layer (and a session without one has none)
    {
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        UltraGateAudioProcessor other;
        CHECK (other.getMacroLayer().isEmpty());
        other.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        CHECK (other.getMacroLayer() == proc.getMacroLayer() && other.getMacroOf (gain) == 7 && std::abs (getParam (other, ug::idx::macro (3)) - getParam (proc, ug::idx::macro (3))) < 1.0e-5f);

        proc.clearMacros();
        juce::MemoryBlock empty;
        proc.getStateInformation (empty);
        other.setStateInformation (empty.getData(), static_cast<int> (empty.getSize()));
        CHECK (other.getMacroLayer().isEmpty() && other.getMacroOf (gain) == -1);
        CHECK (proc.undoHistory.undo());
    }

    // the library keeps the layer through every way a preset is copied: rename, info, move, a copy in the new format, export and import, a bank, GENERATE BANK
    {
        const auto layer = proc.getMacroLayer();
        CHECK (proc.savePreset ({ "Macros", "Layered" }));
        CHECK (proc.renamePreset ({ "Macros", "Layered" }, "Renamed"));
        ug::PresetInfo info;
        CHECK (ug::PresetLibrary::load ({ "Macros", "Renamed" }, info) && info.macroLayer == layer);

        auto meta = info.meta;
        meta.description = "Changed";
        CHECK (proc.updatePresetInfo ({ "Macros", "Renamed" }, meta) && ug::PresetLibrary::load ({ "Macros", "Renamed" }, info) && info.macroLayer == layer && info.meta.description == "Changed");

        const auto copy = ug::PresetLibrary::saveAsNewFormat ({ "Macros", "Renamed" });
        ug::PresetInfo copied;
        CHECK (copy.has_value() && ug::PresetLibrary::load (*copy, copied) && copied.macroLayer == layer && copied.values == info.values);

        const auto share = folder.getSiblingFile (folder.getFileName() + "_share");
        share.deleteRecursively();
        share.createDirectory();
        CHECK (ug::PresetLibrary::exportPreset ({ "Macros", "Renamed" }, share.getChildFile ("One.ugpreset")) && ug::PresetLibrary::exportBank ("Macros", share.getChildFile ("All.ugbank")));
        ug::PresetLibrary::createBank ("Imported");
        CHECK (ug::PresetLibrary::importFile (share.getChildFile ("One.ugpreset"), "Imported").ok);
        ug::PresetInfo imported;
        CHECK (ug::PresetLibrary::load ({ "Imported", "One" }, imported) && imported.macroLayer == layer && imported.values == info.values);
        const auto bank = ug::PresetLibrary::importFile (share.getChildFile ("All.ugbank"), {});
        CHECK (bank.ok);
        ug::PresetInfo fromBank;
        CHECK (ug::PresetLibrary::load ({ bank.bank, "Renamed" }, fromBank) && fromBank.macroLayer == layer);
        share.deleteRecursively();

        // moving to another bank keeps it; a damaged block in a file leaves the preset loadable with no layer
        ug::PresetLibrary::createBank ("Elsewhere");
        const auto moved = ug::PresetLibrary::movePreset ({ "Macros", "Renamed" }, "Elsewhere");
        ug::PresetInfo movedInfo;
        CHECK (moved.has_value() && ug::PresetLibrary::load (*moved, movedInfo) && movedInfo.macroLayer == layer);

        const auto file = folder.getChildFile ("Elsewhere").getChildFile ("Renamed.ugpreset");
        auto text = file.loadFileAsString();
        auto json = juce::JSON::parse (text);
        json.getDynamicObject()->setProperty ("macros", "junk");
        file.replaceWithText (juce::JSON::toString (json));
        ug::PresetInfo damaged;
        CHECK (ug::PresetLibrary::load ({ "Elsewhere", "Renamed" }, damaged) && damaged.macroLayer.isEmpty() && damaged.values == info.values);

        // GENERATE BANK gives every preset of a batch the macros of the sound it started from
        ug::GenerateSource source;
        source.values = proc.currentValues();
        source.context = proc.randomizerContext();
        source.macroLayer = layer;
        ug::GenerateRequest request;
        request.prefix = "Spin";
        request.count = 3;
        request.startSeed = 11;
        const auto made = ug::generateBank (request, source);
        CHECK (made.ok);
        bool all = made.written == 3;
        if (const auto spun = ug::PresetLibrary::scanBank (made.bank))
            for (const auto& preset : spun->presets)
                all = all && preset.macroLayer == layer;
        CHECK (all);
    }

    // Mutate does not count a source that only differs in its macros as another sound
    {
        auto current = proc.currentValues();
        auto source = current;
        source[static_cast<size_t> (ug::idx::macro (2))] = 0.9f;
        ug::RandomizerOptions options;
        options.seed = 5;
        options.amount = 1.0f;
        ug::MutateReport report;
        const auto result = ug::mutate (current, proc.randomizerContext(), { source }, options, {}, &report);
        CHECK (report.usable == 0 && result == current);
        source[static_cast<size_t> (ug::idx::decay)] = source[static_cast<size_t> (ug::idx::decay)] > 0.5f ? 0.1f : 0.9f;
        ug::mutate (current, proc.randomizerContext(), { source }, options, {}, &report);
        CHECK (report.usable == 1);
    }

    ug::PresetLibrary::setFolderOverride (previousFolder);
    folder.deleteRecursively();
}

// ---- the macro strip and assigning, in a real editor (0.41.0) --------------------------------------------------------------------------
void testMacroStripEditor (const TestEnv&)
{
    namespace M = ug::macros;
    const std::function<ug::MacroStrip* (juce::Component&)> findStrip = [&findStrip] (juce::Component& root) -> ug::MacroStrip*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* strip = dynamic_cast<ug::MacroStrip*> (child))
                return strip;
            if (auto* found = findStrip (*child))
                return found;
        }
        return nullptr;
    };
    const std::function<ug::LabeledKnob* (juce::Component&, const juce::String&)> findKnob = [&findKnob] (juce::Component& root, const juce::String& title) -> ug::LabeledKnob*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* knob = dynamic_cast<ug::LabeledKnob*> (child))
                if (knob->getFullName() == title)
                    return knob;
            if (auto* found = findKnob (*child, title))
                return found;
        }
        return nullptr;
    };

    UltraGateAudioProcessor host;
    host.prepareToPlay (kSampleRate, kBlock);
    auto editor = openEditor (host);

    auto* strip = findStrip (*editor);
    auto* attack = findKnob (*editor, "Gate Attack");
    auto* decay = findKnob (*editor, "Gate Decay");
    auto* gain = findKnob (*editor, "Gate Gain");
    auto* delayTime = findKnob (*editor, "Ch1 Delay Time");
    CHECK (strip != nullptr && attack != nullptr && decay != nullptr && gain != nullptr && delayTime != nullptr);

    if (strip != nullptr && attack != nullptr && decay != nullptr && gain != nullptr && delayTime != nullptr)
    {
        // where it is: on the page, in the band under the chains, clear of the transport row
        CHECK (strip->getBounds() == ug::layout::macroStrip() && strip->isVisible());
        CHECK (strip->getNameText (0) == "Macro 1" && strip->getNameText (7) == "Macro 8" && strip->getCountText (0) == "no controls" && ! strip->isArmed (0));
        CHECK (attack->getMacroInfo().macro == -1 && gain->getMacroInfo().macro == -1);

        // a dial is the macro's parameter, both ways
        strip->getDial (2).setValue (0.6, juce::sendNotificationSync);
        CHECK (std::abs (getParam (host, ug::idx::macro (3)) - 0.6f) < 1.0e-4f);
        setParam (host, ug::idx::macro (3), 0.25f);
        eventually ([&]
        {
            CHECK (std::abs (strip->getDial (2).getValue() - 0.25) < 1.0e-4);
        });
        setParam (host, ug::idx::macro (3), 0.0f);

        // the default set shows in the strip and on the knobs: names, counts, the badge and the range
        CHECK (host.applyDefaultMacros());
        eventually ([&]
        {
            CHECK (strip->getNameText (0) == "Decay" && strip->getNameText (7) == "Gain" && strip->getCountText (0) == "1 control" && strip->getCountText (4) == "1 control");
            CHECK (decay->getMacroInfo().macro == 0 && gain->getMacroInfo().macro == 7 && attack->getMacroInfo().macro == -1);
            CHECK (decay->getMacroInfo().amount == host.getMacroLayer().find (ug::idx::decay)->amount && std::abs (decay->getMacroInfo().effective - getParam (host, ug::idx::decay)) < 1.0e-5f);
        });
        setParam (host, ug::idx::macro (1), 1.0f);   // the marker follows the macro, the knob keeps its stored value
        eventually ([&]
        {
            CHECK (std::abs (decay->getMacroInfo().effective - host.getEffectiveValue (ug::idx::decay)) < 1.0e-5f && decay->getMacroInfo().effective != getParam (host, ug::idx::decay));
        });
        setParam (host, ug::idx::macro (1), 0.0f);
        CHECK (host.clearMacros());
        eventually ([&]
        {
            CHECK (strip->getNameText (0) == "Macro 1" && decay->getMacroInfo().macro == -1);
        });

        // assigning: click the name, then the knobs
        const auto* kslider = dynamic_cast<ug::KnobSlider*> (&attack->getSlider());
        CHECK (kslider != nullptr && ! kslider->interceptMouseDown() && ! attack->onAssignClick());   // not armed: a click is a drag
        strip->clickName (2);
        eventually ([&]
        {
            CHECK (strip->isArmed (2) && ! strip->isArmed (1) && strip->getCountText (2) == "click controls");
            CHECK (kslider != nullptr && kslider->interceptMouseDown() && host.getMacroOf (ug::idx::attack) == 2);   // a left click on the knob is the assigning click
            CHECK (decay->onAssignClick() && host.getMacroOf (ug::idx::decay) == 2);
        });
        eventually ([&]
        {
            CHECK (attack->getMacroInfo().macro == 2 && attack->getMacroInfo().highlighted && decay->getMacroInfo().highlighted && strip->getCountText (2) == "click controls");
        });

        CHECK (attack->onAssignClick() && host.getMacroOf (ug::idx::attack) == -1 && host.getMacroLayer().assignments.size() == 1);   // a second click takes it away
        const auto layerBefore = host.getMacroLayer();
        CHECK (delayTime->onAssignClick() && host.getMacroLayer() == layerBefore);                                                       // a control that cannot be driven: the click is used, nothing changes

        // another macro can take a control; arming another macro moves the arming
        strip->clickName (4);
        eventually ([&]
        {
            CHECK (strip->isArmed (4) && ! strip->isArmed (2) && decay->onAssignClick() && host.getMacroOf (ug::idx::decay) == 4);
        });
        eventually ([&]
        {
            CHECK (decay->getMacroInfo().macro == 4 && strip->getCountText (4) == "click controls");
        });

        // Escape stops (the first press), and a click is then a drag again
        CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
        eventually ([&]
        {
            CHECK (! strip->isArmed (4) && ! kslider->interceptMouseDown() && ! decay->onAssignClick() && strip->getCountText (4) == "1 control");
        });
        CHECK (! editor->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
        strip->clickName (1);
        strip->clickName (1);
        pump (100);
        CHECK (! strip->isArmed (1));

        // every one of those was an undo step, and the preset shows as modified
        CHECK (host.isProgramModified() && host.undoHistory.getUndoNames()[0].startsWith ("Assign Gate Decay"));

        // renaming
        const auto steps = host.undoHistory.getUndoNames().size();
        strip->beginRename (1);
        CHECK (strip->isRenaming (1));
        strip->commitRename (1, "  Chop  ");
        eventually ([&]
        {
            CHECK (! strip->isRenaming (1) && strip->getNameText (1) == "Chop" && host.getMacroLayer().names[1] == "Chop" && host.undoHistory.getUndoNames().size() == steps + 1);
        });
        strip->commitRename (1, "Macro 2");
        eventually ([&]
        {
            CHECK (strip->getNameText (1) == "Macro 2" && host.getMacroLayer().names[1].isEmpty());
        });

        // the right-click menu of a knob: nothing for a control that cannot be driven; for one that can: the macros, and with a macro the range and removing
        {
            const auto itemsOf = [] (const juce::PopupMenu& menu)
            {
                std::vector<std::pair<juce::String, std::function<void()>>> items;
                juce::PopupMenu::MenuItemIterator it (menu);
                while (it.next())
                    if (! it.getItem().isSeparator)
                        items.emplace_back (it.getItem().text, it.getItem().action);
                return items;
            };

            juce::PopupMenu none;
            delayTime->extendContextMenu (none);
            CHECK (itemsOf (none).empty());

            host.clearMacros();
            juce::PopupMenu plain;
            attack->extendContextMenu (plain);
            const auto plainItems = itemsOf (plain);
            CHECK (plainItems.size() == 1 && plainItems[0].first == "Assign to macro");

            int submenuItems = 0;
            juce::PopupMenu::MenuItemIterator it (plain);
            while (it.next())
                if (it.getItem().subMenu != nullptr)
                {
                    const auto subs = itemsOf (*it.getItem().subMenu);
                    submenuItems = static_cast<int> (subs.size());
                    CHECK (subs.size() == 8 && subs[3].first == "4   Macro 4");
                    subs[3].second();   // choose macro 4
                }
            CHECK (submenuItems == 8 && host.getMacroOf (ug::idx::attack) == 3);

            juce::PopupMenu driven;
            attack->extendContextMenu (driven);
            const auto drivenItems = itemsOf (driven);
            CHECK (drivenItems.size() == 3 && drivenItems[1].first == "Set the range of Macro 4..." && drivenItems[2].first == "Remove Macro 4 from this control");
            drivenItems[2].second();
            CHECK (host.getMacroOf (ug::idx::attack) == -1);
        }

        // a macro's range is one undo step however far it is dragged (the preview moves the sound without recording)
        {
            CHECK (host.assignMacro (ug::idx::attack, 0));
            const auto start = host.getMacroLayer();
            const auto stepsBefore = host.undoHistory.getUndoNames().size();
            auto layer = start;
            for (const float a : { 0.1f, 0.3f, -0.2f, 0.45f })
            {
                M::assign (layer, ug::idx::attack, 0, a);
                host.previewMacroLayer (layer);
                CHECK (host.getMacroLayer().find (ug::idx::attack)->amount == a && host.undoHistory.getUndoNames().size() == stepsBefore);
            }
            host.previewMacroLayer (start);
            CHECK (host.setMacroLayer (layer, "Macro range of Gate Attack") && host.undoHistory.getUndoNames().size() == stepsBefore + 1);
            CHECK (host.undoHistory.undo() && host.getMacroLayer() == start && host.undoHistory.redo() && host.getMacroLayer() == layer);
        }

        // a pattern of more than 16 steps makes the page taller: the strip moves with the rows, like the transport row
        setParam (host, ug::idx::lengthMode, 1.0f);
        setParam (host, ug::idx::patternLength, ug::encodePatternLength (24));
        eventually ([&]
        {
            CHECK (strip->getY() == ug::layout::macroStrip().getY() + ug::layout::kSecondRowExtra);
        });
        setParam (host, ug::idx::lengthMode, 0.0f);
        eventually ([&]
        {
            CHECK (strip->getY() == ug::layout::macroStrip().getY());
        });
    }
}

// ---- the morph (0.42.0): the arithmetic, the snapshots, the processor, the audio, presets, sessions and undo ---------------------------------
void testMorphEngine (const TestEnv&)
{
    namespace Mo = ug::morph;
    const std::array<float, ug::kNumMacros> zeroSnap {};

    // the weights: they add up to 1, a corner counts fully at itself, the middle counts all four alike, and the place is limited to the pad
    {
        bool sum = true, nonNegative = true;
        for (int i = 0; i <= 20; ++i)
            for (int j = 0; j <= 20; ++j)
            {
                const auto w = Mo::weights (static_cast<float> (i) / 20.0f, static_cast<float> (j) / 20.0f);
                sum = sum && std::abs (w[0] + w[1] + w[2] + w[3] - 1.0f) < 1.0e-5f;
                nonNegative = nonNegative && w[0] >= 0.0f && w[1] >= 0.0f && w[2] >= 0.0f && w[3] >= 0.0f;
            }
        CHECK (sum && nonNegative);

        for (int c = 0; c < ug::kNumCorners; ++c)
        {
            const auto w = Mo::weights (Mo::cornerX (c), Mo::cornerY (c));
            CHECK (w[static_cast<size_t> (c)] == 1.0f && w[0] + w[1] + w[2] + w[3] == 1.0f);
        }

        const auto middle = Mo::weights (0.5f, 0.5f);
        CHECK (middle[0] == 0.25f && middle[1] == 0.25f && middle[2] == 0.25f && middle[3] == 0.25f);
        CHECK (Mo::weights (-3.0f, 9.0f) == Mo::weights (0.0f, 1.0f) && Mo::weights (std::nanf (""), 0.5f) == Mo::weights (0.0f, 0.5f));
        CHECK (Mo::cornerX (0) == 0.0f && Mo::cornerX (1) == 1.0f && Mo::cornerY (1) == 0.0f && Mo::cornerY (2) == 1.0f && Mo::cornerX (3) == 1.0f && Mo::cornerY (3) == 1.0f);
    }

    // the blend: the snapshot at a corner, the mean in the middle, along an edge only the two corners of that edge
    {
        ug::MorphSettings m;
        m.snapshot[0][2] = 0.2f; m.snapshot[1][2] = 0.6f; m.snapshot[2][2] = 1.0f; m.snapshot[3][2] = 0.0f;
        CHECK (Mo::blend (m, 2, 0.0f, 0.0f) == 0.2f && Mo::blend (m, 2, 1.0f, 0.0f) == 0.6f && Mo::blend (m, 2, 0.0f, 1.0f) == 1.0f && Mo::blend (m, 2, 1.0f, 1.0f) == 0.0f);
        CHECK (std::abs (Mo::blend (m, 2, 0.5f, 0.5f) - 0.45f) < 1.0e-6f && std::abs (Mo::blend (m, 2, 0.5f, 0.0f) - 0.4f) < 1.0e-6f && std::abs (Mo::blend (m, 2, 0.0f, 0.25f) - 0.4f) < 1.0e-6f);
        CHECK (Mo::blend (m, 0, 0.3f, 0.7f) == 0.0f && Mo::blend (m, -1, 0.5f, 0.5f) == 0.0f && Mo::blend (m, 8, 0.5f, 0.5f) == 0.0f);
        CHECK (! m.drives (2) && ! m.drives (-1));
        m.enabled = true;
        CHECK (m.drives (2) && m.drives (7) && ! m.drives (8));
        m.mask &= ~(1u << 2);
        CHECK (! m.drives (2) && m.drives (3));
    }

    // snapshots: random ones are made from the seed (the same seed, the same values; another corner or seed, others), stored ones are limited, clearing, a bad corner is refused
    {
        ug::MorphSettings a, b, c;
        Mo::randomise (a, 1, 77);
        Mo::randomise (b, 1, 77);
        Mo::randomise (c, 1, 78);
        bool inRange = true, spread = false;
        for (int m = 0; m < ug::kNumMacros; ++m)
        {
            inRange = inRange && a.snapshot[1][static_cast<size_t> (m)] >= 0.0f && a.snapshot[1][static_cast<size_t> (m)] < 1.0f;
            spread = spread || std::abs (a.snapshot[1][static_cast<size_t> (m)] - a.snapshot[1][0]) > 0.05f;
        }
        CHECK (a == b && a != c && inRange && spread && a.snapshot[0] == zeroSnap);   // (only the chosen corner changes)
        ug::MorphSettings d;
        Mo::randomise (d, 2, 77);
        CHECK (d.snapshot[2] != a.snapshot[1]);   // another corner: other values from the same seed

        std::array<float, ug::kNumMacros> values { 0.1f, -2.0f, 3.0f, 0.5f, 0.0f, 1.0f, 0.25f, std::nanf ("") };
        values[7] = 0.9f;
        Mo::store (a, 3, values);
        CHECK (a.snapshot[3][0] == 0.1f && a.snapshot[3][1] == 0.0f && a.snapshot[3][2] == 1.0f && a.snapshot[3][7] == 0.9f);
        const auto before = a;
        Mo::randomise (a, 4, 1);
        Mo::randomise (a, -1, 1);
        Mo::store (a, 9, values);
        CHECK (a == before);
        Mo::clearSnapshots (a);
        CHECK (a.snapshot == ug::MorphSettings().snapshot && a.isDefault());
    }

    // the layer keeps it, and a default morph is not written at all
    {
        ug::MacroLayer layer;
        CHECK (layer.isEmpty() && ug::macros::toVar (layer).isVoid() && layer.morph.isDefault());
        layer.morph.enabled = true;
        CHECK (! layer.isEmpty() && ! layer.morph.isDefault());
        layer.morph.mask = 0b10100101u;
        Mo::randomise (layer.morph, 0, 5);
        Mo::randomise (layer.morph, 3, 6);

        ug::MacroLayer back;
        CHECK (ug::macros::fromVar (juce::JSON::parse (juce::JSON::toString (ug::macros::toVar (layer), true)), back));
        bool close = back.morph.enabled && back.morph.mask == layer.morph.mask;
        for (int c = 0; c < ug::kNumCorners; ++c)
            for (int m = 0; m < ug::kNumMacros; ++m)
                close = close && std::abs (back.morph.snapshot[static_cast<size_t> (c)][static_cast<size_t> (m)] - layer.morph.snapshot[static_cast<size_t> (c)][static_cast<size_t> (m)]) < 1.0e-4f;
        CHECK (close);

        ug::MacroLayer onlyMorph;
        onlyMorph.morph.snapshot[2][4] = 0.5f;   // a snapshot alone (nothing else in the layer) is kept too
        ug::MacroLayer onlyBack;
        CHECK (! onlyMorph.isEmpty() && ug::macros::fromVar (ug::macros::toVar (onlyMorph), onlyBack) && onlyBack.morph.snapshot[2][4] == 0.5f && ! onlyBack.morph.enabled && onlyBack.morph.mask == 255u);
        CHECK (! ug::macros::toVar (onlyMorph).getProperty ("morph", {}).getDynamicObject()->hasProperty ("mask"));   // every switch on is the default: not written

        // a damaged block gives what is valid
        ug::MacroLayer damaged;
        CHECK (ug::macros::fromVar (juce::JSON::parse ("{\"morph\":{\"enabled\":\"yes\",\"mask\":4095,\"snapshots\":[[0.5,\"x\",7,-3],[0.1],5,[1,1,1,1,1,1,1,1,0.9,0.9]]}}"), damaged));
        CHECK (! damaged.morph.enabled && damaged.morph.mask == 255u && damaged.morph.snapshot[0][0] == 0.5f && damaged.morph.snapshot[0][1] == 0.0f && damaged.morph.snapshot[0][2] == 1.0f
               && damaged.morph.snapshot[0][3] == 0.0f && damaged.morph.snapshot[1][0] == 0.1f && damaged.morph.snapshot[3][0] == 1.0f && damaged.morph.snapshot[2][0] == 0.0f);
        ug::MacroLayer junk;
        CHECK (ug::macros::fromVar (juce::JSON::parse ("{\"morph\":\"nonsense\"}"), junk) && junk.morph.isDefault());
    }
}

void testMorphInPlugin (const TestEnv& env)
{
    const auto& presetFolder = env.presetFolder;

    // the morph in the plug-in, in its own preset library
    const auto previousFolder = ug::PresetLibrary::getFolder();
    const auto folder = presetFolder.getSiblingFile (presetFolder.getFileName() + "_morph");
    folder.deleteRecursively();
    ug::PresetLibrary::setFolderOverride (folder);
    ug::PresetLibrary::ensureFolder();

    namespace M = ug::macros;
    const int gain = ug::idx::gateGain, decay = ug::idx::decay;
    const std::array<float, ug::kNumMacros> zeroSnap {};

    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);
    const auto values = [&proc] (int corner)
    {
        std::array<float, ug::kNumMacros> v {};
        for (int m = 0; m < ug::kNumMacros; ++m)
            v[static_cast<size_t> (m)] = proc.getMacroLayer().morph.snapshot[static_cast<size_t> (corner)][static_cast<size_t> (m)];
        return v;
    };

    // nothing is morphed by default: the puck is at the first corner, the dials are what the macros are
    CHECK (getParam (proc, ug::idx::puckX) == 0.0f && getParam (proc, ug::idx::puckY) == 0.0f && ! proc.getMacroLayer().morph.enabled);
    setParam (proc, ug::idx::macro (3), 0.4f);
    CHECK (proc.getMacroValue (2) == 0.4f && ! proc.isMacroMorphed (2) && proc.getMacroValue (0) == 0.0f);
    setParam (proc, ug::idx::macro (3), 0.0f);
    CHECK (! proc.isProgramModified());

    // a random snapshot: the same seed gives the same values, it switches the morph on, and it is one undo step
    const auto steps = proc.undoHistory.getUndoNames().size();
    CHECK (proc.randomizeSnapshot (1, 4242) && proc.getMacroLayer().morph.enabled && proc.undoHistory.getUndoNames().size() == steps + 1 && proc.undoHistory.getUndoNames()[0] == "Random snapshot 2");
    const auto second = values (1);
    CHECK (second != zeroSnap && values (0) == zeroSnap && proc.isProgramModified());
    CHECK (proc.undoHistory.undo() && ! proc.getMacroLayer().morph.enabled && values (1) == zeroSnap && ! proc.isProgramModified());
    CHECK (proc.randomizeSnapshot (1, 4242) && values (1) == second);
    CHECK (proc.randomizeSnapshot (1, 4243) && values (1) != second && proc.undoHistory.undo());
    CHECK (! proc.randomizeSnapshot (4) && ! proc.randomizeSnapshot (-1) && ! proc.captureSnapshot (4));
    CHECK (proc.randomizeSnapshot (0));   // a seed is made when none is given: two in a row differ
    const auto madeFirst = values (0);
    CHECK (proc.randomizeSnapshot (0) && values (0) != madeFirst);
    while (proc.undoHistory.canUndo())
        proc.undoHistory.undo();
    CHECK (proc.getMacroLayer().morph.isDefault());

    // the four corners: set them directly, then the macro is what the puck makes of them
    {
        auto layer = proc.getMacroLayer();
        layer.morph.enabled = true;
        layer.morph.snapshot[0][0] = 0.2f; layer.morph.snapshot[1][0] = 0.6f; layer.morph.snapshot[2][0] = 1.0f; layer.morph.snapshot[3][0] = 0.0f;
        layer.morph.snapshot[0][1] = 0.9f; layer.morph.snapshot[1][1] = 0.9f; layer.morph.snapshot[2][1] = 0.9f; layer.morph.snapshot[3][1] = 0.9f;
        CHECK (proc.setMacroLayer (layer, "Test snapshots"));

        const auto at = [&] (float x, float y) { setParam (proc, ug::idx::puckX, x); setParam (proc, ug::idx::puckY, y); };
        at (0.0f, 0.0f);
        CHECK (proc.getMacroValue (0) == 0.2f && proc.isMacroMorphed (0) && proc.getMacroValue (1) == 0.9f);
        at (1.0f, 0.0f);
        CHECK (proc.getMacroValue (0) == 0.6f);
        at (0.0f, 1.0f);
        CHECK (proc.getMacroValue (0) == 1.0f);
        at (1.0f, 1.0f);
        CHECK (proc.getMacroValue (0) == 0.0f);
        at (0.5f, 0.5f);
        CHECK (std::abs (proc.getMacroValue (0) - 0.45f) < 1.0e-5f && std::abs (proc.getMacroValue (1) - 0.9f) < 1.0e-5f);

        // the macro's own dial is kept under it, and it is used again where the morph does not drive the macro: a switch off, or the morph off
        setParam (proc, ug::idx::macro (1), 0.33f);
        CHECK (std::abs (proc.getMacroValue (0) - 0.45f) < 1.0e-5f);
        CHECK (proc.setMorphSwitch (0, false) && ! proc.isMacroMorphed (0) && proc.isMacroMorphed (1) && std::abs (proc.getMacroValue (0) - 0.33f) < 1.0e-5f);
        CHECK (proc.setMorphSwitch (0, true) && proc.isMacroMorphed (0) && ! proc.setMorphSwitch (0, true) && ! proc.setMorphSwitch (8, true));
        CHECK (proc.setMorphEnabled (false) && ! proc.isMacroMorphed (0) && std::abs (proc.getMacroValue (0) - 0.33f) < 1.0e-5f && ! proc.setMorphEnabled (false));
        CHECK (proc.setMorphEnabled (true) && proc.isMacroMorphed (0));
        CHECK (proc.setAllMorphSwitches (false) && ! proc.isMacroMorphed (1) && proc.getMacroLayer().morph.mask == 0u && ! proc.setAllMorphSwitches (false));
        CHECK (proc.setAllMorphSwitches (true) && proc.getMacroLayer().morph.mask == 255u && proc.isMacroMorphed (7));
        setParam (proc, ug::idx::macro (1), 0.0f);

        // a macro that drives a control moves it with the puck: stored + amount * the blend
        CHECK (proc.assignMacro (decay, 0));
        const float amount = proc.getMacroLayer().find (decay)->amount, stored = getParam (proc, decay);
        at (0.5f, 0.0f);
        CHECK (std::abs (proc.getEffectiveValue (decay) - M::effective (stored, amount, 0.4f)) < 1.0e-5f && getParam (proc, decay) == stored);
        at (0.0f, 1.0f);
        CHECK (std::abs (proc.getEffectiveValue (decay) - M::effective (stored, amount, 1.0f)) < 1.0e-5f);
        CHECK (proc.unassignMacro (decay));

        // storing a corner takes what the macros are now: the blend where the morph drives them, the dial where it does not
        at (0.5f, 0.5f);
        setParam (proc, ug::idx::macro (6), 0.77f);
        CHECK (proc.setMorphSwitch (5, false));
        const auto steps2 = proc.undoHistory.getUndoNames().size();
        CHECK (proc.captureSnapshot (3) && proc.undoHistory.getUndoNames().size() == steps2 + 1 && proc.undoHistory.getUndoNames()[0] == "Store snapshot 4");
        const auto stored4 = values (3);
        CHECK (std::abs (stored4[0] - 0.45f) < 1.0e-5f && std::abs (stored4[1] - 0.9f) < 1.0e-5f && std::abs (stored4[5] - 0.77f) < 1.0e-5f && stored4[2] == 0.0f);
        CHECK (proc.clearSnapshots() && values (0) == zeroSnap && values (3) == zeroSnap && ! proc.clearSnapshots());
        CHECK (proc.undoHistory.undo() && values (3) == stored4 && proc.undoHistory.redo() && values (3) == zeroSnap);

        // the default macros and clearing the macros leave the pad alone
        CHECK (proc.randomizeSnapshot (2, 9));
        const auto kept = proc.getMacroLayer().morph;
        CHECK (proc.applyDefaultMacros() && proc.getMacroLayer().morph == kept && proc.clearMacros() && proc.getMacroLayer().morph == kept && proc.getMacroLayer().assignments.empty());
        setParam (proc, ug::idx::macro (6), 0.0f);
        at (0.0f, 0.0f);
    }

    // the sound: a macro that drives the gate gain, with 0 in the first corner and 1 in the second: the puck at the first corner sounds as if there were no macro, at the second the gate is shut
    {
        while (proc.undoHistory.canUndo())
            proc.undoHistory.undo();
        allFxOff (proc);
        const auto level = [&] { run (proc, playHead, 0.0, 8.0); return run (proc, playHead, 0.0, 8.0).maxAbs; };
        const float plain = level();
        CHECK (plain > 0.05f);

        CHECK (proc.assignMacro (gain, 0));
        proc.setMacroAmount (gain, -getParam (proc, gain));
        auto layer = proc.getMacroLayer();
        layer.morph.enabled = true;
        layer.morph.snapshot[0][0] = 0.0f;
        layer.morph.snapshot[1][0] = 1.0f;
        layer.morph.snapshot[2][0] = 0.0f;
        layer.morph.snapshot[3][0] = 1.0f;
        CHECK (proc.setMacroLayer (layer, "Test snapshots"));

        setParam (proc, ug::idx::puckX, 0.0f);
        CHECK (std::abs (level() - plain) < 1.0e-4f);
        setParam (proc, ug::idx::puckX, 1.0f);
        CHECK (level() < 1.0e-3f);
        setParam (proc, ug::idx::puckX, 0.5f);
        const float half = level();
        CHECK (half > 0.3f * plain && half < 0.7f * plain);
        setParam (proc, ug::idx::puckY, 1.0f);   // the vertical axis does the same here (corners 3 and 4 are 0 and 1 as well)
        CHECK (std::abs (level() - half) < 1.0e-3f);

        CHECK (proc.setMorphEnabled (false));   // morph off: the macro's own dial (0) again
        CHECK (std::abs (level() - plain) < 1.0e-4f);
        setParam (proc, ug::idx::puckX, 0.0f);
        setParam (proc, ug::idx::puckY, 0.0f);
    }

    // presets keep the morph and the puck; one without them clears them; the file says so only when there is something
    {
        CHECK (proc.randomizeSnapshot (0, 1) && proc.randomizeSnapshot (3, 2));
        proc.setMorphSwitch (4, false);
        setParam (proc, ug::idx::puckX, 0.25f);
        setParam (proc, ug::idx::puckY, 0.75f);
        const auto layer = proc.getMacroLayer();

        CHECK (proc.savePreset ({ "Morphs", "Pad" }) && ! proc.isProgramModified());
        ug::PresetInfo info;
        CHECK (ug::PresetLibrary::load ({ "Morphs", "Pad" }, info) && info.macroLayer == layer && std::abs (info.values[static_cast<size_t> (ug::idx::puckX)] - 0.25f) < 1.0e-5f
               && std::abs (info.values[static_cast<size_t> (ug::idx::puckY)] - 0.75f) < 1.0e-5f);

        const auto json = juce::JSON::parse (folder.getChildFile ("Morphs").getChildFile ("Pad.ugpreset").loadFileAsString());
        CHECK (json["macros"]["morph"]["enabled"] == juce::var (true) && static_cast<int> (json["macros"]["morph"]["mask"]) == 255 - 16 && json["macros"]["morph"]["snapshots"].size() == 4);
        CHECK (json["params"].getDynamicObject()->hasProperty ("p382") && json["params"].getDynamicObject()->hasProperty ("p383"));

        // modified: the puck, a snapshot and a switch each count
        CHECK (! proc.isProgramModified());
        setParam (proc, ug::idx::puckX, 0.5f);
        CHECK (proc.isProgramModified());
        setParam (proc, ug::idx::puckX, 0.25f);
        CHECK (! proc.isProgramModified() && proc.setMorphSwitch (1, false) && proc.isProgramModified() && proc.setMorphSwitch (1, true) && ! proc.isProgramModified());

        // a preset with no morph: loading it switches everything off and brings the puck back; undoing the load brings the pad back
        proc.initPreset();
        CHECK (proc.getMacroLayer().morph.isDefault() && getParam (proc, ug::idx::puckX) == 0.0f && getParam (proc, ug::idx::puckY) == 0.0f && ! proc.isMacroMorphed (0));
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer() == layer && std::abs (getParam (proc, ug::idx::puckY) - 0.75f) < 1.0e-5f);
        proc.clearSnapshots();
        proc.clearMacros();   // (the gate's macro from the sound test)
        proc.setMorphEnabled (false);
        proc.setAllMorphSwitches (true);
        setParam (proc, ug::idx::puckX, 0.0f);
        setParam (proc, ug::idx::puckY, 0.0f);
        CHECK (proc.savePreset ({ "Morphs", "Plain" }));
        const auto plainJson = juce::JSON::parse (folder.getChildFile ("Morphs").getChildFile ("Plain.ugpreset").loadFileAsString());
        CHECK (! plainJson.hasProperty ("macros") && ! plainJson["params"].getDynamicObject()->hasProperty ("p382"));
        CHECK (proc.loadPreset ({ "Morphs", "Pad" }) && proc.getMacroLayer() == layer && ! proc.isProgramModified());
        CHECK (proc.loadPreset ({ "Morphs", "Plain" }) && proc.getMacroLayer().morph.isDefault());
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer() == layer);

        // a session keeps the pad and the puck
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        UltraGateAudioProcessor other;
        other.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        CHECK (other.getMacroLayer() == layer && std::abs (getParam (other, ug::idx::puckX) - 0.25f) < 1.0e-5f && other.isMacroMorphed (0) && ! other.isMacroMorphed (4));
        CHECK (std::abs (other.getMacroValue (0) - proc.getMacroValue (0)) < 1.0e-5f);

        // GENERATE BANK keeps the pad of the sound it starts from; Mutate does not count a source that only has another puck place as another sound
        ug::GenerateSource source;
        source.values = proc.currentValues();
        source.context = proc.randomizerContext();
        source.macroLayer = layer;
        ug::GenerateRequest request;
        request.prefix = "Pads";
        request.count = 2;
        request.startSeed = 3;
        const auto made = ug::generateBank (request, source);
        bool all = made.ok && made.written == 2;
        if (const auto bank = ug::PresetLibrary::scanBank (made.bank))
            for (const auto& preset : bank.value().presets)
                all = all && preset.macroLayer == layer;
        CHECK (all);

        auto current = proc.currentValues();
        auto twin = current;
        twin[static_cast<size_t> (ug::idx::puckX)] = 0.9f;
        ug::MutateReport report;
        ug::RandomizerOptions options;
        options.seed = 5;
        options.amount = 1.0f;
        ug::mutate (current, proc.randomizerContext(), { twin }, options, {}, &report);
        CHECK (report.usable == 0);
    }

    ug::PresetLibrary::setFolderOverride (previousFolder);
    folder.deleteRecursively();
}

// the paths: twelve, named, closed, continuous and inside the pad
void testAnimatorPaths ()
{
    namespace An = ug::animator;

    static_assert (ug::kNumAnimatorPaths == 12 && ug::kNumTripLengths == 8);
    std::set<juce::String> names;
    bool inside = true, closed = true, smooth = true, moving = true, wraps = true;

    for (int p = 0; p < ug::kNumAnimatorPaths; ++p)
    {
        names.insert (An::pathName (p));
        constexpr int n = 400;
        double length = 0.0;
        auto previous = An::pointAt (p, 0.0);

        for (int i = 1; i <= n; ++i)
        {
            const auto point = An::pointAt (p, static_cast<double> (i) / n);
            inside = inside && point.first >= 0.0f && point.first <= 1.0f && point.second >= 0.0f && point.second <= 1.0f;
            const double step = std::hypot (static_cast<double> (point.first - previous.first), static_cast<double> (point.second - previous.second));
            smooth = smooth && step < 0.1;
            length += step;
            previous = point;
        }

        moving = moving && length > 1.5;
        closed = closed && std::abs (previous.first - An::pointAt (p, 0.0).first) < 1.0e-4f && std::abs (previous.second - An::pointAt (p, 0.0).second) < 1.0e-4f;
        wraps = wraps && An::pointAt (p, 1.25) == An::pointAt (p, 0.25) && An::pointAt (p, -0.75) == An::pointAt (p, 0.25);
    }

    CHECK (inside && closed && smooth && moving && wraps && names.size() == 12 && ! names.count (juce::String()));
    CHECK (An::pathName (-1).isEmpty() && An::pathName (12).isEmpty() && An::pointAt (99, 0.3) == std::make_pair (0.5f, 0.5f));

    // the square goes round the corners 1, 2, 4, 3; the circle starts at the top; the diagonal goes to the far corner and back
    CHECK (An::pointAt (0, 0.0) == std::make_pair (0.0f, 0.0f) && An::pointAt (0, 0.25) == std::make_pair (1.0f, 0.0f)
           && An::pointAt (0, 0.5) == std::make_pair (1.0f, 1.0f) && An::pointAt (0, 0.75) == std::make_pair (0.0f, 1.0f));
    CHECK (std::abs (An::pointAt (1, 0.0).first - 0.5f) < 1.0e-6f && std::abs (An::pointAt (1, 0.0).second) < 1.0e-6f && std::abs (An::pointAt (1, 0.25).first - 1.0f) < 1.0e-6f);
    CHECK (An::pointAt (3, 0.5) == std::make_pair (1.0f, 1.0f) && An::pointAt (3, 0.0) == std::make_pair (0.0f, 0.0f));

    // reverse runs the same path the other way
    ug::AnimatorSettings s;
    s.path = 0;
    CHECK (An::position (s, 0.25) == An::pointAt (0, 0.25));
    s.reverse = true;
    CHECK (An::position (s, 0.25) == An::pointAt (0, 0.75) && An::position (s, 0.0) == An::pointAt (0, 1.0));
}

// the lengths of a trip and the rate
void testAnimatorTripLengths ()
{
    namespace An = ug::animator;

    CHECK (An::tripBars (0) == 0.25 && An::tripBars (2) == 1.0 && An::tripBars (4) == 4.0 && An::tripBars (7) == 32.0 && An::tripBars (99) == 32.0 && An::tripBars (-3) == 0.25);
    CHECK (An::tripText (0) == "1/4 bar" && An::tripText (2) == "1 bar" && An::tripText (4) == "4 bars");
    CHECK (An::hzText (0.25f) == "0.25 Hz" && An::hzText (2.5f) == "2.5 Hz");
    CHECK (An::quantisedHz (100.0f) == An::kMaxHz && An::quantisedHz (0.0f) == An::kMinHz && An::quantisedHz (std::nanf ("")) == 0.25f && An::quantisedHz (0.123456f) == 0.1235f);
    ug::AnimatorSettings s;
    CHECK (An::speedText (s) == "4 bars");
    s.sync = false;
    CHECK (An::speedText (s) == "0.25 Hz");
}

// the clock: the phase is a function of the bar position while the host plays
void testAnimatorClock ()
{
    namespace An = ug::animator;

    ug::AnimatorSettings s;
    s.sync = true;
    s.bars = 2;   // a trip is one bar
    An::Block b;
    b.playing = true;
    b.blockBars = 0.01;
    b.blockSeconds = 0.02;

    An::Engine e1, e2;
    b.bars = 0.25;
    CHECK (std::abs (e1.advance (s, b, true) - 0.25) < 1.0e-9);
    b.bars = 3.75;
    CHECK (std::abs (e1.advance (s, b, true) - 0.75) < 1.0e-9);
    b.bars = 0.25;
    CHECK (std::abs (e1.advance (s, b, true) - 0.25) < 1.0e-9);   // a loop or a jump: the same place again
    b.bars = 3.75;
    CHECK (std::abs (e2.advance (s, b, true) - 0.75) < 1.0e-9);   // a fresh engine at the same position agrees with one that was there before
    b.bars = -0.25;
    CHECK (std::abs (e2.advance (s, b, true) - 0.75) < 1.0e-9);   // before the start of the song the path runs backwards, still inside the trip

    s.bars = 4;   // four bars
    b.bars = 6.0;
    CHECK (std::abs (e2.advance (s, b, true) - 0.5) < 1.0e-9);
    s.bars = 0;   // a quarter of a bar
    b.bars = 0.3;
    CHECK (std::abs (e2.advance (s, b, true) - 0.2) < 1.0e-9);
}

// stopped: the clock carries on from where the host left it
void testAnimatorClockWhenStopped ()
{
    namespace An = ug::animator;

    ug::AnimatorSettings s;
    s.bars = 2;
    An::Block b;
    b.playing = true;
    b.bars = 0.25;
    b.blockBars = 0.5;
    An::Engine e;
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9);
    b.playing = false;
    b.bars = 99.0;   // not valid while stopped
    CHECK (std::abs (e.advance (s, b, true) - 0.75) < 1.0e-9);
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9);   // 1.25
    b.playing = true;
    b.bars = 5.5;
    CHECK (std::abs (e.advance (s, b, true) - 0.5) < 1.0e-9);   // playing again: locked
}

// RETRIGGER: from the transport start and from a change of pattern
void testAnimatorRetrigger ()
{
    namespace An = ug::animator;

    ug::AnimatorSettings s;
    s.bars = 2;
    s.mode = ug::AnimatorMode::retrigger;
    An::Block b;
    b.playing = true;
    b.bars = 10.0;
    b.blockBars = 0.01;
    An::Engine e;
    CHECK (std::abs (e.advance (s, b, true)) < 1.0e-9);   // starts at the start of the path wherever the song is
    b.bars = 10.25;
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9);
    b.bars = 10.5;
    b.pattern = 2;
    CHECK (std::abs (e.advance (s, b, true)) < 1.0e-9);   // the pattern changed: again from the start
    b.bars = 10.75;
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9);
    b.playing = false;
    const double stopped = e.advance (s, b, true);
    CHECK (std::abs (stopped - 0.26) < 1.0e-9);   // free running from where it was
    b.playing = true;
    b.bars = 20.0;
    CHECK (std::abs (e.advance (s, b, true)) < 1.0e-9);   // the transport started: again from the start

    // FOLLOW takes no notice of either
    s.mode = ug::AnimatorMode::follow;
    b.bars = 20.25;
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9);
    b.pattern = 3;
    b.bars = 20.5;
    CHECK (std::abs (e.advance (s, b, true) - 0.5) < 1.0e-9);
}

// FREEZE holds the puck until it is unfrozen (and then the clock is where it would have been); off, nothing moves
void testAnimatorFreeze ()
{
    namespace An = ug::animator;

    ug::AnimatorSettings s;
    s.bars = 2;
    An::Block b;
    b.playing = true;
    b.bars = 0.25;
    b.blockBars = 0.01;
    An::Engine e;
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9);
    s.mode = ug::AnimatorMode::freeze;
    b.bars = 0.6;
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9);
    b.bars = 7.9;
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9 && std::abs (e.getPhase() - 0.25) < 1.0e-9);
    s.mode = ug::AnimatorMode::follow;
    CHECK (std::abs (e.advance (s, b, true) - 0.9) < 1.0e-9);
    CHECK (std::abs (e.advance (s, b, false) - 0.9) < 1.0e-9);   // switched off: where it was
    b.bars = 8.2;
    CHECK (std::abs (e.advance (s, b, false) - 0.9) < 1.0e-9);
    CHECK (std::abs (e.advance (s, b, true) - 0.2) < 1.0e-9);
    e.reset();
    CHECK (e.getPhase() == 0.0);
}

// a free trip counts seconds, whether the host plays or not
void testAnimatorFreeTrip ()
{
    namespace An = ug::animator;

    ug::AnimatorSettings s;
    s.sync = false;
    s.hz = 1.0f;
    An::Block b;
    b.blockSeconds = 0.25;
    An::Engine e;
    const double expected[5] = { 0.0, 0.25, 0.5, 0.75, 0.0 };
    bool same = true;

    for (int i = 0; i < 5; ++i)
    {
        b.playing = i == 2;   // the transport does not matter
        b.bars = 100.0 * i;
        same = same && std::abs (e.advance (s, b, true) - expected[i]) < 1.0e-9;
    }

    CHECK (same);
    s.mode = ug::AnimatorMode::retrigger;
    b.pattern = 2;
    CHECK (std::abs (e.advance (s, b, true)) < 1.0e-9);   // a new pattern: again from the start
    b.pattern = 2;
    CHECK (std::abs (e.advance (s, b, true) - 0.25) < 1.0e-9);
}

// the shape: size, stretch, rotation, place, flip and where a trip starts; the path always stays inside the pad
void testAnimatorShape ()
{
    namespace An = ug::animator;

    namespace A = ug::animator;
    const auto extent = [] (const ug::AnimatorSettings& s, float& minX, float& maxX, float& minY, float& maxY)
    {
        const auto shape = A::makeShape (s);
        minX = minY = 2.0f;
        maxX = maxY = -2.0f;
        for (int i = 0; i < 720; ++i)
        {
            const auto p = shape.at (static_cast<double> (i) / 720.0 - s.start);   // (REVERSE and START do not change the curve)
            minX = std::min (minX, p.first);
            maxX = std::max (maxX, p.first);
            minY = std::min (minY, p.second);
            maxY = std::max (maxY, p.second);
        }
    };
    float x0, x1, y0, y1;

    // limits and quantising
    {
        ug::AnimatorSettings wild;
        wild.size = 7.0f; wild.stretch = -3.0f; wild.rotate = 190.0f; wild.moveX = 2.0f; wild.moveY = -9.0f; wild.start = 1.25f; wild.path = 99; wild.bars = -1; wild.hz = 0.123456f;
        const auto clean = A::sanitised (wild);
        CHECK (clean.size == 1.0f && clean.stretch == -A::kMaxStretch && clean.rotate == -170.0f && clean.moveX == 1.0f && clean.moveY == -1.0f && clean.start == 0.25f
               && clean.path == 11 && clean.bars == 0 && clean.hz == 0.1235f);
        wild.size = 0.0f; wild.rotate = 12.34567f; wild.start = -0.25f; wild.stretch = std::nanf ("");
        const auto again = A::sanitised (wild);
        CHECK (again.size == A::kMinSize && again.rotate == 12.3457f && again.start == 0.75f && again.stretch == 0.0f && A::sanitised (again) == again);
        CHECK (ug::AnimatorSettings().isPlainShape() && ug::AnimatorSettings().isDefault() && ! wild.isPlainShape());
    }

    // as it is drawn: nothing changes (and the path's room: none where it touches the pad, some where it does not)
    {
        ug::AnimatorSettings s;
        s.path = 0;
        auto shape = A::makeShape (s);
        CHECK (shape.plain && shape.at (0.3) == A::pointAt (0, 0.3) && shape.centreX == 0.5f && shape.centreY == 0.5f && shape.roomPosX < 1.0e-3f && shape.roomNegY < 1.0e-3f);
        s.path = 4;   // the wave reaches the sides but not the top and bottom
        shape = A::makeShape (s);
        CHECK (shape.roomPosX < 1.0e-3f && shape.roomPosY > 0.09f && shape.roomPosY < 0.11f && std::abs (shape.baseHalfY - 0.4f) < 0.01f);
        s.reverse = true;
        s.start = 0.25f;
        shape = A::makeShape (s);
        CHECK (shape.plain && shape.at (0.1) == A::pointAt (4, 1.0 - 0.1 + 0.25));   // REVERSE, then START
    }

    // size, stretch, flip
    {
        ug::AnimatorSettings s;   // the circle
        s.size = 0.5f;
        extent (s, x0, x1, y0, y1);
        CHECK (std::abs (x0 - 0.25f) < 0.01f && std::abs (x1 - 0.75f) < 0.01f && std::abs (y0 - 0.25f) < 0.01f && std::abs (y1 - 0.75f) < 0.01f);
        s.size = 1.0f;
        s.stretch = 0.5f;   // wider than tall: the height is halved
        extent (s, x0, x1, y0, y1);
        CHECK (x0 < 0.01f && x1 > 0.99f && std::abs ((y1 - y0) - 0.5f) < 0.01f);
        s.stretch = -0.5f;
        extent (s, x0, x1, y0, y1);
        CHECK (y0 < 0.01f && y1 > 0.99f && std::abs ((x1 - x0) - 0.5f) < 0.01f);

        s = ug::AnimatorSettings();
        s.flip = true;
        const auto flipped = A::makeShape (s);
        CHECK (std::abs (flipped.at (0.25).first - 0.0f) < 1.0e-5f && std::abs (flipped.at (0.25).second - 0.5f) < 1.0e-5f && ! flipped.plain);
    }

    // rotation: a turned square shrinks to fit (it keeps touching the edges at SIZE 100 %), and every turn stays inside the pad
    {
        ug::AnimatorSettings s;
        s.path = 0;
        s.rotate = 45.0f;
        const auto shape = A::makeShape (s);
        extent (s, x0, x1, y0, y1);
        CHECK (std::abs (shape.fit - 0.7071f) < 0.01f && x0 > -1.0e-4f && x1 < 1.0001f && x1 > 0.98f && x0 < 0.02f && y1 > 0.98f && y0 < 0.02f);

        bool inside = true;
        for (int path = 0; path < ug::kNumAnimatorPaths; ++path)
            for (float turn : { -170.0f, -90.0f, -37.0f, 0.0f, 22.5f, 60.0f, 135.0f })
                for (float stretch : { -0.7f, 0.0f, 0.6f })
                    for (float move : { -1.0f, 0.0f, 1.0f })
                    {
                        ug::AnimatorSettings t;
                        t.path = path; t.rotate = turn; t.stretch = stretch; t.moveX = move; t.moveY = -move; t.size = 0.8f; t.flip = turn > 0.0f;
                        const auto sh = A::makeShape (t);
                        for (int i = 0; i < 90; ++i)
                        {
                            const auto p = sh.at (i / 90.0);
                            // no point was moved by the limit that keeps the puck on the pad: the raw point is where the shape's own matrix puts it
                            const auto base = A::pointAt (path, i / 90.0);
                            const float lx = (base.first - 0.5f) * (t.flip ? -1.0f : 1.0f), ly = base.second - 0.5f;
                            const float rawX = sh.centreX + sh.m00 * lx + sh.m01 * ly, rawY = sh.centreY + sh.m10 * lx + sh.m11 * ly;
                            const bool good = rawX >= -0.002f && rawX <= 1.002f && rawY >= -0.002f && rawY <= 1.002f && std::abs (p.first - rawX) < 0.003f && std::abs (p.second - rawY) < 0.003f;
                            if (inside && ! good)
                                std::cout << "  shape outside: path " << path << " turn " << turn << " stretch " << stretch << " move " << move << " raw " << rawX << "," << rawY << "\n";
                            inside = inside && good;
                        }
                    }
        CHECK (inside);
    }

    // move: a share of the room that is left, so +-1 puts the path against an edge and it never goes past; up is above 0
    {
        ug::AnimatorSettings s;
        s.size = 0.5f;
        s.moveX = 1.0f;
        extent (s, x0, x1, y0, y1);
        CHECK (x1 > 0.995f && x1 <= 1.0f && std::abs (x0 - 0.5f) < 0.01f && std::abs (y0 - 0.25f) < 0.01f);
        s.moveX = -1.0f;
        extent (s, x0, x1, y0, y1);
        CHECK (x0 < 0.005f && x0 >= 0.0f && std::abs (x1 - 0.5f) < 0.01f);
        s.moveX = 0.0f;
        s.moveY = 1.0f;
        extent (s, x0, x1, y0, y1);
        CHECK (y0 < 0.005f && y0 >= 0.0f && std::abs (y1 - 0.5f) < 0.01f);
        s.moveY = -1.0f;
        extent (s, x0, x1, y0, y1);
        CHECK (y1 > 0.995f && y1 <= 1.0f);
        s.size = 1.0f;   // no room at 100 %
        s.moveX = 1.0f;
        CHECK (std::abs (A::makeShape (s).centreX - 0.5f) < 1.0e-4f);
    }

    // START: a trip begins part of the way round
    {
        ug::AnimatorSettings s;
        s.path = 0;
        s.start = 0.5f;
        const auto shape = A::makeShape (s);
        CHECK (shape.at (0.0) == A::pointAt (0, 0.5) && shape.at (0.25) == A::pointAt (0, 0.75));
    }

    // the handles: what the settings become when the shape is moved, turned or pulled to a place of the pad
    {
        ug::AnimatorSettings s;
        s.size = 0.5f;
        const auto moved = A::movedTo (s, 0.7f, 0.3f);
        const auto movedShape = A::makeShape (moved);
        CHECK (std::abs (movedShape.centreX - 0.7f) < 1.0e-3f && std::abs (movedShape.centreY - 0.3f) < 1.0e-3f && moved.moveX > 0.0f && moved.moveY > 0.0f);
        const auto limited = A::movedTo (s, 2.0f, -3.0f);   // not past the room it has
        CHECK (limited.moveX == 1.0f && limited.moveY == 1.0f);
        ug::AnimatorSettings full;
        CHECK (A::movedTo (full, 0.9f, 0.9f).moveX == 0.0f);   // no room at 100 %

        // the rotation handle is above the frame: pointing it right is 90 degrees, down 180 and left -90
        const auto turn = [&] (float x, float y, float snap = 0.0f) { return A::rotatedTo (s, x, y, snap).rotate; };
        CHECK (std::abs (turn (0.5f + 0.2f, 0.5f) - 90.0f) < 0.01f && std::abs (turn (0.5f - 0.2f, 0.5f) + 90.0f) < 0.01f && std::abs (turn (0.5f, 0.5f - 0.2f)) < 0.01f);
        CHECK (std::abs (std::abs (turn (0.5f, 0.5f + 0.2f)) - 180.0f) < 0.01f && turn (0.5f + 0.2f, 0.5f - 0.18f, 15.0f) == 45.0f && A::rotatedTo (s, 0.5f, 0.5f).rotate == 0.0f);

        // the corner handle: pulling it where the corner of another shape is gives that shape
        ug::AnimatorSettings aim;
        aim.size = 0.5f; aim.stretch = 0.3f; aim.rotate = 30.0f;
        const auto aimShape = A::makeShape (aim);
        const auto corner = aimShape.framePoint (aimShape.halfX, aimShape.halfY);
        ug::AnimatorSettings from;
        from.rotate = 30.0f;
        const auto free = A::scaledTo (from, corner.first, corner.second, false);
        CHECK (std::abs (free.size - 0.5f) < 0.01f && std::abs (free.stretch - 0.3f) < 0.01f && free.rotate == 30.0f);

        aim.stretch = 0.0f;
        const auto aimedPlain = A::makeShape (aim);
        const auto plainCorner = aimedPlain.framePoint (aimedPlain.halfX, aimedPlain.halfY);
        from.stretch = 0.4f;
        const auto uniform = A::scaledTo (from, plainCorner.first, plainCorner.second, true);
        CHECK (uniform.stretch == 0.4f && uniform.size > 0.5f && uniform.size < 0.7f);   // only the size follows
        CHECK (A::scaledTo (from, 0.5f, 0.5f, false).size >= A::kMinSize);                  // the middle itself is not a division by zero

        // putting the shape back
        ug::AnimatorSettings busy;
        busy.path = 3; busy.reverse = true; busy.size = 0.4f; busy.stretch = 0.2f; busy.rotate = 40.0f; busy.moveX = 0.3f; busy.moveY = -0.2f; busy.start = 0.25f; busy.flip = true; busy.locked = true;
        const auto plainAgain = A::plainShape (busy);
        CHECK (plainAgain.isPlainShape() && plainAgain.path == 3 && plainAgain.reverse && plainAgain.start == 0.25f && plainAgain.locked);
        CHECK (A::plainShape (busy, true).start == 0.0f);
    }

    // saved: only what is not as it is drawn, and damage is repaired
    {
        ug::MacroLayer layer;
        layer.animator.size = 0.6f; layer.animator.stretch = -0.25f; layer.animator.rotate = 33.5f; layer.animator.moveX = -0.4f; layer.animator.moveY = 0.75f;
        layer.animator.start = 0.125f; layer.animator.flip = true; layer.animator.locked = true;
        const auto asVar = ug::macros::toVar (layer);
        ug::MacroLayer back;
        CHECK (ug::macros::fromVar (asVar, back) && back == layer && back.animator.locked && back.animator.flip);

        const auto onlyShape = ug::macros::toVar (ug::MacroLayer());
        CHECK (onlyShape.isVoid());
        ug::MacroLayer lockedOnly;
        lockedOnly.animator.locked = true;
        CHECK (! lockedOnly.isEmpty() && ug::macros::fromVar (ug::macros::toVar (lockedOnly), back) && back.animator.locked && back.animator.isPlainShape());
        const auto lockedVar = ug::macros::toVar (lockedOnly);
        const auto* keys = lockedVar["animator"].getDynamicObject();
        CHECK (keys != nullptr && ! keys->hasProperty ("size") && ! keys->hasProperty ("rotate") && ! keys->hasProperty ("flip") && keys->hasProperty ("locked"));

        CHECK (ug::macros::fromVar (juce::JSON::parse ("{\"animator\":{\"size\":9,\"stretch\":\"x\",\"rotate\":200,\"moveX\":-5,\"moveY\":0.5,\"start\":2.5,\"flip\":1,\"locked\":\"yes\"}}"), back));
        CHECK (back.animator.size == 1.0f && back.animator.stretch == 0.0f && back.animator.rotate == -160.0f && back.animator.moveX == -1.0f && back.animator.moveY == 0.5f
               && back.animator.start == 0.5f && ! back.animator.flip && ! back.animator.locked);
    }
}

// the settings in the layer: kept, a default is not written, and damage is repaired
void testAnimatorSettingsInLayer ()
{
    namespace An = ug::animator;

    ug::MacroLayer layer;
    CHECK (layer.animator.isDefault() && layer.isEmpty() && ug::macros::toVar (layer).isVoid());
    layer.animator.path = 7;
    layer.animator.reverse = true;
    layer.animator.sync = false;
    layer.animator.bars = 6;
    layer.animator.hz = 0.1235f;
    layer.animator.mode = ug::AnimatorMode::retrigger;
    CHECK (! layer.isEmpty() && ! layer.animator.isDefault());

    ug::MacroLayer back;
    const auto asVar = ug::macros::toVar (layer);
    CHECK (ug::macros::fromVar (asVar, back) && back.animator == layer.animator && back == layer);
    CHECK (static_cast<int> (asVar["animator"]["path"]) == 8 && asVar["animator"]["mode"] == juce::var ("retrigger") && ! asVar.getProperty ("morph", {}).getDynamicObject());

    ug::MacroLayer freeze;
    freeze.animator.mode = ug::AnimatorMode::freeze;
    CHECK (ug::macros::fromVar (ug::macros::toVar (freeze), back) && back.animator.mode == ug::AnimatorMode::freeze);

    ug::MacroLayer damaged;
    CHECK (ug::macros::fromVar (juce::JSON::parse ("{\"animator\":{\"path\":99,\"reverse\":\"yes\",\"sync\":3,\"bars\":-4,\"hz\":900,\"mode\":\"bogus\"}}"), damaged));
    CHECK (damaged.animator.path == 11 && ! damaged.animator.reverse && damaged.animator.sync && damaged.animator.bars == 0 && damaged.animator.hz == An::kMaxHz && damaged.animator.mode == ug::AnimatorMode::follow);
    ug::MacroLayer junk;
    CHECK (ug::macros::fromVar (juce::JSON::parse ("{\"animator\":\"nonsense\"}"), junk) && junk.animator.isDefault());
    CHECK (ug::macros::fromVar (juce::JSON::parse ("{\"animator\":{\"path\":0,\"hz\":\"fast\"}}"), junk) && junk.animator.path == 0 && junk.animator.hz == 0.25f);
}

// ---- the animator (0.43.0): the paths, the clock, the settings in the layer, the processor, the audio, presets and sessions ------------------------
void testAnimatorEngine (const TestEnv&)
{
    namespace An = ug::animator;

    testAnimatorPaths ();

    testAnimatorTripLengths ();

    testAnimatorClock ();

    testAnimatorClockWhenStopped ();

    testAnimatorRetrigger ();

    testAnimatorFreeze ();

    testAnimatorFreeTrip ();

    testAnimatorShape ();

    testAnimatorSettingsInLayer ();
}

void testAnimatorInPlugin (const TestEnv& env)
{
    const auto& presetFolder = env.presetFolder;

    // the animator in the plug-in, in its own preset library
    const auto previousFolder = ug::PresetLibrary::getFolder();
    const auto folder = presetFolder.getSiblingFile (presetFolder.getFileName() + "_animator");
    folder.deleteRecursively();
    ug::PresetLibrary::setFolderOverride (folder);
    ug::PresetLibrary::ensureFolder();

    namespace An = ug::animator;
    namespace M = ug::macros;
    const int decay = ug::idx::decay;

    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);
    const auto undoCount = [&proc] { return proc.undoHistory.getUndoNames (1000).size(); };
    const auto oneBlock = [&] (double ppq) { return run (proc, playHead, ppq, 0.0214); };
    constexpr double perBlock = kBlock / kSampleRate * 2.0;   // quarter notes in a block at 120 BPM

    CHECK (! proc.isAnimatorEnabled() && proc.getMacroLayer().animator.isDefault() && getParam (proc, ug::idx::animatorOn) == 0.0f && ! proc.isProgramModified());

    // switching it on: the morph comes on first (its own step), then the switch; both can be undone, and it does nothing twice
    {
        const auto steps = undoCount();
        CHECK (proc.setAnimatorEnabled (true) && proc.isAnimatorEnabled() && proc.getMacroLayer().morph.enabled && undoCount() == steps + 2);
        CHECK (! proc.setAnimatorEnabled (true) && proc.isProgramModified());
        CHECK (proc.setAnimatorEnabled (false) && ! proc.isAnimatorEnabled() && proc.getMacroLayer().morph.enabled);
        while (proc.undoHistory.canUndo())
            proc.undoHistory.undo();
        CHECK (! proc.isAnimatorEnabled() && ! proc.getMacroLayer().morph.enabled && ! proc.isProgramModified());
        CHECK (proc.setAnimatorEnabled (true) && proc.undoHistory.undo() && ! proc.isAnimatorEnabled() && proc.getMacroLayer().morph.enabled && proc.undoHistory.undo() && ! proc.getMacroLayer().morph.enabled);
        CHECK (! proc.isAnimatorEnabled() && ! proc.isProgramModified());
    }

    // the settings: one undo step each, quantised, nothing recorded when nothing changes
    {
        auto s = proc.getMacroLayer().animator;
        CHECK (! proc.setAnimatorSettings (s, "Animator path"));
        const auto steps = undoCount();
        s.path = 5;
        s.hz = 0.123456f;
        CHECK (proc.setAnimatorSettings (s, "Animator path") && proc.getMacroLayer().animator.path == 5 && proc.getMacroLayer().animator.hz == 0.1235f
               && undoCount() == steps + 1 && proc.undoHistory.getUndoNames()[0] == "Animator path" && proc.isProgramModified());
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer().animator.isDefault() && ! proc.isProgramModified() && proc.undoHistory.redo() && proc.getMacroLayer().animator.path == 5);
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer().animator.isDefault());
    }

    // the sound: four corners that make a macro the puck's X, a macro that drives the decay, and a square path (one bar a trip)
    {
        auto layer = proc.getMacroLayer();
        layer.morph.enabled = true;
        layer.morph.snapshot[0][0] = 0.0f;
        layer.morph.snapshot[1][0] = 1.0f;
        layer.morph.snapshot[2][0] = 0.0f;
        layer.morph.snapshot[3][0] = 1.0f;
        CHECK (proc.setMacroLayer (layer, "Test snapshots") && proc.assignMacro (decay, 0));
        auto s = proc.getMacroLayer().animator;
        s.path = 0;
        s.bars = 2;
        CHECK (proc.setAnimatorSettings (s, "Animator path"));
        const float amount = proc.getMacroLayer().find (decay)->amount, stored = getParam (proc, decay);

        // off: the puck is the parameters
        auto r = oneBlock (0.5);
        CHECK (r.allFinite && proc.getMacroValue (0) == 0.0f && proc.getLivePuck() == std::make_pair (0.0f, 0.0f));
        setParam (proc, ug::idx::puckX, 0.75f);
        CHECK (std::abs (proc.getMacroValue (0) - 0.75f) < 1.0e-5f);

        // on: the path moves it, locked to the bar, whatever the parameters say; and they are left as they were
        CHECK (proc.setAnimatorEnabled (true));
        r = oneBlock (0.5);   // bar 0.125, the square at 0.125 is half way along the top edge
        CHECK (r.allFinite && std::abs (proc.getMacroValue (0) - 0.5f) < 1.0e-4f && std::abs (proc.getAnimatorPhase() - 0.125) < 1.0e-6);
        CHECK (std::abs (proc.getLivePuck().first - 0.5f) < 1.0e-4f && std::abs (proc.getLivePuck().second) < 1.0e-4f && std::abs (getParam (proc, ug::idx::puckX) - 0.75f) < 1.0e-5f);
        CHECK (std::abs (proc.getEffectiveValue (decay) - M::effective (stored, amount, 0.5f)) < 1.0e-4f);
        oneBlock (2.0);   // bar 0.5: the far corner
        CHECK (std::abs (proc.getMacroValue (0) - 1.0f) < 1.0e-4f && std::abs (proc.getEffectiveValue (decay) - M::effective (stored, amount, 1.0f)) < 1.0e-4f);
        oneBlock (3.0);   // bar 0.75: bottom left
        CHECK (std::abs (proc.getMacroValue (0)) < 1.0e-4f);
        oneBlock (0.5);   // a jump back: the same as before
        CHECK (std::abs (proc.getMacroValue (0) - 0.5f) < 1.0e-4f);

        // reverse, and another path
        s = proc.getMacroLayer().animator;
        s.reverse = true;
        CHECK (proc.setAnimatorSettings (s, "Animator direction"));
        oneBlock (0.5);   // phase 0.125 backwards = 0.875: up the left edge, x is 0
        CHECK (std::abs (proc.getMacroValue (0)) < 1.0e-4f && std::abs (proc.getLivePuck().second - 0.5f) < 1.0e-4f);
        s.reverse = false;
        s.path = 3;   // the diagonal
        CHECK (proc.setAnimatorSettings (s, "Animator path"));
        oneBlock (1.0);   // phase 0.25: half way along the diagonal
        CHECK (std::abs (proc.getMacroValue (0) - 0.5f) < 1.0e-4f && std::abs (proc.getLivePuck().second - 0.5f) < 1.0e-4f);

        // the shape moves the puck and the macros follow it: the circle a quarter of the way round is at the right edge; half the size and moved right it is at the pad's edge; moved left, in the middle
        s.path = 1;
        s.size = 0.5f;
        s.moveX = 1.0f;
        CHECK (proc.setAnimatorSettings (s, "Animator shape"));
        oneBlock (1.0);
        CHECK (std::abs (proc.getLivePuck().first - 1.0f) < 1.0e-3f && std::abs (proc.getLivePuck().second - 0.5f) < 1.0e-3f && std::abs (proc.getMacroValue (0) - 1.0f) < 1.0e-3f);
        s.moveX = -1.0f;
        CHECK (proc.setAnimatorSettings (s, "Animator shape"));
        oneBlock (1.0);
        CHECK (std::abs (proc.getLivePuck().first - 0.5f) < 1.0e-3f && std::abs (proc.getMacroValue (0) - 0.5f) < 1.0e-3f);
        s.rotate = 190.0f;   // kept as -170
        CHECK (proc.setAnimatorSettings (s, "Animator shape") && proc.getMacroLayer().animator.rotate == -170.0f);
        s = ug::animator::plainShape (proc.getMacroLayer().animator);
        CHECK (proc.setAnimatorSettings (s, "Animator shape") && proc.getMacroLayer().animator.isPlainShape());

        // RETRIGGER starts the path where the mode was chosen; FREEZE holds it
        s.path = 0;
        s.mode = ug::AnimatorMode::retrigger;
        CHECK (proc.setAnimatorSettings (s, "Animator mode"));
        const int blocks = static_cast<int> (2.0 / perBlock);
        r = run (proc, playHead, 8.0, 2.0);
        const double lastBars = (8.0 + (blocks - 1) * perBlock) / 4.0 - 2.0;   // measured from the start (bar 2)
        CHECK (r.allFinite && std::abs (proc.getAnimatorPhase() - (lastBars - std::floor (lastBars))) < 1.0e-6);
        s.mode = ug::AnimatorMode::freeze;
        CHECK (proc.setAnimatorSettings (s, "Animator mode"));
        oneBlock (10.0);
        const double held = proc.getAnimatorPhase();
        oneBlock (11.3);
        oneBlock (12.9);
        CHECK (proc.getAnimatorPhase() == held);
        s.mode = ug::AnimatorMode::follow;
        CHECK (proc.setAnimatorSettings (s, "Animator mode"));

        // free: a rate, not the bar
        s.sync = false;
        s.hz = 2.0f;
        CHECK (proc.setAnimatorSettings (s, "Animator speed"));
        run (proc, playHead, 0.0, 1.0);   // a second is two quarter notes at 120 BPM
        const double afterSecond = proc.getAnimatorPhase();
        CHECK (afterSecond >= 0.0 && afterSecond < 1.0);
        s.sync = true;
        CHECK (proc.setAnimatorSettings (s, "Animator speed"));

        // off again: the puck goes back to its parameters
        CHECK (proc.setAnimatorEnabled (false));
        oneBlock (0.5);
        CHECK (std::abs (proc.getMacroValue (0) - 0.75f) < 1.0e-5f);
        setParam (proc, ug::idx::puckX, 0.0f);
        CHECK (proc.unassignMacro (decay));
    }

    // the default macros and clearing the macros leave the animator alone
    {
        auto s = proc.getMacroLayer().animator;
        s.path = 9;
        s.mode = ug::AnimatorMode::retrigger;
        CHECK (proc.setAnimatorSettings (s, "Animator path"));
        CHECK (proc.applyDefaultMacros() && proc.getMacroLayer().animator == s && proc.clearMacros() && proc.getMacroLayer().animator == s);
    }

    // presets keep the settings and the switch; one without them clears them; the file says so only when there is something
    {
        CHECK (proc.setAnimatorEnabled (true));
        const auto layer = proc.getMacroLayer();
        CHECK (proc.savePreset ({ "Moves", "Path" }) && ! proc.isProgramModified());
        ug::PresetInfo info;
        CHECK (ug::PresetLibrary::load ({ "Moves", "Path" }, info) && info.macroLayer == layer && info.values[static_cast<size_t> (ug::idx::animatorOn)] == 1.0f);

        const auto json = juce::JSON::parse (folder.getChildFile ("Moves").getChildFile ("Path.ugpreset").loadFileAsString());
        CHECK (static_cast<int> (json["macros"]["animator"]["path"]) == 10 && json["macros"]["animator"]["mode"] == juce::var ("retrigger") && json["params"].getDynamicObject()->hasProperty ("p384"));

        // modified: the switch and each setting count
        CHECK (! proc.isProgramModified() && proc.setAnimatorEnabled (false) && proc.isProgramModified() && proc.setAnimatorEnabled (true) && ! proc.isProgramModified());
        auto changed = layer.animator;
        changed.bars = 0;
        CHECK (proc.setAnimatorSettings (changed, "Animator speed") && proc.isProgramModified() && proc.setAnimatorSettings (layer.animator, "Animator speed") && ! proc.isProgramModified());

        proc.initPreset();
        CHECK (proc.getMacroLayer().animator.isDefault() && ! proc.isAnimatorEnabled());
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer() == layer && proc.isAnimatorEnabled());

        CHECK (proc.setAnimatorEnabled (false) && proc.setAnimatorSettings (ug::AnimatorSettings(), "Animator path"));
        proc.setMorphEnabled (false);
        proc.clearSnapshots();
        CHECK (proc.getMacroLayer().isEmpty());
        CHECK (proc.savePreset ({ "Moves", "Plain" }));
        const auto plainJson = juce::JSON::parse (folder.getChildFile ("Moves").getChildFile ("Plain.ugpreset").loadFileAsString());
        CHECK (! plainJson.hasProperty ("macros") && ! plainJson["params"].getDynamicObject()->hasProperty ("p384"));
        CHECK (proc.loadPreset ({ "Moves", "Path" }) && proc.getMacroLayer() == layer && proc.isAnimatorEnabled());
        CHECK (proc.loadPreset ({ "Moves", "Plain" }) && proc.getMacroLayer().animator.isDefault() && ! proc.isAnimatorEnabled());
        CHECK (proc.undoHistory.undo() && proc.getMacroLayer() == layer && proc.isAnimatorEnabled());

        // a session keeps both
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        UltraGateAudioProcessor other;
        other.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        CHECK (other.getMacroLayer() == layer && other.getMacroLayer().animator.path == 9 && other.isAnimatorEnabled());

        // GENERATE BANK keeps the animator of the sound it starts from
        ug::GenerateSource source;
        source.values = proc.currentValues();
        source.context = proc.randomizerContext();
        source.macroLayer = layer;
        ug::GenerateRequest request;
        request.prefix = "Moves";
        request.count = 2;
        request.startSeed = 3;
        const auto made = ug::generateBank (request, source);
        bool all = made.ok && made.written == 2;
        if (const auto bank = ug::PresetLibrary::scanBank (made.bank))
            for (const auto& preset : bank.value().presets)
                all = all && preset.macroLayer == layer && preset.values[static_cast<size_t> (ug::idx::animatorOn)] == 1.0f;
        CHECK (all);

        // Mutate does not count a source that only has the animator on as another sound
        auto current = proc.currentValues();
        auto twin = current;
        twin[static_cast<size_t> (ug::idx::animatorOn)] = 1.0f - twin[static_cast<size_t> (ug::idx::animatorOn)];
        ug::MutateReport report;
        ug::RandomizerOptions options;
        options.seed = 5;
        options.amount = 1.0f;
        ug::mutate (current, proc.randomizerContext(), { twin }, options, {}, &report);
        CHECK (report.usable == 0);
    }

    ug::PresetLibrary::setFolderOverride (previousFolder);
    folder.deleteRecursively();
}

} // namespace

void runMacroTests (const TestEnv& env)
{
    testMacrosEngineAndState (env);
    testMacrosInPlugin (env);
    testMacroStripEditor (env);
    testMorphEngine (env);
    testMorphInPlugin (env);
    testAnimatorEngine (env);
    testAnimatorInPlugin (env);
}
} // namespace ugtest
