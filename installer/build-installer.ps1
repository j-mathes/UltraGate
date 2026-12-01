# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Jared Mathes
<#
.SYNOPSIS
    Builds UltraGate and gathers everything the installer carries; then compiles the installer when installer\UltraGate.iss exists.

.DESCRIPTION
    1. reads the version from CMakeLists.txt and builds the VST3, the Standalone and the test program (unless -SkipBuild);
    2. checks that the binaries are of that version (a stale build is an error);
    3. stages, in build\installer-staging:
         vst3\UltraGate.vst3         the plug-in
         standalone\UltraGate.exe    the Standalone
         presets\<bank>\...          the generated banks (generated\) and the built-in Starter bank, as folders of presets
         docs\                       LICENSE, THIRD_PARTY_NOTICES.md, README.md
         redist\vc_redist.x64.exe    Microsoft's Visual C++ runtime (see Get-VcRedist.ps1)
    4. loads every staged preset with the test program (--check-presets), so a damaged bank stops the build;
    5. compiles installer\UltraGate.iss with Inno Setup into dist\UltraGate-<version>-Setup.exe and prints its SHA-256.

    Nothing is installed and nothing outside the repository (and its build folder) is touched.
#>
param(
    [switch] $SkipBuild,
    [string] $Config = 'Release'
)

$ErrorActionPreference = 'Stop'
$root    = Split-Path $PSScriptRoot -Parent
$build   = Join-Path $root 'build'
$staging = Join-Path $build 'installer-staging'
$dist    = Join-Path $root 'dist'
$script  = Join-Path $PSScriptRoot 'UltraGate.iss'

function Step ($text) { Write-Host "== $text" -ForegroundColor Cyan }

# ---- the version -----------------------------------------------------------------------------------------------
$cmakeLists = Get-Content (Join-Path $root 'CMakeLists.txt') -Raw
if ($cmakeLists -notmatch 'project\s*\(\s*UltraGate\s+VERSION\s+(\d+\.\d+\.\d+)') { throw 'No version found in CMakeLists.txt.' }
$version = $Matches[1]

# The project's address is written once, in Source\ProjectInfo.h.
$projectInfo = Get-Content (Join-Path $root 'Source\ProjectInfo.h') -Raw
if ($projectInfo -notmatch 'kRepositoryUrl\s*=\s*"([^"]+)"') { throw 'No kRepositoryUrl found in Source\ProjectInfo.h.' }
$repositoryUrl = $Matches[1]
Step "UltraGate $version ($Config)"

# ---- the tools -------------------------------------------------------------------------------------------------
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake)
{
    $cmake = Get-ChildItem 'C:\Program Files\Microsoft Visual Studio' -Recurse -Filter cmake.exe -ErrorAction SilentlyContinue |
             Where-Object { $_.FullName -match 'CMake\\bin\\cmake.exe$' } | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $cmake) { throw 'cmake was not found (put it on PATH or install Visual Studio with its CMake component).' }

$iscc = (Get-Command iscc -ErrorAction SilentlyContinue).Source
if (-not $iscc)
{
    $iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") |
            Where-Object { Test-Path $_ } | Select-Object -First 1
}

# ---- the build -------------------------------------------------------------------------------------------------
if (-not $SkipBuild)
{
    Step 'Building the VST3, the Standalone and the test program'

    # JUCE writes the version resource (what Windows shows in the file's Properties) once and never again, so an old build folder keeps
    # the version and company it was first made with. Deleting it makes the next build write it from CMakeLists.txt.
    Get-ChildItem (Join-Path $build 'UltraGate_artefacts\JuceLibraryCode') -Filter '*_resources.rc' -ErrorAction SilentlyContinue | Remove-Item -Force

    & $cmake -S $root -B $build -DFETCHCONTENT_UPDATES_DISCONNECTED=ON | Out-Null
    $output = & $cmake --build $build --config $Config --target UltraGate_VST3 UltraGate_Standalone UltraGateSmokeTest -- /m 2>&1
    if ($LASTEXITCODE -ne 0) { $output | Select-Object -Last 40; throw 'The build failed.' }
    $warnings = @($output | Select-String 'warning C')
    if ($warnings.Count -gt 0) { Write-Host "$($warnings.Count) compiler warning(s):" -ForegroundColor Yellow; $warnings | Select-Object -First 10 }
}

$artefacts = Join-Path $build "UltraGate_artefacts\$Config"
$vst3      = Join-Path $artefacts 'VST3\UltraGate.vst3'
$exe       = Join-Path $artefacts 'Standalone\UltraGate.exe'
$smoke     = Join-Path $build "UltraGateSmokeTest_artefacts\$Config\UltraGateSmokeTest.exe"

foreach ($path in $vst3, $exe, $smoke)
{
    if (-not (Test-Path $path)) { throw "Missing $path (build with ULTRAGATE_BUILD_TESTS=ON, or run without -SkipBuild)." }
}

$binary = Join-Path $vst3 'Contents\x86_64-win\UltraGate.vst3'
foreach ($file in $binary, $exe)
{
    $found = (Get-Item $file).VersionInfo.FileVersion
    if ($found -notmatch "^$([regex]::Escape($version))(\.0)?$") { throw "$file is version $found, not ${version} (a stale build)." }
}

# ---- the staging folder ----------------------------------------------------------------------------------------
Step "Staging in $staging"
if (Test-Path $staging) { Remove-Item $staging -Recurse -Force }
foreach ($folder in 'vst3', 'standalone', 'presets', 'docs', 'redist') { New-Item -ItemType Directory -Force (Join-Path $staging $folder) | Out-Null }

Copy-Item $vst3 (Join-Path $staging 'vst3') -Recurse
Copy-Item $exe  (Join-Path $staging 'standalone')

foreach ($bank in 'UltraGate Essentials', 'UltraGate Explorations', 'UltraGate Motion')
{
    $source = Join-Path $root "generated\$bank"
    if (-not (Test-Path (Join-Path $source 'bank.json'))) { throw "The generated bank '$bank' is missing or has no bank.json." }
    Copy-Item $source (Join-Path $staging 'presets') -Recurse
}

& $smoke --embedded-banks (Join-Path $staging 'presets')
if ($LASTEXITCODE -ne 0) { throw 'The built-in banks could not be written.' }

foreach ($doc in 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'README.md') { Copy-Item (Join-Path $root $doc) (Join-Path $staging 'docs') }

# The licence page of the installer shows LICENSE as it is; it needs Windows line ends to look right.
$licence = Join-Path $staging 'docs\LICENSE'
[IO.File]::WriteAllText($licence, ((Get-Content $licence -Raw) -replace "`r?`n", "`r`n"), (New-Object Text.UTF8Encoding($false)))

$redist = & (Join-Path $PSScriptRoot 'Get-VcRedist.ps1')
Copy-Item $redist.File (Join-Path $staging 'redist')

# ---- the checks ------------------------------------------------------------------------------------------------
Step 'Checking the staged presets'
$checkLog = & $smoke --check-presets (Join-Path $staging 'presets')
if ($LASTEXITCODE -ne 0) { $checkLog; throw 'A staged preset does not load.' }

$banks = Get-ChildItem (Join-Path $staging 'presets') -Directory
foreach ($bank in $banks)
{
    $count = (Get-ChildItem $bank.FullName -Filter *.ugpreset).Count
    if ($count -eq 0 -or -not (Test-Path (Join-Path $bank.FullName 'bank.json'))) { throw "The staged bank '$($bank.Name)' is incomplete." }
    Write-Host ("   {0,-24} {1,4} presets" -f $bank.Name, $count)
}
if ($banks.Count -ne 4) { throw "Expected 4 banks, staged $($banks.Count)." }

# ---- the installer ---------------------------------------------------------------------------------------------
if (-not (Test-Path $script))
{
    Write-Host 'installer\UltraGate.iss does not exist yet: staged only.' -ForegroundColor Yellow
    return
}
if (-not $iscc) { throw 'Inno Setup was not found (winget install JRSoftware.InnoSetup).' }

Step 'Compiling the installer'
New-Item -ItemType Directory -Force $dist | Out-Null
& $iscc "/DAppVersion=$version" "/DStagingDir=$staging" "/DRepositoryUrl=$repositoryUrl" "/O$dist" "/FUltraGate-$version-Setup" /Qp $script
if ($LASTEXITCODE -ne 0) { throw 'Inno Setup failed.' }

$setup = Join-Path $dist "UltraGate-$version-Setup.exe"
Write-Host ''
Write-Host ("{0}  ({1:N1} MB)" -f $setup, ((Get-Item $setup).Length / 1MB))
Write-Host ("SHA-256 {0}" -f (Get-FileHash $setup -Algorithm SHA256).Hash)
