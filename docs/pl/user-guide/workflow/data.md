# 1. Przygotowanie danych

Wtyczka potrzebuje dwóch rodzajów danych:

- **raportu GUGiK w formacie CSV**: listy kafli z ich zasięgiem i punktacją,
- **plików ZIP z modelami kafli** (OBJ), wskazanych w tym raporcie.

## Raport CSV

Raporty GUGiK (np. `03_Jakosc_kafli.csv`, `04_Styki_kafli.csv`) to rankingi kafli: każdy
wiersz opisuje jeden kafel i jego punktację. Wtyczka oczekuje pliku:

- z polami rozdzielonymi średnikiem (`;`),
- w kodowaniu UTF-8,
- z nagłówkiem w pierwszym wierszu.

???+ note "Przykładowy szablon pliku"

    Poniżej zamieszczono przykładową minimalną zawartość pliku CSV:

    ```toml
    "Kafel";"Nazwa kafla";"Ścieżka źródłowa";"X min. [m]";"X maks. [m]";"Y min. [m]";"Y maks. [m]";"Punkty"
    "zip://<sciezka-do-pliku-1>.zip|1111_1111.obj";"1111_1111.obj";"<sciezka-do-pliku-1>.zip";"503547";"503752";"685487";"685694";"200"
    "zip://<sciezka-do-pliku-2>.zip|2222_2222.obj";"2222_2222.obj";"<sciezka-do-pliku-2>.zip";"503947";"504152";"684087";"684292";"100"
    "zip://<sciezka-do-pliku-3>.zip|3333_3333.obj";"3333_3333.obj";"<sciezka-do-pliku-3>.zip";"503947";"504152";"683886";"684092";"0"
    ```

Kolumny są rozpoznawane po nazwach w nagłówku (wielkość liter nie ma znaczenia), więc ich
kolejność jest dowolna. Wymagane są kolumny:

| Kolumna | Zawartość |
| --- | --- |
| `Kafel` | Unikalny identyfikator kafla: plik ZIP i ścieżka pliku OBJ w nim |
| `Nazwa kafla` | Nazwa pliku OBJ, np. `6712_5810.obj` |
| `Ścieżka źródłowa` | Pełna ścieżka do pliku ZIP z modelem kafla |
| `X min. [m]` | Minimalny zasięg kafla w osi X (współrzędna wschodnia) |
| `X maks. [m]` | Maksymalny zasięg kafla w osi X (współrzędna wschodnia) |
| `Y min. [m]` | Minimalny zasięg kafla w osi Y (współrzędna północna) |
| `Y maks. [m]` | Maksymalny zasięg kafla w osi Y (współrzędna północna) |
| `Punkty` | Punktacja kafla |

Pozostałe kolumny raportu są opcjonalne. Wtyczka pokazuje je w tabeli kafli.

!!! note "Kiedy raport zostanie odrzucony"

    Wartości w kolumnie `Kafel` oraz nazwy plików w kolumnie `Nazwa kafla` (bez rozszerzenia)
    muszą być unikalne i niepuste, ponieważ od nich pochodzą nazwy plików BIN. Jeśli tak nie
    jest, wtyczka odrzuca cały plik. Pojedyncze wiersze, których nie da się odczytać (np. bez
    współrzędnych), są pomijane, a informacja o nich pojawia się w konsoli CloudCompare.

## Pliki ZIP z modelami

Każdy wiersz raportu wskazuje w kolumnie `Ścieżka źródłowa` plik ZIP z modelem kafla.
Pliki ZIP muszą być dostępne pod tymi ścieżkami (na dysku lokalnym lub sieciowym) w czasie
[budowania szybkich podglądów](build-previews.md). Jeden plik ZIP może zawierać kilka plików
OBJ, np. kolejne poziomy wysokości; każdy z nich jest osobnym kaflem.

Po zbudowaniu podglądów pliki ZIP nie są już potrzebne do przeglądania kafli. Są potrzebne
tylko do konwersji kafli, które nie mają jeszcze pliku BIN.
