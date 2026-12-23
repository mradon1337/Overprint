# Overprint

Strzelanka 5 na 5 z bombą, inspirowana CS2 i Valorantem. Unreal Engine 5.9, C++. Projekt w trakcie prac.

- mecz z botami i gra przez sieć (serwer 128 Hz, cofanie czasu przy trafieniach)
- ekonomia, sześć broni, smoke i flash, ładunek wyburzeniowy, niszczenie wybranych ścian
- duża mapa budowana z kodu, własne modele, materiały i światło

## Czego brakuje w tym repozytorium

Pliki z szablonów Unreal Engine (postacie Manny i Quinn, karabin, pistolet) nie są częścią repozytorium. Bez nich projekt się skompiluje, ale postacie i bronie się nie pokażą.
Skopiuj je z własnej instalacji silnika (`UE_5.9/Templates/TemplateResources`) do:

- `Content/Characters/Mannequins`
- `Content/Weapons/Pistol` i `Content/Weapons/Rifle`
- `Content/LevelPrototyping`
- `Content/Characters/Team` (własna zbroja, ale ciało pod nią to uproszczony manekin Epica; powstaje ze `Scripts/make_char.py`)
- `Scripts/manny_data.json` (wierzchołki manekina)

## Budowanie

Unreal Engine 5.9 i Visual Studio z kompilatorem MSVC 14.50. Otwórz `Overprint.uproject` albo użyj skryptów z folderu `Scripts` (ścieżki są ustawione pod jeden komputer).

## Gotowa gra

Wersje do uruchomienia (Windows, 64 bity) są w zakładce Releases. Rozpakuj ZIP i uruchom `Overprint.exe`.
