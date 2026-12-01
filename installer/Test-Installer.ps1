# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Jared Mathes
<#
.SYNOPSIS
    Tests the installer with silent installs into a throw-away folder.

.DESCRIPTION
    Runs the Setup program silently (/CURRENTUSER, so no administrator rights) with /DIR, /STANDALONEDIR and /PRESETS pointing into %TEMP%, so it never touches a
    real VST3 folder or your presets. Checks, against build\installer-staging:
      - a plug-in only install, and its uninstall
      - a full install: the plug-in, the Standalone in its own folder, the licence files, the four banks, the uninstaller (not in the VST3 folder) and the Visual C++ runtime check
      - an upgrade with "keep" (an edited preset stays, a deleted one comes back, a preset of your own stays), "replace" (the shipped presets come back, your own stays)
        and "skip" (nothing is installed)
      - the uninstall: the plug-in, the Standalone and the shortcut go; the presets stay
    The licence files, the uninstaller and the Start menu shortcut cannot be redirected, so they go to their real places (under
    %LOCALAPPDATA%\Programs\UltraGate) and are removed again by the uninstall. It stops at once if UltraGate is already installed for this user.
    Run build-installer.ps1 first. Pass -Setup to test another file. Prints PASS or FAIL for every check; the exit code is the number of failures.
#>
param([string] $Setup)

$ErrorActionPreference = 'Stop'
$repo    = Split-Path $PSScriptRoot -Parent
$staging = Join-Path $repo 'build\installer-staging'
if (-not $Setup) { $Setup = Get-ChildItem (Join-Path $repo 'dist') -Filter 'UltraGate-*-Setup.exe' | Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName }
if (-not $Setup -or -not (Test-Path $Setup)) { throw 'No installer found: run installer\build-installer.ps1 (or pass -Setup).' }
if (-not (Test-Path $staging)) { throw 'No staging folder: run installer\build-installer.ps1 first.' }

$programs   = Join-Path $env:LOCALAPPDATA 'Programs\UltraGate'
$uninstKey  = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{C745631F-D957-4929-A1EF-1974644D9C32}_is1'
$shortcut   = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\UltraGate.lnk'
if ((Test-Path $uninstKey) -or @(Get-ChildItem $programs -Recurse -File -ErrorAction SilentlyContinue).Count -gt 0) { throw "UltraGate is already installed for this user ($programs); uninstall it first." }

$work    = Join-Path $env:TEMP ('ug_installer_test_' + [guid]::NewGuid().ToString('N').Substring(0, 8))
$vstDir  = Join-Path $work 'VST3'
$standaloneDir = Join-Path $work 'Standalone'
$presets = Join-Path $work 'Presets'
$logs    = Join-Path $work 'logs'
New-Item -ItemType Directory -Force $vstDir, $presets, $logs | Out-Null

$failures = 0
$logNumber = 0
function Check ($ok, $text)
{
    if ($ok) { Write-Host "  PASS  $text" -ForegroundColor Green }
    else     { Write-Host "  FAIL  $text" -ForegroundColor Red; $script:failures++ }
}

function Install ([string[]] $more)
{
    $script:logNumber++
    $script:lastLog = Join-Path $logs "setup$($script:logNumber).log"
    $arguments = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/CURRENTUSER', "/DIR=`"$vstDir`"", "/STANDALONEDIR=`"$standaloneDir`"", "/PRESETS=`"$presets`"", "/LOG=`"$($script:lastLog)`"") + @($more | Where-Object { $_ })
    $process = Start-Process -FilePath $Setup -ArgumentList $arguments -Wait -PassThru
    return $process.ExitCode
}

function Uninstall
{
    $uninstaller = Join-Path $programs 'unins000.exe'
    if (-not (Test-Path $uninstaller)) { return -1 }
    return (Start-Process -FilePath $uninstaller -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait -PassThru).ExitCode
}

function Count-Presets ($folder) { if (Test-Path $folder) { @(Get-ChildItem $folder -Filter *.ugpreset).Count } else { -1 } }

# Every file of a staged folder is in the installed one with the same content.
function Same-Tree ($source, $installed)
{
    if (-not (Test-Path $installed)) { return $false }
    foreach ($file in Get-ChildItem $source -Recurse -File)
    {
        $relative = $file.FullName.Substring($source.Length).TrimStart('\')
        $other = Join-Path $installed $relative
        if (-not (Test-Path $other) -or (Get-FileHash $file.FullName).Hash -ne (Get-FileHash $other).Hash) { return $false }
    }
    return $true
}

function Hash ($path) { if (Test-Path $path) { (Get-FileHash $path).Hash } else { '' } }

$banks = 'Starter', 'UltraGate Essentials', 'UltraGate Explorations', 'UltraGate Motion'
$expected = @{ 'Starter' = 1; 'UltraGate Essentials' = 127; 'UltraGate Explorations' = 127; 'UltraGate Motion' = 127 }

try
{
    Write-Host "Testing $Setup" -ForegroundColor Cyan
    Write-Host "Working in $work"

    # ---- the plug-in only ---------------------------------------------------------------------------------------
    Write-Host '== the plug-in only'
    $code = Install '/COMPONENTS=vst3', '/NOREDIST=1'
    Check ($code -eq 0) "Setup exits with 0 (was $code)"
    Check (Same-Tree (Join-Path $staging 'vst3\UltraGate.vst3') (Join-Path $vstDir 'UltraGate.vst3')) 'UltraGate.vst3 is in the chosen folder and identical to the build'
    Check (-not (Test-Path (Join-Path $standaloneDir 'UltraGate.exe'))) 'the Standalone is not installed'
    Check (@(Get-ChildItem $presets -Directory -ErrorAction SilentlyContinue).Count -eq 0) 'no presets are installed'
    Check (Test-Path (Join-Path $programs 'unins000.exe')) 'the uninstaller exists'
    Check (-not (Test-Path (Join-Path $vstDir 'unins000.exe'))) 'the uninstaller is not in the VST3 folder'
    Check ((Test-Path $uninstKey)) 'Setup registered itself for Apps & features (current user)'
    $repositoryUrl = [regex]::Match((Get-Content (Join-Path $repo 'Source\ProjectInfo.h') -Raw), 'kRepositoryUrl\s*=\s*"([^"]+)"').Groups[1].Value
    $registered = Get-ItemProperty $uninstKey
    Check ($registered.URLInfoAbout -eq $repositoryUrl -and $registered.HelpLink -eq "$repositoryUrl/issues" -and $registered.URLUpdateInfo -eq "$repositoryUrl/releases") 'Apps & features links to the project, its issues and its releases'
    $code = Uninstall
    Check ($code -eq 0) "the uninstaller exits with 0 (was $code)"
    Check (-not (Test-Path (Join-Path $vstDir 'UltraGate.vst3'))) 'the uninstall removed UltraGate.vst3'
    Check (-not (Test-Path $programs)) 'the uninstall removed the program folder'
    Check (-not (Test-Path $uninstKey)) 'the uninstall removed the registration'

    # ---- everything ---------------------------------------------------------------------------------------------
    Write-Host '== a full install (the runtime check is not skipped)'
    $code = Install
    Check ($code -eq 0) "Setup exits with 0 (was $code)"
    Check (Same-Tree (Join-Path $staging 'vst3\UltraGate.vst3') (Join-Path $vstDir 'UltraGate.vst3')) 'UltraGate.vst3 is identical to the build'
    Check ((Hash (Join-Path $standaloneDir 'UltraGate.exe')) -eq (Hash (Join-Path $staging 'standalone\UltraGate.exe'))) 'the Standalone is in the folder chosen for it and identical to the build'
    Check (-not (Test-Path (Join-Path $programs 'UltraGate.exe'))) 'the Standalone is not in the default folder'
    Check (Test-Path $shortcut) 'the Start menu shortcut exists'
    $shortcutTarget = (New-Object -ComObject WScript.Shell).CreateShortcut($shortcut).TargetPath
    Check ((Hash $shortcutTarget) -eq (Hash (Join-Path $standaloneDir 'UltraGate.exe')) -and (Hash $shortcutTarget) -ne '') 'the shortcut points to the chosen folder'
    foreach ($doc in 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'README.md') { Check (Test-Path (Join-Path $programs "docs\$doc")) "docs\$doc is installed" }
    foreach ($bank in $banks)
    {
        Check ((Count-Presets (Join-Path $presets $bank)) -eq $expected[$bank] -and (Test-Path (Join-Path $presets "$bank\bank.json"))) "bank '$bank' has $($expected[$bank]) preset(s) and a bank.json"
        Check (Same-Tree (Join-Path $staging "presets\$bank") (Join-Path $presets $bank)) "bank '$bank' is identical to the staged one"
    }
    Check ((Get-Content $script:lastLog -Raw) -match 'Visual C\+\+ runtime: not needed') 'Setup found the Visual C++ runtime and did not install it again'

    # ---- an upgrade: keep -----------------------------------------------------------------------------------------
    Write-Host '== again, with "keep"'
    $essentials = Join-Path $presets 'UltraGate Essentials'
    $edited     = Join-Path $essentials 'Airy Vocal Chop.ugpreset'
    $deleted    = Join-Path $essentials 'Amber Trail.ugpreset'
    $mine       = Join-Path $essentials 'My Own.ugpreset'
    $shippedEdited = Hash (Join-Path $staging 'presets\UltraGate Essentials\Airy Vocal Chop.ugpreset')
    $shippedDeleted = Hash (Join-Path $staging 'presets\UltraGate Essentials\Amber Trail.ugpreset')
    $shippedBank = Hash (Join-Path $staging 'presets\UltraGate Essentials\bank.json')

    [IO.File]::WriteAllText($edited, ((Get-Content $edited -Raw) -replace '"author": "UltraGate"', '"author": "Me"'))
    Remove-Item $deleted
    Copy-Item (Join-Path $staging 'presets\UltraGate Essentials\Classic Chatter.ugpreset') $mine
    $editedHash = Hash $edited
    Check ($editedHash -ne $shippedEdited) '(set up) a shipped preset is edited, one deleted, one added'

    $code = Install '/COMPONENTS=vst3,presets\essentials', '/NOREDIST=1', '/POLICY=keep'
    Check ($code -eq 0) "Setup exits with 0 (was $code)"
    Check ((Hash $edited) -eq $editedHash) 'the edited preset was not overwritten'
    Check ((Hash $deleted) -eq $shippedDeleted) 'the deleted preset came back'
    Check (Test-Path $mine) 'the preset of my own is still there'

    # ---- an upgrade: replace --------------------------------------------------------------------------------------
    Write-Host '== again, with "replace"'
    [IO.File]::WriteAllText((Join-Path $essentials 'bank.json'), '{ "format": "ultragate-bank-info", "version": 1, "order": [] }')
    $code = Install '/COMPONENTS=vst3,presets\essentials', '/NOREDIST=1', '/POLICY=replace'
    Check ($code -eq 0) "Setup exits with 0 (was $code)"
    Check ((Hash $edited) -eq $shippedEdited) 'the edited preset is the shipped one again'
    Check ((Hash (Join-Path $essentials 'bank.json')) -eq $shippedBank) 'bank.json is the shipped one again'
    Check (Test-Path $mine) 'the preset of my own is still there'
    Check ((Count-Presets $essentials) -eq 128) 'the bank has the 127 shipped presets and the one of my own'

    # ---- an upgrade: skip -----------------------------------------------------------------------------------------
    Write-Host '== again, with "skip"'
    Remove-Item (Join-Path $presets 'UltraGate Motion') -Recurse -Force
    [IO.File]::WriteAllText($edited, ((Get-Content $edited -Raw) -replace '"author": "UltraGate"', '"author": "Me"'))
    $editedHash = Hash $edited
    $code = Install '/COMPONENTS=vst3,presets\motion,presets\essentials', '/NOREDIST=1', '/POLICY=skip'
    Check ($code -eq 0) "Setup exits with 0 (was $code)"
    Check (-not (Test-Path (Join-Path $presets 'UltraGate Motion'))) 'the bank that was removed was not installed'
    Check ((Hash $edited) -eq $editedHash) 'the edited preset was not touched'

    # ---- the uninstall --------------------------------------------------------------------------------------------
    Write-Host '== the uninstall'
    $code = Uninstall
    Check ($code -eq 0) "the uninstaller exits with 0 (was $code)"
    Check (-not (Test-Path (Join-Path $vstDir 'UltraGate.vst3'))) 'UltraGate.vst3 is gone'
    Check (-not (Test-Path $programs)) 'the documents and the uninstaller are gone'
    Check (-not (Test-Path (Join-Path $standaloneDir 'UltraGate.exe'))) 'the Standalone is gone'
    Check (-not (Test-Path $shortcut)) 'the Start menu shortcut is gone'
    Check (-not (Test-Path $uninstKey)) 'the registration is gone'
    Check ((Count-Presets $essentials) -eq 128 -and (Test-Path $mine)) 'the presets are still there, the one of my own as well'
    Check ((Count-Presets (Join-Path $presets 'UltraGate Explorations')) -eq 127) 'the other banks are still there'
}
finally
{
    # Whatever happened, leave nothing of the test installed.
    if (Test-Path (Join-Path $programs 'unins000.exe')) { Uninstall | Out-Null }
    if ($failures -gt 0) { Write-Host "Logs and files are kept in $work" -ForegroundColor Yellow }
    else { Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue }
}

Write-Host ''
if ($failures -eq 0) { Write-Host 'All installer checks passed.' -ForegroundColor Green } else { Write-Host "$failures installer check(s) FAILED." -ForegroundColor Red }
exit $failures
