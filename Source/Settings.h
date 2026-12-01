// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <map>

#include <juce_core/juce_core.h>

#include "Randomizer.h"
#include "Mutator.h"

namespace ug
{
/** User preferences shared by every UltraGate instance on the machine, kept in a small XML file in the user's
    application-data folder. Message thread only. */
class Settings
{
public:
    /** High-contrast theme (default off). */
    static bool highContrast();
    static void setHighContrast (bool enabled);

    /** Glide the effect settings to their new values when a program or preset is loaded, instead of jumping
        (default on). The glide takes glideTimeMs() milliseconds. */
    static bool smoothProgramChanges();
    static void setSmoothProgramChanges (bool enabled);

    static constexpr int kMinGlideMs = 5, kMaxGlideMs = 500, kDefaultGlideMs = 50;
    /** How long the glide takes (default 50 ms), always between kMinGlideMs and kMaxGlideMs. */
    static int glideTimeMs();
    static void setGlideTimeMs (int milliseconds);

    /** Start the pattern chain (1>2, 3>4, 1>4) over at the next bar when a program or preset is loaded, instead of
        carrying on from where it was (default off). */
    static bool restartOnProgramChange();
    static void setRestartOnProgramChange (bool enabled);

    /** Loading a preset leaves the step pattern, ties and the four stored patterns as they are (default off: a preset
        brings its own). */
    static bool keepPatternsOnLoad();
    static void setKeepPatternsOnLoad (bool enabled);

    /** Draw the faint line after every fourth step of the step grid (default on). */
    static bool beatDividers();
    static void setBeatDividers (bool shown);

    /** The timing panel under the step grid is open (default off: only its slim strip shows). */
    static bool timingExpanded();
    static void setTimingExpanded (bool expanded);

    /** The help opens in its own window (POP OUT) instead of over the plug-in, and where that window was last (juce::Component::getWindowStateAsString). */
    static bool helpPopOut();
    static void setHelpPopOut (bool poppedOut);
    static juce::String helpWindow();
    static void setHelpWindow (const juce::String& state);

    /** How the level and loudness meters look and behave (the METERS panel). Always within the limits below. */
    struct Meters
    {
        enum class PeakKind { digital, truePeak };
        enum class VuMode { standard, k20, k14, k12 };   // where 0 VU is: full scale, or 20 / 14 / 12 dB below it
        enum class LoudnessScale { ebu18, ebu9, absolute };   // -59..-5 LUFS, -41..-14 LUFS (both around -23), or -60..0 LUFS

        PeakKind peakKind = PeakKind::digital;
        int releaseDbPerSecond = 24;       // how fast a peak bar falls
        int peakHoldMs = 1500;             // how long a peak tick and the peak LED are held
        VuMode vuMode = VuMode::standard;
        int vuResolutionMs = 300;          // RMS averaging time
        int rangeInertiaMs = 2000;         // how slowly the min / max range lines move
        LoudnessScale loudnessScale = LoudnessScale::ebu18;
        int targetLufs = -23;
        int toleranceTenths = 10;          // the acceptable deviation from the target, in tenths of an LU
        bool showMaximum = false;          // show the highest short-term and momentary values instead of their range
        bool showRange = true;             // draw the range of the short-term and momentary loudness
        bool showHistogram = true;         // draw the loudness curve

        static constexpr int kMinRelease = 6, kMaxRelease = 96, kMaxHoldMs = 10000, kMinResolutionMs = 10, kMaxResolutionMs = 1000,
                             kMinInertiaMs = 200, kMaxInertiaMs = 10000, kMinTarget = -40, kMaxTarget = -5, kMinTolerance = 1, kMaxTolerance = 50;
    };

    static Meters meters();
    static void setMeters (const Meters& values);

    /** The Standalone transport: the tempo and time signature it starts with (they are saved when changed; the Standalone always
        starts stopped). A host supplies its own, so these are not used in one. Always valid (20 to 400 BPM, a signature that
        isValidSignature accepts). */
    struct Transport
    {
        double tempo = 120.0;
        int numerator = 4, denominator = 4;
    };

    static Transport transport();
    static void setTransport (const Transport& values);

    /** How many taps the Standalone's TAP button averages (default 5; the tempo is worked out from the intervals between them). Always
        between kMinTapTaps and kMaxTapTaps. */
    static constexpr int kMinTapTaps = 3, kMaxTapTaps = 9, kDefaultTapTaps = 5;
    static int tapTaps();
    static void setTapTaps (int taps);

    /** The Randomizer's options: which modules it changes, the amount, the styles and the pattern options. Always valid; the seed is not kept (it is 0). */
    static RandomizerOptions randomizer();
    static void setRandomizer (const RandomizerOptions& options);

    /** What the RANDOMIZER panel and the toolbar's RND button do: make new values (RANDOMIZE, the default) or take modules and patterns from other presets
        (MUTATE), and for MUTATE the method and where the sources come from. */
    struct Generator
    {
        bool mutate = false;
        MutateMethod method = MutateMethod::swap;
        MutateScope scope = MutateScope::library;
    };

    static Generator generator();
    static void setGenerator (const Generator& values);

    /** What GENERATE BANK was last asked: the name prefix and how many presets (1 to 128). */
    struct Generate
    {
        juce::String prefix;
        int count = 8;
    };

    static Generate generate();
    static void setGenerate (const Generate& values);

    /** Revision of each built-in bank that has been installed into the presets folder (0 = never). It is what keeps a
        bank you deleted from coming back every time the plugin starts; a new revision adds the presets that are missing. */
    static int seededBankRevision (const juce::String& bank);
    static void setSeededBankRevision (const juce::String& bank, int revision);

    /** Author name filled in when a new preset is saved (default empty). */
    static juce::String defaultAuthor();
    static void setDefaultAuthor (const juce::String& name);

    /** The folder the last import or export dialog used (empty until one has). */
    static juce::String lastFolder();
    static void setLastFolder (const juce::String& path);

    /** Favourite presets, by preset id (so a favourite survives renaming and moving the preset). Ids of presets that no
        longer exist stay in the list, harmlessly. */
    static bool isFavourite (const juce::String& presetId);
    static void setFavourite (const juce::String& presetId, bool favourite);
    static juce::StringArray favourites();
    /** Removes several favourites at once (one write). Returns how many were in the list. */
    static int removeFavourites (const juce::StringArray& presetIds);

    /** Uses the given file instead of the user settings file and forgets anything already loaded (for tests). */
    static void setFileOverride (const juce::File& file);

    /** True when the last change of a setting could not be written to the settings file (a read-only or full disk, say): it holds for the
        session, and the new value is still used until the plug-in is closed. */
    static bool lastSaveFailed();

private:
    /** Everything that is kept, with its defaults. The cache holds one of these, so there is one list of settings, not two. */
    struct Values
    {
        bool highContrast = false, smoothProgramChanges = true, restartOnProgramChange = false;
        int glideTimeMs = kDefaultGlideMs;
        std::map<juce::String, int> seededBanks;
        juce::String defaultAuthor, lastFolder;
        juce::StringArray favourites;
        bool keepPatternsOnLoad = false;
        bool beatDividers = true;
        bool timingExpanded = false;
        bool helpPopOut = false;
        juce::String helpWindow;
        Meters meters;
        Transport transport;
        int tapTaps = kDefaultTapTaps;
        RandomizerOptions randomizer;
        Generate generate;
        Generator generator;
    };

    struct Cache;
    static Cache& cache();
    static Values load();
    static bool save (const Values& values);
    static juce::File getFile();
};
} // namespace ug
