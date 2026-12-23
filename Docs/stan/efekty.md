# Efekty (gałąź `efekty`, kopia `Saved/Wk_mapa`)

Strzał, trafienie, smoke, flash, wybuchy i niszczenie mają jeden wspólny, bezalokacyjny system: `OPFx.h/.cpp`.

## Jak to działa
- Trzy pule instancji (jedna `UInstancedStaticMeshComponent` każda): sprite'y 512, ślady po kulach 200, smugi 64. Tworzone raz na świat
  (w ekranie ładowania: `OPFx::WarmUp`), najstarszy slot jest nadpisywany pierwszy. Zero aktorów na efekt, zero ticków.
- Cała animacja (billboard, opór, grawitacja, wzrost, zanikanie, smuga lecąca do celu) liczy się w shaderze `/Game/Materials/M_Fx`
  z 16 liczb na instancję + czasu materiału. Koszt w grze = zapis jednej instancji przy narodzinach (~µs).
  Rodzaje: 0 kłąb, 1 gwiazda, 2 iskra, 3 smuga pocisku, 4 pierścień (płaski), 5 ślad po kuli (płaski, wyrównany do ściany, 0,6 cm nad powierzchnią),
  6 poświata, 7 odłamek/łuska, 8 pył, 9 kolumna dymu.
- Materiały powstają ze `Scripts/make_fx_materials.py` (`bash Scripts/fxmaterials.sh`): `M_Fx`, `M_FxSmoke`, `M_FxMuzzle`.
  Punkt podmiany światła otoczenia (agent światła): stała `Amb` w kodzie HLSL każdego z trzech (komentarz `AMBIENT swap point`).
- Wszystko jest bez efektu na serwerze dedykowanym (`OPFx::Get` zwraca null).
- Kolory: czerwień/róż i jasny niebieski tylko dla drużyn. Efekty używają ciepłej żółci, kremu, bieli i turkusu (głowa).

## Co się dzieje w której klatce (strzelec)
Kliknięcie → `TickComponent` → `FireOne` w tej samej klatce: błysk lufy (`OnShotVisual`), kopnięcie broni (`KickVel`), dźwięk 2D, smuga (dyskretna),
uderzenie w ścianę/ziemię/skrzynię (z lokalnego tracea, teraz także w zniszczalne ściany), łuska, **kopnięcie widoku** (`SetViewPunch` zaraz po strzale,
wcześniej dopiero w następnej klatce – to była jedyna spóźniona rzecz). Nic nie czeka na serwer.
Potwierdzenie trafienia: jedna wiadomość `ClientHitConfirm(Kind)` zamiast dwóch (marker nieniezawodny + dźwięk niezawodny): marker i dźwięk w tej samej klatce.
Ciało = biały krzyżyk, głowa = ciepły żółty, zabójstwo = większy złoty (i dłużej); dźwięki jak wcześniej (ciało/głowa/zabójstwo). Czerwień markera głowy usunięta (kolor drużyny).
Eksplozja błysku/trafienia gracza u innych klientów: `MulticastTracer(Start, End, Info, Normal)` niesie rodzaj trafienia i powierzchnię (wyliczoną na serwerze).

## Efekty
- Błysk lufy: trzy płaszczyzny na modelu broni (pierwsza i trzecia osoba), kształt/rozmiar/czas na klasę broni, losowy kąt i ziarno co strzał, 32–50 ms,
  cichy karabin prawie bez. Światła na otoczeniu nie dodano (nie jest „prawie za darmo”).
- Smugi: cienkie, szybkie (15 000 cm/s, snajperka 22 000), cudze pełne, własne dyskretne (0,45 krycia, cieńsze).
- Uderzenia: według powierzchni (styl `M_Paint`): tynk, kamień, kafel, drewno, metal (iskry + błysk), tkanina, ziemia, szkło.
- Trafienie w gracza: gwiazda + pierścień + iskry (turkus przy głowie), bez krwi.
- Smoke: **jedna elipsoida = dokładnie objętość blokująca** (`AOPSmoke::BlockFactor`, ta sama liczba co w `HasLineOfSight`, ten sam wzrost `GetGrowth` – widoczne i blokujące
  są zawsze tym samym kształtem, u wszystkich graczy i w każdym ustawieniu grafiki). Materiał `M_FxSmoke`: maskowany, malowany szum 3D w przestrzeni świata, wnętrze zamknięte jednolicie
  (brak przezroczystych dziur w stanie ustalonym; rozpuszczanie rastrem tylko przy narastaniu 0,9 s i zanikaniu 1,2 s). Koszt przy pełnym ekranie: jedna warstwa, patrz tabela.
- Flash: biel z przytrzymaniem i łagodnym zanikiem zależnym od siły + ciemny „powidok” w miejscu granatu (HUD), błysk w miejscu granatu.
- Bomba: pulsująca poświata (bursztyn → biel), wybuch: rdzeń, gwiazda, pierścień uderzeniowy, fala pyłu po ziemi, kolumna dymu, odłamki, wstrząs kamery.
  Ładunek: mniejsza wersja w kierunku ściany. Wstrząs kamery to tylko prezentacja (nie dotyka ruchu ani celowania), wyłączany w ustawieniach.
- Niszczenie ściany: pył wzdłuż krawędzi i odłamki w materiale ściany (w istniejących limitach: pule OPFx + 60 odłamków `UOPDebrisSubsystem`);
  ślady po kulach na usuniętych klockach znikają.

## Ustawienia
„Efekty”: Niskie/Średnie/Wysokie zmienia tylko ilość ozdób (kłęby, odłamki, iskry: 25/60/100 %). Smoke, flash, smugi i potwierdzenia trafień są identyczne (uczciwość).
„Wstrząs kamery (wybuchy)” – włącznik, domyślnie włączony.

## Pomiary (bench `-OPFxBench`, A-B-A-B po 3–4 rundy, komputer współdzielony z innymi zadaniami, więc podaję minimum i medianę)
Różnice „z efektami” − „bez” (ms). Cel w nawiasie.
| Co | 1080p | 4K | Cel |
| --- | --- | --- | --- |
| Efekty w ciężkiej walce (100 strzałów/s w ściany i gracze, ładunek co 2 s, bomba co 6 s) – GPU min / mediana | +0,06 / +0,05 | +0,14 / +0,13 | ≤ 0,5 |
| to samo – wątek gry (mediana, czas wywołań OPFx na klatkę) | +0,03, 0,005 | +0,00, 0,006 | ≤ 0,3 |
| Bomba + ładunek co 1,4 s tuż przed kamerą (najgorszy przypadek, w grze raz na rundę) – GPU mediana | +0,9 | +1,2 | – |
| Pełny ekran w smoke | ≤ baseline (+0,01 min) | ≤ baseline (smoke zasłania resztę sceny) | ≤ 1 |
| Niszczenie (100 pęknięć/s + ładunek co 2 s), wątek gry mediana / p99 | +0,25 / +0,36 | +0,24 / +1,5 | ≤ 0,5 / bez zacięć > 2 |
Pomiar `game_max` jest zaszumiony przez inne procesy (pojedyncze klatki 14–26 ms także w fazach bez niszczenia).
Surowe CSV: `Saved/Bench/fxbench_*.csv` (podsumowanie: `python Scripts/fxsum.py <csv>`).

## Narzędzia
- `-OPFxShow [-OPFxOnly=a+b]`: serie obrazów (0, 30, 60, 120, 250, 500 ms; dylatacja czasu 0,05–0,5) do `Saved/Shots/fx_<scena>_<ms>.png`; arkusz: `bash Scripts/fxs.sh <scena>`.
  Sceny: `impact_near/mid/far/ground`, `hit_body/head`, `flash_pop`, `bomb_blast`, `charge_wall`, `wall_break`, `smoke_out/edge/in`, `muzzle_*`.
- `-OPFxBench [-OPFxRounds=n] [-OPFxTag=_x]`, uruchomienie: `bash Scripts/fxrun.sh <timeout> <log> -OPFxBench` (`RX=3840 RY=2160` dla 4K).

## Ryzyko scalania
`OPWeaponComponent` (RPC: `ClientHitConfirm`, `MulticastTracer`), `OPCharacter` (`ClientFlash` ma teraz pozycję, `GetAfterImage`, wstrząs w kamerze), `OPView` (nowa `BuildMuzzleFlash`, `FlashMuzzle`/`Tick` modelu),
`OPGrenade` (smoke = jedna elipsoida; `Blobs/Core` usunięte), `OPBomb` (wybuch), `OPBreakable::SpawnDebris`, `OPHUD` (marker, powidok), `OPSettings/OPMenu` (`bCamShake`), `OPLoading`, `OPBench`.

## Smoke v2 (22.12.2026): suma 16 kul
- Objętość = 16 kul (`AOPSmoke::BuildLayout(seed)`, seed replikowany): płaska podstawa na ziemi, ok. 5,7 m szerokości i 3,9 m wysokości, kalafiorowa. Zewnętrzny pierścień kul ma środki tuż nad podłogą (z=24), więc brzeg przy podłodze jest prawie pionowy i nie ma szczeliny.
- Wygląd i linia wzroku to te same kule: `UInstancedStaticMeshComponent` (16 instancji, 1 draw call) i `BlocksSegment` (kula otaczająca, potem odcinek-kula dla każdej). Skalowanie wzrostu to skala `Body` (kule rosną razem z promieniami).
- Materiał `M_FxSmoke`: nieprzezroczyste kłęby, normalne zmiękczone między kulami (wykładnicze wagi), ciepłe światło od słońca, chłodny cień, malarski ton na kulę, miękkie ściemnienie w załamaniach, wolne „pęcznienie” tylko w cieniowaniu. Dither tylko podczas wzrostu/zaniku.
- Wnętrze: gdy kamera jest w sumie kul, cały smoke rysuje się jednym jasnoszarym kolorem, a `M_FxSmokeFog` (kula przy kamerze, translucent, bez testu głębi, krycie z `SceneDepth`: 0 przy 25 cm, 1 przy 100 cm) ucina widok do ok. 1 m. Jednakowe dla wszystkich ustawień i obserwatorów (kamera z `PlayerCameraManager`).
- Czasy: wzrost 0,9 s, 18 s, zanik 1,2 s (bez zmian).
- Test: `-OPFxBench -OPFxSmokeTest`: 2000 losowych odcinków, analityczny wynik vs. przecięcie z trójkątami siatki renderu: 1 niezgodność na 2000 (0,05 %).
- Test zacięć: `-OPFxBench -OPFxHitch` (strzał, trafienie, smoke, wybuch, flash, zniszczenie ściany; 3 rundy). Pierwsze użycie nie odbiega od kolejnych poza pierwszym `wall_break` (13,9 ms przy 6 ms bazowo; reszta ≤ +0,5 ms).
- Rozgrzewka (`OPLoading`): materiały smoke i fog także na instancjonowanych siatkach.

## Dopracowanie 22.12.2026 (wieczór)
- **Pierwsze zniszczenie ściany:** przyczyną było leniwe tworzenie puli odłamków (`UOPDebrisSubsystem::EnsurePool`: aktor, ISM, materiał) w pierwszym `Burst`: 3,8 ms w samym wywołaniu. `UOPDebrisSubsystem::WarmUp` w `OPLoading` tworzy pulę i rysuje jeden kawałek. Pierwsze wywołanie `ServerBreak` kosztuje teraz 0,08 ms, a pierwsza klatka po zniszczeniu ok. +1 ms względem późniejszych (test `-OPFxBench -OPFxHitch`).
- **Budowanie przy włączonym Live Coding:** `Build.bat ... -NoHotReloadFromIDE` (otwarty edytor użytkownika blokuje zwykłe budowanie, mutex jest per `UnrealEditor.exe`). Uruchamianie testów z `-NoLiveCoding`.
- **Paczka do testów PSO:** `Scripts/packagefx.sh` (własna kopia `Saved/PackFx`, wynik `Saved/Wk_mapa/DistFx`). Opis PSO: `-ini:Engine:[SystemSettings]:r.ShaderPipelineCache.PrintNewPSODescriptors=2` w paczce.
- **Aktualizacja 23.12.2026:** tych pięciu przejść pełnoekranowych w obecnym buildzie już nie widać (`-OPFrameLog` i `LogPSOHitching`); po załadowaniu powstawały stany cieni dalekich kaskad i compute, patrz `ustawienia.md`. Opis historyczny:
- **5 późnych PSO** (627008419, 2145167655, 3116080750 oraz 2752406680, 3481477571): zawężone, niezidentyfikowane. Wszystkie to przejścia pełnoekranowe bez bufora głębi (grupa 1: 2 wierzchołkowe elementy, RT fmt 9 i 10 z MSAA 4; grupa 2: 5 elementów wierzchołkowych, RT fmt 18, w tym wariant z mieszaniem). Występują tylko w pierwszej rundzie, zawsze 1 do 4 s po pierwszych strzałach widzianych przez obserwatora i 12 do 20 s później. Nie zależą od: zabójstw (sonda `-OPKillProbe`), zrzutów (`-OPShots`), odłamków (rozgrzewka dodana, bez zmiany), skóry postaci (rozgrzewka dodana, bez zmiany), smoke i efektów OPFx (rozgrzane). Podobne trzy PSO pojawiają się też przy starcie benchmarku (zmiana widoku kamery i preset High).
- **Koszt smoke** (2560x1440 / 3840x2160, mediany GPU ms): bez smoke 6,95 / 9,14; w środku 5,05 / 8,03; dwa smoki z 10 m 6,63 / 8,95. Koszt nie przekracza bazy (smoke zasłania geometrię).
- Zdjęcia w `Saved/Keep`: `s_smoke_*` (wolne pozycje kamery na ubranej mapie), `s_muzzle_tp`, `s_shell`, `s_*_eff0` (niskie) i `s_*_eff1` (średnie).
