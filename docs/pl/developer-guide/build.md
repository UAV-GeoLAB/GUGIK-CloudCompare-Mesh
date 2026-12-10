# Budowanie

Przed budowaniem zainstaluj narzędzia opisane w [Zależnościach](dependencies.md).
Budowanie obsługują skrypty PowerShell z folderu `scripts/`.

## W skrócie

```powershell
git clone https://github.com/UAV-GeoLAB/GUGIK-CloudCompare-Mesh.git
cd GUGIK-CloudCompare-Mesh

.\scripts\bootstrap.ps1   # raz: Qt 5.15.2, źródła CloudCompare, dowiązania wtyczek
.\scripts\build.ps1       # konfiguracja CMake i budowanie DLL wtyczki
.\scripts\install.ps1     # kopiowanie DLL do zainstalowanego CloudCompare
```

## 1. Przygotowanie: bootstrap.ps1

Skrypt uruchamia się raz po sklonowaniu repozytorium. Można go uruchamiać ponownie: kroki już
wykonane są pomijane.

1. Instaluje Qt 5.15.2 (`msvc2019_64`) narzędziem aqtinstall, uruchamianym z osobnego
   środowiska Pythona w `.tools/aqt-venv`.
2. Inicjuje submoduł `3rdparty/CloudCompare` i w nim tylko submoduł CCCoreLib. Opcja
   `--recursive` przy klonowaniu nie jest więc potrzebna.
3. Dowiązuje każdy folder wtyczki z `plugins/` (folder z plikiem `CMakeLists.txt`) do
   `3rdparty/CloudCompare/plugins/private/` jako *directory junction* (bez uprawnień
   administratora). CloudCompare automatycznie dodaje do budowania wszystkie foldery
   z `plugins/private/`.

## 2. Konfiguracja i budowanie: build.ps1

```powershell
.\scripts\build.ps1          # konfiguracja i budowanie
.\scripts\build.ps1 -Clean   # najpierw usuwa folder build/
```

1. Uruchamia `configure.ps1` (zob. [niżej](#konfiguracja-configureps1)).
2. Sprawdza, czy używany kompilator to v141 (14.16). Jeśli nie, przerywa budowanie.
3. Buduje tylko wtyczki i biblioteki CloudCompare, z którymi są linkowane (bez
   `CloudCompare.exe`).

Wynik:

```
build/plugins/private/qGugikMesh/QGUGIK_MESH_PLUGIN.dll
build/plugins/private/qGugikMesh/QGUGIK_MESH_PLUGIN.pdb
```

Konfiguracja budowania to `RelWithDebInfo`: biblioteka uruchomieniowa *release* (`/MD`), jak
w CloudCompare, oraz plik PDB z symbolami do debugowania.

### Konfiguracja: configure.ps1

Wywoływany przez `build.ps1`; można go uruchomić osobno.

1. Ustawia środowisko kompilatora MSVC x64 w wersji 14.16 (`vcvarsall.bat`), chyba że
   kompilator `cl.exe` jest już dostępny w `PATH`.
2. Uruchamia CMake na drzewie źródeł `3rdparty/CloudCompare` z generatorem Ninja, do folderu
   `build/`. Włącza opcję CMake każdej wtyczki z `plugins/` (wtyczki CloudCompare są domyślnie
   wyłączone), dla qGugikMesh: `PLUGIN_GUGIK_MESH`.
3. Kopiuje `build/compile_commands.json` do katalogu głównego repozytorium, zamieniając ścieżki
   dowiązań na rzeczywiste ścieżki w `plugins/`. Dzięki temu clangd podpowiada składnię
   w edytowanych plikach.

`configure.ps1` trzeba uruchomić ponownie po dodaniu lub usunięciu plików źródłowych albo
wtyczek. Samo budowanie też ponawia konfigurację CMake, ale tylko ten skrypt odświeża kopię
`compile_commands.json`.

!!! tip "Konfiguracja tylko dla edytora"

    Bez narzędzi v141 można skonfigurować projekt nowszym kompilatorem, np.
    `.\scripts\configure.ps1 -VcVarsVer 14.44`. Wystarczy to do podpowiedzi składni (clangd),
    ale tak zbudowanej wtyczki nie należy wczytywać do CloudCompare.

### Kontrole w CMake

`plugins/qGugikMesh/CMakeLists.txt` przerywa konfigurację, gdy ustawienia nie pasują do
oficjalnego CloudCompare 2.13.2:

| Kontrola | Skutek |
| --- | --- |
| Kompilator inny niż MSVC x64 | Błąd |
| MSVC nowszy niż v141 | Ostrzeżenie |
| Qt spoza serii 5.15 | Błąd |
| Qt 5.15, ale nie 5.15.2 | Informacja: nie używaj API Qt dodanego po 5.15.2 |
| `CCCORELIB_SCALAR_DOUBLE` włączone | Błąd: oficjalny CloudCompare używa `float` |

### Wersja wtyczki

Numer wersji jest ustawiony w jednym miejscu: w `project()` w
`plugins/qGugikMesh/CMakeLists.txt`. Z niego powstają `info.json` (metadane wtyczki
w CloudCompare) oraz zasób wersji Windows (zakładka **Szczegóły** we właściwościach pliku DLL).

## 3. Instalacja: install.ps1

```powershell
.\scripts\install.ps1           # kopiuje DLL i PDB do CloudCompare
.\scripts\install.ps1 -Remove   # usuwa wtyczkę z CloudCompare
```

Skrypt kopiuje `QGUGIK_MESH_PLUGIN.dll` i `.pdb` z folderu `build/` do folderu `plugins`
zainstalowanego CloudCompare (domyślnie `C:\Program Files\CloudCompare`, inny wskazuje
zmienna `GUGIK_CC_DIR`).

- Zapis w `C:\Program Files` wymaga uprawnień administratora: uruchomiony bez nich, skrypt
  sam prosi o nie (okno UAC) i pokazuje wynik w bieżącym oknie.
- CloudCompare musi być zamknięty, bo blokuje plik wtyczki.
- Przed kopiowaniem skrypt sprawdza, czy wskazany CloudCompare używa Qt 5.15.

## 4. Paczka do dystrybucji: package.ps1

```powershell
.\scripts\package.ps1
```

Skrypt pakuje zbudowane `QGUGIK_MESH_PLUGIN.dll` i `.pdb` do pliku ZIP w folderze `dist/`
(ignorowanym przez git):

```
dist/gugik_mesh_plugin-<WERSJA>-cc2.13.2.zip
```

Oba pliki leżą bezpośrednio w archiwum, bez podfolderów: użytkownik kopiuje je do folderu
`plugins` CloudCompare, zob. [Instalacja](../user-guide/installation.md).

Wersja w nazwie pliku jest odczytywana z zasobu wersji zbudowanego DLL, więc zawsze odpowiada
zawartości paczki. Jeśli `project()` w `CMakeLists.txt` ma już inną wersję (DLL zbudowano
przed jej zmianą), skrypt wyświetla ostrzeżenie: przed pakowaniem trzeba ponownie uruchomić
`build.ps1`.
