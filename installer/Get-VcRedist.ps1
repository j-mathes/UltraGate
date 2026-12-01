# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Jared Mathes
<#
.SYNOPSIS
    Gets Microsoft's Visual C++ 2015-2022 Redistributable (x64) for the installer.

.DESCRIPTION
    UltraGate links the Visual C++ runtime dynamically, so the installer carries Microsoft's redistributable and installs it
    only when the PC does not have it. This runs when the installer is BUILT; the installer itself makes no network requests.

    The file goes to installer\redist\vc_redist.x64.exe (not in git). It is kept unless -Force is given, and it is only
    accepted when Windows says its Authenticode signature is valid and made by Microsoft Corporation.
#>
param([switch] $Force)

$ErrorActionPreference = 'Stop'
$url  = 'https://aka.ms/vs/17/release/vc_redist.x64.exe'
$dir  = Join-Path $PSScriptRoot 'redist'
$file = Join-Path $dir 'vc_redist.x64.exe'

function Test-MicrosoftSigned ($path)
{
    $signature = Get-AuthenticodeSignature -FilePath $path
    return $signature.Status -eq 'Valid' -and $signature.SignerCertificate.Subject -match 'O=Microsoft Corporation'
}

New-Item -ItemType Directory -Force $dir | Out-Null

if ($Force -or -not (Test-Path $file))
{
    $download = "$file.download"
    Invoke-WebRequest -Uri $url -OutFile $download -UseBasicParsing

    if (-not (Test-MicrosoftSigned $download))
    {
        Remove-Item $download -Force
        throw "The downloaded file is not signed by Microsoft Corporation; it was deleted."
    }

    Move-Item -Force $download $file
}
elseif (-not (Test-MicrosoftSigned $file))
{
    throw "$file is not validly signed by Microsoft Corporation. Run again with -Force."
}

$info = Get-Item $file
[pscustomobject]@{
    File    = $info.FullName
    Version = $info.VersionInfo.ProductVersion
    SizeMB  = [math]::Round($info.Length / 1MB, 1)
    SHA256  = (Get-FileHash $file -Algorithm SHA256).Hash
    Signer  = (Get-AuthenticodeSignature $file).SignerCertificate.Subject
}
