// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_core/juce_core.h>

// Build-time switch, set from CMake (option ULTRAGATE_ENABLE_LICENSE_CHECK).
//   0 (default): the plugin is always activated.
//   1          : a local key file is required; when it is missing/invalid the plugin is a dry passthrough.
#ifndef ULTRAGATE_REQUIRE_LICENSE
 #define ULTRAGATE_REQUIRE_LICENSE 0
#endif

namespace ug::LicenseManager
{
/** True when the plugin may process audio. Always true when ULTRAGATE_REQUIRE_LICENSE == 0.
    Reads a file when licensing is enabled, so call it from a non-audio thread. */
bool isActivated();

/** <user AppData>/UltraGate/license.key  (Windows: %APPDATA%\UltraGate\license.key). */
juce::File getLicenseFile();

/** Redirects the key lookup to another file (portable installs and automated tests).
    Pass juce::File() to restore the default AppData location. */
void setLicenseFileOverride (const juce::File& file);

/** Key format: "UG-XXXX-XXXX-CCCC" (hex groups; CCCC is a 16-bit checksum of the first two groups).
    This is a placeholder scheme for development, not copy protection. */
bool isKeyValid (const juce::String& keyText);

/** Short text for the editor footer. */
juce::String getStatusText();
} // namespace ug::LicenseManager
