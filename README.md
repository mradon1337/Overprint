# Overprint

Strzelanka 5 na 5 z bombą, inspirowana CS2 i Valorantem. Unreal Engine 5.9, C++. Projekt w trakcie prac.

- mecz z botami i gra przez sieć (serwer 128 Hz, cofanie czasu przy trafieniach)
- ekonomia, sześć broni, smoke i flash, ładunek wyburzeniowy, niszczenie wybranych ścian
- duża mapa budowana z kodu, własne modele, materiały i światło

## Czego brakuje w tym repozytorium

Pliki należące do Epic Games nie są tu publikowane. Bez nich projekt się skompiluje, ale postacie i bronie się nie pokażą.
Skopiuj je z własnej instalacji silnika (`UE_5.9/Templates/TemplateResources`) do:

- `Content/Characters/Mannequins`
- `Content/Weapons/Pistol` i `Content/Weapons/Rifle`
- `Content/LevelPrototyping`

## Budowanie

Unreal Engine 5.9 i Visual Studio z kompilatorem MSVC 14.50. Otwórz `Overprint.uproject` albo użyj skryptów z folderu `Scripts` (ścieżki są ustawione pod jeden komputer).
