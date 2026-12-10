<#
.SYNOPSIS
    Builds the documentation: the English and Polish Zensical sites plus the root redirect page.

.DESCRIPTION
    1. Copies the shared images (docs\images) into each language folder (docs\<lang>\images).
       Each Zensical build only sees files inside its own docs_dir, and it does not follow
       junctions, so the images are copied. The copies are generated (ignored by git): edit
       docs\images only. Pages link them as images/... relative to docs\<lang>.
    2. Builds zensical.en.toml (docs\en -> site\en) and zensical.pl.toml (docs\pl -> site\pl).
    3. Copies docs\index.html to site\index.html. That page is not part of either Zensical
       build; it redirects to pl/ or en/ by the browser's preferred language.

    Requires uv (https://docs.astral.sh/uv/): Zensical runs through 'uvx', nothing is installed
    in the repo.

.PARAMETER ImagesOnly
    Only copy the shared images (step 1), e.g. before 'uvx zensical serve'.

    Also run by the GitHub Actions workflow .github/workflows/docs.yml (PowerShell 7 on Linux),
    which publishes site\ to GitHub Pages.

.EXAMPLE
    .\scripts\build-docs.ps1
    .\scripts\build-docs.ps1 -ImagesOnly
#>
param(
    [switch]$ImagesOnly
)

$ErrorActionPreference = 'Stop'

$RepoRoot  = Split-Path -Parent $PSScriptRoot
$DocsDir   = Join-Path $RepoRoot 'docs'
$ImagesDir = Join-Path $DocsDir 'images'
$SiteDir   = Join-Path $RepoRoot 'site'
$Languages = @('en', 'pl')

# --- 1. Shared images into each language folder --------------------------------------------
foreach ($lang in $Languages) {
    # one segment per Join-Path: also runs on Linux (GitHub Actions), where '\' is no separator
    $dest = Join-Path (Join-Path $DocsDir $lang) 'images'
    # Recreate the copy, so images removed from docs\images disappear from it too.
    if (Test-Path $dest) {
        $item = Get-Item $dest -Force
        if ($item.LinkType) { throw "$dest is a $($item.LinkType), not a plain folder. Remove it and re-run." }
        Remove-Item -Recurse -Force $dest
    }
    if (Test-Path $ImagesDir) {
        Copy-Item -Recurse $ImagesDir $dest
        Write-Host "Shared images copied: docs\images -> docs\$lang\images"
    }
}
if ($ImagesOnly) { return }

if (-not (Get-Command uvx -ErrorAction SilentlyContinue)) {
    throw "uvx not found in PATH. Install uv (e.g. 'winget install astral-sh.uv'), open a new shell and re-run."
}

# --- 2. One Zensical build per language ----------------------------------------------------
foreach ($lang in $Languages) {
    $config = Join-Path $RepoRoot "zensical.$lang.toml"
    Write-Host "Building docs ($lang): $config ..."
    # docs_dir / site_dir in the config are relative to the config file, not the current folder.
    & uvx zensical build -f $config
    if ($LASTEXITCODE -ne 0) { throw "Docs build ($lang) failed (exit code $LASTEXITCODE)." }
}

# --- 3. Root redirect page -----------------------------------------------------------------
Copy-Item (Join-Path $DocsDir 'index.html') (Join-Path $SiteDir 'index.html') -Force

Write-Host ''
Write-Host "Docs built: $SiteDir (index.html redirects to $($Languages -join ' / '))"
