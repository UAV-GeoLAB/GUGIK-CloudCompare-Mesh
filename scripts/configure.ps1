<#
.SYNOPSIS
    Configures the CloudCompare tree (with our plugins linked in) into build\ and writes
    compile_commands.json in the repo root for clangd.

.DESCRIPTION
    1. Sets up the MSVC x64 environment (vcvarsall -vcvars_ver=<VcVarsVer>), unless cl.exe is
       already in PATH.
    2. Runs CMake on 3rdparty\CloudCompare (the CMake root) with Ninja into build\, enabling the
       option() of every plugin folder in plugins\. Eigen comes from vcpkg (vcpkg.json in the
       repo root), Qt from the prebuilt Qt 5.15.2 installed by bootstrap.ps1.
    3. Copies build\compile_commands.json to the repo root, rewriting the junction paths
       (3rdparty\CloudCompare\plugins\private\<name>) to the real ones (plugins\<name>), so
       clangd finds the compile flags of the files you actually edit.

    Run bootstrap.ps1 first. Re-run this script after adding/removing source files or plugins
    (a rebuild re-runs CMake by itself, but only this script refreshes the root copy).

.PARAMETER VcVarsVer
    MSVC toolset passed to vcvarsall.bat -vcvars_ver. 14.16 = v141 (VS 2017), the toolset the
    official CloudCompare 2.13.2 was built with. Ignored when cl.exe is already in PATH.

.PARAMETER Clean
    Delete build\ first.

.EXAMPLE
    .\scripts\configure.ps1
    .\scripts\configure.ps1 -VcVarsVer 14.44   # IDE/code completion only, see warning
#>
param(
    [string]$VcVarsVer = '14.16',
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

$RepoRoot    = Split-Path -Parent $PSScriptRoot
$CcSourceDir = Join-Path $RepoRoot '3rdparty\CloudCompare'
$BuildDir    = Join-Path $RepoRoot 'build'
$PluginsDir  = Join-Path $RepoRoot 'plugins'
$QtRoot      = if ($env:GUGIK_QT_ROOT) { $env:GUGIK_QT_ROOT } else { 'C:\Qt' }
$QtDir       = Join-Path $QtRoot '5.15.2\msvc2019_64'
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
               "'MSVC v141 - VS 2017 C++ x64/x86 build tools', or for an IDE-only configure pass " +
               "e.g. -VcVarsVer 14.44 (binaries built that way are not safe to load into CloudCompare).")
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
if (-not (Test-Path (Join-Path $CcSourceDir 'libs\qCC_db\extern\CCCoreLib\CMakeLists.txt'))) {
    throw 'CloudCompare sources / CCCoreLib missing. Run scripts\bootstrap.ps1 first.'
}
if (-not (Test-Path (Join-Path $QtDir 'lib\cmake\Qt5\Qt5Config.cmake'))) {
    throw "Qt 5.15.2 not found in $QtDir. Run scripts\bootstrap.ps1 first."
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
        throw "Plugin $($plugin.Name) is not linked into $privateDir. Run scripts\bootstrap.ps1."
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
if ($env:VCToolsVersion -notlike '14.16*') {
    Write-Warning ("Toolset $env:VCToolsVersion is not v141 (14.16). Fine for code completion, but plugins " +
                   "built with it may fail to load or crash in CloudCompare 2.13.2 (it ships the 14.16 C++ runtime).")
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
    "-DVCPKG_INSTALLED_DIR=$(ConvertTo-CMakePath (Join-Path $RepoRoot 'vcpkg_installed'))",
    # Static libraries, /MD, v141 toolset: see triplets\x64-windows-static-md-v141.cmake
    "-DVCPKG_OVERLAY_TRIPLETS=$(ConvertTo-CMakePath (Join-Path $RepoRoot 'triplets'))",
    '-DVCPKG_TARGET_TRIPLET=x64-windows-static-md-v141',
    "-DQT5_ROOT_PATH=$(ConvertTo-CMakePath $QtDir)",
    "-DCMAKE_PREFIX_PATH=$(ConvertTo-CMakePath $QtDir)",   # DeployQt.cmake searches before QT5_ROOT_PATH is applied
    '-DCCCORELIB_SCALAR_DOUBLE=OFF'             # official build: ScalarType = float
) + $pluginOptions

Write-Host "cmake $($cmakeArgs -join ' ')"
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed (exit code $LASTEXITCODE)." }

# --- 3. compile_commands.json for clangd ---------------------------------------------------
$src = Join-Path $BuildDir 'compile_commands.json'
$dst = Join-Path $RepoRoot 'compile_commands.json'
if (-not (Test-Path $src)) { throw "$src was not generated." }

$text = [IO.File]::ReadAllText($src)
foreach ($plugin in $pluginFolders) {
    # Matches both JSON-escaped backslashes (\\) and forward slashes; keeps the separator style.
    $pattern = '(?i)3rdparty(\\\\|/)CloudCompare\1plugins\1private\1' + [regex]::Escape($plugin.Name) + '(?![\w.-])'
    $text = [regex]::Replace($text, $pattern, 'plugins${1}' + $plugin.Name)
}
[IO.File]::WriteAllText($dst, $text, (New-Object Text.UTF8Encoding $false))
Write-Host "Wrote $dst"
