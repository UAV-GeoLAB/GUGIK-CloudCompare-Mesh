# 5. Ocena kafli

Podczas przeglądania kafle można oznaczać jako obejrzane i dodawać do nich komentarze.
Ocenia się je w oknie otwartej przestrzeni roboczej:

![Okno CloudCompare z otwartą przestrzenią roboczą](../../images/plugin-workspace-setup.png)

Na zrzucie ekranu kolorami zaznaczono: na czerwono widok z modelami wczytanych kafli, na
zielono mapę kafli, a na niebiesko panel **Tiles** z tabelą kafli.

## Oznaczanie obejrzanych kafli

Pole **Inspected** w tabeli oznacza kafel jako obejrzany. Każdy kafel ma to pole, także
kafel, którego nie da się wczytać.

???+ note "Uznanie kafla za obejrzany"
    
    Włączenie i wyświetlenie kafla **nie zaznacza** Inspected automatycznie. Tylko użytkownik
    może ręcznie zarządzać tą wartością w panelu **Tiles**.

## Komentarze

Kliknięcie komórki **Comment** otwiera okno z wielowierszowym polem tekstowym. **OK** zapisuje
komentarz; pusty tekst usuwa komentarz. W tabeli widać początek pierwszego wiersza
komentarza, a cały komentarz pokazuje się po najechaniu na komórkę kursorem.

???+ failure "Kolumna z komentarzami"

    Aby przejść do kolumny **Comment** (oraz pola Inspected) należy przesunąć zawartość zakładki **Tiles**
    w prawą stronę. Inicjalny widok przedstawia pierwsze kolumny aktywnego pliku CSV.

![Okno komentarza do kafla](../../images/review-comment.png){width=40% style="display: block; margin: 0 auto;"}

## Zapisywanie

Oznaczenia i komentarze są zapisywane od razu po każdej zmianie do pliku `comments.csv`
w folderze przestrzeni roboczej. Po ponownym otwarciu przestrzeni roboczej wracają do tabeli.

Plik `comments.csv` jest wspólny dla wszystkich raportów przestrzeni roboczej: zmiana
**Active ranking** nie zmienia oznaczeń ani komentarzy. Plik można otworzyć np. w arkuszu
kalkulacyjnym. Ma kolumny:

| Kolumna | Zawartość |
| --- | --- |
| `Kafel` | Identyfikator kafla, jak w raporcie |
| `Nazwa kafla` | Nazwa kafla, jak w raporcie |
| `inspected` | `1`: kafel obejrzany, `0`: nie |
| `comment` | Komentarz |

!!! warning "Edycja pliku comments.csv"

    Plik `comments.csv` można edytować poza CloudCompare, gdy przestrzeń robocza nie jest
    otwarta. Wtyczka zapisuje plik ponownie przy każdej zmianie, więc zmiany wprowadzone
    w trakcie pracy z przestrzenią roboczą zostaną nadpisane. Dodatkowe kolumny dodane do
    pliku nie są zachowywane.

Jeśli zapis się nie powiedzie, wtyczka wyświetla ostrzeżenie. Zmiana zostaje w tabeli,
a plik jest zapisywany ponownie przy następnej zmianie.
