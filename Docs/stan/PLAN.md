# Stan i plan (22.12.2026, ok. 19:00)

Zacznij tutaj. Szczegóły obszarów są w tym folderze (`siec.md`, `mapa.md`, `postacie.md`, `ustawienia.md`, `swiatlo.md`, `efekty.md`, `znaki.md`). Wtyczka do edytora: `../unreal-mcp.md`.

## Gałęzie
| Gałąź | Kopia robocza | Stan |
| --- | --- | --- |
| `main` | `D:\Overprint` (zwykle otwarta jest `scalanie`) | ostatnia wersja wydana graczowi |
| `scalanie` | `D:\Overprint` | tu trafia wszystko sprawdzone; potem paczka, `Dist`, `main`, GitHub |
| `detale` | `Saved/Wk_ubranie` | runda 3 przyjęta: sceny ustawiane ręcznie z tabel (`OPDressScenes_*.inc`), dziedziniec A bardzo dobry, uliczka do rynku po drobnych poprawkach. Potem scalić i robić kolejne miejsca tą metodą (dwóch wykonawców: strona A i strona B) |
| `postacie` | `Saved/Wk_postacie` | w toku: własne postacie i bronie. NIE scalać przed spełnieniem warunków niżej |

Scalone i zakończone: `sciany` (v0.3.0), `modele`, `ubranie`, `zielen`, `swiatlo`, `znaki`, `efekty`.

## Warunki scalenia postaci
- Głowa widoczna u klienta a pole trafienia na serwerze (`-OPHeadLog`, `Scripts/headbox_an.py`, w gałęzi `postacie`): mediana ogółem <= 3 cm, p95 <= 7 cm; w biegu <= 4 / 8 cm.
  Zwykły mecz przed poprawką (hb2): ogółem 2,2 / 10,2, bieg 7,4 / 14,1. Po poprawce 4bac61f (hb3): 0,9 / 5,4 i 2,9 / 16,5. Ogółem cel spełniony, w biegu zostały rzadkie odchyłki (start, stop, zmiana kierunku).
  Kucanie u innych graczy działa poprawnie w wydanej wersji (sprawdzone); wpis o błędzie w `postacie.md` dotyczy tylko scenariusza testowego.
- Jeden krótki test sieci przed scaleniem (30 ms po obu stronach): bez nowych korekt ruchu na płynnych klatkach i ok. 97 % potwierdzonych trafień. Bez serii powtórek.
- Po scaleniu rozgrzewka w `OPLoading.cpp` ma używać nowych modeli, nie Manny + `M_Suit`.

## Wydawanie wersji
1. `bash Saved/pktest.sh origin/scalanie Dist_test <nazwa>` (paczka i mecz botów), obejrzeć zrzuty.
2. Skopiować do `Dist` (gdy gra nie działa), z pamięcią światła `Saved/OPLight`, bez reszty `Saved`.
3. `main` na `scalanie`, `bash Scripts/publish.sh vX.Y.Z "opis"`, ZIP z `Docs/wydanie/LICENCJA.txt`, rozpakować i uruchomić, `gh release create`.

## Następne kroki
1. Detale mapy (`detale`), potem pomiar kosztu na wolnym komputerze.
2. Postacie według warunków wyżej.
3. Pięć stanów grafiki (PSO) powstaje dopiero w pierwszej rundzie, przejścia pełnoekranowe. Źródło nieznane, nie wiadomo, czy je czuć; zmierzyć w paczce.
4. Wybór trudności botów w menu, atak botów trochę słabszy.
5. Baza ataku ma nadal dużo gołych ścian; brakuje 4 z 16 drogowskazów.

## Czekamy na użytkownika
- Ocena ruchu, strzelania i dźwięków. (Obraz w 1440p: na ten moment w porządku, 22.12. Dalej według planu, zmiany po graniu.)
- Próba przez internet z drugą osobą (UDP 7777 na routerze).

## Pułapki
- Pomiar GPU bez okna waha się o 1 ms przez zmiany taktowania karty; porównywać na zmianę i patrzeć na minima.
- Pierwszy start z czystego ZIP-a przygotowuje ok. 2000 stanów grafiki: 70–120 s na zajętym komputerze. Limit ekranu ładowania podniesiony do 300 s (po v0.3.0).
- Obcy, otwarty edytor blokuje budowanie przez Live Coding: skrypty używają `-NoHotReloadFromIDE`, gra testowa `-NoLiveCoding`.
- `-OPDressCheck` kończy grę po sprawdzeniu, więc zdjęcia (`-OPTour`) robić osobno. Wynik `-OPMapCheck` pojawia się tylko razem z `-OPWatch`.
- Nazwy postaci (`OPCharacter_3`) są inne u klienta i na serwerze; w logach parować po położeniu.
- Wyniki sieci i FPS z obciążonego komputera nic nie znaczą. Regułę odrzucania biegów ustalić przed testem.
- `Scripts/package.sh` odłącza `Saved/PackSrc` od gałęzi; przed poprawką w kopii wróć na gałąź.
- Pola tylko z edytora (np. `MipGenSettings`) psują paczkę; budować też cel `Overprint`.
- SkyLight nic nie daje w tym ustawieniu; nowe materiały mają wołać `mat_light.lit_color` (`Scripts/mat_light.py`).
- Odcień tynku domów nie może trafić na kamień (łuki robią się fioletowe).
- Tekst na Canvasie wymaga `UFont`; sam font Slate jest po cichu pomijany.
