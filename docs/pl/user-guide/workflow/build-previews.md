# 2. Budowanie szybkich podglądów

Polecenie **Plugins › GUGIK Mesh Analysis › Build fast mesh previews** zamienia modele kafli
z plików ZIP (OBJ) na pliki BIN CloudCompare i zapisuje je w przestrzeni roboczej. Ten krok
wykonuje się raz dla danego raportu. Przy dużej liczbie kafli może trwać długo.

## Opcje

![Okno opcji Build fast previews](../../images/build-previews-options.png){width=40% style="display: block; margin: 0 auto;"}

| Opcja | Opis |
| --- | --- |
| **Input data CSV** | [Raport GUGiK](data.md) z listą kafli |
| **Input ZIP directory** | Opcjonalnie: folder ze wszystkimi plikami ZIP kafli, gdy nie leżą tam, gdzie wskazuje raport (zob. niżej). Puste pole: ścieżki z kolumny `Ścieżka źródłowa` raportu |
| **Output workspace location** | Folder przestrzeni roboczej. Musi istnieć: najlepiej utworzyć pusty folder dla danego zestawu danych |
| **Minimum score value** | Gdy zaznaczone: tylko kafle z punktacją równą tej wartości lub wyższą |
| **Max number of CSV rows** | Gdy zaznaczone: tylko tyle pierwszych kafli z raportu (po filtrze punktacji) |
| **Force BIN files overwrite** | Gdy zaznaczone: kafle z istniejącym plikiem BIN są konwertowane ponownie. Gdy nie: są pomijane |

Ostatnio użyte wartości są zapamiętywane.

Opcje **Minimum score value** i **Max number of CSV rows** pozwalają zacząć od części kafli,
np. tych z najwyższą punktacją. Pozostałe kafle można przekonwertować później: ponownie tą 
samą funkcją albo [na bieżąco](load-tiles.md#konwersja-na-biezaco) przy ich wczytywaniu.

### Pliki ZIP w innym folderze

Raport zawiera pełną ścieżkę każdego pliku ZIP (kolumna `Ścieżka źródłowa`), zwykle z komputera,
na którym go utworzono, np. `F:\KONTROLA\...\Modele3D_1992_OBJ\6712_5810.zip`. Jeśli pliki ZIP
są w innym miejscu, wskaż folder z nimi w polu **Input ZIP directory**. Wtyczka bierze z raportu
tylko nazwę pliku (`6712_5810.zip`) i szuka go w tym folderze. Plików nie trzeba nigdzie
przenosić ani kopiować: raport, pliki ZIP i przestrzeń robocza mogą leżeć w trzech różnych
miejscach.

- Wszystkie pliki ZIP z raportu muszą być bezpośrednio w tym folderze (bez podfolderów).
- Jeśli raport zawiera dwa różne pliki ZIP o tej samej nazwie (z różnych folderów), wtyczka
  odrzuca taki raport, bo w jednym folderze nie mogą leżeć oba.
- Wybrany folder jest zapamiętywany w przestrzeni roboczej (plik `workspace.json`) i używany
  także po jej [otwarciu](open-workspace.md), przy [konwersji na bieżąco](load-tiles.md#konwersja-na-biezaco).
  Obowiązuje wybór z ostatniego uruchomienia *Build fast previews* dla tej przestrzeni roboczej:
  puste pole przywraca ścieżki z raportu.

!!! note "Kilka raportów w jednej przestrzeni roboczej"

    W obrębie jednej przestrzeni roboczej można wyświetlić kilka raportów (np. różne rankingi
    tych samych kafli). Każdy nowy plik CSV **należy** wczytywać z wykorzystaniem *Build fast
    previews*. Wszystkie dodawane raporty muszą zawierać ten sam zestaw kafli. Plik z niezgodnym
    zestawem zostanie odrzucony z komunikatem o różnicach. Między raportami przełącza
    się w [przestrzeni roboczej](open-workspace.md#panel-tiles) (**Active ranking**).

!!! failure "Kopiowanie plików"

    Nie należy ręcznie kopiować raportów CSV do folderu przestrzeni roboczej.

## Postęp konwersji

Po zatwierdzeniu opcji okno postępu pokazuje procent wykonania, czas, który upłynął,
szacowany czas do końca oraz dziennik konwersji. Do zakończenia konwersji główne okno
CloudCompare jest zablokowane.

![Okno postępu Build fast previews](../../images/build-previews-progress.png){width=40% style="display: block; margin: 0 auto;"}

- **Abort** (lub ++esc++, lub zamknięcie okna) przerywa konwersję. Kafle już
  przekonwertowane zostają zachowane.
- Po zakończeniu przycisk zmienia się na **Close**.

???+ note "Zamknięcie okna"

    Naciśnięcie przycisku ++x++ w trakcie konwersji przerywa proces. Dopiero ponowne
    kliknięcie umożliwia zamknięcie okna *Build fast previews*.

Każdy plik ZIP jest rozpakowywany do folderu tymczasowego i konwertowany przez osobny proces
CloudCompare działający w tle. Kilka plików ZIP może być konwertowanych jednocześnie, zob.
[ustawienia](#ustawienia).

## Przestrzeń robocza

Po konwersji folder przestrzeni roboczej zawiera:

```
<przestrzeń robocza>/
├── 03_Jakosc_kafli.csv    kopia raportu (jedna na każdy zaimportowany raport)
├── comments.csv           oznaczenia i komentarze (tworzony przy pierwszym otwarciu)
├── workspace.json         folder z plikami ZIP (tylko gdy wybrano Input ZIP directory)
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
