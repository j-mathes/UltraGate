// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "DebugReport.h"

#include <algorithm>
#include <cmath>

#include "Animator.h"
#include "Macros.h"
#include "ParameterSpec.h"
#include "PatternLayout.h"
#include "PluginProcessor.h"
#include "PresetLibrary.h"
#include "Settings.h"

namespace ug::report
{
namespace
{
    using juce::var;

    /** A JSON object that is built a property at a time (the order of the properties is the order they are set in). */
    class Obj
    {
    public:
        Obj& set (const juce::String& name, const var& value)
        {
            object->setProperty (juce::Identifier (name), value);
            return *this;
        }

        var get() const { return var (object.get()); }

    private:
        juce::DynamicObject::Ptr object { new juce::DynamicObject() };
    };

    double round4 (float v) noexcept { return std::round (static_cast<double> (v) * 1.0e4) / 1.0e4; }
    double round6 (double v) noexcept { return std::round (v * 1.0e6) / 1.0e6; }

    /** A folder or file as the report shows it: below %APPDATA% it starts with that, anywhere else only its own name is kept, so that no user name or drive layout leaks. */
    juce::String shortPath (const juce::File& file)
    {
        const auto appData = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);

        if (file == appData)
            return "%APPDATA%";

        if (file.isAChildOf (appData))
            return "%APPDATA%\\" + file.getRelativePathFrom (appData).replaceCharacter ('/', '\\');

        return file.getFileName();
    }

    juce::String below (const juce::File& file, const juce::File& folder)
    {
        return file.isAChildOf (folder) ? file.getRelativePathFrom (folder).replaceCharacter ('/', '\\') : file.getFileName();
    }

    // ---- parameters: what each one is called, where it belongs and how it reads -----------------------------------------------------------------
    const juce::StringArray& parameterGroups()
    {
        static const juce::StringArray groups { "Gate", "Patterns and timing", "Channel 1 Delay", "Channel 1 Filter", "Channel 1 Mod", "Channel 1 EQ", "Channel 1 Output",
                                                 "Channel 2 Delay", "Channel 2 Filter", "Channel 2 Mod", "Channel 2 EQ", "Channel 2 Output", "Macros", "Morph", "Animator" };
        return groups;
    }

    juce::String groupOf (int index)
    {
        if (index >= idx::attack && index <= idx::routing)
            return "Gate";

        if (index == idx::activePattern || index == idx::patternMode || index == idx::midiSwitching || index == idx::disableAutoSwitch || (index >= idx::stepSize && index <= idx::barFit))
            return "Patterns and timing";

        if (isMacroParameter (index))    return "Macros";
        if (isPuckParameter (index))     return "Morph";
        if (isAnimatorParameter (index)) return "Animator";

        static const char* const fxGroups[4] = { "Delay", "Filter", "Mod", "EQ" };

        for (int c = 0; c < 2; ++c)
        {
            for (int fx = 0; fx < 4; ++fx)
                if (index == idx::fxOn (c, fx))
                    return "Channel " + juce::String (c + 1) + " " + fxGroups[fx];

            const int base = idx::chain (c, 0);

            if (index >= base && index < base + 22)
            {
                const int offset = index - base;
                const char* part = offset <= 4 ? "Delay" : (offset <= 8 ? "Filter" : (offset <= 12 ? "Mod" : (offset <= 16 ? "EQ" : "Output")));
                return "Channel " + juce::String (c + 1) + " " + part;
            }
        }

        return "Other";
    }

    /** The parameters that are listed one by one: not the pattern cells (they are in the patterns), the unused legacy pattern parameters, or the reserved ones. */
    bool isListed (int index)
    {
        return ! isCellParameter (index) && ! isLegacyPatternParameter (index) && ! isReservedParameter (index);
    }

    /** A parameter the report compares with the preset: the same ones "modified" does (isProgramModified). */
    bool isCompared (int index)
    {
        return ! isReservedParameter (index) && ! isLegacyPatternParameter (index) && index != idx::activePattern;
    }

    juce::RangedAudioParameter* parameterOf (UltraGateAudioProcessor& proc, int index)
    {
        return proc.apvts.getParameter (paramId (index));
    }

    juce::String textOf (UltraGateAudioProcessor& proc, int index, float value)
    {
        if (auto* parameter = parameterOf (proc, index))
            return parameter->getText (juce::jlimit (0.0f, 1.0f, value), 0);

        return {};
    }

    var parameterEntry (UltraGateAudioProcessor& proc, int index)
    {
        const float value = parameterOf (proc, index)->getValue();
        Obj entry;
        entry.set ("index", index).set ("id", paramId (index)).set ("name", parameterName (index)).set ("group", groupOf (index))
             .set ("value", round4 (value)).set ("text", textOf (proc, index, value)).set ("default", round4 (defaultValue (index)));

        if (const int macro = proc.getMacroOf (index); macro >= 0)
        {
            const float effective = proc.getEffectiveValue (index);
            entry.set ("macro", macro + 1).set ("effective", round4 (effective)).set ("effectiveText", textOf (proc, index, effective));
        }

        return entry.get();
    }

    // ---- the pieces of the report --------------------------------------------------------------------------------------------------------------
    var buildPlugin (UltraGateAudioProcessor& proc)
    {
        Obj license;
        license.set ("checkCompiledIn", static_cast<bool> (ULTRAGATE_REQUIRE_LICENSE)).set ("activated", proc.isActivated());

        Obj plugin;
        plugin.set ("name", "UltraGate").set ("version", JucePlugin_VersionString)
              .set ("format", juce::AudioProcessor::getWrapperTypeDescription (proc.wrapperType))
#if JUCE_DEBUG
              .set ("build", "Debug")
#else
              .set ("build", "Release")
#endif
              .set ("parameters", kNumParams).set ("presetFormat", PresetLibrary::kPresetFormatVersion).set ("license", license.get());
        return plugin.get();
    }

    var buildSystem (UltraGateAudioProcessor& proc)
    {
        Obj host;
        host.set ("description", juce::PluginHostType().getHostDescription());

        Obj audio;
        audio.set ("sampleRate", round6 (proc.getSampleRate())).set ("blockSize", proc.getBlockSize())
             .set ("inputChannels", proc.getTotalNumInputChannels()).set ("outputChannels", proc.getTotalNumOutputChannels())
             .set ("ownTransport", proc.usesInternalClock());

        Obj system;
        system.set ("os", juce::SystemStats::getOperatingSystemName()).set ("os64Bit", juce::SystemStats::isOperatingSystem64Bit())
              .set ("cpu", juce::SystemStats::getCpuModel()).set ("cores", juce::SystemStats::getNumCpus())
              .set ("memoryMB", static_cast<int> (juce::SystemStats::getMemorySizeInMegabytes())).set ("language", juce::SystemStats::getDisplayLanguage())
              .set ("juce", juce::SystemStats::getJUCEVersion()).set ("host", host.get()).set ("audio", audio.get());
        return system.get();
    }

    var buildTiming (UltraGateAudioProcessor& proc)
    {
        const auto display = proc.getTimingDisplay();
        const auto layout = proc.currentLayout();

        Obj layoutObject;
        layoutObject.set ("steps", layout.steps).set ("stepQuarters", round6 (layout.stepQuarters)).set ("cycleQuarters", round6 (layout.cycleQuarters))
                    .set ("followsBar", layout.followsBar).set ("exactFit", layout.exactFit).set ("lastStepShortened", layout.lastStepShortened)
                    .set ("remainder", layout.remainder).set ("capped", layout.capped);

        Obj timing;
        timing.set ("valid", display.valid).set ("fromClock", display.fromClock).set ("tempo", round6 (display.tempo)).set ("numerator", display.numerator)
              .set ("denominator", display.denominator).set ("signatureKnown", display.signatureKnown).set ("bar", display.bar)
              .set ("playing", proc.transportPlaying.load()).set ("currentStep", proc.currentStep.load()).set ("livePattern", proc.getLivePattern().load())
              .set ("positionJumps", static_cast<int> (proc.getPositionJumps())).set ("layout", layoutObject.get());
        return timing.get();
    }

    var buildPreset (UltraGateAudioProcessor& proc, const UndoHistory::Values& reference, const MacroLayer& referenceMacros)
    {
        const auto ref = proc.getActivePreset();
        const bool loaded = ref.isValid();
        const auto library = PresetLibrary::getFolder();

        Obj preset;
        preset.set ("loaded", loaded).set ("name", loaded ? ref.name : juce::String ("Init")).set ("bank", loaded ? ref.bank : juce::String())
              .set ("id", ref.id).set ("modified", proc.isProgramModified()).set ("legacy", proc.isActivePresetLegacy())
              .set ("comparedWith", loaded ? "the preset as it was loaded or last saved" : "the default settings (no preset is loaded)");

        PresetInfo info;
        const bool onDisk = loaded && PresetLibrary::load (ref, info);

        preset.set ("fileFound", onDisk);

        if (onDisk)
        {
            Obj meta;
            meta.set ("author", info.meta.author).set ("category", info.meta.category).set ("description", info.meta.description)
                .set ("createdAt", info.meta.createdAt).set ("modifiedAt", info.meta.modifiedAt);
            juce::Array<var> tags;
            for (const auto& tag : info.meta.tags)
                tags.add (tag);
            meta.set ("tags", tags);

            preset.set ("id", info.meta.id).set ("file", below (info.file, library)).set ("formatVersion", info.formatVersion)
                  .set ("positionInBank", PresetLibrary::positionInBank (ref)).set ("metadata", meta.get());

            if (const auto note = PresetLibrary::hostLimitNote (ref); note.isNotEmpty())
                preset.set ("hostLimitNote", note);
        }

        // what differs from the preset: the same comparison as the * in the toolbar
        juce::Array<var> differences;

        for (int i = 0; i < kNumParams; ++i)
        {
            if (! isCompared (i))
                continue;

            const float now = parameterOf (proc, i)->getValue(), before = reference[static_cast<size_t> (i)];

            if (std::abs (now - before) > 1.0e-3f)
            {
                Obj item;
                item.set ("index", i).set ("id", paramId (i)).set ("name", parameterName (i)).set ("group", groupOf (i))
                    .set ("preset", round4 (before)).set ("presetText", textOf (proc, i, before)).set ("current", round4 (now)).set ("currentText", textOf (proc, i, now));
                differences.add (item.get());
            }
        }

        const auto layer = proc.getMacroLayer();
        Obj layerObject;
        layerObject.set ("differs", layer != referenceMacros).set ("presetAssignments", static_cast<int> (referenceMacros.assignments.size()))
                   .set ("currentAssignments", static_cast<int> (layer.assignments.size()));

        preset.set ("differences", differences).set ("macroLayer", layerObject.get());

        Obj program;
        program.set ("bank", proc.getProgramBank()).set ("hostProgram", proc.getCurrentProgram()).set ("hostPrograms", UltraGateAudioProcessor::kHostPrograms);
        preset.set ("program", program.get());
        return preset.get();
    }

    var buildOptions (UltraGateAudioProcessor& proc)
    {
        Obj session;
        session.set ("smoothProgramChanges", proc.getSmoothProgramChanges()).set ("glideTimeMs", proc.getGlideTimeMs())
               .set ("restartPatternOnChange", proc.getRestartOnProgramChange()).set ("keepMyPatterns", proc.getKeepPatternsOnLoad())
               .set ("oversampleDrive", proc.getDriveOversampling()).set ("softClipOutput", proc.getSoftClip());

        const auto m = Settings::meters();
        static const char* const peaks[2] = { "digital", "true" };
        static const char* const vu[4] = { "standard", "K-20", "K-14", "K-12" };
        static const char* const scales[3] = { "EBU +18", "EBU +9", "absolute" };
        Obj meters;
        meters.set ("peaks", peaks[static_cast<int> (m.peakKind)]).set ("releaseDbPerSecond", m.releaseDbPerSecond).set ("peakHoldMs", m.peakHoldMs)
              .set ("vu", vu[static_cast<int> (m.vuMode)]).set ("resolutionMs", m.vuResolutionMs).set ("inertiaMs", m.rangeInertiaMs)
              .set ("scale", scales[static_cast<int> (m.loudnessScale)]).set ("targetLufs", m.targetLufs).set ("toleranceLu", round6 (m.toleranceTenths / 10.0))
              .set ("showMaximum", m.showMaximum).set ("showRange", m.showRange).set ("showHistogram", m.showHistogram);

        const auto t = Settings::transport();
        Obj transport;
        transport.set ("tempo", round6 (t.tempo)).set ("numerator", t.numerator).set ("denominator", t.denominator).set ("tapTaps", Settings::tapTaps());

        const auto r = Settings::randomizer();
        Obj randomizer;
        randomizer.set ("modules", "0x" + juce::String::toHexString (static_cast<int> (r.modules))).set ("changeTypes", r.changeTypes).set ("amount", round4 (r.amount))
                  .set ("reach", r.reach == Reach::wide ? "wide" : "typical")
                  .set ("styles", "0x" + juce::String::toHexString (static_cast<int> (r.styles)))
                  .set ("combine", r.combine == Combine::mix ? "mix" : (r.combine == Combine::pickOne ? "pick one" : "widen"))
                  .set ("patterns", "0x" + juce::String::toHexString (static_cast<int> (r.patterns))).set ("selectedPatternOnly", r.selectedPatternOnly)
                  .set ("density", round4 (r.density)).set ("accent", round4 (r.accent)).set ("ties", round4 (r.ties)).set ("euclidean", r.euclidean).set ("learn", r.learn);

        const auto g = Settings::generator();
        const auto n = Settings::generate();
        Obj generator;
        generator.set ("mode", g.mutate ? "mutate" : "randomize").set ("method", g.method == MutateMethod::swap ? "swap" : "crossover")
                 .set ("scope", g.scope == MutateScope::bank ? "bank" : "library").set ("generateBankPrefix", n.prefix).set ("generateBankCount", n.count);

        Obj user;
        user.set ("highContrast", Settings::highContrast()).set ("beatDividers", Settings::beatDividers()).set ("timingPanelOpen", Settings::timingExpanded())
            .set ("favourites", Settings::favourites().size()).set ("meters", meters.get()).set ("standaloneTransport", transport.get())
            .set ("randomizer", randomizer.get()).set ("generator", generator.get());

        if (Settings::lastSaveFailed())   // only when it happened: the settings file could not be written, so the options above are not kept
            user.set ("settingsSaveFailed", true);

        Obj editor;
        editor.set ("width", proc.editorWidth.load()).set ("height", proc.editorHeight.load());

        Obj options;
        options.set ("session", session.get()).set ("user", user.get()).set ("editor", editor.get());
        return options.get();
    }

    var buildPatterns (UltraGateAudioProcessor& proc)
    {
        const auto value = [&proc] (int index) { return parameterOf (proc, index)->getValue(); };
        static const char* const modes[4] = { "Selected", "1>2", "3>4", "1>4" };

        Obj settings;
        settings.set ("selected", decodePatternNumber (value (idx::activePattern))).set ("mode", modes[static_cast<int> (decodePatternMode (value (idx::patternMode)))])
                .set ("midiSwitching", value (idx::midiSwitching) > 0.5f).set ("autoSwitching", value (idx::disableAutoSwitch) < 0.5f)
                .set ("stepSize", textOf (proc, idx::stepSize, value (idx::stepSize))).set ("stepFeel", textOf (proc, idx::stepFeel, value (idx::stepFeel)))
                .set ("lengthMode", textOf (proc, idx::lengthMode, value (idx::lengthMode))).set ("freeLength", decodePatternLength (value (idx::patternLength)))
                .set ("barFit", textOf (proc, idx::barFit, value (idx::barFit)));

        juce::Array<var> patterns;

        for (int p = 1; p <= kNumPatterns; ++p)
        {
            juce::String steps, ties;
            int stepCount = 0, tieCount = 0;

            for (int n = 1; n <= kMaxSteps; ++n)
            {
                const bool step = value (idx::patternStep (p, n)) > 0.5f, tie = value (idx::patternTie (p, n)) > 0.5f;
                steps << (step ? '1' : '0');
                ties << (tie ? '1' : '0');
                stepCount += step ? 1 : 0;
                tieCount += (step && tie) ? 1 : 0;
            }

            Obj pattern;
            pattern.set ("number", p).set ("steps", steps).set ("ties", ties).set ("stepsOn", stepCount).set ("tied", tieCount);
            patterns.add (pattern.get());
        }

        settings.set ("patterns", patterns);
        return settings.get();
    }

    var buildParameters (UltraGateAudioProcessor& proc, var& rawValues, var& groups)
    {
        juce::Array<var> list;
        Obj raw;

        for (int i = 0; i < kNumParams; ++i)
        {
            raw.set (paramId (i), round6 (parameterOf (proc, i)->getValue()));

            if (isListed (i))
                list.add (parameterEntry (proc, i));
        }

        juce::Array<var> groupNames;
        for (const auto& group : parameterGroups())
            groupNames.add (group);

        rawValues = raw.get();
        groups = groupNames;
        return list;
    }

    var buildMacros (UltraGateAudioProcessor& proc)
    {
        const auto layer = proc.getMacroLayer();

        juce::Array<var> macroList;
        for (int m = 0; m < kNumMacros; ++m)
        {
            Obj macro;
            macro.set ("number", m + 1).set ("name", macros::displayName (layer, m)).set ("dial", round4 (parameterOf (proc, idx::macro (m + 1))->getValue()))
                 .set ("value", round4 (proc.getMacroValue (m))).set ("drivenByMorph", proc.isMacroMorphed (m)).set ("controls", layer.countFor (m));
            macroList.add (macro.get());
        }

        juce::Array<var> assignments;
        for (const auto& a : layer.assignments)
        {
            const float stored = parameterOf (proc, a.param)->getValue(), effective = proc.getEffectiveValue (a.param);
            Obj item;
            item.set ("param", paramId (a.param)).set ("name", parameterName (a.param)).set ("macro", a.macro + 1).set ("macroName", macros::displayName (layer, a.macro))
                .set ("amount", round4 (a.amount)).set ("stored", round4 (stored)).set ("storedText", textOf (proc, a.param, stored))
                .set ("effective", round4 (effective)).set ("effectiveText", textOf (proc, a.param, effective));
            assignments.add (item.get());
        }

        Obj result;
        result.set ("macros", macroList).set ("assignments", assignments);
        return result.get();
    }

    var buildMorph (UltraGateAudioProcessor& proc)
    {
        const auto layer = proc.getMacroLayer();
        const auto puck = proc.getLivePuck();
        const auto weights = morph::weights (puck.first, puck.second);

        juce::Array<var> mask, snapshots, weightList;

        for (int m = 0; m < kNumMacros; ++m)
            mask.add (((layer.morph.mask >> m) & 1u) != 0u);

        for (int c = 0; c < kNumCorners; ++c)
        {
            juce::Array<var> row;
            for (int m = 0; m < kNumMacros; ++m)
                row.add (round4 (layer.morph.snapshot[static_cast<size_t> (c)][static_cast<size_t> (m)]));
            snapshots.add (row);
            weightList.add (round4 (weights[static_cast<size_t> (c)]));
        }

        Obj parameters, live;
        parameters.set ("x", round4 (parameterOf (proc, idx::puckX)->getValue())).set ("y", round4 (parameterOf (proc, idx::puckY)->getValue()));
        live.set ("x", round4 (puck.first)).set ("y", round4 (puck.second));

        Obj result;
        result.set ("enabled", layer.morph.enabled).set ("macrosDriven", mask).set ("snapshots", snapshots).set ("puckParameters", parameters.get())
              .set ("puck", live.get()).set ("weights", weightList);
        return result.get();
    }

    var buildAnimator (UltraGateAudioProcessor& proc)
    {
        const auto a = proc.getMacroLayer().animator;
        const auto puck = proc.getLivePuck();

        Obj shape;
        shape.set ("size", round4 (a.size)).set ("stretch", round4 (a.stretch)).set ("rotate", round4 (a.rotate)).set ("moveX", round4 (a.moveX)).set ("moveY", round4 (a.moveY))
             .set ("start", round4 (a.start)).set ("flip", a.flip).set ("locked", a.locked);

        Obj live;
        live.set ("x", round4 (puck.first)).set ("y", round4 (puck.second));

        Obj result;
        result.set ("on", proc.isAnimatorEnabled()).set ("path", a.path + 1).set ("pathName", animator::pathName (a.path)).set ("reverse", a.reverse).set ("sync", a.sync)
              .set ("trip", animator::speedText (a)).set ("bars", a.bars).set ("hz", round4 (a.hz))
              .set ("mode", a.mode == AnimatorMode::follow ? "follow" : (a.mode == AnimatorMode::retrigger ? "retrigger" : "freeze"))
              .set ("shape", shape.get()).set ("phase", round4 (static_cast<float> (proc.getAnimatorPhase()))).set ("puck", live.get());
        return result.get();
    }

    var buildLibrary()
    {
        juce::Array<var> banks;
        int total = 0;

        for (const auto& name : PresetLibrary::listBanks())
        {
            const auto bank = PresetLibrary::scanBank (name);
            const int count = bank.has_value() ? static_cast<int> (bank->presets.size()) : 0;
            int legacy = 0;

            if (bank.has_value())
                for (const auto& preset : bank->presets)
                    legacy += preset.legacy ? 1 : 0;

            total += count;
            Obj item;
            item.set ("name", name).set ("presets", count).set ("originalFormat", legacy);
            banks.add (item.get());
        }

        Obj library;
        library.set ("folder", shortPath (PresetLibrary::getFolder())).set ("bankCount", banks.size()).set ("presetCount", total).set ("banks", banks);
        return library.get();
    }

    var buildUndo (UltraGateAudioProcessor& proc)
    {
        const auto undo = proc.undoHistory.getUndoNames (1000);
        const auto redo = proc.undoHistory.getRedoNames (1000);

        juce::Array<var> recent, ahead;
        for (int i = 0; i < std::min (12, undo.size()); ++i)
            recent.add (undo[i]);
        for (int i = 0; i < std::min (6, redo.size()); ++i)
            ahead.add (redo[i]);

        Obj result;
        result.set ("undoSteps", undo.size()).set ("redoSteps", redo.size()).set ("recent", recent).set ("redoNext", ahead);
        return result.get();
    }
} // namespace

// ---------------------------------------------------------------------------------------------------------------------------------------------------
juce::var build (UltraGateAudioProcessor& proc)
{
    UndoHistory::Values reference {};
    MacroLayer referenceMacros;
    proc.getPresetReference (reference, referenceMacros);

    var rawValues, groups;
    const auto parameters = buildParameters (proc, rawValues, groups);

    Obj root;
    root.set ("format", "ultragate-report").set ("reportVersion", kReportVersion).set ("generatedAt", juce::Time::getCurrentTime().toISO8601 (true))
        .set ("plugin", buildPlugin (proc)).set ("system", buildSystem (proc)).set ("timing", buildTiming (proc))
        .set ("preset", buildPreset (proc, reference, referenceMacros)).set ("options", buildOptions (proc)).set ("patterns", buildPatterns (proc))
        .set ("parameterGroups", groups).set ("parameters", parameters).set ("macros", buildMacros (proc)).set ("morph", buildMorph (proc))
        .set ("animator", buildAnimator (proc)).set ("library", buildLibrary()).set ("undo", buildUndo (proc)).set ("rawValues", rawValues);
    return root.get();
}

juce::String toJsonText (const juce::var& report)
{
    return juce::JSON::toString (report, false, 6) + "\n";
}

juce::String suggestedName()
{
    return "UltraGate-report-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
}

Result write (UltraGateAudioProcessor& proc, const juce::File& baseFile)
{
    Result result;
    auto name = baseFile.getFileName();

    for (const char* extension : { ".json", ".html", ".htm" })
        if (name.endsWithIgnoreCase (extension))
        {
            name = name.dropLastCharacters (juce::String (extension).length());
            break;
        }

    if (name.isEmpty())
    {
        result.error = "There is no file name.";
        return result;
    }

    const auto folder = baseFile.getParentDirectory();

    if (! folder.createDirectory())
    {
        result.error = "The folder \"" + folder.getFileName() + "\" could not be made.";
        return result;
    }

    result.jsonFile = folder.getChildFile (name + ".json");
    result.htmlFile = folder.getChildFile (name + ".html");

    const auto data = build (proc);
    const auto json = toJsonText (data);
    const auto html = toHtml (data, json);

    if (! result.jsonFile.replaceWithText (json))
    {
        result.error = "Could not write " + result.jsonFile.getFileName() + ".";
        return result;
    }

    if (! result.htmlFile.replaceWithText (html))
    {
        result.error = "Could not write " + result.htmlFile.getFileName() + ".";
        return result;
    }

    result.ok = true;
    return result;
}
} // namespace ug::report
