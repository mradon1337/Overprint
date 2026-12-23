# Stan i plan (23.12.2026)

Zacznij tutaj. Szczegóły obszarów są w tym folderze (`siec.md`, `mapa.md`, `postacie.md`, `ustawienia.md`, `swiatlo.md`, `efekty.md`, `znaki.md`). Wtyczka do edytora: `../unreal-mcp.md`.

## Gałęzie
| Gałąź | Kopia robocza | Stan |
| --- | --- | --- |
| `main` | `D:\Overprint` (zwykle otwarta jest `scalanie`) | ostatnia wersja wydana graczowi |
| `scalanie` | `D:\Overprint` | tu trafia wszystko sprawdzone; potem paczka, `Dist`, `main`, GitHub |
| `detale` | `Saved/Wk_ubranie` | WSTRZYMANE do wyboru stylu. Sceny ustawiane ręcznie z tabel (`OPDressScenes_*.inc`), dziedziniec A bardzo dobry. Poprawka materiału `M_Paint` już jest w `scalanie` |
| `postacie` | `Saved/Wk_postacie` | w toku: własne postacie i bronie w stylu Nocy lampionów. NIE scalać przed spełnieniem warunków niżej |
| `styl` | `Saved/Wk_styl` | trzy style do wyboru pod `-OPStyle=1/2/3` (Porcelana, Noc lampionów, Rysunek), opis w `styl.md` tej gałęzi, obrazy w `Saved/Podglad/styl`. Koszt GPU jak obecny wygląd. WYBRANA Noc lampionów (23.12.2026); w toku dziedziniec do końca |

Scalone i zakończone: `naprawa` i `boty2` (v0.4.0, naprawy z `Docs/rewizja/LISTA.md`, paczki 1-3), `sciany` (v0.3.0), `modele`, `ubranie`, `zielen`, `swiatlo`, `znaki`, `efekty`.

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
1. Wybrany styl: najpierw jeden dziedziniec do końca, potem cała gra. Dopiero wtedy wracają `detale` i `postacie`.
2. Reszta paczki 4 z `Docs/rewizja/LISTA.md` (światło, rośliny zasłaniające graczy, cień przy podłodze ze starej mapy, poświata) razem ze stylem, bo od niego zależy. Paczka 5 (porządki w kodzie) potem.
3. Wybór trudności botów w menu (poziomy 0, 1, 2 już są, różnice zmierzone w `boty.md`).
4. Boty: miejsca do trzymania środka mapy (dziś brak, więc środek jest pusty), zmiana site'u po rotacji obrony.
5. Pięć stanów grafiki (PSO) powstaje dopiero w pierwszej rundzie; zmierzyć w paczce, czy je czuć. Brakuje 4 z 16 drogowskazów.

## Czekamy na użytkownika
- Ocena ruchu, nowego powrotu odrzutu, strzelania i dźwięków. (Obraz w 1440p: na ten moment w porządku, 22.12. Dalej według planu, zmiany po graniu.)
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
