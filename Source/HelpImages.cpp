// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "HelpImages.h"
#include "BinaryData.h"
#include <map>

namespace ug::help
{
juce::StringArray imageNames()
{
    juce::StringArray names;

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const juce::String file (BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i]));

        if (file.endsWithIgnoreCase (".png"))
            names.add (file.upToLastOccurrenceOf (".", false, false));
    }

    return names;
}

juce::Image image (const juce::String& name)
{
    static std::map<juce::String, juce::Image> cache;

    if (const auto found = cache.find (name); found != cache.end())
        return found->second;

    juce::Image result;

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const auto* resource = BinaryData::namedResourceList[i];

        if (juce::String (BinaryData::getNamedResourceOriginalFilename (resource)) == name + ".png")
        {
            int size = 0;

            if (const auto* data = BinaryData::getNamedResource (resource, size))
                result = juce::ImageFileFormat::loadFrom (data, static_cast<size_t> (size));

            break;
        }
    }

    cache[name] = result;
    return result;
}
} // namespace ug::help
