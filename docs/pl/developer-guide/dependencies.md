# Zależności

Wtyczka jest ładowana przez oficjalną wersję CloudCompare dla Windows. Musi więc być zbudowana
tak samo jak ona: tym samym kompilatorem MSVC dla x64, z tą samą wersją Qt, w konfiguracji
*release*. Wtyczka zbudowana inaczej może się nie wczytać albo zawiesić CloudCompare. Dlatego
część zależności jest przypięta do konkretnych wersji.

Obsługiwane są dwie wersje CloudCompare. Plik DLL wtyczki wczytuje się tylko do wersji, dla
której został zbudowany, więc każda z nich ma osobne budowanie:

| CloudCompare | Qt | Narzędzia MSVC | Folder budowania |
| --- | --- | --- | --- |
| **2.14.0** (domyślna) | 6.8.3 (`msvc2022_64`) | v143, **14.44** (Visual Studio 2022) | `build/cc2.14.0/` |
| 2.13.2 | 5.15.2 (`msvc2019_64`) | v141, **14.16** (Visual Studio 2017) | `build/cc2.13.2/` |

Wszystkie skrypty przyjmują parametr `-Cc <wersja>` (domyślnie `2.14.0`). Ustawienia każdej
wersji są zebrane w jednym pliku: `scripts/CcTargets.ps1`.

## Narzędzia

| Narzędzie | Wersja | Uwagi |
| --- | --- | --- |
| Windows | 10/11, x64 | |
| Visual Studio lub Build Tools for Visual Studio | 2022 lub nowsze | Z narzędziami MSVC wersji, dla której budujesz (zob. niżej) |
| CMake i Ninja | | Np. komponent **C++ CMake tools for Windows** instalatora Visual Studio |
| [vcpkg](https://github.com/microsoft/vcpkg) | | Pełny klon repozytorium (zob. niżej) |
| Python | 3.8 lub nowszy | Tylko do instalacji Qt przez `bootstrap.ps1` |
| git | | |
| CloudCompare | 2.14.0 lub 2.13.2 | Do uruchamiania i testowania wtyczki, zob. [Wymagania](../user-guide/requirements.md) |

### Kompilator MSVC

Oficjalny CloudCompare dostarcza bibliotekę uruchomieniową C++ w wersji narzędzi, którymi go
zbudowano, i to jej używa wtyczka. Kod zbudowany nowszym kompilatorem może wymagać nowszej
biblioteki, więc wtyczka musi być budowana tymi samymi narzędziami:

| CloudCompare | Narzędzia | Komponent instalatora Visual Studio (**Individual components**) |
| --- | --- | --- |
| 2.14.0 | v143, MSVC 14.44 | **MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.44)** |
| 2.13.2 | v141, MSVC 14.16 | **MSVC v141 - VS 2017 C++ x64/x86 build tools** |

Nowszy kompilator (np. 14.5x z Visual Studio 2026) nie nadaje się do budowania wtyczki dla
żadnej z tych wersji. Skrypty budowania same znajdują instalację Visual Studio z potrzebnym
komponentem, nie trzeba uruchamiać ich z wiersza poleceń programisty (*Developer Command
Prompt*).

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
| CloudCompare (źródła) | 2.14.0 i 2.13.2 | Submoduły git `3rdparty/CloudCompare-<wersja>` |
| Qt | 6.8.3 (`msvc2022_64`) i 5.15.2 (`msvc2019_64`) | Oficjalne pakiety Qt, instalowane przez `bootstrap.ps1` |
| Eigen | 3.4.0 | vcpkg (`vcpkg.json`) |
| minizip | wersja z bazowego commita vcpkg | vcpkg (`vcpkg.json`) |

### CloudCompare

Wtyczka jest budowana wewnątrz drzewa źródeł CloudCompare, jak wtyczki dołączone do
CloudCompare. Każda obsługiwana wersja ma własny submoduł git, ustawiony na jej znacznik:
`3rdparty/CloudCompare-2.14.0` (`v2.14.0`) i `3rdparty/CloudCompare-2.13.2` (`v2.13.2`).
Z zagnieżdżonych submodułów CloudCompare pobierane są tylko te, których potrzebują jego
biblioteki podstawowe (dla 2.13.2: CCCoreLib, dla 2.14.0: CCCoreLib, qPCP i QDarkStyleSheet);
opcjonalne wtyczki CloudCompare nie są pobierane.

Z CloudCompare budowane są tylko biblioteki, z którymi wtyczka jest linkowana. W czasie
działania wtyczka używa ich kopii z zainstalowanego CloudCompare. Klasy tych bibliotek różnią
się między wersjami, to drugi powód, dla którego DLL wtyczki pasuje tylko do jednej wersji.

### Qt

Qt nie pochodzi z vcpkg. `bootstrap.ps1` instaluje oficjalną, gotową kompilację Qt
narzędziem [aqtinstall](https://github.com/miurahr/aqtinstall), z serwera download.qt.io;
konto Qt nie jest potrzebne. To ta sama kompilacja co pliki `Qt*.dll` dołączone do danej
wersji CloudCompare: Qt 6.8.3 (`msvc2022_64`) dla 2.14.0 i Qt 5.15.2 (`msvc2019_64`) dla
2.13.2.

Domyślna lokalizacja to `C:\Qt` (np. Qt 6.8.3 trafia do `C:\Qt\6.8.3\msvc2022_64`). Inną
wskazuje zmienna środowiskowa `GUGIK_QT_ROOT`.

### Eigen i minizip

Pakiety z vcpkg są opisane w `vcpkg.json` w katalogu głównym repozytorium:

- **Eigen** 3.4.0: algebra liniowa (biblioteka tylko z nagłówkami),
- **minizip** (z zlib): odczyt plików ZIP z modelami kafli.

Są budowane z własnym trypletem vcpkg dla każdej wersji CloudCompare
(`triplets/x64-windows-static-md-v143.cmake` dla 2.14.0,
`triplets/x64-windows-static-md-v141.cmake` dla 2.13.2):

| Ustawienie | Wartość | Powód |
| --- | --- | --- |
| Biblioteki | statyczne | Są wbudowane w DLL wtyczki, obok niej nie trzeba instalować innych plików |
| Biblioteka uruchomieniowa C/C++ | dynamiczna (`/MD`) | Ta sama co CloudCompare |
| Narzędzia | v143 (14.44) albo v141 (14.16) | Jak dana wersja CloudCompare |

Pakiety są instalowane przy pierwszej konfiguracji CMake do folderu
`vcpkg_installed/cc<wersja>/` w repozytorium, osobnego dla każdej wersji CloudCompare.

## Zmienne środowiskowe

Wszystkie są opcjonalne:

| Zmienna | Domyślnie | Znaczenie |
| --- | --- | --- |
| `GUGIK_VCPKG_ROOT` | `C:\vcpkg` | Pełny klon vcpkg |
| `GUGIK_QT_ROOT` | `C:\Qt` | Folder instalacji Qt |
| `GUGIK_CC_DIR` | `C:\Program Files\CloudCompare` | Instalacja CloudCompare, do której `install.ps1` kopiuje wtyczkę |
