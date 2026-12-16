<#
.SYNOPSIS
    Prepares the build prerequisites for one CloudCompare version. Safe to re-run: steps that
    are already done are skipped.

.DESCRIPTION
    The settings of each CloudCompare version (Qt, submodules, ...) are in CcTargets.ps1.

    1. Installs the official prebuilt Qt of that CloudCompare version with aqtinstall
       (2.13.2: Qt 5.15.2 msvc2019_64, 2.14.0: Qt 6.8.3 msvc2022_64): the same Qt build as the
       Qt*.dll files shipped with CloudCompare. aqtinstall downloads the packages from
       download.qt.io and checks their hashes; no Qt account is needed. It runs from a private
       Python venv in .tools\aqt-venv.
    2. Initialises the 3rdparty\CloudCompare-<version> submodule (if the repo was cloned
       without --recursive) and, inside it, only the submodules the core libraries need.
       CloudCompare's optional plugin submodules are left out.
    3. Links every plugin folder in plugins\ (a folder with a CMakeLists.txt) into
       3rdparty\CloudCompare-<version>\plugins\private\ as a directory junction (no admin
       needed). CloudCompare's CMake adds every folder in plugins\private\ automatically, and
       upstream .gitignore ignores that folder, so the submodule stays clean.

    Requires Python 3 (python.org installer or 'winget install Python.Python.3.12') and git.

.PARAMETER Cc
    CloudCompare version to prepare for (see CcTargets.ps1). Default: 2.14.0.

.PARAMETER QtRoot
    Folder Qt is installed into (e.g. Qt 6.8.3 ends up in <QtRoot>\6.8.3\msvc2022_64).
    Default: $env:GUGIK_QT_ROOT, or C:\Qt.

.EXAMPLE
    .\scripts\bootstrap.ps1
    .\scripts\bootstrap.ps1 -Cc 2.13.2
#>
param(
    [string]$Cc,
    [string]$QtRoot = $(if ($env:GUGIK_QT_ROOT) { $env:GUGIK_QT_ROOT } else { 'C:\Qt' })
)

$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'CcTargets.ps1')
$env:GUGIK_QT_ROOT = $QtRoot   # this process only: Get-CcTarget takes the Qt folder from it
$CcTarget = Get-CcTarget $Cc

$RepoRoot  = Split-Path -Parent $PSScriptRoot
$AqtVenv   = Join-Path $RepoRoot '.tools\aqt-venv'
$QtVersion = $CcTarget.QtVersion
$QtArch    = $CcTarget.QtAqtArch   # aqtinstall name of the package
$QtDir     = $CcTarget.QtDir       # where that package lands

$CcSubmodule   = $CcTarget.Submodule
$CcSourceDir   = $CcTarget.SourceDir
$PluginsDir    = Join-Path $RepoRoot 'plugins'
# Submodules of CloudCompare needed to configure and build its core libraries
$CcRequiredSubmodules = $CcTarget.SubSubmodules

Write-Host "Preparing the build for CloudCompare $($CcTarget.Version)"

# Returns the command (as an array: exe + leading args) of a working Python 3, or $null.
# 'python' on a machine without Python is the Microsoft Store stub, which exits with 9009,
# so every candidate is actually run, not just looked up.
function Find-Python {
    $candidates = @( @('py', '-3'), @('python'), @('python3') )
    foreach ($c in $candidates) {
        if (-not (Get-Command $c[0] -ErrorAction SilentlyContinue)) { continue }
        $exe  = $c[0]
        $rest = @($c | Select-Object -Skip 1)
        try {
            & $exe @rest -c "import sys; sys.exit(0 if sys.version_info >= (3, 8) else 1)" *> $null
            if ($LASTEXITCODE -eq 0) { return $c }
        } catch { }
    }
    return $null
}

function Invoke-Checked([string]$Exe, [string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "'$Exe $($Arguments -join ' ')' failed with exit code $LASTEXITCODE" }
}

# --- 1. Qt ---------------------------------------------------------------------------------
$qtConfig = $CcTarget.QtConfig
if (Test-Path $qtConfig) {
    Write-Host "Qt $QtVersion already installed: $QtDir"
}
else {
    $venvPython = Join-Path $AqtVenv 'Scripts\python.exe'
    if (-not (Test-Path $venvPython)) {
        $python = Find-Python
        if (-not $python) {
            throw "Python 3.8+ not found (needed for aqtinstall). Install it, e.g. 'winget install Python.Python.3.12', open a new shell and re-run."
        }
        Write-Host "Creating venv for aqtinstall: $AqtVenv"
        $pyExe  = $python[0]
        $pyArgs = @($python | Select-Object -Skip 1) + @('-m', 'venv', $AqtVenv)
        Invoke-Checked $pyExe $pyArgs
    }

    Write-Host 'Installing/updating aqtinstall ...'
    Invoke-Checked $venvPython @('-m', 'pip', 'install', '--disable-pip-version-check', '--upgrade', 'aqtinstall')

    Write-Host "Installing Qt $QtVersion ($QtArch) into $QtRoot ..."
    Invoke-Checked $venvPython @('-m', 'aqt', 'install-qt', 'windows', 'desktop', $QtVersion, $QtArch, '--outputdir', $QtRoot)

    if (-not (Test-Path $qtConfig)) {
        throw "aqtinstall finished but $qtConfig is missing."
    }
}

# --- 2. CloudCompare sources -------------------------------------------------------------
if (-not (Get-Command git -ErrorAction SilentlyContinue)) { throw 'git not found in PATH.' }

# Checks out the commit recorded in this repo (tag v<version>). Does nothing if already there.
Write-Host "Initialising submodule $CcSubmodule ..."
Invoke-Checked 'git' @('-C', $RepoRoot, 'submodule', 'update', '--init', '--', $CcSubmodule)

Write-Host "Initialising CloudCompare submodules: $($CcRequiredSubmodules -join ', ') ..."
Invoke-Checked 'git' (@('-C', $CcSourceDir, 'submodule', 'update', '--init', '--recursive', '--') + $CcRequiredSubmodules)

# --- 3. Link our plugins into plugins\private --------------------------------------------
$privateDir = Join-Path $CcSourceDir 'plugins\private'
if (-not (Test-Path $privateDir)) {
    New-Item -ItemType Directory -Path $privateDir | Out-Null
}

$pluginFolders = @()
if (Test-Path $PluginsDir) {
    $pluginFolders = @(Get-ChildItem $PluginsDir -Directory |
        Where-Object { Test-Path (Join-Path $_.FullName 'CMakeLists.txt') })
}
if ($pluginFolders.Count -eq 0) {
    Write-Warning "No plugin folders (with CMakeLists.txt) found in $PluginsDir - nothing to link."
}

foreach ($plugin in $pluginFolders) {
    $link = Join-Path $privateDir $plugin.Name
    $item = Get-Item $link -Force -ErrorAction SilentlyContinue

    if ($item) {
        if ($item.LinkType -ne 'Junction') {
            throw "$link exists and is not a junction. Move it away and re-run."
        }
        if (($item.Target | Select-Object -First 1) -eq $plugin.FullName) {
            Write-Host "Junction OK: plugins\private\$($plugin.Name) -> $($plugin.FullName)"
            continue
        }
        # Wrong target: remove only the junction itself (non-recursive), never the target's files.
        [System.IO.Directory]::Delete($link, $false)
    }

    New-Item -ItemType Junction -Path $link -Target $plugin.FullName | Out-Null
    Write-Host "Junction created: plugins\private\$($plugin.Name) -> $($plugin.FullName)"
}

Write-Host ''
Write-Host "Ready for CloudCompare $($CcTarget.Version): Qt in $QtDir, sources in $CcSourceDir"
Write-Host "Next: .\scripts\build.ps1 -Cc $($CcTarget.Version)"
