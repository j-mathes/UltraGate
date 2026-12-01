// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

namespace ug::project
{
/** Where UltraGate's source code lives. This is the one place the address is written: the plug-in's vendor URL (CMakeLists.txt) and the installer
    (installer\build-installer.ps1) read it from this line, so keep the line in this form. UltraGate itself never connects to it; the ABOUT tab's
    button opens it in the user's web browser, when the user clicks it. */
inline constexpr const char* kRepositoryUrl = "https://github.com/j-mathes/UltraGate";

inline constexpr const char* kIssuesUrl   = "https://github.com/j-mathes/UltraGate/issues";
inline constexpr const char* kReleasesUrl = "https://github.com/j-mathes/UltraGate/releases";
} // namespace ug::project
