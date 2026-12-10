# 3. Otwarcie przestrzeni roboczej

Polecenie **Plugins › GUGIK Mesh Analysis › Open workspace** pyta o folder przestrzeni
roboczej, czyli folder wskazany wcześniej jako **Output workspace location** przy
[budowaniu szybkich podglądów](build-previews.md). Wtyczka zapamiętuje ostatnio otwarty
folder.

!!! warning "Otwarte widoki 3D zostaną zamknięte"

    Otwarcie przestrzeni roboczej zamyka wszystkie widoki 3D CloudCompare i tworzy dwa nowe.
    Poprzednio otwarta przestrzeń robocza jest zastępowana nową.

Jeśli w przestrzeni roboczej jest kilka raportów CSV, otwiera się pierwszy w kolejności
alfabetycznej. Inny raport można wybrać później w panelu **Tiles** (**Active ranking**).

## Układ okna

![Okno CloudCompare z otwartą przestrzenią roboczą](../../images/plugin-workspace-setup.png)

| Część | Kolor na zrzucie | Zawartość |
| --- | --- | --- |
| Lewy widok | czerwony | Modele wczytanych kafli (na początku pusty) |
| Prawy widok | zielony | Mapa kafli: widok z góry, bez obrotu (tylko przesuwanie i powiększanie). Każdy kafel to prostokąt w kolorze zależnym od jego punktacji |
| Panel **Tiles** | niebieski | Tabela kafli i przyciski do ich wczytywania |

W drzewie obiektów (*DB Tree*) wtyczka tworzy dwie grupy: **Tile index** (mapa kafli
i obrysy wczytanych kafli) oraz **Loaded tiles** (modele wczytanych kafli).

### Kolory na mapie

Kolor kafla zależy od wartości z kolumny `Punkty` aktywnego raportu. Domyślnie mapa używa
względnej skali kolorów CloudCompare **Blue>Green>Yellow>Red**, rozciągniętej od najniższej
do najwyższej punktacji w raporcie. Kolory pokazują więc, jak kafel wypada na tle pozostałych
kafli tego raportu.

Wtyczka dodaje do CloudCompare także skalę bezwzględną **GUGiK Score (absolute)**, w której
kolory są przypisane do stałych wartości punktacji, niezależnie od raportu. Domyślnie:

| Punktacja | Kolor |
| --- | --- |
| 0 | zielony |
| 50 | żółty |
| 100 | czerwony |

Skalę mapy można zmienić w panelu **Properties** CloudCompare po zaznaczeniu mapy kafli
(**GUGIK tile index**) w drzewie obiektów. Progi i kolory skali bezwzględnej można zmienić
w ustawieniach (zob. [niżej](#ustawienia)).

## Panel Tiles

<!-- TODO screenshot: images/open-workspace-tiles-panel.png
     The "Tiles" panel: Active ranking, the two buttons and the table with a few loaded
     (checked) tiles and one tile with a comment.
     When the file is in docs/images, replace this comment with:
     ![Panel Tiles](../../images/open-workspace-tiles-panel.png)
-->

| Element | Opis |
| --- | --- |
| **Active ranking** | Raport CSV przestrzeni roboczej, z którego pochodzą punktacja, kolory mapy i kolumny tabeli |
| **Load tiles by selection** | Tryb wczytywania kafli zaznaczonych prostokątem na mapie, zob. [Przeglądanie i wczytywanie kafli](load-tiles.md#wczytywanie-przez-zaznaczenie-na-mapie) |
| **Clear view** | Usuwa z widoku wszystkie wczytane kafle |
| Tabela | Lista kafli. Kliknięcie nagłówka kolumny sortuje tabelę; domyślnie według punktacji, malejąco |

Kolumny tabeli:

| Kolumna | Opis |
| --- | --- |
| **Load** | Pole wyboru: kafel wczytany do lewego widoku |
| **Name** | Nazwa kafla (nazwa pliku OBJ bez rozszerzenia) |
| *kolumny raportu* | Kolumny z raportu CSV, w kolejności z pliku |
| **BIN** | Czy kafel ma już plik BIN w przestrzeni roboczej |
| **Inspected** | Pole wyboru: kafel obejrzany, zob. [Ocena kafli](review.md) |
| **Comment** | Komentarz do kafla, zob. [Ocena kafli](review.md) |

Kafle bez pliku BIN i bez dostępnego pliku ZIP są wyszarzone i nie można ich wczytać.

## Ustawienia

W **Plugins › GUGIK Mesh Analysis › Settings**, w grupie **Workspace**:

| Ustawienie | Opis |
| --- | --- |
| **Absolute score colorscale** | Progi i kolory skali **GUGiK Score (absolute)**. Przyciski **+** i **-** dodają i usuwają progi |
| **Show limited column set in table view** | Ukrywa w tabeli kolumny `Kafel`, zasięg kafla i `Ścieżka źródłowa` |
| **Check if ZIP files exist on workspace open** | Przy otwieraniu sprawdza, które kafle bez pliku BIN mają dostępny plik ZIP. Na dysku sieciowym może to trwać długo. Gdy wyłączone: wtyczka zakłada, że każdy plik ZIP istnieje |

Zmiany obowiązują od następnego otwarcia przestrzeni roboczej.
