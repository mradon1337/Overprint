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
- Czy wolno użyć darmowych paczek modeli z Fab (pytanie zadane, bez odpowiedzi).
- Ocena ruchu, strzelania i dźwięków.
- Ręcznie: tryb okna, rozdzielczość, Reflex, zmiana klawiszy.
- Próba przez internet z drugą osobą (UDP 7777 na routerze).

## Pułapki
- `Scripts/package.sh` odłącza `Saved/PackSrc` od gałęzi; przed poprawką w kopii wróć na gałąź.
- Pola tylko z edytora (np. `MipGenSettings`) psują paczkę; budować też cel `Overprint`.
- SkyLight nic nie daje w tym ustawieniu; materiały mają własne światło otoczenia.
- Tekst na Canvasie wymaga `UFont`; sam font Slate jest po cichu pomijany.
