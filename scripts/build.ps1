<#
.SYNOPSIS
    Builds our plugin DLLs for the installed (official) CloudCompare 2.13.2.

.DESCRIPTION
    1. Runs configure.ps1 (MSVC environment + CMake configure into build\ + compile_commands.json).
       The MSVC environment it imports stays set in this process for the build step.
    2. Refuses to continue unless the toolset is v141 (14.16): CloudCompare 2.13.2 ships the
       14.16 C++ runtime, and a DLL built with a newer toolset may fail to load or crash.
    3. Builds only the plugin targets (and the CloudCompare libraries they link against),
       not CloudCompare.exe - the installed CloudCompare provides those DLLs at runtime.

    Build type is RelWithDebInfo (set in configure.ps1): release runtime (/MD, QT_NO_DEBUG)
    as the official build, plus a PDB for debugging.

    Run bootstrap.ps1 once before the first build. Install the result with install.ps1.

.PARAMETER Clean
    Delete build\ first (passed to configure.ps1).

.EXAMPLE
    .\scripts\build.ps1
    .\scripts\build.ps1 -Clean
#>
param(
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

$RepoRoot   = Split-Path -Parent $PSScriptRoot
$BuildDir   = Join-Path $RepoRoot 'build'
$PluginsDir = Join-Path $RepoRoot 'plugins'
$VcVarsVer  = '14.16'   # v141 (VS 2017), the toolset of the official CloudCompare 2.13.2

# CMake target (= DLL name) of every plugin folder: the project( ... ) name in its CMakeLists.txt.
function Get-PluginTargets {
    $targets = @()
    $folders = @(Get-ChildItem $PluginsDir -Directory |
        Where-Object { Test-Path (Join-Path $_.FullName 'CMakeLists.txt') })
    foreach ($folder in $folders) {
        $text = Get-Content (Join-Path $folder.FullName 'CMakeLists.txt') -Raw
        $m = [regex]::Match($text, '(?im)^\s*project\s*\(\s*(\w+)')
        if (-not $m.Success) { throw "No project( ... ) found in $($folder.FullName)\CMakeLists.txt." }
        $targets += $m.Groups[1].Value
    }
    return $targets
}

$targets = @(Get-PluginTargets)
if ($targets.Count -eq 0) { throw "No plugin folders (with CMakeLists.txt) found in $PluginsDir." }

# --- 1. Configure --------------------------------------------------------------------------
& (Join-Path $PSScriptRoot 'configure.ps1') -VcVarsVer $VcVarsVer -Clean:$Clean

# --- 2. Toolset guard ----------------------------------------------------------------------
# configure.ps1 only warns (a newer toolset is fine for code completion); a build meant for the
# installed CloudCompare must use v141. It is skipped by configure.ps1 when cl.exe was already
# in PATH, so check what is actually in use.
if ($env:VCToolsVersion -notlike "$VcVarsVer*") {
    throw ("MSVC toolset in this shell is $env:VCToolsVersion, but the installed CloudCompare needs " +
           "$VcVarsVer (v141). Run this script from a shell without a VS developer environment, so " +
           "configure.ps1 can set up $VcVarsVer itself.")
}

# --- 3. Build plugin targets ---------------------------------------------------------------
Write-Host "Building: $($targets -join ', ') ..."
& cmake --build $BuildDir --target $targets
if ($LASTEXITCODE -ne 0) { throw "Build failed (exit code $LASTEXITCODE)." }

Write-Host ''
foreach ($t in $targets) {
    $dll = Get-ChildItem (Join-Path $BuildDir 'plugins') -Recurse -Filter "$t.dll" | Select-Object -First 1
    if (-not $dll) { throw "$t.dll was not found under $BuildDir\plugins after the build." }
    Write-Host "Built: $($dll.FullName)"
}
Write-Host 'Next (CloudCompare closed): .\scripts\install.ps1'
