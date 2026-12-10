# 2. Budowanie szybkich podglądów

Polecenie **Plugins › GUGIK Mesh Analysis › Build fast mesh previews** zamienia modele kafli
z plików ZIP (OBJ) na pliki BIN CloudCompare i zapisuje je w przestrzeni roboczej. Ten krok
wykonuje się raz dla danego raportu. Przy dużej liczbie kafli może trwać długo.

## Opcje

<!-- TODO screenshot: images/build-previews-options.png
     The "Build fast previews" options dialog with both paths filled in.
     When the file is in docs/images, replace this comment with:
     ![Okno opcji Build fast previews](../../images/build-previews-options.png)
-->

| Opcja | Opis |
| --- | --- |
| **Input data CSV** | [Raport GUGiK](data.md) z listą kafli |
| **Output workspace location** | Folder przestrzeni roboczej. Musi istnieć: najlepiej utworzyć pusty folder dla danego zestawu danych |
| **Minimum score value** | Gdy zaznaczone: tylko kafle z punktacją równą tej wartości lub wyższą |
| **Max number of CSV rows** | Gdy zaznaczone: tylko tyle pierwszych kafli z raportu (po filtrze punktacji) |
| **Force BIN files overwrite** | Gdy zaznaczone: kafle z istniejącym plikiem BIN są konwertowane ponownie. Gdy nie: są pomijane |

Ostatnio użyte wartości są zapamiętywane.

Opcje **Minimum score value** i **Max number of CSV rows** pozwalają zacząć od części kafli,
np. tych z najwyższą punktacją. Pozostałe kafle można przekonwertować później: ponownie tym
poleceniem albo [na bieżąco](load-tiles.md#konwersja-na-biezaco) przy ich wczytywaniu.

!!! note "Kilka raportów w jednej przestrzeni roboczej"

    Do jednej przestrzeni roboczej można zaimportować kilka raportów (np. różne rankingi tych
    samych kafli). Wszystkie muszą jednak zawierać ten sam zestaw kafli. Raport z innym
    zestawem kafli zostanie odrzucony z komunikatem o różnicach. Między raportami przełącza
    się w [przestrzeni roboczej](open-workspace.md#panel-tiles) (**Active ranking**).

## Postęp konwersji

Po zatwierdzeniu opcji okno postępu pokazuje procent wykonania, czas, który upłynął,
szacowany czas do końca oraz dziennik konwersji. Do zakończenia konwersji główne okno
CloudCompare jest zablokowane.

<!-- TODO screenshot: images/build-previews-progress.png
     The "Build fast previews" progress dialog during a conversion (progress bar and log).
     When the file is in docs/images, replace this comment with:
     ![Okno postępu Build fast previews](../../images/build-previews-progress.png)
-->

- **Abort** (lub ++esc++, lub zamknięcie okna) przerywa konwersję. Kafle już
  przekonwertowane zostają zachowane.
- Po zakończeniu przycisk zmienia się na **Close**.

Każdy plik ZIP jest rozpakowywany do folderu tymczasowego i konwertowany przez osobny proces
CloudCompare działający w tle. Kilka plików ZIP może być konwertowanych jednocześnie, zob.
[ustawienia](#ustawienia).

## Przestrzeń robocza

Po konwersji folder przestrzeni roboczej zawiera:

```
<przestrzeń robocza>/
├── 03_Jakosc_kafli.csv    kopia raportu (jedna na każdy zaimportowany raport)
├── comments.csv           oznaczenia i komentarze (tworzony przy pierwszym otwarciu)
└── mesh_tiles/
    ├── 6712_5810.bin      jeden plik BIN na każdy plik OBJ
    └── ...
```

Wszystkie pliki BIN przestrzeni roboczej mają wspólne przesunięcie współrzędnych
(*global shift*): środek zasięgu wszystkich kafli z raportu. Dzięki temu sąsiednie kafle
wczytane razem do jednego widoku stykają się ze sobą.

## Ustawienia

W **Plugins › GUGIK Mesh Analysis › Settings**, w grupie **Fast previews**:

| Ustawienie | Opis |
| --- | --- |
| **Parallel processing** | Konwersja kilku plików ZIP jednocześnie. Gdy wyłączone: po jednym |
| **Number of processes** | Liczba jednocześnie działających procesów CloudCompare |

Domyślna liczba procesów to połowa rdzeni logicznych procesora, od 2 do 4. Konwersja dużego
kafla może zająć kilka GB pamięci, więc przy mniejszej ilości pamięci RAM warto ją zmniejszyć.
Zmiana ustawień obowiązuje od następnej konwersji.
