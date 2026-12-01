// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <atomic>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "ChannelChain.h"
#include "Animator.h"
#include "Dsp.h"
#include "GateSequencer.h"
#include "LevelMeter.h"
#include "Macros.h"
#include "MeterAnalyser.h"
#include "ParameterLayout.h"
#include "ParameterSpec.h"
#include "PresetLibrary.h"
#include "Randomizer.h"
#include "Mutator.h"
#include "TransportClock.h"
#include "UndoHistory.h"

class UltraGateAudioProcessor : public juce::AudioProcessor,
                                private juce::AudioProcessorValueTreeState::Listener,
                                private juce::Timer
{
public:
    UltraGateAudioProcessor();
    ~UltraGateAudioProcessor() override;

    // --- AudioProcessor ---------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    /** The host sees a fixed number of programs: VST3 hosts size their program list when the plugin is first created and
        never again, while the program bank changes whenever a preset from another bank is loaded. Program n is the
        n-th preset of the program bank (so it matches the MIDI program change number); slots beyond the bank are named
        "(empty)" and ignored. With no presets at all, program 0 is "Init" and loads the default settings. A bank with more
        presets than slots is only reachable up to the last slot from the host; the current program then reads as the last
        slot so that the number stays in range. */
    static constexpr int kHostPrograms = ug::PresetLibrary::kMaxHostPrograms;

    int getNumPrograms() override                   { return kHostPrograms; }
    int getCurrentProgram() override { return currentProgram.load (std::memory_order_relaxed); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}   // programs are the presets of the bank, renamed on disk

    /** True when any setting differs from the loaded preset (or from the defaults while no preset is loaded). Pattern
        memory and the active pattern are ignored, but live steps and ties are not, so AUTO / MIDI pattern switching can
        make this true. */
    bool isProgramModified() const;
    /** What "unmodified" means: the stored values and macro layer of the loaded preset (the defaults while none is loaded), which isProgramModified compares with. */
    void getPresetReference (ug::UndoHistory::Values& values, ug::MacroLayer& macros) const;

    // --- Presets (see PresetLibrary.h). All of these are for the message thread. ----------------------------
    /** The preset that is loaded, or an empty reference while none is ("Init"). */
    ug::PresetRef getActivePreset() const;
    /** Name of the loaded preset, or "Init". */
    juce::String getActivePresetName() const;
    /** The bank whose presets are the host's programs (the bank of the last preset that was loaded). */
    juce::String getProgramBank() const;
    /** Loads a preset as one undo step. Its bank becomes the program bank. */
    bool loadPreset (const ug::PresetRef& ref);
    /** Moves through the presets of the program bank, wrapping around, reading the preset's file again so that edits
        made outside the plugin are picked up. With no preset loaded, forwards starts at the first one and backwards at
        the last. Returns false if the bank is empty (or the preset's file is gone, in which case the bank is re-read). */
    bool stepProgram (int delta);
    /** Saves the current settings as a preset (overwriting one of that name) and makes it the active preset. `info`
        replaces the preset's author, category, tags and description; without it an existing preset keeps its own. */
    bool savePreset (const ug::PresetRef& ref, const ug::PresetMeta* info = nullptr);
    /** True while the loaded preset is a file of the original format (its settings were converted when it was loaded). SAVE does not
        overwrite such a file: it saves a copy in the new format instead (see saveAsNewFormat). */
    bool isActivePresetLegacy() const;
    /** Saves a preset of the original format as a new preset in the new format, next to it; the original is not touched. */
    std::optional<ug::PresetRef> saveAsNewFormat (const ug::PresetRef& ref);
    /** The same for every preset of a bank, into a new bank "<bank> (new format)". Returns its name, or empty. */
    juce::String saveBankAsNewFormat (const juce::String& bank);
    /** Saves the current settings over the loaded preset (the SAVE button). False if no preset is loaded or its file is gone, or
        if it is of the original format. */
    bool saveActivePreset();
    /** Replaces the author, category, tags and description of a preset, keeping its stored values. */
    bool updatePresetInfo (const ug::PresetRef& ref, const ug::PresetMeta& info);
    /** Loads the default settings and unloads the preset ("Init") as one undo step. */
    void initPreset (bool notifyHost = true);
    bool deletePreset (const ug::PresetRef& ref);
    bool renamePreset (const ug::PresetRef& ref, const juce::String& newName);
    /** Renames a bank; the loaded preset and the program bank follow it. */
    bool renameBank (const juce::String& oldName, const juce::String& newName);
    /** Deletes a bank and its presets (to the Recycle Bin). If the loaded preset was in it, the settings stay as they are
        but no longer belong to a preset. */
    bool deleteBank (const juce::String& name);
    /** Moves a preset to another bank; if it is the loaded one, it stays loaded. */
    bool movePreset (const ug::PresetRef& ref, const juce::String& targetBank);
    /** Moves a preset up or down in its bank's play order (see PresetLibrary::movePresetInOrder). The host's program
        numbers follow, so the program list is read again. */
    bool movePresetInOrder (const ug::PresetRef& ref, int delta);
    /** Re-reads the program bank from disk (after presets were added, removed or changed outside the plugin). */
    void refreshPrograms();
    /** After presets were added, changed or reset by files (import, restore): re-reads the program bank and the loaded
        preset's stored values, so the * marker compares against what is on disk now. */
    void refreshLibrary();
    /** The loaded preset is gone (or leaves the library): the settings stay, but belong to no preset. */
    void forgetActivePreset();
    /** Installs the banks built into the plugin the first time (see PresetLibrary::installEmbeddedBanks). Called when the
        plugin is prepared to play or its editor is opened, never from the constructor. */
    void installBuiltInBanks();

    // --- What a program or preset change does (saved as user settings, see Settings.h) -----------------------
    /** Glide the effect settings to their new values when a program or preset is loaded (default on). */
    bool getSmoothProgramChanges() const noexcept   { return smoothProgramChanges.load (std::memory_order_relaxed); }
    void setSmoothProgramChanges (bool enabled);
    /** How long the glide takes, in milliseconds (5 to 500, default 50). With save = false the value is only used
        for now (while a slider is being dragged); it is written to the user settings when save is true. */
    int getGlideTimeMs() const noexcept             { return glideTimeMs.load (std::memory_order_relaxed); }
    void setGlideTimeMs (int milliseconds, bool save = true);
    /** Start the pattern chain over at the next bar after loading a program or preset (default off: it carries on). */
    bool getRestartOnProgramChange() const noexcept { return restartOnProgramChange.load (std::memory_order_relaxed); }
    void setRestartOnProgramChange (bool enabled);
    /** Loading a preset (or a host program change) leaves the step pattern, ties and the four stored patterns as they are,
        and takes everything else from the preset. INIT still resets everything. Default off. */
    bool getKeepPatternsOnLoad() const noexcept     { return keepPatternsOnLoad.load (std::memory_order_relaxed); }
    void setKeepPatternsOnLoad (bool enabled);

    /** Run the Drive of the EQ stage at twice the sample rate, so what it creates above the Nyquist frequency is filtered
        out instead of folded back as aliasing (default off, which is the original sound). It belongs to this instance and
        is saved with the session; it is not one of the 113 parameters, so presets, programs and sessions made without it
        are unchanged. Not part of the undo history. */
    bool getDriveOversampling() const noexcept      { return driveOversampling.load (std::memory_order_relaxed); }
    void setDriveOversampling (bool enabled) noexcept { driveOversampling.store (enabled, std::memory_order_relaxed); }

    /** Bend the peaks of the output smoothly towards full scale (a soft clip, see ug::dsp::softClip) instead of cutting them off
        at full scale (the hard clip at +/-1). Default off, which is the original sound. It belongs to this instance and is saved
        with the session, like the drive oversampling: it is not a parameter. Not part of the undo history. */
    bool getSoftClip() const noexcept               { return softClip.load (std::memory_order_relaxed); }
    void setSoftClip (bool enabled) noexcept        { softClip.store (enabled, std::memory_order_relaxed); }
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Shared with the editor --------------------------------------------------
    std::shared_ptr<ug::ModeLinks> modeLinks = std::make_shared<ug::ModeLinks>();   // must precede apvts
    juce::AudioProcessorValueTreeState apvts;
    ug::UndoHistory undoHistory { apvts, [this] (const ug::UndoHistory::Values& values, const ug::PresetRef& preset, const ug::MacroLayer* layer)
                                  {
                                      applyParameterValues (values, resolveUndoTarget (preset));
                                      if (layer != nullptr)
                                          applyMacroLayer (*layer);
                                      updateHostDisplay (ChangeDetails().withProgramChanged (true));
                                  } };

    /** Active playback step 1..32, or 0 when idle/bypassed or in the silent end of a bar. Written by the audio thread, read by the UI. */
    std::atomic<int> currentStep { 0 };
    std::atomic<bool> transportPlaying { false };
    /** How many steps the pattern has for the block that was processed last (1..32). */
    std::atomic<int> patternSteps { ug::kNumSteps };

    /** The timing of the patterns: what the user asks for with the timing strip's panel. Everything left empty stays.
        The patterns follow the change so that the rhythm stays: a new step size moves every step to where it was in time (and in FREE the
        length follows, so the pattern keeps its duration), a new FREE length spreads the steps over the new length. Switching between AUTO
        and FREE only changes how the length is decided: FREE starts at the length AUTO had. One undo step. */
    struct TimingChange
    {
        std::optional<ug::StepSize> size;
        std::optional<ug::StepFeel> feel;
        std::optional<bool> freeLength;
        std::optional<int> length;            // FREE length; also switches to FREE
        std::optional<bool> shortenLast;
    };

    /** Returns false if nothing changed. Message thread. */
    bool changePatternTiming (const TimingChange& change);

    /** How the pattern is laid out right now (steps, step length, what repeats), worked out from the settings and the time signature the
        footer shows. For the editor; the audio thread uses the sequencer's own copy. */
    ug::PatternLayout currentLayout() const;

    /** Randomizes the modules the options include (see Randomizer.h). One undo step, the effects glide to their new values when SMOOTH PROGRAM
        CHANGES is on, and the loaded preset stays loaded (it shows as modified). A seed of 0 in the options means a new one is made. Returns the seed that
        was used, so the result can be made again; the values are unchanged (and no undo step is recorded) when nothing would change. Message thread. */
    uint64_t randomize (ug::RandomizerOptions options);

    /** What a Mutate did. */
    struct MutateOutcome
    {
        enum class Status { done, noSources, unchanged };

        Status status = Status::noSources;
        uint64_t seed = 0;          // the seed that was used, so the result can be made again
        int sources = 0;            // how many presets could give something
        uint32_t modules = 0;       // the modules that changed (a bit for each, see ug::moduleBit)
        juce::String partner;       // CROSSOVER: the name of the preset the modules came from
    };

    /** Mutates the sound with modules and patterns of other presets of the library (see Mutator.h): the whole library or the loaded preset's bank
        (`settings.scope`), limited to the presets of the categories in `options.styles` when there are any. The loaded preset itself is never a
        source. CROSSOVER takes `partner` (a preset of the library, even one outside the chosen categories) when it is given, otherwise the seed
        chooses. One undo step, the effects glide when SMOOTH PROGRAM CHANGES is on, and the loaded preset stays loaded. A seed of 0 means a new one is
        made. Nothing changes (and nothing is recorded) with no source or when nothing would change. Message thread. */
    MutateOutcome mutate (ug::RandomizerOptions options, ug::MutateSettings settings, const ug::PresetRef* partner = nullptr);

    /** The 374 values as they are now (what a batch of variations starts from), and what the Randomizer needs to know about the moment: the bar
        of the time signature the footer shows and the selected pattern. */
    ug::RandomizerValues currentValues() const { return captureValues(); }
    ug::RandomizerContext randomizerContext() const;

    // --- Macros (see Macros.h): the layer is what the preset keeps (names and assignments); the values of the macros are the parameters p374..p381 ---------
    /** The macro layer as it is now. */
    ug::MacroLayer getMacroLayer() const;
    /** Makes `layer` the macro layer as one undo step called `undoName`. False (and nothing recorded) if it is what it was. Message thread. */
    bool setMacroLayer (const ug::MacroLayer& layer, const juce::String& undoName);
    /** The edits the editor makes: each is one undo step. assignMacro uses the amount that takes the control to the far end of its travel (macros::defaultAmount of its
        stored value); a control that is not a target is refused. */
    bool assignMacro (int param, int macro);
    bool unassignMacro (int param);
    bool setMacroAmount (int param, float amount);
    bool renameMacro (int macro, const juce::String& name);
    /** Assigns the default set of eight macros over the controls of the sound (macros::defaultLayer), replacing the layer. */
    bool applyDefaultMacros();
    /** Removes every assignment and name (the morph is kept). */
    bool clearMacros();
    /** Makes `layer` the live layer without recording an undo step (a range that is being dragged); setMacroLayer afterwards, from the layer the drag started with,
        records the whole change as one step. */
    void previewMacroLayer (const ug::MacroLayer& layer) { applyMacroLayer (layer); }
    /** What a control is at now, with the macro that drives it applied (its stored value when it has none), 0..1. */
    float getEffectiveValue (int param) const noexcept { return effectiveValue (param); }
    /** The macro (0 to kNumMacros - 1) that drives a control, or -1. */
    int getMacroOf (int param) const noexcept { return juce::isPositiveAndBelow (param, ug::kNumParams) ? macroSlot[static_cast<size_t> (param)].load (std::memory_order_relaxed) : -1; }

    // --- The morph (Macros.h, PLAN_generators.md 6.2): the pad's four snapshots of the macro values and the puck (the parameters Morph X and Y) -------------------
    /** What a macro is now, 0 to 1: the blend the puck makes of the snapshots when the morph drives it, else its dial. This is what the controls follow. */
    float getMacroValue (int macro) const noexcept { return macroValue (macro); }
    /** True when the morph (on, and switched on for this macro) drives the macro: its dial then only shows the value. */
    bool isMacroMorphed (int macro) const noexcept;
    /** The edits of the pad; each is one undo step. The morph switches itself on with the first snapshot that is made or stored. */
    bool setMorphEnabled (bool enabled);
    bool setMorphSwitch (int macro, bool on);
    bool setAllMorphSwitches (bool on);
    /** Gives a corner (0 to 3) random macro values (a seed of 0 makes one); the same seed gives the same values. */
    bool randomizeSnapshot (int corner, uint64_t seed = 0);
    /** Stores what the macros are now (their dials, or the blend where the morph drives them) in a corner. */
    bool captureSnapshot (int corner);
    bool clearSnapshots();

    // --- The animator (Animator.h, PLAN_generators.md 6.3): moves the puck along a path --------------------------------------------------------------------------
    /** Switches the animator (the parameter Animator) on or off; switching it on also switches the morph on when it is off (its own undo step first). */
    bool setAnimatorEnabled (bool enabled);
    bool isAnimatorEnabled() const noexcept { return raw (ug::idx::animatorOn) > 0.5f; }
    /** Makes `settings` the animator's settings as one undo step called `undoName` (they are part of the macro layer). */
    bool setAnimatorSettings (const ug::AnimatorSettings& settings, const juce::String& undoName);
    /** Where the puck is for the audio: the animator's place while it is on, else the parameters Morph X and Y. */
    std::pair<float, float> getLivePuck() const noexcept { return livePuck(); }
    /** Where on its path the animator is, 0 to 1 (before REVERSE). */
    double getAnimatorPhase() const noexcept { return animPhase.load (std::memory_order_relaxed); }

    // --- Timing: from the host, or from the Standalone's own transport ---------------------------------------------------------
    /** The Standalone has no host to supply a tempo, a time signature or a position, so it runs its own transport (the footer's
        PLAY / STOP, tempo and signature). A plugin in a host never uses it. It is on when the plugin is the Standalone. */
    bool usesInternalClock() const noexcept          { return useInternalClock.load (std::memory_order_relaxed); }
    void setUsesInternalClock (bool enabled) noexcept { useInternalClock.store (enabled, std::memory_order_relaxed); }

    /** The Standalone transport. The tempo and signature are saved with the user settings, the Standalone always starts stopped. */
    ug::TransportClock& getTransportClock() noexcept { return transportClock; }
    void setClockTempo (double bpm, bool save = true);
    void setClockSignature (int numerator, int denominator);

    /** The timing the last block ran on, for the footer: published by the audio thread. */
    struct TimingDisplay
    {
        double tempo = 120.0;
        int numerator = 4, denominator = 4;
        bool signatureKnown = false;   // false: the host gave no signature and 4/4 is assumed
        bool fromClock = false;        // the timing is the Standalone's own
        bool valid = false;            // a block has been processed: before that the values above are only defaults
        int bar = 0;                   // the bar the transport is in (1 is the first), 0 while it is not playing
    };

    TimingDisplay getTimingDisplay() const noexcept
    {
        return { shownTempo.load (std::memory_order_relaxed), shownNumerator.load (std::memory_order_relaxed),
                 shownDenominator.load (std::memory_order_relaxed), shownSignatureKnown.load (std::memory_order_relaxed),
                 usesInternalClock(), shownValid.load (std::memory_order_relaxed), shownBar.load (std::memory_order_relaxed) };
    }

    /** How many times the host looped or jumped the position while playing (counted by the audio thread; the editor watches it change). */
    unsigned getPositionJumps() const noexcept { return positionJumps.load (std::memory_order_relaxed); }

    /** The pattern (1..4) the sequencer plays right now. After a pattern is selected this lags behind the selected one until
        the sequencer switches at the start of the next cycle. */
    const std::atomic<int>& getLivePattern() const noexcept { return patternMemory.livePattern; }

    /** Last editor size (0 = never set). Saved with the plugin state and restored when the editor opens. */
    std::atomic<int> editorWidth { 0 }, editorHeight { 0 };

    /** What the level and loudness meters measure on the input and on the output, published by the audio thread. */
    ug::MeterBus inputMeter, outputMeter;

    bool isActivated() const noexcept { return activated.load (std::memory_order_relaxed); }

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void timerCallback() override;

    void syncPatternMemoryFromParameters();
    void mirrorPatternMemoryToParameters();
    /** Moves the patterns of a session in the original format into the pattern parameters. */
    void convertLegacySession();
    void applyParameterValues (const ug::UndoHistory::Values& values, const ug::PresetRef& preset,
                               const ug::PresetInfo* known = nullptr);
    ug::UndoHistory::Values captureValues() const;
    /** Makes `after` the sound as one undo step called `undoName`, the way a Randomize does: the changed parameters only, the pattern memory following,
        the effects gliding when smoothing is on. */
    void applyGeneratedValues (const ug::UndoHistory::Values& before, const ug::UndoHistory::Values& after, const char* undoName);
    /** Loads the preset's values as one undo step (the preset is already read). With "keep my patterns" on, the steps,
        ties and stored patterns are left as they are unless `honourKeepPatterns` is false (INIT). */
    void loadPresetInfo (const ug::PresetInfo& preset, bool honourKeepPatterns = true);
    /** Makes `ref` the active preset, with its stored values as the "unmodified" reference; `known` saves reading it
        again. An empty or unreadable reference means no preset is active. Switches the program bank to the preset's. */
    void setActivePreset (const ug::PresetRef& ref, const ug::PresetInfo* known);
    int indexOfActiveProgram() const;   // -1 if the active preset is not in the program bank; the lock must be held
    int hostProgramIndex() const;       // the same as the host sees it: 0 if there is none, at most the last slot; the lock must be held
    /** Where the preset of an undo step is now. A step remembers its preset by bank and name, and by id: if the preset was
        renamed or moved since, it is found by its id; if it is gone, the settings come back without a preset. */
    ug::PresetRef resolveUndoTarget (const ug::PresetRef& ref) const;

    float raw (int index) const noexcept { return rawValues[static_cast<size_t> (index)]->load (std::memory_order_relaxed); }
    /** The puck for the controls: where the animator has put it while it is on, else the parameters. */
    std::pair<float, float> livePuck() const noexcept
    {
        if (raw (ug::idx::animatorOn) > 0.5f)
            return { animX.load (std::memory_order_relaxed), animY.load (std::memory_order_relaxed) };

        return { raw (ug::idx::puckX), raw (ug::idx::puckY) };
    }
    /** A control's value with its macro applied: what the audio thread uses for the controls a macro can drive. */
    float effectiveValue (int index) const noexcept
    {
        const int macro = macroSlot[static_cast<size_t> (index)].load (std::memory_order_relaxed);
        return macro < 0 ? raw (index)
                         : ug::macros::effective (raw (index), macroAmount[static_cast<size_t> (index)].load (std::memory_order_relaxed), macroValue (macro));
    }
    /** A macro's value: the puck's blend of its four snapshots when the morph drives it, else its own parameter. */
    float macroValue (int macro) const noexcept
    {
        if (macro < 0 || macro >= ug::kNumMacros)
            return 0.0f;

        if (morphOn.load (std::memory_order_relaxed) && ((morphMask.load (std::memory_order_relaxed) >> macro) & 1u) != 0u)
        {
            const auto puck = livePuck();
            const auto w = ug::morph::weights (puck.first, puck.second);
            float value = 0.0f;

            for (int c = 0; c < ug::kNumCorners; ++c)
                value += w[static_cast<size_t> (c)] * morphSnapshot[static_cast<size_t> (c * ug::kNumMacros + macro)].load (std::memory_order_relaxed);

            return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
        }

        return raw (ug::idx::macro (macro + 1));
    }
    /** Makes `layer` the live macro layer (message thread): what the audio thread reads follows it. Does not record an undo step. */
    void applyMacroLayer (const ug::MacroLayer& layer);
    /** Moves the animator on by one block (audio thread): works out where on its path the puck is. */
    void runAnimator (const ug::BlockTiming& timing, int numSamples) noexcept;
    ug::ChainParams readChainParams (int chain) const noexcept;
    void saveClockSettings() const;

    // The parts of processBlock, in the order it runs them (audio thread).
    /** The block's timing: the host's (every query is null/optional safe) or the Standalone's own transport, made safe to use. */
    ug::BlockTiming readBlockTiming (int numSamples, bool ownClock);
    /** Tells the editor what the block's timing was. */
    void publishBlockTiming (const ug::BlockTiming& timing);
    /** Everything that is set once for the block: the animator, the gate, the program change glide, the chains and the routing fades. */
    void beginProcessing (const ug::BlockTiming& timing, int numSamples);
    /** MIDI pattern switching: the note-ons C, C#, D, D# (any octave) are kept in midiNotes. Returns how many. */
    int collectMidiNotes (const juce::MidiBuffer& midi);
    /** The per-sample work: the gate, the two chains, the mix, the output limit and the meters. */
    void renderSamples (float* left, float* right, int numSamples, int numNotes);

    std::array<std::atomic<float>*, ug::kNumParams> rawValues {};

    ug::PatternMemory patternMemory;
    ug::GateSequencer sequencer { patternMemory };
    std::array<ug::ChannelChain, 2> chains;
    ug::dsp::Smoother gateGainSmoother;
    ug::dsp::Fade gateFade, passthruFade;   // the routing: is the gate shaping the signal (1) or bypassed (0), and is it Passthru

    struct MidiNote { int position; int note; };
    std::array<MidiNote, 256> midiNotes {};

    double currentSampleRate = 44100.0;
    std::atomic<bool> activated { true };
    std::atomic<bool> mirrorSuppressed { false };
    std::atomic<int> currentProgram { 0 };
    std::atomic<bool> smoothProgramChanges { true }, restartOnProgramChange { false }, keepPatternsOnLoad { false };
    std::atomic<bool> driveOversampling { false }, softClip { false };
    std::atomic<int> glideTimeMs { 50 };
    std::atomic<bool> smoothingRequested { false };   // set by a program change, consumed by the audio thread

    ug::TransportClock transportClock;
    std::atomic<bool> useInternalClock { false };
    std::atomic<double> shownTempo { 120.0 };
    std::atomic<int> shownNumerator { 4 }, shownDenominator { 4 };
    std::atomic<bool> shownSignatureKnown { false }, shownValid { false };
    std::atomic<int> shownBar { 0 };
    std::atomic<unsigned> positionJumps { 0 };

    // The active preset and its stored values (what "unmodified" means), and the program bank: the presets of one bank,
    // in play order, which are the host's programs. Guarded: the host may call these from another thread.
    mutable juce::CriticalSection presetLock;
    ug::PresetRef activePreset;
    bool activeLegacy = false;   // the loaded preset is a file of the original format
    std::atomic<bool> legacyTimingPending { false };   // a converted preset or session waits for the time signature (see timerCallback)
    juce::String activePresetId;
    ug::UndoHistory::Values activeReference {};
    ug::MacroLayer activeReferenceMacros;   // the loaded preset's macro layer (what "unmodified" means for the layer)
    juce::String programBank;
    std::vector<ug::PresetInfo> programs;
    int licenseTick = 0;

    // The macro layer: `macroLayer` is for the message thread (and the state), the two arrays are what the audio thread reads (-1: no macro).
    mutable juce::CriticalSection macroLock;
    ug::MacroLayer macroLayer;
    std::array<std::atomic<int>, ug::kNumParams> macroSlot {};
    std::array<std::atomic<float>, ug::kNumParams> macroAmount {};
    std::atomic<bool> morphOn { false };                       // the morph (what the audio thread reads of the layer's MorphSettings)
    std::atomic<uint32_t> morphMask { 0u };
    std::array<std::atomic<float>, ug::kNumCorners * ug::kNumMacros> morphSnapshot {};   // [corner * kNumMacros + macro]

    // The animator: its settings as the audio thread reads them (published by applyMacroLayer), its clock and the shape it has made of them (audio thread only), and where it has put the puck (for the audio and the editor).
    std::atomic<int> animPath { 1 }, animBars { 4 }, animMode { 0 };
    std::atomic<bool> animReverse { false }, animSync { true }, animFlip { false };
    std::atomic<float> animHz { 0.25f }, animSize { 1.0f }, animStretch { 0.0f }, animRotate { 0.0f }, animMoveX { 0.0f }, animMoveY { 0.0f }, animStart { 0.0f };
    ug::animator::Engine animEngine;
    ug::animator::Shape animShape;
    ug::AnimatorSettings animShapeFor;
    bool animShapeMade = false;
    std::atomic<float> animX { 0.5f }, animY { 0.0f };
    std::atomic<double> animPhase { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UltraGateAudioProcessor)
};
