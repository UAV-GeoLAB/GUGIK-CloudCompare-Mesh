# Zależności

Wtyczka jest ładowana przez oficjalną wersję **CloudCompare 2.13.2** dla Windows. Musi więc
być zbudowana tak samo jak ona: kompilatorem MSVC 2017 (v141) dla x64, z Qt 5.15.2,
w konfiguracji *release*. Wtyczka zbudowana inaczej może się nie wczytać albo zawiesić
CloudCompare. Dlatego część zależności jest przypięta do konkretnych wersji.

## Narzędzia

| Narzędzie | Wersja | Uwagi |
| --- | --- | --- |
| Windows | 10/11, x64 | |
| Visual Studio lub Build Tools for Visual Studio | 2017 lub nowsze | Z komponentem **MSVC v141 - VS 2017 C++ x64/x86 build tools** (zob. niżej) |
| CMake i Ninja | | Np. komponent **C++ CMake tools for Windows** instalatora Visual Studio |
| [vcpkg](https://github.com/microsoft/vcpkg) | | Pełny klon repozytorium (zob. niżej) |
| Python | 3.8 lub nowszy | Tylko do instalacji Qt przez `bootstrap.ps1` |
| git | | |
| CloudCompare | 2.13.2 | Do uruchamiania i testowania wtyczki, zob. [Wymagania](../user-guide/requirements.md) |

### Kompilator MSVC v141

Oficjalny CloudCompare 2.13.2 jest zbudowany narzędziami **v141** (MSVC 14.16, Visual Studio
2017) i dostarcza bibliotekę uruchomieniową C++ w tej wersji. Kod zbudowany nowszym
kompilatorem może wymagać nowszej biblioteki, więc wtyczka musi być budowana kompilatorem v141.

Narzędzia v141 instaluje się jako komponent instalatora Visual Studio (2017, 2019 lub 2022):
**Individual components › MSVC v141 - VS 2017 C++ x64/x86 build tools**. Skrypty budowania
same znajdują instalację Visual Studio z tym komponentem, nie trzeba uruchamiać ich
z wiersza poleceń programisty (*Developer Command Prompt*).

### vcpkg

vcpkg dostarcza biblioteki Eigen i minizip. Wymagany jest **pełny klon** repozytorium vcpkg
(nie kopia dołączona do Visual Studio): projekt przypina wersje pakietów, a do tego vcpkg
potrzebuje historii repozytorium.

```powershell
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
```

Domyślna lokalizacja to `C:\vcpkg`. Inną wskazuje zmienna środowiskowa `GUGIK_VCPKG_ROOT`.

## Biblioteki

| Biblioteka | Wersja | Źródło |
| --- | --- | --- |
| CloudCompare (źródła) | 2.13.2 | Submoduł git `3rdparty/CloudCompare` |
| Qt | 5.15.2 (msvc2019_64) | Oficjalne pakiety Qt, instalowane przez `bootstrap.ps1` |
| Eigen | 3.4.0 | vcpkg (`vcpkg.json`) |
| minizip | wersja z bazowego commita vcpkg | vcpkg (`vcpkg.json`) |

### CloudCompare

Wtyczka jest budowana wewnątrz drzewa źródeł CloudCompare, jak wtyczki dołączone do
CloudCompare. Źródła są submodułem git `3rdparty/CloudCompare`, ustawionym na wersję
`v2.13.2`. Z zagnieżdżonych submodułów CloudCompare potrzebny jest tylko **CCCoreLib**;
opcjonalne wtyczki CloudCompare nie są pobierane.

Z CloudCompare budowane są tylko biblioteki, z którymi wtyczka jest linkowana. W czasie
działania wtyczka używa ich kopii z zainstalowanego CloudCompare.

### Qt

Qt 5.15.2 nie pochodzi z vcpkg. `bootstrap.ps1` instaluje oficjalną, gotową kompilację Qt
(`msvc2019_64`) narzędziem [aqtinstall](https://github.com/miurahr/aqtinstall), z serwera
download.qt.io; konto Qt nie jest potrzebne. To ta sama kompilacja co pliki `Qt5*.dll`
dołączone do CloudCompare 2.13.2.

Domyślna lokalizacja to `C:\Qt` (Qt trafia do `C:\Qt\5.15.2\msvc2019_64`). Inną wskazuje
zmienna środowiskowa `GUGIK_QT_ROOT`.

### Eigen i minizip

Pakiety z vcpkg są opisane w `vcpkg.json` w katalogu głównym repozytorium:

- **Eigen** 3.4.0: algebra liniowa (biblioteka tylko z nagłówkami),
- **minizip** (z zlib): odczyt plików ZIP z modelami kafli.

Są budowane z własnym trypletem vcpkg `triplets/x64-windows-static-md-v141.cmake`:

| Ustawienie | Wartość | Powód |
| --- | --- | --- |
| Biblioteki | statyczne | Są wbudowane w DLL wtyczki, obok niej nie trzeba instalować innych plików |
| Biblioteka uruchomieniowa C/C++ | dynamiczna (`/MD`) | Ta sama co CloudCompare |
| Narzędzia | v141 (14.16) | Jak CloudCompare 2.13.2 |

Pakiety są instalowane do folderu `vcpkg_installed/` w repozytorium przy pierwszej
konfiguracji CMake.

## Zmienne środowiskowe

Wszystkie są opcjonalne:

| Zmienna | Domyślnie | Znaczenie |
| --- | --- | --- |
| `GUGIK_VCPKG_ROOT` | `C:\vcpkg` | Pełny klon vcpkg |
| `GUGIK_QT_ROOT` | `C:\Qt` | Folder instalacji Qt |
| `GUGIK_CC_DIR` | `C:\Program Files\CloudCompare` | Instalacja CloudCompare, do której `install.ps1` kopiuje wtyczkę |
