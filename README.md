# GUGIK-CloudCompare-Mesh

A CloudCompare plugin (`qGugikMesh`) for working with the 3D mesh models (OBJ tiles) published
in the GUGiK open data repository.

The plugin:

- reads the GUGiK tile index (CSV),
- converts the tile ZIPs (OBJ files) into CloudCompare BIN files for fast loading
  ("Build fast mesh previews"),
- opens a workspace with a 2D map view and a tile table, where you browse, select and load
  tiles into the 3D views.

## Requirements

The plugin is built for the official CloudCompare Windows builds (x64). A plugin DLL loads only
into the CloudCompare version it was built for, so each version gets its own build:

| CloudCompare | Qt | MSVC toolset | Build folder |
| --- | --- | --- | --- |
| **2.14.0** (default) | 6.8.3 (`msvc2022_64`) | v143 **14.44** (VS 2022) | `build/cc2.14.0/` |
| 2.13.2 | 5.15.2 (`msvc2019_64`) | v141 **14.16** (VS 2017) | `build/cc2.13.2/` |

The toolset must be the one the official build was made with: CloudCompare ships that C++
runtime, and a plugin built with a newer toolset may fail to load. All the per-version settings
are in `scripts/CcTargets.ps1`.

To build it you need:

- Windows 10/11 x64
- the CloudCompare version you build for, installed (default `C:\Program Files\CloudCompare`)
- Visual Studio (or Build Tools) with the toolset of that version: **MSVC v143 - VS 2022 C++
  x64/x86 build tools (v14.44)** for 2.14.0, **MSVC v141 - VS 2017 C++ x64/x86 build tools**
  for 2.13.2 (Visual Studio Installer > Individual components)
- A full clone of [vcpkg](https://github.com/microsoft/vcpkg) (default `C:\vcpkg`;
  otherwise set `GUGIK_VCPKG_ROOT`)
- Python 3 and git

Qt is not taken from vcpkg. `bootstrap.ps1` installs the official prebuilt Qt with
aqtinstall, and no Qt account is needed.

## Building

```powershell
git clone https://github.com/UAV-GeoLAB/GUGIK-CloudCompare-Mesh.git
cd GUGIK-CloudCompare-Mesh

.\scripts\bootstrap.ps1   # Qt 6.8.3, CloudCompare 2.14.0 submodule, plugin junctions (run once)
.\scripts\build.ps1       # configure + build the plugin DLLs (RelWithDebInfo, v143 14.44)
.\scripts\install.ps1     # copy the DLLs into the CloudCompare installation (asks for admin)
```

Every script takes `-Cc <version>` (default `2.14.0`). For CloudCompare 2.13.2:

```powershell
.\scripts\bootstrap.ps1 -Cc 2.13.2
.\scripts\build.ps1 -Cc 2.13.2
.\scripts\install.ps1 -Cc 2.13.2 -CcInstallDir 'C:\Program Files\CloudCompare 2.13.2'
```

- `bootstrap.ps1` installs the Qt of that version (default `C:\Qt`, or set `GUGIK_QT_ROOT`)
  and initialises the `3rdparty/CloudCompare-<version>` submodule with, inside it, only the
  submodules CloudCompare's core libraries need (CloudCompare's optional plugin submodules are
  not downloaded, so `--recursive` is not needed). It then links every folder in `plugins/`
  into that tree's `plugins/private/`.
- `configure.ps1` (called by `build.ps1`) runs CMake with Ninja into `build/cc<version>/`. It
  also writes `compile_commands.json` in the repo root for clangd, for the version configured
  last.
- `package.ps1` packs the built DLL and PDB into
  `dist/gugik_mesh_plugin-<VERSION>-cc<CloudCompare version>.zip` for distribution. The version
  is read from the DLL (set by `project()` in `plugins/qGugikMesh/CMakeLists.txt`).
- `install.ps1` checks that the target installation uses the Qt of the version the DLLs were
  built for. `install.ps1 -Remove` uninstalls the plugin. Set `GUGIK_CC_DIR` if CloudCompare is
  installed somewhere else.

The plugin code must compile for every supported version: C++14 and the MSVC v141 compiler
(2.13.2), and Qt API that exists in Qt 5.15 and is not deprecated before Qt 6.4 (2.14.0 builds
with `QT_DISABLE_DEPRECATED_UP_TO=0x060400`). Where CloudCompare's own API differs, use the
`GUGIK_CC_VERSION` macro (e.g. `#if GUGIK_CC_VERSION >= 21400`) set by the plugin's
`CMakeLists.txt`.

## Documentation

The docs are written in Markdown and built with [Zensical](https://zensical.org), as two
separate sites, one per language:

| Language | Sources | Configuration | Output |
| --- | --- | --- | --- |
| English | `docs/en/` | `zensical.en.toml` | `site/en/` |
| Polish | `docs/pl/` | `zensical.pl.toml` | `site/pl/` |

Zensical builds one language per project, so a page added in one language has to be added to
the other by hand. Both configurations differ only in the language-specific lines (paths,
`site_url`, description, `nav` titles, `language`, toggle labels); keep the rest in sync. The
language selector in the header links to the published sites on GitHub Pages.

The root page `site/index.html` comes from `docs/index.html` (not part of either Zensical
build). It redirects to `pl/` when the browser's preferred language is Polish and to `en/`
otherwise (to `pl/` without JavaScript).

Images shared by both languages live in `docs/images/`. A build only sees files inside its own
language folder, so `build-docs.ps1` copies `docs/images/` to `docs/en/images/` and
`docs/pl/images/` (ignored by git; edit `docs/images/` only). Pages link them as
`images/...` relative to the language folder, e.g. `../images/name.png` from
`docs/pl/user-guide/`.

With [uv](https://docs.astral.sh/uv/) installed, nothing else is needed:

```powershell
.\scripts\build-docs.ps1                                # both languages + root page into site/
.\scripts\build-docs.ps1 -ImagesOnly                    # only copy shared images (before serve)
uvx zensical serve -f zensical.en.toml                  # live preview at http://localhost:8000
uvx zensical serve -f zensical.pl.toml -a localhost:8001
```

The GitHub Actions workflow `.github/workflows/docs.yml` runs `build-docs.ps1` on every push
to `main` that changes the docs (or by hand: Actions > Documentation > Run workflow) and
publishes `site/` to https://uav-geolab.github.io/GUGIK-CloudCompare-Mesh/. It needs the
repository setting Settings > Pages > Build and deployment > Source: "GitHub Actions".

## Repository layout

| Path | Contents |
| --- | --- |
| `plugins/qGugikMesh/` | The CloudCompare plugin |
| `scripts/` | Bootstrap, configure, build and install scripts (plugin and docs) |
| `docs/` | Documentation sources (Zensical) |
| `triplets/` | vcpkg triplets for the v141 (2.13.2) and v143 (2.14.0) toolsets |
| `3rdparty/CloudCompare-<version>/` | CloudCompare sources of each supported version (git submodules) |

## Authors

3D GeoLAB, Łukasz Wilk

## License

GNU General Public License v2.0. See [LICENSE](LICENSE).
