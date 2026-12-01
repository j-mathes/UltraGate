// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "Macros.h"

#include <algorithm>
#include <cmath>

#include "Randomizer.h"
#include "Animator.h"

namespace ug
{
namespace
{
    /** A value as the preset file keeps it (four decimals), so that what is in memory is what is read back: a saved preset must not look modified because of rounding. */
    float quantised (float v) noexcept
    {
        return static_cast<float> (std::round (static_cast<double> (v) * 1.0e4) / 1.0e4);
    }
}

bool MorphSettings::isDefault() const noexcept
{
    if (enabled || mask != (1u << kNumMacros) - 1u)
        return false;

    for (const auto& corner : snapshot)
        for (const float v : corner)
            if (v != 0.0f)
                return false;

    return true;
}

bool AnimatorSettings::isDefault() const noexcept
{
    return *this == AnimatorSettings();
}

bool MacroLayer::isEmpty() const noexcept
{
    if (! assignments.empty() || ! morph.isDefault() || ! animator.isDefault())
        return false;

    for (const auto& name : names)
        if (name.isNotEmpty())
            return false;

    return true;
}

const MacroAssignment* MacroLayer::find (int param) const noexcept
{
    for (const auto& a : assignments)
        if (a.param == param)
            return &a;

    return nullptr;
}

int MacroLayer::countFor (int macro) const noexcept
{
    int count = 0;

    for (const auto& a : assignments)
        count += a.macro == macro ? 1 : 0;

    return count;
}

namespace macros
{
namespace
{
    constexpr std::array<int, kNumMacros> kDefaultTargets = { idx::decay, idx::shuffle, idx::chain (0, idx::filterCutoff), idx::chain (0, idx::filterReso),
                                                              idx::chain (0, idx::delayVolume), idx::chain (0, idx::delayFeedback),
                                                              idx::chain (1, idx::delayVolume), idx::gateGain };

    const char* const kDefaultNames[kNumMacros] = { "Decay", "Shuffle", "Cutoff", "Reso", "Delay", "Feedback", "Delay 2", "Gain" };

    float clampAmount (float amount) noexcept
    {
        return std::isfinite (amount) ? std::min (1.0f, std::max (-1.0f, amount)) : 0.0f;
    }
}

bool isTarget (int param) noexcept
{
    if (param == idx::attack || param == idx::decay || param == idx::shuffle || param == idx::gateGain)
        return true;

    for (int c = 0; c < 2; ++c)
        for (const int offset : { idx::delayFeedback, idx::delayVolume, idx::filterCutoff, idx::filterReso, idx::filterLfo, idx::modRate, idx::modDepth, idx::modWidth,
                                  idx::eqBass, idx::eqMid, idx::eqTreble, idx::eqDrive, idx::chanGain, idx::chanPan, idx::chanLfoPan })
            if (param == idx::chain (c, offset))
                return true;

    return false;
}

juce::String defaultName (int macro)
{
    return "Macro " + juce::String (macro + 1);
}

juce::String displayName (const MacroLayer& layer, int macro)
{
    if (macro < 0 || macro >= kNumMacros)
        return {};

    return layer.names[static_cast<size_t> (macro)].isNotEmpty() ? layer.names[static_cast<size_t> (macro)] : defaultName (macro);
}

juce::String cleanName (const juce::String& name)
{
    return name.trim().substring (0, kMaxNameLength).trim();
}

float effective (float stored, float amount, float macro) noexcept
{
    const float value = stored + amount * macro;
    return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

float defaultAmount (float stored) noexcept
{
    return stored <= 0.5f ? 1.0f - stored : -stored;
}

bool assign (MacroLayer& layer, int param, int macro, float amount)
{
    if (! isTarget (param) || macro < 0 || macro >= kNumMacros)
        return false;

    amount = quantised (clampAmount (amount));

    for (auto& a : layer.assignments)
        if (a.param == param)
        {
            a.macro = macro;
            a.amount = amount;
            return true;
        }

    layer.assignments.push_back ({ param, macro, amount });
    return true;
}

bool unassign (MacroLayer& layer, int param)
{
    const auto before = layer.assignments.size();
    layer.assignments.erase (std::remove_if (layer.assignments.begin(), layer.assignments.end(), [param] (const MacroAssignment& a) { return a.param == param; }),
                             layer.assignments.end());
    return layer.assignments.size() != before;
}

bool clearMacro (MacroLayer& layer, int macro)
{
    const auto before = layer.assignments.size();
    layer.assignments.erase (std::remove_if (layer.assignments.begin(), layer.assignments.end(), [macro] (const MacroAssignment& a) { return a.macro == macro; }),
                             layer.assignments.end());
    return layer.assignments.size() != before;
}

const std::array<int, kNumMacros>& defaultTargets() noexcept
{
    return kDefaultTargets;
}

MacroLayer defaultLayer (const std::array<float, kNumParams>& stored)
{
    MacroLayer layer;

    for (int m = 0; m < kNumMacros; ++m)
    {
        layer.names[static_cast<size_t> (m)] = kDefaultNames[m];
        const int param = kDefaultTargets[static_cast<size_t> (m)];
        assign (layer, param, m, defaultAmount (stored[static_cast<size_t> (param)]));
    }

    return layer;
}

juce::String describeTargets (const MacroLayer& layer, int macro, int limit)
{
    juce::StringArray names;

    for (const auto& a : layer.assignments)
        if (a.macro == macro)
            names.add (parameterName (a.param));

    if (names.isEmpty())
        return "nothing yet";

    const int total = names.size();

    if (total > limit)
        names.removeRange (limit, total - limit);

    return names.joinIntoString (", ") + (total > limit ? " and " + juce::String (total - limit) + " more" : juce::String());
}

juce::var toVar (const MacroLayer& layer)
{
    if (layer.isEmpty())
        return {};

    auto* root = new juce::DynamicObject();
    juce::var result (root);

    bool anyName = false;
    juce::Array<juce::var> names;

    for (const auto& name : layer.names)
    {
        names.add (name);
        anyName = anyName || name.isNotEmpty();
    }

    if (anyName)
        root->setProperty ("names", names);

    juce::Array<juce::var> list;

    for (const auto& a : layer.assignments)
    {
        auto* item = new juce::DynamicObject();
        item->setProperty ("param", paramId (a.param));
        item->setProperty ("macro", a.macro + 1);
        item->setProperty ("amount", std::round (static_cast<double> (a.amount) * 1.0e4) / 1.0e4);
        list.add (juce::var (item));
    }

    if (! list.isEmpty())
        root->setProperty ("assignments", list);

    if (! layer.morph.isDefault())
    {
        auto* morphObject = new juce::DynamicObject();
        morphObject->setProperty ("enabled", layer.morph.enabled);

        if (layer.morph.mask != (1u << kNumMacros) - 1u)
            morphObject->setProperty ("mask", static_cast<int> (layer.morph.mask));

        juce::Array<juce::var> corners;
        for (const auto& corner : layer.morph.snapshot)
        {
            juce::Array<juce::var> values;
            for (const float v : corner)
                values.add (std::round (static_cast<double> (v) * 1.0e4) / 1.0e4);
            corners.add (juce::var (values));
        }
        morphObject->setProperty ("snapshots", corners);
        root->setProperty ("morph", juce::var (morphObject));
    }

    if (! layer.animator.isDefault())
    {
        const auto& a = layer.animator;
        auto* animatorObject = new juce::DynamicObject();
        animatorObject->setProperty ("path", a.path + 1);
        animatorObject->setProperty ("reverse", a.reverse);
        animatorObject->setProperty ("sync", a.sync);
        animatorObject->setProperty ("bars", a.bars);
        animatorObject->setProperty ("hz", std::round (static_cast<double> (a.hz) * 1.0e4) / 1.0e4);
        animatorObject->setProperty ("mode", a.mode == AnimatorMode::follow ? "follow" : (a.mode == AnimatorMode::retrigger ? "retrigger" : "freeze"));

        // the shape: only what is not as it is drawn
        const auto number = [] (float v) { return std::round (static_cast<double> (v) * 1.0e4) / 1.0e4; };
        if (a.size != 1.0f)    animatorObject->setProperty ("size", number (a.size));
        if (a.stretch != 0.0f) animatorObject->setProperty ("stretch", number (a.stretch));
        if (a.rotate != 0.0f)  animatorObject->setProperty ("rotate", number (a.rotate));
        if (a.moveX != 0.0f)   animatorObject->setProperty ("moveX", number (a.moveX));
        if (a.moveY != 0.0f)   animatorObject->setProperty ("moveY", number (a.moveY));
        if (a.start != 0.0f)   animatorObject->setProperty ("start", number (a.start));
        if (a.flip)            animatorObject->setProperty ("flip", true);
        if (a.locked)          animatorObject->setProperty ("locked", true);
        root->setProperty ("animator", juce::var (animatorObject));
    }

    return result;
}

bool fromVar (const juce::var& value, MacroLayer& layer)
{
    layer = {};

    if (value.getDynamicObject() == nullptr)
        return false;

    if (const auto* names = value.getProperty ("names", {}).getArray())
        for (int i = 0; i < std::min (static_cast<int> (names->size()), kNumMacros); ++i)
            if ((*names)[i].isString())
                layer.names[static_cast<size_t> (i)] = cleanName ((*names)[i].toString());

    if (const auto* list = value.getProperty ("assignments", {}).getArray())
        for (const auto& item : *list)
        {
            const int param = indexFromId (item.getProperty ("param", {}).toString());
            const auto macro = item.getProperty ("macro", {});
            const auto amount = item.getProperty ("amount", {});

            if (param < 0 || ! (macro.isInt() || macro.isInt64() || macro.isDouble()) || ! (amount.isInt() || amount.isInt64() || amount.isDouble()))
                continue;

            if (layer.find (param) == nullptr)
                assign (layer, param, static_cast<int> (macro) - 1, static_cast<float> (static_cast<double> (amount)));
        }

    const auto morphVar = value.getProperty ("morph", {});

    if (morphVar.getDynamicObject() != nullptr)
    {
        auto& m = layer.morph;
        const auto enabled = morphVar.getProperty ("enabled", {});
        m.enabled = enabled.isBool() ? static_cast<bool> (enabled) : false;

        const auto mask = morphVar.getProperty ("mask", {});
        if (mask.isInt() || mask.isInt64() || mask.isDouble())
            m.mask = static_cast<uint32_t> (static_cast<int> (mask)) & ((1u << kNumMacros) - 1u);

        if (const auto* corners = morphVar.getProperty ("snapshots", {}).getArray())
            for (int c = 0; c < std::min (static_cast<int> (corners->size()), kNumCorners); ++c)
                if (const auto* values = (*corners)[c].getArray())
                    for (int v = 0; v < std::min (static_cast<int> (values->size()), kNumMacros); ++v)
                    {
                        const auto number = (*values)[v];
                        if (number.isInt() || number.isInt64() || number.isDouble())
                        {
                            const double d = static_cast<double> (number);
                            m.snapshot[static_cast<size_t> (c)][static_cast<size_t> (v)] = std::isfinite (d) ? quantised (static_cast<float> (std::min (1.0, std::max (0.0, d)))) : 0.0f;
                        }
                    }
    }

    const auto animatorVar = value.getProperty ("animator", {});

    if (animatorVar.getDynamicObject() != nullptr)
    {
        auto& a = layer.animator;
        const auto isNumber = [] (const juce::var& v) { return v.isInt() || v.isInt64() || v.isDouble(); };

        const auto path = animatorVar.getProperty ("path", {});
        if (isNumber (path))
            a.path = std::min (kNumAnimatorPaths, std::max (1, static_cast<int> (path))) - 1;

        const auto reverse = animatorVar.getProperty ("reverse", {});
        if (reverse.isBool())
            a.reverse = static_cast<bool> (reverse);

        const auto sync = animatorVar.getProperty ("sync", {});
        if (sync.isBool())
            a.sync = static_cast<bool> (sync);

        const auto bars = animatorVar.getProperty ("bars", {});
        if (isNumber (bars))
            a.bars = std::min (kNumTripLengths - 1, std::max (0, static_cast<int> (bars)));

        const auto hz = animatorVar.getProperty ("hz", {});
        if (isNumber (hz) && std::isfinite (static_cast<double> (hz)))
            a.hz = quantised (static_cast<float> (std::min (5.0, std::max (0.02, static_cast<double> (hz)))));

        const auto mode = animatorVar.getProperty ("mode", {}).toString();
        a.mode = mode == "retrigger" ? AnimatorMode::retrigger : (mode == "freeze" ? AnimatorMode::freeze : AnimatorMode::follow);

        // the shape (each limited and kept to four decimals by animator::sanitised)
        const auto readFloat = [&] (const char* key, float& into)
        {
            const auto v = animatorVar.getProperty (key, {});
            if (isNumber (v) && std::isfinite (static_cast<double> (v)))
                into = static_cast<float> (static_cast<double> (v));
        };
        readFloat ("size", a.size);
        readFloat ("stretch", a.stretch);
        readFloat ("rotate", a.rotate);
        readFloat ("moveX", a.moveX);
        readFloat ("moveY", a.moveY);
        readFloat ("start", a.start);

        const auto flip = animatorVar.getProperty ("flip", {});
        if (flip.isBool())
            a.flip = static_cast<bool> (flip);

        const auto locked = animatorVar.getProperty ("locked", {});
        if (locked.isBool())
            a.locked = static_cast<bool> (locked);

        a = animator::sanitised (a);
    }

    return true;
}
} // namespace macros

namespace morph
{
std::array<float, kNumCorners> weights (float x, float y) noexcept
{
    x = std::isfinite (x) ? std::min (1.0f, std::max (0.0f, x)) : 0.0f;
    y = std::isfinite (y) ? std::min (1.0f, std::max (0.0f, y)) : 0.0f;
    return { (1.0f - x) * (1.0f - y), x * (1.0f - y), (1.0f - x) * y, x * y };
}

float blend (const MorphSettings& morph, int macro, float x, float y) noexcept
{
    if (macro < 0 || macro >= kNumMacros)
        return 0.0f;

    const auto w = weights (x, y);
    float value = 0.0f;

    for (int c = 0; c < kNumCorners; ++c)
        value += w[static_cast<size_t> (c)] * morph.snapshot[static_cast<size_t> (c)][static_cast<size_t> (macro)];

    return std::min (1.0f, std::max (0.0f, value));
}

void randomise (MorphSettings& morph, int corner, uint64_t seed) noexcept
{
    if (corner < 0 || corner >= kNumCorners)
        return;

    for (int m = 0; m < kNumMacros; ++m)
        morph.snapshot[static_cast<size_t> (corner)][static_cast<size_t> (m)] = quantised (static_cast<float> (randomUnit (seed, 7000u + static_cast<uint64_t> (corner) * 16u + static_cast<uint64_t> (m))));
}

void store (MorphSettings& morph, int corner, const std::array<float, kNumMacros>& values) noexcept
{
    if (corner < 0 || corner >= kNumCorners)
        return;

    for (int m = 0; m < kNumMacros; ++m)
        morph.snapshot[static_cast<size_t> (corner)][static_cast<size_t> (m)] = quantised (std::min (1.0f, std::max (0.0f, values[static_cast<size_t> (m)])));
}

void clearSnapshots (MorphSettings& morph) noexcept
{
    for (auto& corner : morph.snapshot)
        corner.fill (0.0f);
}
} // namespace morph
} // namespace ug
