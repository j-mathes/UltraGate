// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "PluginProcessor.h"

#include <algorithm>
#include <cmath>

#include "LicenseManager.h"
#include "GenerateBank.h"
#include "PluginEditor.h"
#include "PresetLibrary.h"
#include "Settings.h"

namespace
{
    /** The parameters whose values the audio thread reads as lock-free masks: the active pattern, and the cells of the patterns. */
    constexpr size_t kNumPatternListeners = 1 + static_cast<size_t> (ug::kFirstMacroParam - ug::kFirstCellParam);

    constexpr std::array<int, kNumPatternListeners> patternListenerIndices() noexcept
    {
        std::array<int, kNumPatternListeners> indices {};
        indices[0] = ug::idx::activePattern;
        for (size_t i = 1; i < kNumPatternListeners; ++i)
            indices[i] = ug::kFirstCellParam + static_cast<int> (i) - 1;
        return indices;
    }

    constexpr const char* kProgramBankProperty = "programBank";
    constexpr const char* kPresetBankProperty = "presetBank";
    constexpr const char* kPresetNameProperty = "presetName";
    constexpr const char* kPresetIdProperty = "presetId";
    constexpr const char* kLegacyUserPresetProperty = "userPreset";   // sessions saved by 0.10 to 0.12
    constexpr const char* kEditorWidthProperty = "editorWidth";
    constexpr const char* kEditorHeightProperty = "editorHeight";
    constexpr const char* kDriveOversamplingProperty = "driveOversampling";   // written only when on
    constexpr const char* kSoftClipProperty = "softClip";                      // written only when on
    constexpr const char* kMacrosProperty = "macros";                          // the macro layer as JSON; written only when it has something
    constexpr const char* kPatternFormatProperty = "patternFormat";            // 2 = the pattern parameters; a session without it is in the original format
    constexpr int kPatternFormat = 2;
}

UltraGateAudioProcessor::UltraGateAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "UltraGateState", ug::createParameterLayout (modeLinks))
{
    for (auto& slot : macroSlot)
        slot.store (-1, std::memory_order_relaxed);   // no control has a macro until a layer is applied

    for (auto& amount : macroAmount)
        amount.store (0.0f, std::memory_order_relaxed);

    ug::bindModeLinks (apvts, *modeLinks);
    for (int i = 0; i < ug::kNumParams; ++i)
        rawValues[static_cast<size_t> (i)] = apvts.getRawParameterValue (ug::paramId (i));

    // Listen to everything the sequencer keeps in lock-free form: the steps and ties of the patterns and the active pattern.
    for (const int i : patternListenerIndices())
        apvts.addParameterListener (ug::paramId (i), this);

    for (auto& chain : chains)
        chain.prepare (currentSampleRate);   // valid buffers even if the host never calls prepareToPlay

    syncPatternMemoryFromParameters();
    activated.store (ug::LicenseManager::isActivated());
    smoothProgramChanges.store (ug::Settings::smoothProgramChanges());
    restartOnProgramChange.store (ug::Settings::restartOnProgramChange());
    keepPatternsOnLoad.store (ug::Settings::keepPatternsOnLoad());
    glideTimeMs.store (ug::Settings::glideTimeMs());

    useInternalClock.store (wrapperType == wrapperType_Standalone);
    {
        const auto saved = ug::Settings::transport();
        transportClock.setTempo (saved.tempo);
        transportClock.setSignature (saved.numerator, saved.denominator);
        shownTempo.store (saved.tempo);
        shownNumerator.store (saved.numerator);
        shownDenominator.store (saved.denominator);
    }
    for (int i = 0; i < ug::kNumParams; ++i)
        activeReference[static_cast<size_t> (i)] = ug::defaultValue (i);   // "Init": no preset loaded

    refreshPrograms();   // reads the library; nothing is written until the plugin is really used (see installBuiltInBanks)
    startTimerHz (20);
}

UltraGateAudioProcessor::~UltraGateAudioProcessor()
{
    stopTimer();

    for (const int i : patternListenerIndices())
        apvts.removeParameterListener (ug::paramId (i), this);
}

const juce::String UltraGateAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool UltraGateAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void UltraGateAudioProcessor::prepareToPlay (double sampleRate, int)
{
    installBuiltInBanks();   // the plugin is in use now, not just being scanned

    currentSampleRate = sampleRate;

    // playback starts again: the animator starts its path again too, with the puck where the path has it (before anything below reads it)
    {
        const juce::ScopedLock lock (macroLock);
        animEngine.reset();
        animShapeMade = false;
        animPhase.store (0.0, std::memory_order_relaxed);
        const auto puck = ug::animator::position (macroLayer.animator, 0.0);
        animX.store (puck.first, std::memory_order_relaxed);
        animY.store (puck.second, std::memory_order_relaxed);
    }
    for (auto& chain : chains)
        chain.prepare (sampleRate);

    sequencer.prepare (sampleRate);
    inputMeter.prepare (sampleRate);
    outputMeter.prepare (sampleRate);
    gateGainSmoother.prepare (sampleRate);
    gateGainSmoother.snap (2.0f * effectiveValue (ug::idx::gateGain));

    gateFade.prepare (sampleRate, ug::ChannelChain::kFadeSeconds);
    passthruFade.prepare (sampleRate, ug::ChannelChain::kFadeSeconds);
    const auto routingNow = ug::decodeRouting (raw (ug::idx::routing));
    gateFade.snap (routingNow != ug::RoutingMode::bypass ? 1.0f : 0.0f);      // start in whatever routing is set
    passthruFade.snap (routingNow == ug::RoutingMode::passthru ? 1.0f : 0.0f);

    patternMemory.resync.store (true);
}

// ---------------------------------------------------------------------------
// Parameter plumbing (message thread / host thread)
// ---------------------------------------------------------------------------
void UltraGateAudioProcessor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (mirrorSuppressed.load())
        return;

    const int index = ug::indexFromId (parameterID);
    if (index < 1)
        return;

    if (ug::isCellParameter (index))
    {
        const auto cell = ug::cellOf (index);
        auto& mask = (cell.isTie ? patternMemory.tieMasks : patternMemory.stepMasks)[static_cast<size_t> (cell.pattern - 1)];
        const uint32_t bit = 1u << (cell.number - 1);
        if (newValue > 0.5f) mask.fetch_or (bit); else mask.fetch_and (~bit);
    }
    else if (index == ug::idx::activePattern)
    {
        patternMemory.activePattern.store (ug::decodePatternNumber (newValue));
    }
}

void UltraGateAudioProcessor::syncPatternMemoryFromParameters()
{
    auto value = [this] (int i) { return apvts.getParameter (ug::paramId (i))->getValue(); };

    for (int p = 1; p <= ug::kNumPatterns; ++p)
    {
        uint32_t steps = 0, ties = 0;
        for (int n = 1; n <= ug::kMaxSteps; ++n)
        {
            if (value (ug::idx::patternStep (p, n)) > 0.5f) steps |= 1u << (n - 1);
            if (value (ug::idx::patternTie (p, n))  > 0.5f) ties  |= 1u << (n - 1);
        }

        patternMemory.stepMasks[static_cast<size_t> (p - 1)].store (steps);
        patternMemory.tieMasks[static_cast<size_t> (p - 1)].store (ties);
    }

    patternMemory.activePattern.store (ug::decodePatternNumber (value (ug::idx::activePattern)));
    patternMemory.livePattern.store (patternMemory.activePattern.load());   // the selected pattern is the one that plays until the sequencer switches
    patternMemory.resync.store (true);
}

void UltraGateAudioProcessor::mirrorPatternMemoryToParameters()
{
    // The audio thread changes only which pattern is active (pattern chains and MIDI switching); the steps are edited by the user.
    mirrorSuppressed.store (true);

    if (auto* p = apvts.getParameter (ug::paramId (ug::idx::activePattern)))
    {
        const float v = static_cast<float> (patternMemory.activePattern.load()) / 10.0f;
        if (std::abs (p->getValue() - v) > 1.0e-6f)
            p->setValueNotifyingHost (v);
    }

    mirrorSuppressed.store (false);
}

void UltraGateAudioProcessor::timerCallback()
{
    // Audio-thread changes (pattern switching, MIDI switching) are published to the host/UI here, off the audio thread.
    if (patternMemory.dirty.exchange (false))
        mirrorPatternMemoryToParameters();

    // A preset or session of the original format with an AUTO length: once the time signature is known, anything but 4/4 makes it a
    // FREE length of 16 steps, which is how it played. (Not an undo step: nobody asked for it, and it is not a change to the preset.)
    if (legacyTimingPending.load())
    {
        const auto shown = getTimingDisplay();

        if (shown.signatureKnown)
        {
            legacyTimingPending.store (false);

            auto* mode = apvts.getParameter (ug::paramId (ug::idx::lengthMode));
            if (ug::barLengthInQuarters (shown.numerator, shown.denominator) != 4.0 && mode != nullptr && mode->getValue() < 0.5f)
            {
                mode->setValueNotifyingHost (1.0f);

                const juce::ScopedLock lock (presetLock);
                activeReference[static_cast<size_t> (ug::idx::lengthMode)] = 1.0f;   // the preset still counts as unchanged
            }
        }
    }

    if (++licenseTick >= 40)   // every ~2 s
    {
        licenseTick = 0;
        activated.store (ug::LicenseManager::isActivated());
    }
}

// ---------------------------------------------------------------------------
// Audio
// ---------------------------------------------------------------------------
ug::ChainParams UltraGateAudioProcessor::readChainParams (int c) const noexcept
{
    using namespace ug;

    ChainParams p;
    p.delayOn  = raw (idx::fxOn (c, idx::fxDelay))  > 0.5f;
    p.filterOn = raw (idx::fxOn (c, idx::fxFilter)) > 0.5f;
    p.modOn    = raw (idx::fxOn (c, idx::fxMod))    > 0.5f;
    p.eqOn     = raw (idx::fxOn (c, idx::fxEq))     > 0.5f;

    p.syncFactor    = raw (idx::chain (c, idx::syncFactor));
    p.delayMode     = raw (idx::chain (c, idx::delayMode));
    p.delayTime     = raw (idx::chain (c, idx::delayTime));
    p.delayFeedback = effectiveValue (idx::chain (c, idx::delayFeedback));
    p.delayVolume   = effectiveValue (idx::chain (c, idx::delayVolume));
    p.filterType    = raw (idx::chain (c, idx::filterType));
    p.filterCutoff  = effectiveValue (idx::chain (c, idx::filterCutoff));
    p.filterReso    = effectiveValue (idx::chain (c, idx::filterReso));
    p.filterLfo     = effectiveValue (idx::chain (c, idx::filterLfo));
    p.modType       = raw (idx::chain (c, idx::modType));
    p.modRate       = effectiveValue (idx::chain (c, idx::modRate));
    p.modDepth      = effectiveValue (idx::chain (c, idx::modDepth));
    p.modWidth      = effectiveValue (idx::chain (c, idx::modWidth));
    p.eqBass        = effectiveValue (idx::chain (c, idx::eqBass));
    p.eqMid         = effectiveValue (idx::chain (c, idx::eqMid));
    p.eqTreble      = effectiveValue (idx::chain (c, idx::eqTreble));
    p.eqDrive       = effectiveValue (idx::chain (c, idx::eqDrive));
    p.chanGain      = effectiveValue (idx::chain (c, idx::chanGain));
    p.chanPan       = effectiveValue (idx::chain (c, idx::chanPan));
    p.chanLfoPan    = effectiveValue (idx::chain (c, idx::chanLfoPan));
    p.chanLfoMode   = raw (idx::chain (c, idx::chanLfoMode));
    p.chanLfoRate   = raw (idx::chain (c, idx::chanLfoRate));
    p.oversampleDrive = driveOversampling.load (std::memory_order_relaxed);
    return p;
}

void UltraGateAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (buffer.getNumChannels() < 2 || numSamples <= 0)
        return;

    // Unlicensed: dry passthrough (buffer left untouched).
    if (! activated.load (std::memory_order_relaxed))
    {
        currentStep.store (0, std::memory_order_relaxed);
        transportPlaying.store (false, std::memory_order_relaxed);
        return;
    }

    const bool ownClock = useInternalClock.load (std::memory_order_relaxed);
    const auto timing = readBlockTiming (numSamples, ownClock);
    publishBlockTiming (timing);
    beginProcessing (timing, numSamples);
    const int numNotes = collectMidiNotes (midi);

    renderSamples (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples, numNotes);

    inputMeter.endBlock();
    outputMeter.endBlock();

    currentStep.store (sequencer.getCurrentStep(), std::memory_order_relaxed);
    transportPlaying.store (timing.playing, std::memory_order_relaxed);

    if (ownClock)
        transportClock.advance (numSamples, timing.sampleRate);
}

ug::BlockTiming UltraGateAudioProcessor::readBlockTiming (int numSamples, bool ownClock)
{
    ug::BlockTiming timing;
    timing.sampleRate = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    timing.numSamples = numSamples;
    double hostBarStart = 0.0;
    bool hostGaveBarStart = false;

    if (ownClock)
    {
        transportClock.fill (timing);
    }
    else if (auto* host = getPlayHead())
    {
        if (const auto position = host->getPosition())
        {
            if (const auto bpm = position->getBpm())
                timing.tempo = *bpm;

            if (const auto ppq = position->getPpqPosition())
            {
                timing.ppq = *ppq;
                timing.playing = position->getIsPlaying();
            }

            if (const auto signature = position->getTimeSignature())
                timing.setSignature (signature->numerator, signature->denominator, true);

            if (const auto barStart = position->getPpqPositionOfLastBarStart())
            {
                hostBarStart = *barStart;
                hostGaveBarStart = true;
            }
        }
    }

    if (! std::isfinite (timing.tempo))
        timing.tempo = 120.0;
    timing.tempo = std::clamp (timing.tempo, ug::kMinTempo, ug::kMaxTempo);
    if (! std::isfinite (timing.ppq))
        timing.playing = false;
    timing.finish (hostBarStart, hostGaveBarStart);
    return timing;
}

void UltraGateAudioProcessor::publishBlockTiming (const ug::BlockTiming& timing)
{
    shownTempo.store (timing.tempo, std::memory_order_relaxed);
    shownNumerator.store (timing.numerator, std::memory_order_relaxed);
    shownDenominator.store (timing.denominator, std::memory_order_relaxed);
    shownSignatureKnown.store (timing.signatureKnown, std::memory_order_relaxed);
    shownBar.store (timing.playing ? static_cast<int> (std::floor (timing.barStartPpq / timing.barQuarters + 1.0e-6)) + 1 : 0, std::memory_order_relaxed);
    shownValid.store (true, std::memory_order_relaxed);
}

void UltraGateAudioProcessor::beginProcessing (const ug::BlockTiming& timing, int numSamples)
{
    runAnimator (timing, numSamples);   // first: it moves the puck, which the macros (and so the controls below) follow

    ug::GateBlockParams gate;
    gate.autoLength         = raw (ug::idx::lengthMode) < 0.5f;
    gate.length             = ug::decodePatternLength (raw (ug::idx::patternLength));
    gate.stepQuarters       = ug::stepLengthInQuarters (ug::decodeStepSize (raw (ug::idx::stepSize)), ug::decodeStepFeel (raw (ug::idx::stepFeel)));
    gate.shortenLast        = raw (ug::idx::barFit) > 0.5f;
    gate.attack             = effectiveValue (ug::idx::attack);
    gate.decay              = effectiveValue (ug::idx::decay);
    gate.shuffle            = effectiveValue (ug::idx::shuffle);
    gate.patternMode        = ug::decodePatternMode (raw (ug::idx::patternMode));
    gate.autoSwitchDisabled = raw (ug::idx::disableAutoSwitch) > 0.5f;
    sequencer.beginBlock (timing, gate);
    if (sequencer.jumpedInBlock())
        positionJumps.fetch_add (1, std::memory_order_relaxed);
    patternSteps.store (sequencer.getLayout().steps, std::memory_order_relaxed);

    // A program change asks the effect chains to glide to their new settings instead of jumping.
    if (smoothingRequested.exchange (false, std::memory_order_relaxed))
    {
        const double seconds = glideTimeMs.load (std::memory_order_relaxed) / 1000.0;
        chains[0].armSmoothing (seconds);
        chains[1].armSmoothing (seconds);
    }

    chains[0].beginBlock (readChainParams (0), timing);
    chains[1].beginBlock (readChainParams (1), timing);

    const auto routing = ug::decodeRouting (raw (ug::idx::routing));

    // The routing changes three things: whether the gate shapes the signal (not in Bypass), whether the delay leaves out its dry
    // signal (Passthru), and whether the ungated input joins the final mix (Passthru). Switching it fades them over a few
    // milliseconds instead of jumping, which would click.
    gateFade.setGoal (routing != ug::RoutingMode::bypass ? 1.0f : 0.0f);
    passthruFade.setGoal (routing == ug::RoutingMode::passthru ? 1.0f : 0.0f);
    gateGainSmoother.setTarget (2.0f * effectiveValue (ug::idx::gateGain));
}

int UltraGateAudioProcessor::collectMidiNotes (const juce::MidiBuffer& midi)
{
    int numNotes = 0;
    if (raw (ug::idx::midiSwitching) > 0.5f)
    {
        for (const auto metadata : midi)
        {
            const auto message = metadata.getMessage();
            if (message.isNoteOn() && numNotes < static_cast<int> (midiNotes.size()))
                midiNotes[static_cast<size_t> (numNotes++)] = { metadata.samplePosition, message.getNoteNumber() };
        }
    }

    return numNotes;
}

void UltraGateAudioProcessor::renderSamples (float* left, float* right, int numSamples, int numNotes)
{
    const bool softClipOutput = softClip.load (std::memory_order_relaxed);
    int noteIndex = 0;

    for (int i = 0; i < numSamples; ++i)
    {
        while (noteIndex < numNotes && midiNotes[static_cast<size_t> (noteIndex)].position <= i)
        {
            const int pattern = midiNotes[static_cast<size_t> (noteIndex)].note % 12;
            if (pattern < ug::kNumPatterns)
            {
                patternMemory.activePattern.store (pattern + 1);
                patternMemory.dirty.store (true);
            }
            ++noteIndex;
        }

        const float inL = left[i];
        const float inR = right[i];

        inputMeter.process (inL, inR);
        const float envelope = sequencer.tick (i);
        const float gain = gateGainSmoother.next();
        const float gateMix = gateFade.next(), wetOnly = passthruFade.next();
        const float shape = gateMix >= 1.0f ? envelope : (gateMix <= 0.0f ? 1.0f : 1.0f + (envelope - 1.0f) * gateMix);
        const float k = shape * gain;
        const float gatedL = inL * k;
        const float gatedR = inR * k;

        float c1L, c1R, c2L, c2R;
        chains[0].process (gatedL, gatedR, wetOnly, c1L, c1R);
        chains[1].process (gatedL, gatedR, wetOnly, c2L, c2R);

        float outL = c1L + c2L;
        float outR = c1R + c2R;
        if (wetOnly > 0.0f)   // Passthru: the ungated input joins the final mix
        {
            outL += inL * wetOnly;
            outR += inR * wetOnly;
        }

        if (! std::isfinite (outL)) outL = 0.0f;
        if (! std::isfinite (outR)) outR = 0.0f;

        // The output limit: the hard clip at full scale, or (an option) a soft clip that bends the peaks towards it.
        left[i]  = softClipOutput ? ug::dsp::softClip (outL) : std::clamp (outL, -1.0f, 1.0f);
        right[i] = softClipOutput ? ug::dsp::softClip (outR) : std::clamp (outR, -1.0f, 1.0f);

        outputMeter.process (left[i], right[i]);
    }
}

void UltraGateAudioProcessor::setClockTempo (double bpm, bool save)
{
    transportClock.setTempo (bpm);
    if (save)
        saveClockSettings();
}

void UltraGateAudioProcessor::setClockSignature (int numerator, int denominator)
{
    transportClock.setSignature (numerator, denominator);
    saveClockSettings();
}

void UltraGateAudioProcessor::saveClockSettings() const
{
    // Only the Standalone's own transport belongs in the user settings.
    if (usesInternalClock())
        ug::Settings::setTransport ({ transportClock.getTempo(), transportClock.getNumerator(), transportClock.getDenominator() });
}

// ---------------------------------------------------------------------------
// Programs: the presets of the program bank
// ---------------------------------------------------------------------------
const juce::String UltraGateAudioProcessor::getProgramName (int index)
{
    if (! juce::isPositiveAndBelow (index, kHostPrograms))
        return {};

    const juce::ScopedLock lock (presetLock);

    if (juce::isPositiveAndBelow (index, static_cast<int> (programs.size())))
        return programs[static_cast<size_t> (index)].ref.name;

    return programs.empty() && index == 0 ? juce::String ("Init") : juce::String ("(empty)");
}

void UltraGateAudioProcessor::getPresetReference (ug::UndoHistory::Values& values, ug::MacroLayer& macros) const
{
    const juce::ScopedLock lock (presetLock);
    values = activeReference;
    macros = activeReferenceMacros;
}

bool UltraGateAudioProcessor::isProgramModified() const
{
    ug::UndoHistory::Values reference {};
    ug::MacroLayer referenceMacros;
    getPresetReference (reference, referenceMacros);
    if (getMacroLayer() != referenceMacros)
        return true;

    for (int i = 0; i < ug::kNumParams; ++i)
    {
        if (ug::isReservedParameter (i) || ug::isLegacyPatternParameter (i) || i == ug::idx::activePattern)
            continue;

        if (const auto* parameter = apvts.getParameter (ug::paramId (i)))
            if (std::abs (parameter->getValue() - reference[static_cast<size_t> (i)]) > 1.0e-3f)
                return true;
    }

    return false;
}

ug::UndoHistory::Values UltraGateAudioProcessor::captureValues() const
{
    ug::UndoHistory::Values values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = apvts.getParameter (ug::paramId (i))->getValue();
    return values;
}

void UltraGateAudioProcessor::setCurrentProgram (int index)
{
    ug::PresetInfo preset;
    bool init = false;

    {
        const juce::ScopedLock lock (presetLock);

        if (juce::isPositiveAndBelow (index, static_cast<int> (programs.size())))
            preset = programs[static_cast<size_t> (index)];   // the values are cached: no file is read here
        else if (programs.empty() && index == 0)
            init = true;                                      // no presets at all: program 0 is "Init"
        else
            return;
    }

    if (init)
        initPreset (false);   // the host asked for this change, it needs no notice of it
    else
        loadPresetInfo (preset);
}

void UltraGateAudioProcessor::loadPresetInfo (const ug::PresetInfo& loaded, bool honourKeepPatterns)
{
    const auto withId = [] (const ug::PresetInfo& info)
    {
        auto ref = info.ref;
        ref.id = info.meta.id;   // an undo step finds the preset again by this if it is renamed or moved
        return ref;
    };

    const auto before = captureValues();
    const auto presetBefore = getActivePreset();
    const auto layerBefore = getMacroLayer();

    // "Keep my patterns": the steps, ties and stored patterns stay as they are. They also become the preset's reference
    // values, so the preset is not shown as modified just because its own patterns were not loaded.
    auto preset = loaded;
    if (honourKeepPatterns && keepPatternsOnLoad.load (std::memory_order_relaxed))
        for (int i = 0; i < ug::kNumParams; ++i)
            if (ug::isPatternParameter (i))
                preset.values[static_cast<size_t> (i)] = before[static_cast<size_t> (i)];

    applyParameterValues (preset.values, preset.ref, &preset);
    applyMacroLayer (preset.macroLayer);   // the preset's names and assignments come with it (none for a preset that has none)
    if (restartOnProgramChange.load (std::memory_order_relaxed))
        patternMemory.restart.store (true);

    undoHistory.recordBulkChange (preset.ref.isValid() ? "Load preset " + preset.ref.name : juce::String ("Load Init"),
                                  before, presetBefore, captureValues(), withId (preset), &layerBefore, &preset.macroLayer);
}

void UltraGateAudioProcessor::applyParameterValues (const ug::UndoHistory::Values& values, const ug::PresetRef& preset,
                                                    const ug::PresetInfo* known)
{
    // The pattern-memory listener keeps the lock-free masks in step; mirroring is suppressed so
    // the audio-thread "dirty" publisher cannot write stale values back while the values load.
    mirrorSuppressed.store (true);

    for (int i = 0; i < ug::kNumParams; ++i)
        if (auto* parameter = apvts.getParameter (ug::paramId (i)))
            parameter->setValueNotifyingHost (values[static_cast<size_t> (i)]);

    mirrorSuppressed.store (false);

    patternMemory.dirty.store (false);
    syncPatternMemoryFromParameters();
    setActivePreset (preset, known);

    // A preset of the original format that was converted to an AUTO length follows the bar. In a time signature other than 4/4 that
    // would change it from 16 steps to 12 or 14, so it is made FREE with its 16 steps as soon as the signature is known.
    legacyTimingPending.store (known != nullptr && known->legacy && values[static_cast<size_t> (ug::idx::lengthMode)] < 0.5f);

    if (smoothProgramChanges.load (std::memory_order_relaxed))
        smoothingRequested.store (true, std::memory_order_relaxed);
}

void UltraGateAudioProcessor::setSmoothProgramChanges (bool enabled)
{
    smoothProgramChanges.store (enabled);
    ug::Settings::setSmoothProgramChanges (enabled);
}

void UltraGateAudioProcessor::setGlideTimeMs (int milliseconds, bool save)
{
    const int clamped = juce::jlimit (ug::Settings::kMinGlideMs, ug::Settings::kMaxGlideMs, milliseconds);
    glideTimeMs.store (clamped);

    if (save)
        ug::Settings::setGlideTimeMs (clamped);
}

void UltraGateAudioProcessor::setRestartOnProgramChange (bool enabled)
{
    restartOnProgramChange.store (enabled);
    ug::Settings::setRestartOnProgramChange (enabled);
}

void UltraGateAudioProcessor::setKeepPatternsOnLoad (bool enabled)
{
    keepPatternsOnLoad.store (enabled);
    ug::Settings::setKeepPatternsOnLoad (enabled);
}

// ---------------------------------------------------------------------------
// Presets
// ---------------------------------------------------------------------------
ug::PresetRef UltraGateAudioProcessor::getActivePreset() const
{
    const juce::ScopedLock lock (presetLock);
    return activePreset;
}

juce::String UltraGateAudioProcessor::getActivePresetName() const
{
    const auto preset = getActivePreset();
    return preset.isValid() ? preset.name : juce::String ("Init");
}

juce::String UltraGateAudioProcessor::getProgramBank() const
{
    const juce::ScopedLock lock (presetLock);
    return programBank;
}

int UltraGateAudioProcessor::indexOfActiveProgram() const
{
    if (! activePreset.isValid())
        return -1;

    for (size_t i = 0; i < programs.size(); ++i)
        if (programs[i].ref == activePreset)
            return static_cast<int> (i);

    return -1;
}

int UltraGateAudioProcessor::hostProgramIndex() const
{
    return juce::jlimit (0, kHostPrograms - 1, indexOfActiveProgram());
}

ug::PresetRef UltraGateAudioProcessor::resolveUndoTarget (const ug::PresetRef& ref) const
{
    if (! ref.isValid() || ref.id.isEmpty())
        return ref;   // no preset, or one without an id (an old file): the name has to do

    if (const auto found = ug::PresetLibrary::findById (ref.id))
        return *found;

    return {};
}

void UltraGateAudioProcessor::refreshLibrary()
{
    refreshPrograms();

    const auto active = getActivePreset();
    if (active.isValid())
        setActivePreset (active, nullptr);   // the program bank is fresh, so this reads the stored values anew
}

void UltraGateAudioProcessor::installBuiltInBanks()
{
    // Hosts create plugins just to scan them (and so does the build), so constructing one must not write files. The
    // built-in banks are installed the first time the plugin is prepared to play or its editor is opened.
    if (ug::PresetLibrary::installEmbeddedBanks() > 0)
        refreshPrograms();
}

void UltraGateAudioProcessor::refreshPrograms()
{
    juce::String bank;

    {
        const juce::ScopedLock lock (presetLock);
        bank = programBank.isNotEmpty() ? programBank : activePreset.bank;
    }

    std::optional<ug::BankInfo> info;
    if (bank.isNotEmpty())
        info = ug::PresetLibrary::scanBank (bank);

    if (! info.has_value())   // no program bank yet, or it is gone: use the first bank
    {
        const auto banks = ug::PresetLibrary::listBanks();
        if (! banks.isEmpty())
            info = ug::PresetLibrary::scanBank (banks[0]);
    }

    std::vector<ug::PresetInfo> slots;
    juce::String resolved;

    if (info.has_value())
    {
        resolved = info->name;
        slots = std::move (info->presets);
    }

    const juce::ScopedLock lock (presetLock);
    programs = std::move (slots);
    programBank = resolved;
    currentProgram.store (hostProgramIndex(), std::memory_order_relaxed);
}

void UltraGateAudioProcessor::setActivePreset (const ug::PresetRef& ref, const ug::PresetInfo* known)
{
    ug::PresetInfo info;
    bool found = false;

    if (known != nullptr)
    {
        info = *known;
        found = info.ref.isValid();
    }
    else if (ref.isValid())
    {
        {
            const juce::ScopedLock lock (presetLock);   // the program bank already holds its values: no file to read
            for (const auto& slot : programs)
                if (slot.ref == ref)
                {
                    info = slot;
                    found = true;
                    break;
                }
        }

        if (! found)
            found = ug::PresetLibrary::load (ref, info);
    }

    bool bankChanged = false;

    {
        const juce::ScopedLock lock (presetLock);

        if (found)
        {
            activePreset = info.ref;
            activePreset.id = info.meta.id;
            activePresetId = info.meta.id;
            activeReference = info.values;
            activeReferenceMacros = info.macroLayer;
            activeLegacy = info.legacy;
            bankChanged = ! info.ref.bank.equalsIgnoreCase (programBank);

            if (bankChanged)
                programBank = info.ref.bank;
        }
        else
        {
            activePreset = {};   // the settings stay as they are; they just no longer belong to a preset
            activePresetId = {};
            activeLegacy = false;
            activeReferenceMacros = {};

            for (int i = 0; i < ug::kNumParams; ++i)
                activeReference[static_cast<size_t> (i)] = ug::defaultValue (i);
        }

        if (! bankChanged)
            currentProgram.store (hostProgramIndex(), std::memory_order_relaxed);
    }

    if (bankChanged)
        refreshPrograms();
}

bool UltraGateAudioProcessor::loadPreset (const ug::PresetRef& ref)
{
    ug::PresetInfo preset;
    if (! ug::PresetLibrary::load (ref, preset))
        return false;

    loadPresetInfo (preset);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool UltraGateAudioProcessor::stepProgram (int delta)
{
    ug::PresetRef target;
    int next = 0;

    {
        const juce::ScopedLock lock (presetLock);
        const int count = static_cast<int> (programs.size());

        if (count == 0)
            return false;

        const int index = indexOfActiveProgram();
        next = index < 0 ? (delta >= 0 ? 0 : count - 1) : ug::steppedProgramIndex (index, delta, count);
        target = programs[static_cast<size_t> (next)].ref;
    }

    // Read the file again rather than trusting the cached values: it may have been edited outside the plugin.
    ug::PresetInfo fresh;
    if (! ug::PresetLibrary::load (target, fresh))
    {
        refreshPrograms();   // the file is gone or damaged, so the bank has changed
        return false;
    }

    {
        const juce::ScopedLock lock (presetLock);

        if (juce::isPositiveAndBelow (next, static_cast<int> (programs.size())) && programs[static_cast<size_t> (next)].ref == target)
            programs[static_cast<size_t> (next)] = fresh;
    }

    loadPresetInfo (fresh);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool UltraGateAudioProcessor::savePreset (const ug::PresetRef& ref, const ug::PresetMeta* info)
{
    const auto layerToSave = getMacroLayer();

    if (! ref.isValid() || ! ug::PresetLibrary::save (ref, captureValues(), info, &layerToSave))
        return false;

    ug::PresetInfo saved;
    if (! ug::PresetLibrary::load (ref, saved))
        return false;

    setActivePreset (saved.ref, &saved);
    refreshPrograms();   // the bank may have a new preset
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool UltraGateAudioProcessor::saveActivePreset()
{
    const auto active = getActivePreset();

    // A preset of the original format is not overwritten: it is updated by saving a copy (SAVE AS, or "new format" in the BANKS menu).
    return active.isValid() && ! isActivePresetLegacy() && ug::PresetLibrary::exists (active) && savePreset (active);
}

bool UltraGateAudioProcessor::isActivePresetLegacy() const
{
    const juce::ScopedLock lock (presetLock);
    return activePreset.isValid() && activeLegacy;
}

std::optional<ug::PresetRef> UltraGateAudioProcessor::saveAsNewFormat (const ug::PresetRef& ref)
{
    const auto saved = ug::PresetLibrary::saveAsNewFormat (ref);

    if (saved.has_value())
        refreshLibrary();

    return saved;
}

juce::String UltraGateAudioProcessor::saveBankAsNewFormat (const juce::String& bank)
{
    const auto created = ug::PresetLibrary::saveBankAsNewFormat (bank);

    if (created.isNotEmpty())
        refreshLibrary();

    return created;
}

bool UltraGateAudioProcessor::updatePresetInfo (const ug::PresetRef& ref, const ug::PresetMeta& info)
{
    if (! ug::PresetLibrary::updateInfo (ref, info))
        return false;

    refreshPrograms();   // the cached copy carries the information too
    return true;
}

void UltraGateAudioProcessor::initPreset (bool notifyHost)
{
    ug::PresetInfo init;
    for (int i = 0; i < ug::kNumParams; ++i)
        init.values[static_cast<size_t> (i)] = ug::defaultValue (i);

    loadPresetInfo (init, false);   // an empty reference: no preset is loaded. INIT resets everything, patterns included

    if (notifyHost)
        updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void UltraGateAudioProcessor::forgetActivePreset()
{
    const juce::ScopedLock lock (presetLock);

    activePreset = {};   // the settings stay as they are; they just no longer belong to a preset
    activePresetId = {};
    activeReferenceMacros = {};

    for (int i = 0; i < ug::kNumParams; ++i)
        activeReference[static_cast<size_t> (i)] = ug::defaultValue (i);
}

bool UltraGateAudioProcessor::deletePreset (const ug::PresetRef& ref)
{
    ug::PresetInfo gone;
    const bool known = ug::PresetLibrary::load (ref, gone);

    if (! ug::PresetLibrary::remove (ref))
        return false;

    // the star goes with the preset, unless a copy of the file with the same id is still there
    if (known && gone.meta.id.isNotEmpty() && ! ug::PresetLibrary::findById (gone.meta.id).has_value())
        ug::Settings::setFavourite (gone.meta.id, false);

    if (getActivePreset() == ref)
        forgetActivePreset();

    refreshPrograms();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool UltraGateAudioProcessor::renameBank (const juce::String& oldName, const juce::String& newName)
{
    if (! ug::PresetLibrary::renameBank (oldName, newName))
        return false;

    {
        const juce::ScopedLock lock (presetLock);
        const auto clean = ug::PresetLibrary::sanitiseName (newName);

        if (activePreset.bank.equalsIgnoreCase (oldName))
            activePreset.bank = clean;

        if (programBank.equalsIgnoreCase (oldName))
            programBank = clean;
    }

    refreshPrograms();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool UltraGateAudioProcessor::deleteBank (const juce::String& name)
{
    if (! ug::PresetLibrary::deleteBank (name))
        return false;

    if (getActivePreset().bank.equalsIgnoreCase (name))
        forgetActivePreset();

    refreshPrograms();   // the program bank falls back to the first one if it was this bank
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool UltraGateAudioProcessor::movePreset (const ug::PresetRef& ref, const juce::String& targetBank)
{
    const auto moved = ug::PresetLibrary::movePreset (ref, targetBank);
    if (! moved.has_value())
        return false;

    {
        const juce::ScopedLock lock (presetLock);

        if (activePreset == ref)
        {
            const auto id = activePreset.id;
            activePreset = *moved;   // still the same preset (and the same id), in its new bank
            activePreset.id = id;
        }
    }

    refreshPrograms();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool UltraGateAudioProcessor::movePresetInOrder (const ug::PresetRef& ref, int delta)
{
    if (! ug::PresetLibrary::movePresetInOrder (ref, delta))
        return false;

    refreshPrograms();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool UltraGateAudioProcessor::renamePreset (const ug::PresetRef& ref, const juce::String& newName)
{
    if (! ug::PresetLibrary::rename (ref, newName))
        return false;

    {
        const juce::ScopedLock lock (presetLock);

        if (activePreset == ref)
            activePreset.name = ug::PresetLibrary::sanitiseName (newName);
    }

    refreshPrograms();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

// ---------------------------------------------------------------------------
// State / editor
// ---------------------------------------------------------------------------
void UltraGateAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty (kPatternFormatProperty, kPatternFormat, nullptr);

    {
        const juce::ScopedLock lock (presetLock);

        if (programBank.isNotEmpty())
            state.setProperty (kProgramBankProperty, programBank, nullptr);

        if (activePreset.isValid())
        {
            state.setProperty (kPresetBankProperty, activePreset.bank, nullptr);
            state.setProperty (kPresetNameProperty, activePreset.name, nullptr);

            if (activePresetId.isNotEmpty())
                state.setProperty (kPresetIdProperty, activePresetId, nullptr);
        }
    }

    if (driveOversampling.load())
        state.setProperty (kDriveOversamplingProperty, true, nullptr);

    if (softClip.load())
        state.setProperty (kSoftClipProperty, true, nullptr);

    if (const auto layer = ug::macros::toVar (getMacroLayer()); ! layer.isVoid())
        state.setProperty (kMacrosProperty, juce::JSON::toString (layer, true), nullptr);

    if (editorWidth.load() > 0 && editorHeight.load() > 0)
    {
        state.setProperty (kEditorWidthProperty, editorWidth.load(), nullptr);
        state.setProperty (kEditorHeightProperty, editorHeight.load(), nullptr);
    }

    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void UltraGateAudioProcessor::convertLegacySession()
{
    auto values = captureValues();
    ug::convertLegacyPatterns (values);

    mirrorSuppressed.store (true);

    for (int i = 0; i < ug::kNumParams; ++i)
        if (auto* parameter = apvts.getParameter (ug::paramId (i)))
            if (std::abs (parameter->getValue() - values[static_cast<size_t> (i)]) > 1.0e-6f)
                parameter->setValueNotifyingHost (values[static_cast<size_t> (i)]);

    mirrorSuppressed.store (false);

    legacyTimingPending.store (values[static_cast<size_t> (ug::idx::lengthMode)] < 0.5f);   // see timerCallback
}

namespace
{
using TimingValues = ug::UndoHistory::Values;

/** What a timing change does to the settings, worked out without touching anything: the new values and how many steps the pattern has afterwards.
    A new step size moves every step to where it was in time, a new FREE length spreads the steps over it, and AUTO takes as many steps as the bar holds. */
struct TimingPlan
{
    TimingValues values;
    int steps = 0;
    bool free = false;
};

TimingPlan planTimingChange (const UltraGateAudioProcessor::TimingChange& change, TimingValues values, const ug::PatternLayout& layoutBefore, double barQuarters)
{
    const auto at = [&values] (int index) -> float& { return values[static_cast<size_t> (index)]; };

    const bool wasFree = at (ug::idx::lengthMode) > 0.5f;

    const auto size = change.size.value_or (ug::decodeStepSize (at (ug::idx::stepSize)));
    const auto feel = change.feel.value_or (ug::decodeStepFeel (at (ug::idx::stepFeel)));
    const bool wantFree = change.length.has_value() ? true : change.freeLength.value_or (wasFree);
    const double stepQuarters = ug::stepLengthInQuarters (size, feel);
    const bool shorten = change.shortenLast.value_or (at (ug::idx::barFit) > 0.5f);

    at (ug::idx::stepSize) = ug::encodeStepSize (size);
    at (ug::idx::stepFeel) = ug::encodeStepFeel (feel);
    at (ug::idx::lengthMode) = wantFree ? 1.0f : 0.0f;
    at (ug::idx::barFit) = shorten ? 1.0f : 0.0f;

    // how many steps the pattern has, and how the existing steps move
    int newSteps = layoutBefore.steps;
    double factor = 1.0;

    if (std::abs (stepQuarters - layoutBefore.stepQuarters) > 1.0e-9)
        factor = layoutBefore.stepQuarters / stepQuarters;
    else if (change.length.has_value())
        factor = static_cast<double> (*change.length) / static_cast<double> (layoutBefore.steps);

    if (wantFree)
    {
        newSteps = change.length.has_value() ? *change.length
                 : (factor != 1.0 ? static_cast<int> (std::lround (static_cast<double> (layoutBefore.steps) * factor)) : layoutBefore.steps);
        newSteps = juce::jlimit (1, ug::kMaxSteps, newSteps);
        at (ug::idx::patternLength) = ug::encodePatternLength (newSteps);
    }
    else
    {
        newSteps = ug::computePatternLayout (true, 0, stepQuarters, barQuarters, shorten).steps;
    }

    if (factor != 1.0)
        ug::resamplePatterns (values, factor, newSteps);

    return { values, newSteps, wantFree };
}

/** The name of the undo step of a timing change, from what was asked for. */
juce::String timingUndoName (const UltraGateAudioProcessor::TimingChange& change, const TimingPlan& plan)
{
    const auto at = [&plan] (int index) { return plan.values[static_cast<size_t> (index)]; };

    juce::StringArray parts;
    if (change.size.has_value())        parts.add ("step size " + ug::formatParameterValue (ug::idx::stepSize, at (ug::idx::stepSize)));
    if (change.feel.has_value())        parts.add ("step feel " + ug::formatParameterValue (ug::idx::stepFeel, at (ug::idx::stepFeel)).toLowerCase());
    if (change.length.has_value())      parts.add ("length " + juce::String (plan.steps) + " steps");
    else if (change.freeLength.has_value()) parts.add (plan.free ? "length FREE, " + juce::String (plan.steps) + " steps" : juce::String ("length AUTO"));
    if (change.shortenLast.has_value()) parts.add ("bar fit: " + ug::formatParameterValue (ug::idx::barFit, at (ug::idx::barFit)).toLowerCase());

    return "Timing: " + parts.joinIntoString (", ");
}
}

bool UltraGateAudioProcessor::changePatternTiming (const TimingChange& change)
{
    const auto before = captureValues();
    const auto shown = getTimingDisplay();
    const auto plan = planTimingChange (change, before, currentLayout(), ug::barLengthInQuarters (shown.numerator, shown.denominator));
    const auto& values = plan.values;

    bool changed = false;
    for (int i = 0; i < ug::kNumParams; ++i)
        changed = changed || std::abs (values[static_cast<size_t> (i)] - before[static_cast<size_t> (i)]) > 1.0e-6f;

    if (! changed)
        return false;

    const auto name = timingUndoName (change, plan);

    ug::ScopedUndoGroup group (undoHistory, name);
    for (int i = 0; i < ug::kNumParams; ++i)
        if (std::abs (values[static_cast<size_t> (i)] - before[static_cast<size_t> (i)]) > 1.0e-6f)
            if (auto* parameter = apvts.getParameter (ug::paramId (i)))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (values[static_cast<size_t> (i)]);
                parameter->endChangeGesture();
            }

    undoHistory.setGroupName (name);
    return true;
}

ug::PatternLayout UltraGateAudioProcessor::currentLayout() const
{
    const auto shown = getTimingDisplay();
    return ug::computePatternLayout (raw (ug::idx::lengthMode) < 0.5f, ug::decodePatternLength (raw (ug::idx::patternLength)),
                                     ug::stepLengthInQuarters (ug::decodeStepSize (raw (ug::idx::stepSize)), ug::decodeStepFeel (raw (ug::idx::stepFeel))),
                                     ug::barLengthInQuarters (shown.numerator, shown.denominator), raw (ug::idx::barFit) > 0.5f);
}

ug::RandomizerContext UltraGateAudioProcessor::randomizerContext() const
{
    const auto shown = getTimingDisplay();
    ug::RandomizerContext context;
    context.barQuarters = ug::barLengthInQuarters (shown.numerator, shown.denominator);
    context.denominator = shown.denominator;
    context.selectedPattern = ug::decodePatternNumber (raw (ug::idx::activePattern));
    return context;
}

// ---------------------------------------------------------------------------
// Macros (Macros.h)
// ---------------------------------------------------------------------------
ug::MacroLayer UltraGateAudioProcessor::getMacroLayer() const
{
    const juce::ScopedLock lock (macroLock);
    return macroLayer;
}

void UltraGateAudioProcessor::applyMacroLayer (const ug::MacroLayer& layer)
{
    const juce::ScopedLock lock (macroLock);
    macroLayer = layer;

    // what the audio thread reads: for every control the macro that drives it and its amount. The slot is cleared first so that a block never reads an
    // assignment that was removed; the two stores of one control are not atomic together, which a single block can only see as a moment of the old amount.
    for (auto& slot : macroSlot)
        slot.store (-1, std::memory_order_relaxed);

    for (const auto& a : layer.assignments)
        if (juce::isPositiveAndBelow (a.param, ug::kNumParams) && a.macro >= 0 && a.macro < ug::kNumMacros)
        {
            macroAmount[static_cast<size_t> (a.param)].store (a.amount, std::memory_order_relaxed);
            macroSlot[static_cast<size_t> (a.param)].store (a.macro, std::memory_order_relaxed);
        }

    // the morph: the snapshots first, then the switch, so a block never reads the new switch with the old snapshots
    for (int c = 0; c < ug::kNumCorners; ++c)
        for (int m = 0; m < ug::kNumMacros; ++m)
            morphSnapshot[static_cast<size_t> (c * ug::kNumMacros + m)].store (layer.morph.snapshot[static_cast<size_t> (c)][static_cast<size_t> (m)], std::memory_order_relaxed);

    morphMask.store (layer.morph.mask, std::memory_order_relaxed);
    morphOn.store (layer.morph.enabled, std::memory_order_relaxed);

    // the animator's settings; the puck is put where the path has it now, so that it is right before the next block (and when no audio runs)
    animPath.store (layer.animator.path, std::memory_order_relaxed);
    animBars.store (layer.animator.bars, std::memory_order_relaxed);
    animMode.store (static_cast<int> (layer.animator.mode), std::memory_order_relaxed);
    animReverse.store (layer.animator.reverse, std::memory_order_relaxed);
    animSync.store (layer.animator.sync, std::memory_order_relaxed);
    animHz.store (layer.animator.hz, std::memory_order_relaxed);
    animSize.store (layer.animator.size, std::memory_order_relaxed);
    animStretch.store (layer.animator.stretch, std::memory_order_relaxed);
    animRotate.store (layer.animator.rotate, std::memory_order_relaxed);
    animMoveX.store (layer.animator.moveX, std::memory_order_relaxed);
    animMoveY.store (layer.animator.moveY, std::memory_order_relaxed);
    animStart.store (layer.animator.start, std::memory_order_relaxed);
    animFlip.store (layer.animator.flip, std::memory_order_relaxed);

    const auto puck = ug::animator::position (layer.animator, animPhase.load (std::memory_order_relaxed));
    animX.store (puck.first, std::memory_order_relaxed);
    animY.store (puck.second, std::memory_order_relaxed);
}

void UltraGateAudioProcessor::runAnimator (const ug::BlockTiming& timing, int numSamples) noexcept
{
    ug::AnimatorSettings settings;
    settings.path    = animPath.load (std::memory_order_relaxed);
    settings.bars    = animBars.load (std::memory_order_relaxed);
    settings.mode    = static_cast<ug::AnimatorMode> (animMode.load (std::memory_order_relaxed));
    settings.reverse = animReverse.load (std::memory_order_relaxed);
    settings.sync    = animSync.load (std::memory_order_relaxed);
    settings.hz      = animHz.load (std::memory_order_relaxed);
    settings.size    = animSize.load (std::memory_order_relaxed);
    settings.stretch = animStretch.load (std::memory_order_relaxed);
    settings.rotate  = animRotate.load (std::memory_order_relaxed);
    settings.moveX   = animMoveX.load (std::memory_order_relaxed);
    settings.moveY   = animMoveY.load (std::memory_order_relaxed);
    settings.start   = animStart.load (std::memory_order_relaxed);
    settings.flip    = animFlip.load (std::memory_order_relaxed);

    ug::animator::Block block;
    block.playing = timing.playing;
    block.bars = timing.playing && timing.barQuarters > 0.0 ? timing.ppq / timing.barQuarters : 0.0;
    block.blockBars = timing.samplesPerBar > 0.0 ? static_cast<double> (numSamples) / timing.samplesPerBar : 0.0;
    block.blockSeconds = static_cast<double> (numSamples) / timing.sampleRate;
    block.pattern = patternMemory.livePattern.load (std::memory_order_relaxed);

    const bool on = raw (ug::idx::animatorOn) > 0.5f;
    const double phase = animEngine.advance (settings, block, on);

    if (on)
    {
        // the shape is made again only when something about it changed (the settings are read a field at a time, so a block can see a change half made: the next one is right)
        if (! animShapeMade || settings != animShapeFor)
        {
            animShape = ug::animator::makeShape (settings);
            animShapeFor = settings;
            animShapeMade = true;
        }

        const auto puck = animShape.at (phase);
        animX.store (puck.first, std::memory_order_relaxed);
        animY.store (puck.second, std::memory_order_relaxed);
        animPhase.store (phase, std::memory_order_relaxed);
    }
}

bool UltraGateAudioProcessor::setMacroLayer (const ug::MacroLayer& layer, const juce::String& undoName)
{
    const auto before = getMacroLayer();

    if (before == layer)
        return false;

    applyMacroLayer (layer);

    const auto values = captureValues();
    const auto preset = getActivePreset();
    undoHistory.recordBulkChange (undoName, values, preset, values, preset, &before, &layer);   // the same values twice: only the layer changes
    return true;
}

bool UltraGateAudioProcessor::assignMacro (int param, int macro)
{
    if (! ug::macros::isTarget (param) || macro < 0 || macro >= ug::kNumMacros)
        return false;

    auto layer = getMacroLayer();
    ug::macros::assign (layer, param, macro, ug::macros::defaultAmount (raw (param)));
    return setMacroLayer (layer, "Assign " + ug::parameterName (param) + " to " + ug::macros::displayName (layer, macro));
}

bool UltraGateAudioProcessor::unassignMacro (int param)
{
    auto layer = getMacroLayer();
    return ug::macros::unassign (layer, param) && setMacroLayer (layer, "Remove macro from " + ug::parameterName (param));
}

bool UltraGateAudioProcessor::setMacroAmount (int param, float amount)
{
    auto layer = getMacroLayer();

    if (const auto* a = layer.find (param))
        return ug::macros::assign (layer, param, a->macro, amount) && setMacroLayer (layer, "Macro range of " + ug::parameterName (param));

    return false;
}

bool UltraGateAudioProcessor::renameMacro (int macro, const juce::String& name)
{
    if (macro < 0 || macro >= ug::kNumMacros)
        return false;

    auto layer = getMacroLayer();
    const auto cleaned = ug::macros::cleanName (name);
    layer.names[static_cast<size_t> (macro)] = cleaned == ug::macros::defaultName (macro) ? juce::String() : cleaned;
    return setMacroLayer (layer, "Rename " + ug::macros::defaultName (macro));
}

bool UltraGateAudioProcessor::applyDefaultMacros()
{
    auto layer = ug::macros::defaultLayer (captureValues());
    layer.morph = getMacroLayer().morph;   // the pad's snapshots are not part of the default set
    layer.animator = getMacroLayer().animator;
    return setMacroLayer (layer, "Default macros");
}

bool UltraGateAudioProcessor::clearMacros()
{
    auto layer = getMacroLayer();
    layer.names = {};
    layer.assignments.clear();
    return setMacroLayer (layer, "Clear macros");
}

bool UltraGateAudioProcessor::isMacroMorphed (int macro) const noexcept
{
    return morphOn.load (std::memory_order_relaxed) && macro >= 0 && macro < ug::kNumMacros && ((morphMask.load (std::memory_order_relaxed) >> macro) & 1u) != 0u;
}

bool UltraGateAudioProcessor::setMorphEnabled (bool enabled)
{
    auto layer = getMacroLayer();
    layer.morph.enabled = enabled;
    return setMacroLayer (layer, enabled ? "Morph on" : "Morph off");
}

bool UltraGateAudioProcessor::setMorphSwitch (int macro, bool on)
{
    if (macro < 0 || macro >= ug::kNumMacros)
        return false;

    auto layer = getMacroLayer();

    if (on)
        layer.morph.mask |= 1u << macro;
    else
        layer.morph.mask &= ~(1u << macro);

    return setMacroLayer (layer, juce::String (on ? "Morph on for " : "Morph off for ") + ug::macros::displayName (layer, macro));
}

bool UltraGateAudioProcessor::setAllMorphSwitches (bool on)
{
    auto layer = getMacroLayer();
    layer.morph.mask = on ? (1u << ug::kNumMacros) - 1u : 0u;
    return setMacroLayer (layer, on ? "Morph on for every macro" : "Morph off for every macro");
}

bool UltraGateAudioProcessor::randomizeSnapshot (int corner, uint64_t seed)
{
    if (corner < 0 || corner >= ug::kNumCorners)
        return false;

    if (seed == 0)
        seed = 1u + static_cast<uint64_t> (juce::Random::getSystemRandom().nextInt (999999999));

    auto layer = getMacroLayer();
    ug::morph::randomise (layer.morph, corner, seed);
    layer.morph.enabled = true;   // a snapshot that nothing follows would be a puzzle
    return setMacroLayer (layer, "Random snapshot " + juce::String (corner + 1));
}

bool UltraGateAudioProcessor::captureSnapshot (int corner)
{
    if (corner < 0 || corner >= ug::kNumCorners)
        return false;

    std::array<float, ug::kNumMacros> now {};
    for (int m = 0; m < ug::kNumMacros; ++m)
        now[static_cast<size_t> (m)] = macroValue (m);

    auto layer = getMacroLayer();
    ug::morph::store (layer.morph, corner, now);
    layer.morph.enabled = true;
    return setMacroLayer (layer, "Store snapshot " + juce::String (corner + 1));
}

bool UltraGateAudioProcessor::clearSnapshots()
{
    auto layer = getMacroLayer();
    ug::morph::clearSnapshots (layer.morph);
    return setMacroLayer (layer, "Clear the snapshots");
}

bool UltraGateAudioProcessor::setAnimatorEnabled (bool enabled)
{
    auto* parameter = apvts.getParameter (ug::paramId (ug::idx::animatorOn));

    if (parameter == nullptr || enabled == isAnimatorEnabled())
        return false;

    if (enabled && ! getMacroLayer().morph.enabled)
        setMorphEnabled (true);   // an animator that moves a puck nothing follows would be a puzzle; its own step, before the switch

    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (enabled ? 1.0f : 0.0f);
    parameter->endChangeGesture();
    return true;
}

bool UltraGateAudioProcessor::setAnimatorSettings (const ug::AnimatorSettings& settings, const juce::String& undoName)
{
    auto layer = getMacroLayer();
    layer.animator = ug::animator::sanitised (settings);
    return setMacroLayer (layer, undoName);
}

uint64_t UltraGateAudioProcessor::randomize (ug::RandomizerOptions options)
{
    if (options.seed == 0)
        options.seed = 1u + static_cast<uint64_t> (juce::Random::getSystemRandom().nextInt (999999999));   // 1 to 999999999: short enough to read and type

    const auto before = captureValues();
    auto context = randomizerContext();

    ug::LearnedProfiles learned;
    if (options.learn && options.styles != 0u)
    {
        learned = ug::learnProfilesFromLibrary();
        context.learned = &learned;
    }

    const auto after = ug::randomize (before, context, options);
    if (after == before)
        return options.seed;

    applyGeneratedValues (before, after, ug::randomizeUndoName (options));
    return options.seed;
}

void UltraGateAudioProcessor::applyGeneratedValues (const ug::UndoHistory::Values& before, const ug::UndoHistory::Values& after, const char* undoName)
{
    const auto preset = getActivePreset();

    // as a preset load does it: the pattern memory follows the parameters, and the effects glide to the new values
    mirrorSuppressed.store (true);
    for (int i = 0; i < ug::kNumParams; ++i)
        if (after[static_cast<size_t> (i)] != before[static_cast<size_t> (i)])
            if (auto* parameter = apvts.getParameter (ug::paramId (i)))
                parameter->setValueNotifyingHost (after[static_cast<size_t> (i)]);
    mirrorSuppressed.store (false);

    patternMemory.dirty.store (false);
    syncPatternMemoryFromParameters();

    if (smoothProgramChanges.load (std::memory_order_relaxed))
        smoothingRequested.store (true, std::memory_order_relaxed);

    undoHistory.recordBulkChange (undoName, before, preset, after, preset);
}

UltraGateAudioProcessor::MutateOutcome UltraGateAudioProcessor::mutate (ug::RandomizerOptions options, ug::MutateSettings settings, const ug::PresetRef* partner)
{
    MutateOutcome outcome;

    if (options.seed == 0)
        options.seed = 1u + static_cast<uint64_t> (juce::Random::getSystemRandom().nextInt (999999999));

    outcome.seed = options.seed;

    const auto before = captureValues();
    const auto loaded = getActivePreset();
    const auto bankScope = loaded.isValid() ? loaded.bank : getProgramBank();

    // the sources: the presets of the library (or of this bank) that are of a chosen category, except the loaded one
    auto gathered = ug::collectMutateSources (loaded, bankScope, settings.scope, options.styles);
    auto& sources = gathered.values;
    auto& refs = gathered.refs;
    settings.partner = -1;
    if (partner != nullptr && partner->isValid() && ! (loaded.isValid() && *partner == loaded))
    {
        const auto found = std::find (refs.begin(), refs.end(), *partner);
        if (found != refs.end())
        {
            settings.partner = static_cast<int> (found - refs.begin());
        }
        else
        {
            ug::PresetInfo info;
            if (ug::PresetLibrary::load (*partner, info))   // a partner of another category or bank
            {
                sources.push_back (info.values);
                refs.push_back (info.ref);
                settings.partner = static_cast<int> (sources.size()) - 1;
            }
        }
    }

    ug::MutateReport report;
    const auto after = ug::mutate (before, randomizerContext(), sources, options, settings, &report);
    outcome.sources = report.usable;
    outcome.modules = report.modules;

    if (report.usable == 0)
        return outcome;

    if (after == before)
    {
        outcome.status = MutateOutcome::Status::unchanged;
        return outcome;
    }

    if (report.partner >= 0 && report.partner < static_cast<int> (refs.size()))
        outcome.partner = refs[static_cast<size_t> (report.partner)].name;

    applyGeneratedValues (before, after, ug::mutateUndoName (options));
    outcome.status = MutateOutcome::Status::done;
    return outcome;
}

namespace
{
/** The preset a stored session names: its bank and name, from the properties of 0.13 on or those of 0.10 to 0.12 (a user preset that lived outside any bank
    folder), and found again by its id if it was renamed or moved since. Invalid when the session names none. */
ug::PresetRef presetOfSession (const juce::ValueTree& restored)
{
    ug::PresetRef preset { restored.getProperty (kPresetBankProperty, juce::String()).toString(),
                           restored.getProperty (kPresetNameProperty, juce::String()).toString() };
    const auto id = restored.getProperty (kPresetIdProperty, juce::String()).toString();

    if (! preset.isValid())
    {
        // a session saved by 0.10 to 0.12 names a user preset, which lived outside any bank folder
        const auto legacy = restored.getProperty (kLegacyUserPresetProperty, juce::String()).toString();
        if (legacy.isNotEmpty())
            preset = { ug::PresetLibrary::defaultBank(), legacy };
    }

    // renamed or moved since the session was saved: find it again by its id
    if (preset.isValid() && ! ug::PresetLibrary::exists (preset))
        if (const auto moved = ug::PresetLibrary::findById (id))
            preset = *moved;

    return preset;
}
}

void UltraGateAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto restored = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (restored);

            // A session of the original format keeps its patterns in the original parameters: move them to the pattern parameters.
            if (! restored.hasProperty (kPatternFormatProperty))
                convertLegacySession();

            syncPatternMemoryFromParameters();

            const auto preset = presetOfSession (restored);
            {
                const juce::ScopedLock lock (presetLock);
                programBank = restored.getProperty (kProgramBankProperty, juce::String()).toString();
            }

            setActivePreset (preset, nullptr);   // no preset if its file is gone
            refreshPrograms();

            {
                // the macro layer is the session's own (it may have been changed since the preset was loaded); a session without one has none
                ug::MacroLayer layer;
                ug::macros::fromVar (juce::JSON::parse (restored.getProperty (kMacrosProperty, juce::String()).toString()), layer);
                applyMacroLayer (layer);
            }

            const int width = restored.getProperty (kEditorWidthProperty, 0);
            const int height = restored.getProperty (kEditorHeightProperty, 0);
            editorWidth.store (width);
            editorHeight.store (height);
            driveOversampling.store (static_cast<bool> (restored.getProperty (kDriveOversamplingProperty, false)));   // a session without it: off
            softClip.store (static_cast<bool> (restored.getProperty (kSoftClipProperty, false)));
            undoHistory.clear();
        }
    }
}

juce::AudioProcessorEditor* UltraGateAudioProcessor::createEditor()
{
    installBuiltInBanks();
    refreshPrograms();   // the library may have changed while no editor was open
    return new UltraGateAudioProcessorEditor (*this);
}

// Entry point used by the JUCE plugin wrappers.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UltraGateAudioProcessor();
}
