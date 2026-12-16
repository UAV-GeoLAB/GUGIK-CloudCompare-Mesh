# Budowanie

Przed budowaniem zainstaluj narzędzia opisane w [Zależnościach](dependencies.md).
Budowanie obsługują skrypty PowerShell z folderu `scripts/`.

## W skrócie

```powershell
git clone https://github.com/UAV-GeoLAB/GUGIK-CloudCompare-Mesh.git
cd GUGIK-CloudCompare-Mesh

.\scripts\bootstrap.ps1   # raz: Qt 6.8.3, źródła CloudCompare 2.14.0, dowiązania wtyczek
.\scripts\build.ps1       # konfiguracja CMake i budowanie DLL wtyczki
.\scripts\install.ps1     # kopiowanie DLL do zainstalowanego CloudCompare
```

Bez parametrów skrypty budują wtyczkę dla CloudCompare **2.14.0**. Dla innej obsługiwanej
wersji każdy skrypt przyjmuje parametr `-Cc`, np. dla CloudCompare 2.13.2:

```powershell
.\scripts\bootstrap.ps1 -Cc 2.13.2
.\scripts\build.ps1 -Cc 2.13.2
.\scripts\install.ps1 -Cc 2.13.2 -CcInstallDir 'C:\Program Files\CloudCompare 2.13.2'
```

Każda wersja ma własne źródła CloudCompare, Qt, pakiety vcpkg i folder budowania, więc obie
można budować na przemian bez czyszczenia czegokolwiek.

## 1. Przygotowanie: bootstrap.ps1

Skrypt uruchamia się raz dla każdej wersji CloudCompare. Można go uruchamiać ponownie: kroki
już wykonane są pomijane.

1. Instaluje Qt danej wersji (dla 2.14.0: Qt 6.8.3 `msvc2022_64`, dla 2.13.2: Qt 5.15.2
   `msvc2019_64`) narzędziem aqtinstall, uruchamianym z osobnego środowiska Pythona
   w `.tools/aqt-venv`.
2. Inicjuje submoduł `3rdparty/CloudCompare-<wersja>` i w nim tylko submoduły potrzebne
   bibliotekom podstawowym CloudCompare. Opcja `--recursive` przy klonowaniu nie jest więc
   potrzebna.
3. Dowiązuje każdy folder wtyczki z `plugins/` (folder z plikiem `CMakeLists.txt`) do
   `3rdparty/CloudCompare-<wersja>/plugins/private/` jako *directory junction* (bez uprawnień
   administratora). CloudCompare automatycznie dodaje do budowania wszystkie foldery
   z `plugins/private/`.

## 2. Konfiguracja i budowanie: build.ps1

```powershell
.\scripts\build.ps1                 # konfiguracja i budowanie dla CloudCompare 2.14.0
.\scripts\build.ps1 -Cc 2.13.2      # to samo dla CloudCompare 2.13.2
.\scripts\build.ps1 -Clean          # najpierw usuwa folder build/cc2.14.0/
```

1. Uruchamia `configure.ps1` (zob. [niżej](#konfiguracja-configureps1)).
2. Sprawdza, czy używany kompilator to ten, którym zbudowano oficjalny CloudCompare tej wersji
   (dla 2.14.0: v143 14.44, dla 2.13.2: v141 14.16). Jeśli nie, przerywa budowanie.
3. Buduje tylko wtyczki i biblioteki CloudCompare, z którymi są linkowane (bez
   `CloudCompare.exe`).

Wynik, np. dla 2.14.0:

```
build/cc2.14.0/plugins/private/qGugikMesh/QGUGIK_MESH_PLUGIN.dll
build/cc2.14.0/plugins/private/qGugikMesh/QGUGIK_MESH_PLUGIN.pdb
```

Konfiguracja budowania to `RelWithDebInfo`: biblioteka uruchomieniowa *release* (`/MD`), jak
w CloudCompare, oraz plik PDB z symbolami do debugowania.

### Konfiguracja: configure.ps1

Wywoływany przez `build.ps1`; można go uruchomić osobno (też z parametrem `-Cc`).

1. Ustawia środowisko kompilatora MSVC x64 w wersji danej wersji CloudCompare
   (`vcvarsall.bat`), chyba że kompilator `cl.exe` jest już dostępny w `PATH`.
2. Uruchamia CMake na drzewie źródeł `3rdparty/CloudCompare-<wersja>` z generatorem Ninja, do
   folderu `build/cc<wersja>/`. Włącza opcję CMake każdej wtyczki z `plugins/` (wtyczki
   CloudCompare są domyślnie wyłączone), dla qGugikMesh: `PLUGIN_GUGIK_MESH`.
3. Kopiuje `compile_commands.json` do katalogu głównego repozytorium, zamieniając ścieżki
   dowiązań na rzeczywiste ścieżki w `plugins/`. Dzięki temu clangd podpowiada składnię
   w edytowanych plikach. Kopia jest jedna: odpowiada wersji skonfigurowanej jako ostatnia.

`configure.ps1` trzeba uruchomić ponownie po dodaniu lub usunięciu plików źródłowych albo
wtyczek. Samo budowanie też ponawia konfigurację CMake, ale tylko ten skrypt odświeża kopię
`compile_commands.json`.

!!! tip "Konfiguracja tylko dla edytora"

    Bez właściwych narzędzi MSVC można skonfigurować projekt innym zainstalowanym kompilatorem,
    np. `.\scripts\configure.ps1 -Cc 2.13.2 -VcVarsVer 14.44`. Wystarczy to do podpowiedzi
    składni (clangd), ale tak zbudowanej wtyczki nie należy wczytywać do CloudCompare.

### Kontrole w CMake

`plugins/qGugikMesh/CMakeLists.txt` odczytuje wersję CloudCompare z jego źródeł (z `project()`
w `qCC/CMakeLists.txt`) i przerywa konfigurację, gdy ustawienia nie pasują do oficjalnej
kompilacji tej wersji:

| Kontrola | Skutek |
| --- | --- |
| Wersja CloudCompare inna niż 2.13.x lub 2.14.x | Błąd |
| Kompilator inny niż MSVC x64 | Błąd |
| MSVC nowszy niż użyty w CloudCompare (2.13: v141, `MSVC_VERSION` 1916; 2.14: 14.44, 1944) | Ostrzeżenie |
| Qt spoza serii użytej w CloudCompare (2.13: 5.15, 2.14: 6.8) | Błąd |
| Qt z tej serii, ale w innej wersji (2.13: 5.15.2, 2.14: 6.8.3) | Informacja: nie używaj API Qt dodanego po tej wersji |
| `CCCORELIB_SCALAR_DOUBLE` włączone | Błąd: oficjalny CloudCompare używa `float` |

### Kod dla kilku wersji CloudCompare

Ten sam kod wtyczki musi się kompilować dla każdej obsługiwanej wersji:

- standard C++14 i kompilator MSVC v141 (CloudCompare 2.13.2),
- API Qt dostępne w Qt 5.15 i nieoznaczone jako przestarzałe przed Qt 6.4 (CloudCompare 2.14.0
  kompiluje z `QT_DISABLE_DEPRECATED_UP_TO=0x060400`).

Tam, gdzie różni się API samego CloudCompare, kod sprawdza makro `GUGIK_CC_VERSION`, ustawiane
przez `CMakeLists.txt` wtyczki jako `major * 10000 + minor * 100 + patch` (2.14.0 → `21400`):

```cpp
#if GUGIK_CC_VERSION >= 21400
	// CloudCompare 2.14 i nowsze
#else
	// CloudCompare 2.13
#endif
```

### Wersja wtyczki

Numer wersji jest ustawiony w jednym miejscu: w `project()` w
`plugins/qGugikMesh/CMakeLists.txt`. Z niego powstają `info.json` (metadane wtyczki
w CloudCompare) oraz zasób wersji Windows (zakładka **Szczegóły** we właściwościach pliku DLL).

## 3. Instalacja: install.ps1

```powershell
.\scripts\install.ps1                # kopiuje DLL i PDB do CloudCompare (wersja 2.14.0)
.\scripts\install.ps1 -Cc 2.13.2     # to samo z budowania dla 2.13.2
.\scripts\install.ps1 -Remove        # usuwa wtyczkę z CloudCompare
```

Skrypt kopiuje `QGUGIK_MESH_PLUGIN.dll` i `.pdb` z folderu `build/cc<wersja>/` do folderu
`plugins` zainstalowanego CloudCompare (domyślnie `C:\Program Files\CloudCompare`, inny
wskazuje parametr `-CcInstallDir` albo zmienna `GUGIK_CC_DIR`).

- Zapis w `C:\Program Files` wymaga uprawnień administratora: uruchomiony bez nich, skrypt
  sam prosi o nie (okno UAC) i pokazuje wynik w bieżącym oknie.
- CloudCompare musi być zamknięty, bo blokuje plik wtyczki.
- Przed kopiowaniem skrypt sprawdza, czy wskazany CloudCompare używa Qt wersji, dla której
  zbudowano wtyczkę (dla 2.14.0: `Qt6Core.dll` 6.8, dla 2.13.2: `Qt5Core.dll` 5.15).

## 4. Paczka do dystrybucji: package.ps1

```powershell
.\scripts\package.ps1              # budowanie dla CloudCompare 2.14.0
.\scripts\package.ps1 -Cc 2.13.2   # budowanie dla CloudCompare 2.13.2
```

Skrypt pakuje zbudowane `QGUGIK_MESH_PLUGIN.dll` i `.pdb` do pliku ZIP w folderze `dist/`
(ignorowanym przez git), osobnego dla każdej wersji CloudCompare:

```
dist/gugik_mesh_plugin-<WERSJA>-cc2.14.0.zip
dist/gugik_mesh_plugin-<WERSJA>-cc2.13.2.zip
```

Oba pliki leżą bezpośrednio w archiwum, bez podfolderów: użytkownik kopiuje je do folderu
`plugins` CloudCompare, zob. [Instalacja](../user-guide/installation.md).

Wersja w nazwie pliku jest odczytywana z zasobu wersji zbudowanego DLL, więc zawsze odpowiada
zawartości paczki. Jeśli `project()` w `CMakeLists.txt` ma już inną wersję (DLL zbudowano
przed jej zmianą), skrypt wyświetla ostrzeżenie: przed pakowaniem trzeba ponownie uruchomić
`build.ps1`.
