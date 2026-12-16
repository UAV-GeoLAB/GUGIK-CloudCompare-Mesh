<#
.SYNOPSIS
    The CloudCompare versions the plugins are built for, and how to build for each.
    Dot-sourced by the other scripts; does nothing when run on its own.

.DESCRIPTION
    A plugin DLL loads only into the CloudCompare it was built for: it links CloudCompare's own
    DLLs (QCC_DB_LIB, CCCoreLib, ...), whose classes differ between versions, and the Qt and C++
    runtime it was built with must match the ones shipped next to CloudCompare.exe. So every
    version gets its own source tree, Qt, MSVC toolset, vcpkg packages and build folder.

    To add a version: add an entry below, add the submodule
    (git submodule add <url> 3rdparty/CloudCompare-<version>, then check out its tag) and add a
    branch for it to the guards in plugins/<name>/CMakeLists.txt.
#>

# Version used when a script is run without -Cc: the current CloudCompare release.
$CcDefaultVersion = '2.14.0'

$CcTargets = @{
    # Official Windows build: "Compiled with MSVC 1916 and Qt 5.15.2"
    '2.13.2' = @{
        # Submodules of CloudCompare needed to configure and build its core libraries
        SubSubmodules    = @('libs/qCC_db/extern/CCCoreLib')
        QtVersion        = '5.15.2'
        QtAqtArch        = 'win64_msvc2019_64'   # aqtinstall name of the Qt package
        QtDirName        = 'msvc2019_64'         # folder that package lands in, under <QtRoot>\<QtVersion>
        QtMajor          = 5
        # MSVC toolset of the official build; it ships this C++ runtime next to CloudCompare.exe
        VcVarsVer        = '14.16'
        Toolset          = 'v141'
        ToolsetComponent = 'MSVC v141 - VS 2017 C++ x64/x86 build tools'
        Triplet          = 'x64-windows-static-md-v141'
        # Qt DLL next to CloudCompare.exe, and the versions of it the plugins load into
        QtRuntimeDll     = 'Qt5Core.dll'
        QtRuntimeVersion = '5.15.*'
    }
    # Official Windows build: "Compiled with MSVC 1944 and Qt 6.8.3"
    '2.14.0' = @{
        SubSubmodules    = @('libs/qCC_db/extern/CCCoreLib', 'libs/qPCP', 'libs/CCAppCommon/QDarkStyleSheet')
        QtVersion        = '6.8.3'
        QtAqtArch        = 'win64_msvc2022_64'
        QtDirName        = 'msvc2022_64'
        QtMajor          = 6
        VcVarsVer        = '14.44'
        Toolset          = 'v143'
        ToolsetComponent = 'MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.44)'
        Triplet          = 'x64-windows-static-md-v143'
        QtRuntimeDll     = 'Qt6Core.dll'
        QtRuntimeVersion = '6.8.*'
    }
}

# Returns the settings of one CloudCompare version ($null or '' = $CcDefaultVersion), with the
# paths that depend on it resolved:
#   Version, SourceDir, Submodule, BuildDir, VcpkgInstalledDir, QtRoot, QtDir, QtConfig
# plus every key of its $CcTargets entry.
function Get-CcTarget([string]$Version) {
    if ([string]::IsNullOrWhiteSpace($Version)) { $Version = $CcDefaultVersion }
    if (-not $CcTargets.ContainsKey($Version)) {
        $known = ($CcTargets.Keys | Sort-Object) -join ', '
        throw "Unknown CloudCompare version '$Version' (-Cc). Supported: $known."
    }

    $repoRoot = Split-Path -Parent $PSScriptRoot
    $qtRoot   = if ($env:GUGIK_QT_ROOT) { $env:GUGIK_QT_ROOT } else { 'C:\Qt' }

    $t = $CcTargets[$Version].Clone()
    $t.Version           = $Version
    $t.Submodule         = "3rdparty/CloudCompare-$Version"
    $t.SourceDir         = Join-Path $repoRoot "3rdparty\CloudCompare-$Version"
    $t.BuildDir          = Join-Path $repoRoot "build\cc$Version"
    # Per version, so switching versions doesn't make vcpkg remove the other triplet's packages
    $t.VcpkgInstalledDir = Join-Path $repoRoot "vcpkg_installed\cc$Version"
    $t.QtRoot            = $qtRoot
    $t.QtDir             = Join-Path $qtRoot "$($t.QtVersion)\$($t.QtDirName)"
    $t.QtConfig          = Join-Path $t.QtDir "lib\cmake\Qt$($t.QtMajor)\Qt$($t.QtMajor)Config.cmake"
    return $t
}
