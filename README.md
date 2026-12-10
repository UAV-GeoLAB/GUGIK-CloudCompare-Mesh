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

The plugin is built for the official **CloudCompare 2.13.2** Windows build (Qt 5.15, x64).
To build it you need:

- Windows 10/11 x64
- CloudCompare 2.13.2 installed (default `C:\Program Files\CloudCompare`)
- Visual Studio with the **MSVC v141 (14.16, VS 2017)** toolset. This is the toolset the
  official CloudCompare 2.13.2 was built with, and a plugin built with a newer one may fail to
  load.
- A full clone of [vcpkg](https://github.com/microsoft/vcpkg) (default `C:\vcpkg`;
  otherwise set `GUGIK_VCPKG_ROOT`)
- Python 3 and git

Qt 5.15.2 is not taken from vcpkg. `bootstrap.ps1` installs the official prebuilt Qt with
aqtinstall, and no Qt account is needed.

## Building

```powershell
git clone https://github.com/UAV-GeoLAB/GUGIK-CloudCompare-Mesh.git
cd GUGIK-CloudCompare-Mesh

.\scripts\bootstrap.ps1   # Qt 5.15.2, CloudCompare submodule, plugin junctions (run once)
.\scripts\build.ps1       # configure + build the plugin DLLs (RelWithDebInfo, v141)
.\scripts\install.ps1     # copy the DLLs into the CloudCompare installation (asks for admin)
```

- `bootstrap.ps1` installs Qt (default `C:\Qt`, or set `GUGIK_QT_ROOT`) and initialises the
  `3rdparty/CloudCompare` submodule with, inside it, only the CCCoreLib submodule
  (CloudCompare's optional plugin submodules are not downloaded, so `--recursive` is not
  needed). It then links every folder in `plugins/` into CloudCompare's `plugins/private/`.
- `configure.ps1` (called by `build.ps1`) runs CMake with Ninja into `build/`. It also writes
  `compile_commands.json` in the repo root for clangd.
- `package.ps1` packs the built DLL and PDB into `dist/gugik_mesh_plugin-<VERSION>-cc2.13.2.zip`
  for distribution. The version is read from the DLL (set by `project()` in
  `plugins/qGugikMesh/CMakeLists.txt`).
- `install.ps1 -Remove` uninstalls the plugin. Set `GUGIK_CC_DIR` if CloudCompare is installed
  somewhere else.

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
| `triplets/` | vcpkg triplet for the v141 toolset |
| `3rdparty/CloudCompare/` | CloudCompare sources (git submodule) |

## Authors

3D GeoLAB, Łukasz Wilk

## License

GNU General Public License v2.0. See [LICENSE](LICENSE).
