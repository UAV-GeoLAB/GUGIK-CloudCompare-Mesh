# 4. Przeglądanie i wczytywanie kafli

Modele kafli wczytuje się do lewego widoku. Można wczytać kilka kafli naraz: są one
wyświetlane razem i stykają się ze sobą. Wczytane kafle mają obrys na mapie w środkowym panelu
i zaznaczone pole **Load** w tabeli.

## Wczytywanie z tabeli

Zaznaczenie pola **Load** w wierszu kafla wczytuje jego model, a odznaczenie usuwa go
z widoku.

Kliknięcie kafla na mapie w prawym widoku nie wczytuje go, tylko zaznacza jego wiersz
w tabeli. Podobnie samo zaznaczenie wiersza w tabeli niczego nie wczytuje.


![Kafle wczytane z tabeli](../../images/load-tiles-table.png)

## Wczytywanie przez zaznaczenie na mapie

Przycisk **Load tiles by selection** włącza tryb zaznaczania na mapie (ponowne kliknięcie
go wyłącza). W tym trybie:

- przeciągnięcie prostokąta lewym przyciskiem myszy wczytuje kafle, których dotyka,
  i usuwa z widoku pozostałe,
- po zaznaczeniu grupy obiektów można dodawać kolejne grupy poprzez jednoczesne przytrzymanie
  ++shift++ i zaznaczenie oczekiwanych kafli,
- mapę przesuwa się prawym przyciskiem myszy.

![Zaznaczanie kafli prostokątem na mapie](../../images/load-tiles-selection.png)

Jeśli zaznaczenie obejmuje więcej kafli niż próg z ustawień (domyślnie 10, wliczając kafle do
konwersji), wtyczka pyta o potwierdzenie. Domyślną odpowiedzią jest **No**, bo tak duże
zaznaczenie bywa pomyłką.

## Usuwanie kafli z widoku

- Odznaczenie pola **Load** usuwa jeden kafel.
- Przycisk **Clear view** usuwa wszystkie wczytane kafle: modele, obrysy na mapie
  i zaznaczenia w tabeli.

## Konwersja na bieżąco

Kafel, który nie ma jeszcze pliku BIN (np. pominięty filtrem przy
[budowaniu szybkich podglądów](build-previews.md)), ale ma dostępny plik ZIP, jest
konwertowany przy próbie wczytania. Przed konwersją wtyczka pyta o zgodę. Pole
**Do not ask again** wyłącza to pytanie. Konwersja pokazuje to samo okno postępu co
**Build fast mesh previews**, a po jej zakończeniu kafle są wczytywane.

## Ustawienia

W **Plugins › GUGIK Mesh Analysis › Settings**, w grupie **Workspace**:

| Ustawienie | Opis |
| --- | --- |
| **Confirm loading by selection above (tiles)** | Liczba kafli, powyżej której **Load tiles by selection** pyta o potwierdzenie |

Konwersja na bieżąco używa ustawień z grupy **Fast previews**, zob.
[Budowanie szybkich podglądów](build-previews.md#ustawienia).
