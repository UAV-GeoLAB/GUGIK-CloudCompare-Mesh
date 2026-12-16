<#
.SYNOPSIS
    Packs the plugin DLL and PDB built for one CloudCompare version into
    dist\gugik_mesh_plugin-<VERSION>-cc<CloudCompare version>.zip.

.DESCRIPTION
    1. Finds QGUGIK_MESH_PLUGIN.dll and .pdb under build\cc<CloudCompare version>\plugins
       (written by build.ps1 -Cc <CloudCompare version>).
    2. Reads the version from the DLL's version resource. CMake stamps the version of
       project( ... VERSION ) in plugins\qGugikMesh\CMakeLists.txt into it, so the ZIP name
       always matches the DLL inside. Warns if CMakeLists.txt now has another version (the
       build is older than the last version change: run build.ps1 again).
    3. Writes both files, at the top level of the archive, to the ZIP in dist\ (replacing an
       existing ZIP of the same name).

    Users install the plugin by copying both files into CloudCompare's plugins folder.

.PARAMETER Cc
    CloudCompare version whose build to pack (see CcTargets.ps1). Default: 2.14.0.

.EXAMPLE
    .\scripts\package.ps1
    .\scripts\package.ps1 -Cc 2.13.2
#>
param(
    [string]$Cc
)

$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'CcTargets.ps1')
$CcTarget = Get-CcTarget $Cc

$RepoRoot   = Split-Path -Parent $PSScriptRoot
$BuildDir   = $CcTarget.BuildDir
$PluginDir  = Join-Path $RepoRoot 'plugins\qGugikMesh'
$DistDir    = Join-Path $RepoRoot 'dist'
$CcVersion  = $CcTarget.Version   # the CloudCompare version the plugin is built for

# --- 1. Built files --------------------------------------------------------------------------
# CMake target (= DLL name): the project( ... ) name in the plugin's CMakeLists.txt
$cmakeText = Get-Content (Join-Path $PluginDir 'CMakeLists.txt') -Raw
$m = [regex]::Match($cmakeText, '(?im)^\s*project\s*\(\s*(\w+)(?:\s+VERSION\s+([\d.]+))?')
if (-not $m.Success) { throw "No project( ... ) found in $PluginDir\CMakeLists.txt." }
$target        = $m.Groups[1].Value
$cmakeVersion  = $m.Groups[2].Value   # empty if project() has no VERSION

$dll = Get-ChildItem (Join-Path $BuildDir 'plugins') -Recurse -Filter "$target.dll" -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $dll) { throw "$target.dll not found under $BuildDir\plugins. Run scripts\build.ps1 first." }
$pdb = Join-Path $dll.DirectoryName "$target.pdb"
if (-not (Test-Path $pdb)) { throw "$pdb not found. Run scripts\build.ps1 again (RelWithDebInfo writes it)." }

# --- 2. Version ------------------------------------------------------------------------------
$version = $dll.VersionInfo.ProductVersion
if ([string]::IsNullOrWhiteSpace($version)) { throw "$($dll.FullName) has no version resource." }
$version = $version.Trim()
if ($cmakeVersion -and $cmakeVersion -ne $version) {
    Write-Warning ("The built DLL is version $version, but CMakeLists.txt now says $cmakeVersion. " +
                   "Packaging the built DLL; run scripts\build.ps1 first to package $cmakeVersion.")
}

# --- 3. ZIP ----------------------------------------------------------------------------------
if (-not (Test-Path $DistDir)) { New-Item -ItemType Directory -Path $DistDir | Out-Null }
$zip = Join-Path $DistDir "gugik_mesh_plugin-$version-cc$CcVersion.zip"

Compress-Archive -LiteralPath $dll.FullName, $pdb -DestinationPath $zip -Force

Write-Host "Packed $($dll.FullName)"
Write-Host "       $pdb"
Write-Host "Into   $zip"
