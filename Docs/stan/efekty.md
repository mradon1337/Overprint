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
