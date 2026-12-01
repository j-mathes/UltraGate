// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "LicenseManager.h"

namespace ug::LicenseManager
{
namespace
{
    // 16-bit FNV-1a style checksum with a fixed salt.
    juce::String checksumFor (const juce::String& body)
    {
        juce::uint32 h = 2166136261u;
        const juce::String salted = "UltraGate/" + body;

        for (auto c : salted)
        {
            h ^= static_cast<juce::uint32> (c);
            h *= 16777619u;
        }

        return juce::String::toHexString (static_cast<int> ((h ^ (h >> 16)) & 0xffffu)).paddedLeft ('0', 4).toUpperCase();
    }

    bool isHexGroup (const juce::String& s)
    {
        return s.length() == 4 && s.containsOnly ("0123456789ABCDEF");
    }

    juce::CriticalSection overrideLock;
    juce::File licenseOverride;
}

void setLicenseFileOverride (const juce::File& file)
{
    const juce::ScopedLock lock (overrideLock);
    licenseOverride = file;
}

juce::File getLicenseFile()
{
    {
        const juce::ScopedLock lock (overrideLock);
        if (licenseOverride != juce::File())
            return licenseOverride;
    }

    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("UltraGate")
               .getChildFile ("license.key");
}

bool isKeyValid (const juce::String& keyText)
{
    const auto key = keyText.trim().toUpperCase();
    juce::StringArray parts;
    parts.addTokens (key, "-", "");

    if (parts.size() != 4 || parts[0] != "UG")
        return false;

    if (! (isHexGroup (parts[1]) && isHexGroup (parts[2]) && isHexGroup (parts[3])))
        return false;

    return parts[3] == checksumFor (parts[0] + "-" + parts[1] + "-" + parts[2]);
}

bool isActivated()
{
   #if ULTRAGATE_REQUIRE_LICENSE == 0
    return true;
   #else
    const auto file = getLicenseFile();

    if (! file.existsAsFile())
        return false;

    return isKeyValid (file.loadFileAsString().upToFirstOccurrenceOf ("\n", false, false));
   #endif
}

juce::String getStatusText()
{
   #if ULTRAGATE_REQUIRE_LICENSE == 0
    return "License check disabled";
   #else
    return isActivated() ? juce::String ("Licensed")
                         : "Unlicensed - bypassed (key: " + getLicenseFile().getFullPathName() + ")";
   #endif
}
} // namespace ug::LicenseManager
