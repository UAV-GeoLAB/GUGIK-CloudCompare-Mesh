# Przebieg pracy

Praca z wtyczką składa się z dwóch etapów:

1. **Przygotowanie przestrzeni roboczej** (raz dla danego zestawu danych). Wtyczka czyta
   raport GUGiK w formacie CSV, a modele kafli z plików ZIP (OBJ) zamienia na pliki BIN
   CloudCompare (są zapisywane w folderze `mesh_tiles`). Pliki BIN wczytują się znacznie 
   szybciej niż OBJ. Wynik (CSV i `mesh_tiles`) trafia do folderu zadeklarowanego przez
   użytkownika, nazywanego [**przestrzenią roboczą**](build-previews.md/#przestrzen-robocza) 
   (*workspace*).
2. **Praca w przestrzeni roboczej** (dowolnie wiele razy). Po otwarciu przestrzeni roboczej
   CloudCompare pokazuje dwa widoki 3D i tabelę kafli. Środkowy panel działa jak mapa 2D
   z zasięgami kafli pokolorowanymi według punktacji z raportu. Kafle wybrane na mapie lub
   w tabeli wczytują się do lewego widoku. Obejrzane kafle można oznaczać i komentować.

```mermaid
flowchart LR
    A["Raport GUGiK (CSV)<br>+ pliki ZIP z modelami"] --> B["Build fast mesh previews"]
    B --> C[("Przestrzeń robocza<br>CSV + pliki BIN")]
    C --> D["Open workspace"]
    D --> E["Przeglądanie<br>i wczytywanie kafli"]
    E --> F["Ocena kafli:<br>oznaczenia i komentarze"]
```

## Kroki

Wszystkie polecenia wtyczki są w menu **Plugins › GUGIK Mesh Analysis**.

| Krok | Polecenie | Wynik |
| --- | --- | --- |
| 1. [Przygotowanie danych](data.md) | | Raport CSV i pliki ZIP z modelami kafli |
| 2. [Budowanie szybkich podglądów](build-previews.md) | **Build fast mesh previews** | Przestrzeń robocza z plikami BIN |
| 3. [Otwarcie przestrzeni roboczej](open-workspace.md) | **Open workspace** | Mapa kafli, widok modeli i tabela kafli |
| 4. [Przeglądanie i wczytywanie kafli](load-tiles.md) | | Modele wybranych kafli w lewym widoku |
| 5. [Ocena kafli](review.md) | | Oznaczenia i komentarze zapisane w przestrzeni roboczej |

Kroki 1 i 2 wykonuje się raz dla danego raportu. Kroki 3-5 można powtarzać: oznaczenia
i komentarze są zapisywane na bieżąco i wracają przy kolejnym otwarciu przestrzeni roboczej.

Ustawienia wtyczki (**Plugins › GUGIK Mesh Analysis › Settings**) są opisane przy krokach,
których dotyczą.
