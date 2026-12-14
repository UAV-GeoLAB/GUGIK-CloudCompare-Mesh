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

Kolumny są rozpoznawane po nazwach w nagłówku (wielkość liter nie ma znaczenia), więc ich
kolejność jest dowolna. Wymagane są kolumny:

| Kolumna | Zawartość |
| --- | --- |
| `Kafel` | Unikalny identyfikator kafla: plik ZIP i ścieżka pliku OBJ w nim |
| `Nazwa kafla` | Nazwa pliku OBJ, np. `6712_5810.obj` |
| `Ścieżka źródłowa` | Pełna ścieżka do pliku ZIP z modelem kafla |
| `X min. [m]`, `X maks. [m]` | Zasięg kafla w osi X (współrzędna wschodnia) |
| `Y min. [m]`, `Y maks. [m]` | Zasięg kafla w osi Y (współrzędna północna) |
| `Punkty` | Punktacja kafla |

Pozostałe kolumny raportu są dozwolone. Wtyczka pokazuje je w tabeli kafli.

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
