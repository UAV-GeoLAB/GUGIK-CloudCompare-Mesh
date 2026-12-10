# Wymagania

## System

- Windows, wersja 64-bitowa.

## CloudCompare 2.13.2

Wtyczka jest zbudowana dla oficjalnej wersji **CloudCompare 2.13.2** („Kharkiv”) dla Windows
(64-bit, Qt 5.15). Musi być zainstalowana dokładnie ta wersja: w innych wersjach CloudCompare
wtyczka może się nie wczytać.

!!! warning "Nie używaj wersji beta"

    Na stronie CloudCompare jest też wersja **2.14.beta**. Wtyczka nie jest dla niej zbudowana
    i może się w niej nie wczytać. Pobierz wersję stabilną 2.13.2.

### Pobieranie

CloudCompare pobierzesz ze strony [cloudcompare.org/release](https://www.cloudcompare.org/release/),
z sekcji wersji stabilnej (*Latest stable release: 2.13.2*). Do wyboru są dwie wersje:

| Wersja | Plik | Uwagi |
| --- | --- | --- |
| Instalator (zalecana) | `CloudCompare_v2.13.2_setup_x64.exe` | Instaluje program razem ze wszystkimi wtyczkami |
| Archiwum | `CloudCompare_v2.13.2_bin_x64.7z` | Wersja przenośna, bez instalacji |

### Instalacja CloudCompare

=== "Instalator (zalecana)"

    Uruchom `CloudCompare_v2.13.2_setup_x64.exe` i postępuj zgodnie z instrukcjami
    instalatora. Domyślny folder instalacji to:

    ```
    C:\Program Files\CloudCompare
    ```

=== "Archiwum"

    1. Rozpakuj `CloudCompare_v2.13.2_bin_x64.7z` (format 7z, np. programem
       [7-Zip](https://www.7-zip.org/)) do wybranego folderu. Nie rozpakowuj go na starszą
       wersję CloudCompare: usuń ją wcześniej.
    2. Jeśli program się nie uruchamia, zainstaluj
       [Microsoft Visual C++ Redistributable](https://aka.ms/vs/16/release/vc_redist.x64.exe).
    3. Uruchom `CloudCompare.exe` z rozpakowanego folderu.

    Przy [instalacji wtyczki](installation.md) pliki kopiuje się wtedy do podfolderu `plugins`
    w tym folderze.

### Sprawdzenie wersji

Wersję zainstalowanego programu pokazuje okno **Help › About ...** w CloudCompare:

![Okno Help › About w CloudCompare 2.13.2](../images/cloudcompare-about.png)

Sprawdź w nim dwa wiersze pod nazwą programu:

| Wiersz | Wymagana wartość |
| --- | --- |
| `Version: 2.13.2 (Kharkiv - Jul 6 2024) [Windows 64-bit]` | **2.13.2** i **Windows 64-bit** |
| `Compiled with MSVC 1916 and Qt 5.15.2` | **Qt 5.15.2** |

Wtyczka jest zbudowana z Qt 5.15.2. Jeśli CloudCompare używa innej wersji Qt, wtyczka może
się nie wczytać, nawet gdy numer wersji CloudCompare się zgadza.
