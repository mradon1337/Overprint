# Stan i plan (koniec pracy 22.12.2026)

Zacznij tutaj. Szczegóły każdego obszaru: `siec.md`, `mapa.md`, `postacie.md`, `ustawienia.md` w tym folderze. Wtyczka do edytora: `../unreal-mcp.md`.

## Gałęzie (wszystkie są też w głównym repozytorium)
| Gałąź | Kopia robocza | Stan |
| --- | --- | --- |
| `main` | `D:\Overprint` | stary wygląd + poprawki sieci; bez dźwięków, nowej mapy i ustawień |
| `probna` | `Saved/PackSrc` | dźwięki + nowa mała mapa; z niej jest paczka `Dist_mapa` |
| `mapa` | `Saved/Wk_mapa` | `probna` + plan dużej mapy; po scaleniu niebudowana |
| `ustawienia` | `Saved/Wk_ustawienia` | menu ustawień działa w testach; brak ekranu ładowania |
| `postacie` | `Saved/Wk_postacie` | f0fad36, scalona z `mapa`; edytor się buduje, samodzielna gra niesprawdzona. Do poprawy: za duże czarne rękawice i hełm, za ciemny ekwipunek, ułożenie broni, lewa ręka nie trzyma SMG w widoku z boku (sheetF.png), tułów wystaje z hitboksu w biegu, hitboksy z boku; koszt i sieć niezmierzone |

Paczki: `Dist_mapa/Windows/Overprint.exe` (najnowsza grywalna), `Dist/Windows` (stary wygląd + dźwięki).

## Kolejność na jutro
1. Scalić do `main`: `probna`, potem `ustawienia`, potem `postacie`. Ryzyko konfliktów: `OPPlayerController`, `OPWeaponComponent`, `OPCharacter`, `OPHUD`, `OPEnv`.
   Zbudować edytor i samodzielną grę, mecz z botami, test sieci (`Scripts/nettest.sh`).
2. Ekran ładowania shaderów. Pierwszy start świeżej paczki rysuje czarny świat nawet przez 45 s, a mecz już trwa; drugi start jest dobry.
3. Duża mapa, etap 1: układ, plan z góry, pomiar czasów dojścia. Najpierw przegląd układu, potem wygląd.
4. Sprawdzić wypalane światło (GPU Lightmass) na małym kawałku. Od tego zależy droga do jakości filmowej.
5. Postacie i widok z oczu: dokończyć uwagi z `postacie.md`.
6. Boty: jeden stał ponad 30 s z nosem w zniszczalnej ścianie.
7. Pomiary na nieobciążonym komputerze: FPS w walce, przycięcia 20–50 ms, koszt niszczenia (próg 0,5 ms).
8. Efekty (Niagara) przez wtyczkę do edytora, w nowej rozmowie.

## Czekamy na użytkownika
- Ocena ruchu, strzelania i dźwięków.
- Ręcznie: tryb okna, rozdzielczość, Reflex, zmiana klawiszy.
- Próba przez internet z drugą osobą (UDP 7777 na routerze).

## Pułapki
- `Scripts/package.sh` odłącza `Saved/PackSrc` od gałęzi; przed poprawką w kopii wróć na gałąź.
- Pola tylko z edytora (np. `MipGenSettings`) psują paczkę; budować też cel `Overprint`.
- SkyLight nic nie daje w tym ustawieniu; materiały mają własne światło otoczenia.
- Światło (gałąź `swiatlo`, 22.12): własny wolumen irradiancji na dużej mapie, wspólna funkcja materiałów `Scripts/mat_light.py` (bez bindowania w C++), opis i pomiary w `Docs/stan/swiatlo.md`. Nowe materiały (M_Kit, M_Leaf, M_Cloth, M_Far) mają wołać `mat_light.lit_color`.
- Tekst na Canvasie wymaga `UFont`; sam font Slate jest po cichu pomijany.

## Stan z 22.12.2026, ok. 11:00 (nowszy niż reszta tego pliku)
- `scalanie` = `main` + poprawione postacie + nowe boty + kolizja drużynowa (koledzy przez siebie przechodzą). Edytor się buduje, 30 rund botów: 0 zablokowań,
  atak 60 %, podłożenia 70 %. Do zrobienia przed `main`: cel `Overprint`, czyste budowanie w `Saved/PackSrc`, test sieci z kolizją drużynową, paczka (`Saved/pk4.sh`).
- `Dist` = paczka z `main` (duża mapa, nowy HUD, ekran ładowania; stare boty i postacie).
- Sonnety w toku, każdy w kopii `Saved/Wk_<gałąź>`: `postacie` (własny pancerz jako jedna siatka i 6 broni), `swiatlo` (wolumen na dużej mapie, chłodniejsze cienie,
  wspólna funkcja `Scripts/mat_light.py`), `modele` (zestaw architektury), `zielen` (drugie podejście: liście, panorama). Sprawdzić `git log` i `git status` w każdej kopii.
- Potem: ubranie mapy zestawami przez `GetSlots()`, pomiar na pustym komputerze, atak botów lekko w dół (cel 42–58 %), poziom botów w menu.
- Pomiar: 10 postaci kosztuje ok. +2,0 ms GPU (połowa to doczepiany sprzęt), cel 0,7 ms.

## Stan 22.12.2026, ok. 14:30 (limit użycia, ważniejsze niż sekcje wyżej)
- `main` = `scalanie`: duża mapa, boty, nowe światło (z naprawioną wywrotką po niszczeniu), efekty walki. Sieć 60 ms: 0 korekt, 84/86 trafień. Paczka testowa z efektami: `Dist_test` (eb6b81a, bez poprawki światła). `Dist` = stara, 5f965a6.
- W toku, kopie w `Saved/Wk_*` (Sonnety wznawiać przez SendMessage, najpierw sprawdzić `git status` w kopii):
  - `modele`: odchudzenie M_Kit/M_Paint (było 3300 instrukcji, cel ok. 350), smugi na kamieniu (za strome rysy 0,18 cm w HEIGHT, styl 1), szpary w łukach.
  - `ubranie`: runda 8 (drzwi przed ścianami `w`, dachy, step_edge, osłony, kolory do OPLight, nettest).
  - `znaki`: wieże, bazy, rynek, strzałki do A/B (OPDressMarks).
  - `zielen`: rośliny i panorama na prawdziwej mapie (OPDressNature).
  - `efekty` (Wk_mapa): smoke od nowa, suma kul zamiast elipsoidy; pierwszy strzał bez zacięcia.
  - `postacie`: scalenie z efektami (konflikty OPBomb, OPGrenade, OPView), hitboksy w chodzie, test sieci z pitchem.
- Do sprawdzenia: 5 stanów grafiki (PSO) powstaje dopiero w trakcie meczu, ok. 23 i 36 s po starcie rundy (`Saved/Logs/fx3.log`), możliwe drobne zacięcia.
- Potem: scalić wszystko, zmierzyć na wolnym komputerze, sieć, paczka do `Dist`, wybór trudności botów, atak botów trochę słabszy.
