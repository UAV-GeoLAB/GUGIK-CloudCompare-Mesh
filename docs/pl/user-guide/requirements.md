# Wymagania

## System

- Windows, wersja 64-bitowa.

## CloudCompare 2.14.0 lub 2.13.2

Wtyczka jest budowana dla dwóch oficjalnych wersji CloudCompare dla Windows (64-bit):

| CloudCompare | Qt | Paczka wtyczki |
| --- | --- | --- |
| **2.14.0** (aktualna) | 6.8.3 | `gugik_mesh_plugin-<wersja>-cc2.14.0.zip` |
| 2.13.2 | 5.15.2 | `gugik_mesh_plugin-<wersja>-cc2.13.2.zip` |

Każda paczka pasuje dokładnie do jednej wersji: w innej wersji CloudCompare wtyczka może się
nie wczytać. Jeśli dopiero instalujesz CloudCompare, wybierz wersję 2.14.0.

!!! warning "Nie używaj wersji beta"

    Na stronie CloudCompare bywają też wersje testowe (*beta*, *alpha*). Wtyczka nie jest dla
    nich zbudowana i może się w nich nie wczytać. Pobierz wersję stabilną.

### Pobieranie

CloudCompare pobierzesz ze strony [cloudcompare.org/release](https://www.cloudcompare.org/release/),
z sekcji wersji stabilnej (*Latest stable release*); starsze wersje są w archiwum wydań na tej
samej stronie. Do wyboru są dwie wersje:

| Wersja | Plik | Uwagi |
| --- | --- | --- |
| Instalator (zalecana) | `CloudCompare_v<wersja>_setup_x64.exe` | Instaluje program razem ze wszystkimi wtyczkami |
| Archiwum | `CloudCompare_v<wersja>_bin_x64.7z` | Wersja przenośna, bez instalacji |

### Instalacja CloudCompare

=== "Instalator (zalecana)"

    Uruchom `CloudCompare_v<wersja>_setup_x64.exe` i postępuj zgodnie z instrukcjami
    instalatora. Domyślny folder instalacji to:

    ```
    C:\Program Files\CloudCompare
    ```

=== "Archiwum"

    1. Rozpakuj `CloudCompare_v<wersja>_bin_x64.7z` (format 7z, np. programem
       [7-Zip](https://www.7-zip.org/)) do wybranego folderu. Nie rozpakowuj go na starszą
       wersję CloudCompare: usuń ją wcześniej.
    2. Jeśli program się nie uruchamia, zainstaluj
       [Microsoft Visual C++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe).
    3. Uruchom `CloudCompare.exe` z rozpakowanego folderu.

    Przy [instalacji wtyczki](installation.md) pliki kopiuje się wtedy do podfolderu `plugins`
    w tym folderze.

### Sprawdzenie wersji

Wersję zainstalowanego programu pokazuje okno **Help › About ...** w CloudCompare (na
zrzucie: wersja 2.13.2):

![Okno Help › About w CloudCompare 2.13.2](../images/cloudcompare-about.png)

Sprawdź w nim dwa wiersze pod nazwą programu:

| Wiersz | CloudCompare 2.14.0 | CloudCompare 2.13.2 |
| --- | --- | --- |
| `Version: ...` | **2.14.0** i **Windows 64-bit** | **2.13.2** i **Windows 64-bit** |
| `Compiled with MSVC ... and Qt ...` | `MSVC 1944` i **Qt 6.8.3** | `MSVC 1916` i **Qt 5.15.2** |

Wybierz paczkę wtyczki dla tej wersji CloudCompare. Jeśli CloudCompare używa innej wersji Qt
niż podana w tabeli, wtyczka może się nie wczytać, nawet gdy numer wersji CloudCompare się
zgadza.
