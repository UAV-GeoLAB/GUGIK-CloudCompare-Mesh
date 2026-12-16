<#
.SYNOPSIS
    Configures the CloudCompare tree of one CloudCompare version (with our plugins linked in)
    into build\cc<version>\ and writes compile_commands.json in the repo root for clangd.

.DESCRIPTION
    The settings of each CloudCompare version (Qt, toolset, triplet, ...) are in CcTargets.ps1.

    1. Sets up the MSVC x64 environment (vcvarsall -vcvars_ver=<VcVarsVer>), unless cl.exe is
       already in PATH.
    2. Runs CMake on 3rdparty\CloudCompare-<version> (the CMake root) with Ninja into
       build\cc<version>\, enabling the option() of every plugin folder in plugins\. Eigen and
       minizip come from vcpkg (vcpkg.json in the repo root), Qt from the prebuilt Qt installed
       by bootstrap.ps1.
    3. Copies compile_commands.json to the repo root, rewriting the junction paths
       (3rdparty\CloudCompare-<version>\plugins\private\<name>) to the real ones
       (plugins\<name>), so clangd finds the compile flags of the files you actually edit.
       There is only one root copy: it follows the version configured last.

    Run bootstrap.ps1 -Cc <version> first. Re-run this script after adding/removing source files
    or plugins (a rebuild re-runs CMake by itself, but only this script refreshes the root copy).

.PARAMETER Cc
    CloudCompare version to configure for (see CcTargets.ps1). Default: 2.14.0.

.PARAMETER VcVarsVer
    MSVC toolset passed to vcvarsall.bat -vcvars_ver. Default: the toolset the official build
    of that CloudCompare version was made with (2.13.2: 14.16 = v141, 2.14.0: 14.44 = v143).
    Ignored when cl.exe is already in PATH.

.PARAMETER Clean
    Delete build\cc<version>\ first.

.EXAMPLE
    .\scripts\configure.ps1
    .\scripts\configure.ps1 -Cc 2.13.2
    .\scripts\configure.ps1 -Cc 2.13.2 -VcVarsVer 14.44   # IDE/code completion only, see warning
#>
param(
    [string]$Cc,
    [string]$VcVarsVer,
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'CcTargets.ps1')
$CcTarget = Get-CcTarget $Cc
if (-not $VcVarsVer) { $VcVarsVer = $CcTarget.VcVarsVer }

$RepoRoot    = Split-Path -Parent $PSScriptRoot
$CcSourceDir = $CcTarget.SourceDir
$BuildDir    = $CcTarget.BuildDir
$PluginsDir  = Join-Path $RepoRoot 'plugins'
$QtDir       = $CcTarget.QtDir
# Standalone full clone of vcpkg (can do version overrides). Not VCPKG_ROOT: the VS developer
# environment points that at its bundled copy.
$VcpkgRoot   = if ($env:GUGIK_VCPKG_ROOT) { $env:GUGIK_VCPKG_ROOT } else { 'C:\vcpkg' }
$BuildType   = 'RelWithDebInfo'   # release runtime (/MD) as CloudCompare, plus PDBs

function ConvertTo-CMakePath([string]$Path) { $Path -replace '\\', '/' }

# Imports the environment of 'vcvarsall.bat x64 -vcvars_ver=<Version>' into this process.
# Looks through all Visual Studio instances for one that has that toolset.
function Import-MsvcEnvironment([string]$Version) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'vswhere.exe not found. Is Visual Studio (Build Tools) installed?' }

    $instances = @(& $vswhere -all -products * -property installationPath)
    $vs = $instances | Where-Object {
        Get-ChildItem (Join-Path $_ 'VC\Tools\MSVC') -Directory -Filter "$Version*" -ErrorAction SilentlyContinue
    } | Select-Object -First 1
    if (-not $vs) {
        throw ("MSVC toolset $Version not found in any Visual Studio instance. Install " +
               "'$($CcTarget.ToolsetComponent)' (Visual Studio Installer > Individual components), " +
               "or for an IDE-only configure pass another installed toolset with -VcVarsVer " +
               "(binaries built that way are not safe to load into CloudCompare $($CcTarget.Version)).")
    }

    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvarsall.bat'
    # A temporary .cmd avoids Windows PowerShell's quoting problems with cmd /c "...".
    $tmp = Join-Path ([IO.Path]::GetTempPath()) "gugik-vcvars-$PID.cmd"
    Set-Content -Path $tmp -Encoding ASCII -Value "@call `"$vcvars`" x64 -vcvars_ver=$Version >nul || exit /b 1`r`n@set"
    try { $lines = & cmd.exe /c $tmp } finally { Remove-Item $tmp -ErrorAction SilentlyContinue }
    if ($LASTEXITCODE -ne 0) { throw "vcvarsall.bat x64 -vcvars_ver=$Version failed." }

    foreach ($line in $lines) {
        if ($line -match '^([^=]+)=(.*)$') {
            [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
        }
    }
    Write-Host "MSVC environment: $vs, toolset $env:VCToolsVersion"
}

# --- Prerequisites -------------------------------------------------------------------------
Write-Host "Configuring for CloudCompare $($CcTarget.Version) into $BuildDir"
foreach ($sub in $CcTarget.SubSubmodules) {
    if (-not (Get-ChildItem (Join-Path $CcSourceDir $sub) -ErrorAction SilentlyContinue | Select-Object -First 1)) {
        throw "CloudCompare $($CcTarget.Version) sources or their submodule $sub missing. Run scripts\bootstrap.ps1 -Cc $($CcTarget.Version) first."
    }
}
if (-not (Test-Path $CcTarget.QtConfig)) {
    throw "Qt $($CcTarget.QtVersion) not found in $QtDir. Run scripts\bootstrap.ps1 -Cc $($CcTarget.Version) first."
}
$vcpkgToolchain = Join-Path $VcpkgRoot 'scripts\buildsystems\vcpkg.cmake'
if (-not (Test-Path $vcpkgToolchain)) {
    throw "vcpkg not found in $VcpkgRoot (set GUGIK_VCPKG_ROOT to a full vcpkg clone)."
}

# Plugins: folders in plugins\ with a CMakeLists.txt; each must be linked into plugins\private.
$privateDir = Join-Path $CcSourceDir 'plugins\private'
$pluginFolders = @()
if (Test-Path $PluginsDir) {
    $pluginFolders = @(Get-ChildItem $PluginsDir -Directory |
        Where-Object { Test-Path (Join-Path $_.FullName 'CMakeLists.txt') })
}
$pluginOptions = @()
foreach ($plugin in $pluginFolders) {
    if (-not (Test-Path (Join-Path $privateDir $plugin.Name))) {
        throw "Plugin $($plugin.Name) is not linked into $privateDir. Run scripts\bootstrap.ps1 -Cc $($CcTarget.Version)."
    }
    # Enable the plugin's option( PLUGIN_... ) - CloudCompare plugins are OFF by default.
    $cmakeText = Get-Content (Join-Path $plugin.FullName 'CMakeLists.txt') -Raw
    foreach ($m in [regex]::Matches($cmakeText, '(?im)^\s*option\s*\(\s*(\w+)')) {
        $pluginOptions += "-D$($m.Groups[1].Value)=ON"
    }
}
if ($pluginFolders.Count -eq 0) {
    Write-Warning "No plugin folders in $PluginsDir - configuring CloudCompare alone."
}

# --- 1. MSVC environment -------------------------------------------------------------------
if (Get-Command cl.exe -ErrorAction SilentlyContinue) {
    Write-Host "Using the MSVC environment already set (toolset $env:VCToolsVersion); -VcVarsVer ignored."
}
else {
    Import-MsvcEnvironment $VcVarsVer
}
if ($env:VCToolsVersion -notlike "$($CcTarget.VcVarsVer)*") {
    Write-Warning ("Toolset $env:VCToolsVersion is not $($CcTarget.Toolset) ($($CcTarget.VcVarsVer)). Fine for code " +
                   "completion, but plugins built with it may fail to load or crash in CloudCompare " +
                   "$($CcTarget.Version) (it ships the $($CcTarget.VcVarsVer) C++ runtime).")
}
$env:VCPKG_ROOT = $VcpkgRoot   # this process only

# --- 2. CMake configure --------------------------------------------------------------------
if ($Clean -and (Test-Path $BuildDir)) {
    Write-Host "Removing $BuildDir ..."
    Remove-Item $BuildDir -Recurse -Force
}

$cmakeArgs = @(
    '-S', $CcSourceDir,
    '-B', $BuildDir,
    '-G', 'Ninja',
    "-DCMAKE_BUILD_TYPE=$BuildType",
    '-DCMAKE_C_COMPILER=cl',                    # never pick up the MinGW gcc in PATH
    '-DCMAKE_CXX_COMPILER=cl',
    '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
    '-DCMAKE_POLICY_VERSION_MINIMUM=3.5',       # CMake 4 rejects very old cmake_minimum_required()
    '-DCMAKE_DISABLE_FIND_PACKAGE_OpenMP=ON',   # the installed CloudCompare ships no vcomp140.dll
    "-DCMAKE_TOOLCHAIN_FILE=$(ConvertTo-CMakePath $vcpkgToolchain)",
    "-DVCPKG_MANIFEST_DIR=$(ConvertTo-CMakePath $RepoRoot)",   # vcpkg.json is not in the CMake root
    "-DVCPKG_INSTALLED_DIR=$(ConvertTo-CMakePath $CcTarget.VcpkgInstalledDir)",
    # Static libraries, /MD, the toolset of that CloudCompare version: see triplets\*.cmake
    "-DVCPKG_OVERLAY_TRIPLETS=$(ConvertTo-CMakePath (Join-Path $RepoRoot 'triplets'))",
    "-DVCPKG_TARGET_TRIPLET=$($CcTarget.Triplet)",
    # Qt 6 (CloudCompare 2.14+) is found through CMAKE_PREFIX_PATH only. 2.13.2 also reads
    # QT5_ROOT_PATH, but its DeployQt.cmake searches before that is applied.
    "-DCMAKE_PREFIX_PATH=$(ConvertTo-CMakePath $QtDir)",
    '-DCCCORELIB_SCALAR_DOUBLE=OFF'             # official build: ScalarType = float
) + $pluginOptions
if ($CcTarget.QtMajor -eq 5) {
    $cmakeArgs += "-DQT5_ROOT_PATH=$(ConvertTo-CMakePath $QtDir)"
}

Write-Host "cmake $($cmakeArgs -join ' ')"
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed (exit code $LASTEXITCODE)." }

# --- 3. compile_commands.json for clangd ---------------------------------------------------
$src = Join-Path $BuildDir 'compile_commands.json'
$dst = Join-Path $RepoRoot 'compile_commands.json'
if (-not (Test-Path $src)) { throw "$src was not generated." }

$text = [IO.File]::ReadAllText($src)
$ccDirName = [regex]::Escape((Split-Path -Leaf $CcSourceDir))   # CloudCompare-<version>
foreach ($plugin in $pluginFolders) {
    # Matches both JSON-escaped backslashes (\\) and forward slashes; keeps the separator style.
    $pattern = '(?i)3rdparty(\\\\|/)' + $ccDirName + '\1plugins\1private\1' + [regex]::Escape($plugin.Name) + '(?![\w.-])'
    $text = [regex]::Replace($text, $pattern, 'plugins${1}' + $plugin.Name)
}
[IO.File]::WriteAllText($dst, $text, (New-Object Text.UTF8Encoding $false))
Write-Host "Wrote $dst"
