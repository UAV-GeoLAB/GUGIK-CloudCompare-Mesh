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
git clone --recursive https://github.com/UAV-GeoLAB/GUGIK-CloudCompare-Mesh.git
cd GUGIK-CloudCompare-Mesh

.\scripts\bootstrap.ps1   # Qt 5.15.2, CloudCompare submodule, plugin junctions (run once)
.\scripts\build.ps1       # configure + build the plugin DLLs (RelWithDebInfo, v141)
.\scripts\install.ps1     # copy the DLLs into the CloudCompare installation (asks for admin)
```

- `bootstrap.ps1` installs Qt (default `C:\Qt`, or set `GUGIK_QT_ROOT`) and initialises the
  `3rdparty/CloudCompare` submodule. It then links every folder in `plugins/` into
  CloudCompare's `plugins/private/`.
- `configure.ps1` (called by `build.ps1`) runs CMake with Ninja into `build/`. It also writes
  `compile_commands.json` in the repo root for clangd.
- `install.ps1 -Remove` uninstalls the plugin. Set `GUGIK_CC_DIR` if CloudCompare is installed
  somewhere else.

## Repository layout

| Path | Contents |
| --- | --- |
| `plugins/qGugikMesh/` | The CloudCompare plugin |
| `scripts/` | Bootstrap, configure, build and install scripts |
| `triplets/` | vcpkg triplet for the v141 toolset |
| `3rdparty/CloudCompare/` | CloudCompare sources (git submodule) |

## Authors

3D GeoLAB, Łukasz Wilk

## License

GNU General Public License v2.0. See [LICENSE](LICENSE).
