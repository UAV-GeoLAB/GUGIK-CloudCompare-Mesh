<#
.SYNOPSIS
    Copies the built plugin DLLs (and PDBs) into the installed CloudCompare's plugins folder.

.DESCRIPTION
    Writing to C:\Program Files needs administrator rights. From a normal shell the script
    restarts itself elevated (UAC prompt) and shows the elevated run's output here when it ends.
    CloudCompare must be closed, or the DLL is locked.

    Before copying it checks that the installation uses the Qt of the CloudCompare version the
    DLLs were built for (2.13.2: Qt 5.15, 2.14.0: Qt 6.8): a plugin built for one version does
    not load into the other.

.PARAMETER Cc
    CloudCompare version whose build (build\cc<version>\) to install (see CcTargets.ps1).
    Default: 2.14.0.

.PARAMETER Remove
    Remove our plugin DLLs (and PDBs) from the CloudCompare installation instead.

.PARAMETER CcInstallDir
    CloudCompare installation folder. Default: $env:GUGIK_CC_DIR, or C:\Program Files\CloudCompare.

.PARAMETER LogFile
    Internal: where the elevated instance writes its output.

.EXAMPLE
    .\scripts\install.ps1
    .\scripts\install.ps1 -Cc 2.13.2 -CcInstallDir 'C:\Program Files\CloudCompare 2.13.2'
    .\scripts\install.ps1 -Remove
#>
param(
    [string]$Cc,
    [switch]$Remove,
    [string]$CcInstallDir = $(if ($env:GUGIK_CC_DIR) { $env:GUGIK_CC_DIR } else { 'C:\Program Files\CloudCompare' }),
    [string]$LogFile
)

$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'CcTargets.ps1')
$CcTarget = Get-CcTarget $Cc

$RepoRoot   = Split-Path -Parent $PSScriptRoot
$BuildDir   = $CcTarget.BuildDir
$PluginsDir = Join-Path $RepoRoot 'plugins'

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

function Install-Plugins {
    if (Get-Process -Name 'CloudCompare' -ErrorAction SilentlyContinue) {
        throw 'CloudCompare is running. Close it first.'
    }

    $destDir = Join-Path $CcInstallDir 'plugins'
    if (-not (Test-Path $destDir)) { throw "Not found: $destDir" }

    # Removing needs no check: it only deletes our own files
    if (-not $Remove) {
        $built  = "CloudCompare $($CcTarget.Version) (Qt $($CcTarget.QtVersion))"
        $qtCore = Join-Path $CcInstallDir $CcTarget.QtRuntimeDll
        if (-not (Test-Path $qtCore)) {
            throw ("$qtCore not found: $CcInstallDir is not a Qt $($CcTarget.QtMajor) CloudCompare, but the " +
                   "plugins were built for $built. Pass -Cc with the installed CloudCompare version.")
        }
        $qtVersion = (Get-Item $qtCore).VersionInfo.FileVersion
        if ($qtVersion -notlike $CcTarget.QtRuntimeVersion) {
            throw "CloudCompare in $CcInstallDir uses Qt $qtVersion, but the plugins were built for $built."
        }
    }

    $targets = @(Get-PluginTargets)
    if ($targets.Count -eq 0) { throw "No plugin folders (with CMakeLists.txt) found in $PluginsDir." }

    foreach ($name in $targets) {
        if ($Remove) {
            foreach ($ext in @('dll', 'pdb')) {
                $f = Join-Path $destDir "$name.$ext"
                if (Test-Path $f) { Remove-Item -Force $f; Write-Host "Removed $f" }
            }
            continue
        }

        $dll = Get-ChildItem (Join-Path $BuildDir 'plugins') -Recurse -Filter "$name.dll" -ErrorAction SilentlyContinue |
            Select-Object -First 1
        if (-not $dll) { throw "$name.dll not found under $BuildDir\plugins. Run scripts\build.ps1 -Cc $($CcTarget.Version) first." }

        Copy-Item -Force $dll.FullName $destDir
        Write-Host "Copied $($dll.FullName) -> $destDir"

        $pdb = Join-Path $dll.DirectoryName "$name.pdb"
        if (Test-Path $pdb) {
            Copy-Item -Force $pdb $destDir
            Write-Host "Copied $pdb -> $destDir"
        }
    }
}

$principal = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
$isAdmin = $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)

# --- Already elevated, started by hand: just run ---------------------------------------------
if ($isAdmin -and -not $LogFile) {
    Install-Plugins
    exit 0
}

# --- Elevated copy started below: run, capturing everything (incl. Write-Host) into the log --
if ($isAdmin) {
    $exitCode = 0
    try {
        Install-Plugins *>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $LogFile
    }
    catch {
        "ERROR: $_" | Tee-Object -FilePath $LogFile -Append
        $exitCode = 1
    }
    exit $exitCode
}

# --- Not elevated: start an elevated copy of this script, wait, show its output here ----------
# (an elevated process can't write to this terminal directly)
$log = Join-Path $env:TEMP "gugik-install-$PID.log"
$argList = @(
    '-NoProfile', '-ExecutionPolicy', 'Bypass',
    '-File', "`"$PSCommandPath`"",
    '-Cc', $CcTarget.Version,
    '-CcInstallDir', "`"$($CcInstallDir.TrimEnd('\'))`"",
    '-LogFile', "`"$log`""
)
if ($Remove) { $argList += '-Remove' }

Write-Host 'Requesting administrator rights (UAC prompt) ...'
try {
    $process = Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList $argList `
        -WindowStyle Hidden -Wait -PassThru -ErrorAction Stop
}
catch {
    Write-Host 'Elevation was cancelled.' -ForegroundColor Red
    exit 1
}

if (Test-Path $log) {
    Get-Content $log | ForEach-Object { Write-Host $_ }
    Remove-Item $log -Force -ErrorAction SilentlyContinue
}
if ($process.ExitCode -ne 0) {
    Write-Host "Install failed (exit code $($process.ExitCode))." -ForegroundColor Red
    exit $process.ExitCode
}
Write-Host 'Done.' -ForegroundColor Green
