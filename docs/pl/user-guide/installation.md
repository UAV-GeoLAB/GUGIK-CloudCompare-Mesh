# Instalacja

Przed instalacją wtyczki zainstaluj **CloudCompare 2.14.0** albo **2.13.2** (zob.
[Wymagania](requirements.md)).

## Pobieranie

Gotowe paczki ZIP z wtyczką są dostępne na stronie
[wydań projektu w serwisie GitHub](https://github.com/UAV-GeoLAB/GUGIK-CloudCompare-Mesh/releases).
Nazwa pliku zawiera wersję wtyczki i wersję CloudCompare, dla której jest zbudowana. Pobierz
z sekcji **Assets** najnowszego wydania plik dla **swojej** wersji CloudCompare:

```
gugik_mesh_plugin-<wersja>-cc2.14.0.zip    dla CloudCompare 2.14.0
gugik_mesh_plugin-<wersja>-cc2.13.2.zip    dla CloudCompare 2.13.2
```

Wtyczka zbudowana dla jednej wersji CloudCompare nie wczyta się w drugiej.

Rozpakuj archiwum do dowolnego folderu.

## Pliki wtyczki

Archiwum zawiera dwa pliki:

| Plik | Opis |
| --- | --- |
| `QGUGIK_MESH_PLUGIN.dll` | Wtyczka |
| `QGUGIK_MESH_PLUGIN.pdb` | Symbole debugowania (opcjonalny, przydatny przy zgłaszaniu błędów) |

## Kopiowanie plików

1. Zamknij CloudCompare. Działający program blokuje plik wtyczki.
2. Skopiuj `QGUGIK_MESH_PLUGIN.dll` i `QGUGIK_MESH_PLUGIN.pdb` do folderu `plugins`
   w folderze CloudCompare. Dla instalatora domyślnie jest to:

    ```
    C:\Program Files\CloudCompare\plugins
    ```

    Zapis w `C:\Program Files` wymaga uprawnień administratora. Dla wersji z archiwum jest to
    podfolder `plugins` w folderze, do którego je rozpakowano.

3. Uruchom CloudCompare. Wtyczka pojawi się w menu **Plugins** jako **GUGIK Mesh Analysis**.
    Informacje o wtyczce można też znaleźć w menu **Help/About plugins ...**.

## Odinstalowanie

Zamknij CloudCompare i usuń oba pliki z folderu `plugins`.
