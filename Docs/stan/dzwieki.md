# Dźwięki (24.12.2026)

Wszystkie dźwięki poza krokami i lądowaniem powstają w kodzie (`OPSound.cpp`). Kroki z syntezy użytkownik odrzucił trzy razy
(„fatalne”, „zbyt dudniące”, „fatalne”), więc są z nagrań; po odsłuchu na stronie: „te są lepsze”.

## Źródło kroków
Autor: sturmankin, freesound.org, licencja **CC0** (wolno używać i publikować, także komercyjnie). Pobrane pliki do odsłuchu w wysokiej jakości (OGG):

| Podłoże | Nagranie | Adres |
| --- | --- | --- |
| 0 bruk | paving_17c_boots_run | https://freesound.org/people/sturmankin/sounds/273116/ |
| 1 płyty, beton, terakota | concrete_18c_trekkingboots_run | https://freesound.org/people/sturmankin/sounds/272302/ |
| 2 deski, skrzynie | wood_18c_trekkingboots_run | https://freesound.org/people/sturmankin/sounds/273409/ |

## Jak działa
- `Scripts/make_steps.py` tnie nagrania na pojedyncze kroki, wybiera po 6 na nogę i podłoże, wyrównuje głośność i ucina bas poniżej ok. 120 Hz.
  Lądowanie to dwa kroki naraz, trochę niżej. Wynik: `Content/Sounds/kroki.bin` (45 dźwięków, 1,2 MB), w paczce w pliku pak (`DirectoriesToAlwaysStageAsUFS`).
- `AOPCharacter::TickFootSounds` wybiera podłoże (`OPDress::StepFloor`, na skrzyniach zawsze deski), nogę na zmianę i kolejny wariant bez powtórki pod rząd.
- Podgląd: `-OPSoundLog` wypisuje `OPSTEP` z podłożem, nogą i wariantem.
