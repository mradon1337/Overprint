# Boty (gałąź `boty6`)

Pliki: `OPPath.*` (siatka, A*, kolejka, analiza mapy), `OPBotBrain.*` (mózg drużyny, poziomy, statystyki), `OPBotController.*` (pojedynczy bot: zmysły, ruch, celowanie).

## Jak to działa
1. **Migawka siatki** (`FOPNav`): z `AOPMap` (tylko interfejs: `CellWalkable`, `CanStep`, `FloorZ`, `CellBreakable`, `GridVersion`, `GetBombsite*`, `GetSpawn`) powstają tablice: przejścia na 8 kierunków (z/bez zamkniętych zniszczalnych), wysokość, odległość od ściany. Po zmianie `GridVersion` przeliczane są tylko zmienione pola i ich sąsiedzi (0,12 ms zamiast 0,81 ms; `-OPPathBench` porównuje wynik z pełną przebudową).
2. **A\***: kopiec, tablice ze znacznikiem (bez alokacji na szukanie), wznawialne szukanie w kawałkach po 48 węzłów. Kolejka żądań z budżetem 0,2 ms na klatkę dla wszystkich botów (`PumpOncePerFrame`). Wynik: wygładzanie z zapasem na kapsułę (próbkowanie ±36 cm, różnica wysokości ≤ 25 cm), bufor 24 wyników ważny 4 s i do zmiany `GridVersion`. Mapy kosztów: tłok (koledzy wybierają inne linie) i niebezpieczeństwo (gdzie widziano wroga), zanikają co sekundę.
3. **Analiza przy ładowaniu mapy** (`FOPNav::Analyze`, bez współrzędnych ręcznych): dla każdego site'u trasy ataku i obrony (do 3 różnych linii), wejście i najwęższe miejsce (choke), pozycje obrońców z kątem na wejście (mała ekspozycja, przy ścianie), miejsca podłożenia, pozycje po podłożeniu, miejsca zbiórki do odbicia, pozycje do czyszczenia site'u, pozycje z widokiem na podłożoną bombę (`BombSpots`), środek mapy. Środek: najkrótsza droga między spawnami z dala od site'ów, przejście = pole równo odległe od obu spawnów; na tej mapie dwie linie (Zaułek i Rynek), po 5 pozycji dla obrony i ataku i trasy środek -> krótki -> site. Wszystko przez widoczność na siatce z wysokością oczu.
4. **Mózg drużyny** (`FOPTeamBrain`): na początku rundy plan (A, B, split, wolny domyślny, czasem skrót przez zniszczalną ścianę), role, ekonomia drużyny (pistol/eco/half/full, jedna snajperka, limity smoke i ładunków). W rundzie wydaje botom rozkazy (`FOPOrder`: Move, Hold, Plant, Defuse, Pick, Breach) z informacją o rzucie granatu. Informacje drużyny: tylko z widoku, słuchu i meldunków z opóźnieniem.
5. **Ruch i użycie**: bot biegnie. Idzie cicho (`ShouldWalk`) tylko, gdy rozkaz na to pozwala (`bQuiet`): ostatnie metry do kąta albo znany przeciwnik w 14 m; ostrożnie na zakrętach (`bClear`) przy site'cie lub znanym kontakcie. Retake, naciąg na site i ucieczka pod ogniem: zawsze bieg. Kąt z rozkazu pilnowania jest obserwowany dopiero przy miejscu; po drodze patrzy przed siebie (z szansą `PreAim` na widoczny kąt). Rozbraja jeden bot (najkrótsza droga do bomby), zmiana tylko gdy zginie, zatnie się lub nie zdąży. Podkłada i rozbraja stojąc i bez strzelania; gdy po puszczeniu nie byłoby drugiej próby, nie reaguje na wroga. Po przyklejeniu ładunku odbiega na 4 m.
6. **Bot (zmysły i walka)**: widok 120° z promieniami (smoke zasłania, flash oślepia), słuch (kroki biegiem do 14 m, strzały wg `MaxDist` dźwięku, błąd pozycji), reakcja, obrót z limitem deg/s, błąd celu malejący z czasem na celu, kompensacja odrzutu wg poziomu, hamowanie przed strzałem (counter-strafe), serie zależne od dystansu. Rzut granatu: rozwiązanie toru balistycznego (prędkość 1400, grawitacja 980) i sprawdzenie łuku.

## Zachowania
W nawiasie liczba na 60 rund (normalny na normalnego). Wyłączniki do pomiarów: `-OPBotOff=<bity>` (1 środek ataku, 2 obrońca w środku, 4 wymiana, 16 przegrupowanie, 32 ratowanie).
- **Plany ataku**: A 28 %, B 32 %, split 7 %, wolny 3 %, środek i rozdział 30 %. Atak idzie na site najwyżej dwiema drogami; split to jeden site dwiema drogami (wcześniej dwa site'y i rozpraszanie). W wolnym (wejście po 18-26 s) wszyscy poza zwiadowcą i jednym w środku idą na jeden site; zmiana tylko, gdy na drugim widać o 3 obrońców mniej.
- **Środek**: atak bierze pozycje w środku i rozdziela się na krótkie (ok. 18 planów); obrona ma tam zwykle jednego (80 %).
- **Przegrupowanie** (ok. 8): 3 widzianych obrońców na site'cie albo pierwszy z ataku zginął tam bez wymiany, żywych co najmniej 3 i czas starcza: atak przechodzi na drugi site. Próg wejścia losowy wg poziomu (25 / 65 / 85 %).
- **Wymiana** (ok. 135 wysłań; 18-22 % zabójstw to wymiany, przed zmianą 19 %): po śmierci kolegi najbliższy wolny bot wchodzi w to miejsce (35 / 75 / 90 %).
- **Lurker** (ok. 32): dochodzi 4 s po kontakcie reszty albo 16 s po czasie wejścia.
- **Bomba**: po upuszczoną idzie jeden bot (najkrótsza droga; zmiana tylko, gdy ktoś jest o 8 pól bliżej; ratujący broń nie idzie). Podkłada w najbliższym miejscu: przy jednym koledze na site'cie po 0,7 s ciszy, przy dwóch po 0,3 s.
- **Wejście razem**: kto jest o ponad 6 pól przed ostatnim z natarcia, czeka, aż ktoś stanie na site'cie albo drużyna przeczeka łącznie 7 s (jeden zegar na rundę). Czekanie na granat bez zmian, odstępy w kolejce 0,15 s zamiast 0,45 s.
- **Smoke obrony** (nowe): obrońca, którego drużyna widzi na jego site'cie dwóch napastników albo bombę, rzuca smoke na najwęższe miejsce tej linii, którą ostatnio kogoś widziano.
- **Gapienie bez strzału**: gdy walka trwa ponad 3 s bez ani jednego strzału, rozrzut ręki spada do 40 % (daleko losowy błąd był większy niż cel i bot, zwłaszcza ze snajperką, stał i patrzył nawet 30 s). To zmiana w celowaniu, działa tylko w takim impasie.
- **Po podłożeniu**: atak zajmuje pozycje z widokiem na bombę (ok. 100 przydziałów), na słyszane rozbrajanie odwraca się do bomby (rzadko, 0-2). Obrona odbija ze smoke (ok. 5) i flashem (ok. 8).
- **Ratowanie** (ok. 20 ratowań, ok. 40 ucieczek przed wybuchem): gdy nie da się zdążyć albo zostało dużo mniej ludzi, bot z karabinem chowa się poza widokiem, 28 m od zagrożenia, jeśli znajdzie takie pole. Łatwy nie ratuje przy przewadze liczebnej. Z człowiekiem w drużynie boty nie odpuszczają z powodu liczby.
- **Człowiek w drużynie**: bot schodzi z drogi, gdy człowiek w niego wchodzi (test `-OPGiveWayTest`: 36 ustąpień w 20 rund); gdy człowiek rozbraja, boty tylko kryją; człowiek na site'cie liczy się w liczebności.
- **Uczciwość**: przed strzałem i w trakcie bot co 0,1 s sprawdza linię (smoke, ściana) i wstrzymuje ogień; celuje w prawdziwą pozycję tylko, gdy ją widzi.

## Ostatni żywy (boty6)
- **Atak z bombą**: wybiera site po tym, gdzie drużyna widziała mniej obrońców (25 s pamięci) i po drodze; idzie cicho, gdy czasu jest zapas. Przy 1 na 4+ i poniżej 45 s ratuje broń.
- **Atak bez bomby**: idzie po bombę tą samą drogą (liczoną w czas).
- **Obrońca sam przeciw 2+**: nie idzie na wymianę po koledze; po podłożeniu czeka z odbiciem, aż napastnicy są widziani daleko od bomby albo czasu zostaje tyle, ile na dojście, rozbrojenie i 9 s zapasu.
- Wyłącznik: `-OPBotOff=128`. Tylko wiedza drużyny (widok, słuch, meldunki).

## Bezczynny człowiek z bombą
Test `-OPIdleHuman -OPGiveWayTest` (bot o najniższym numerze stoi na spawnie i dostaje bombę), 24 rundy. Przed: boty uznawały, że nie zdążą, i chowały się (17 z 19 żywych na koniec). Po: nie chowają się z tego powodu, zajmują site i walczą (33 żywych na końcu, 0 schowanych, średnio 2,7 na site'cie). Bomby żywemu graczowi zabrać nie mogą, więc rundę i tak przegrywają na czas. Wyłącznik `-OPBotOff=64`.

## Poziomy
`BotLevel=0|1|2` (opcja URL, np. `?BotLevel=2`) lub `-OPBotLevel=N` (domyślnie 1). Tabela w `OPLevel()` w `OPBotBrain.cpp`. Menu startowe nie ma wyboru (nie robiłem, to osobna zmiana w `OPMenu`).

## Flagi
- `-OPBotStats=<rund>`: wiele rund bez człowieka (człowiek bez drużyny), wydruk `OPBOTSTATS` i wyjście. Szybko: `-benchmark -fps=60` (stały krok 1/60 s, bez czekania). Przykład w sekcji niżej.
- `-OPGiveWayTest`: pierwszy bot drużyny liczy się dla reszty jako człowiek (ustępowanie). `-OPBotOff=<bity>`: wyłącza nowe zachowania (wyżej).
- `-OPBotDump`: co 20 s rundy stan wszystkich botów.
- `-OPPathBench`: czasy szukania na mapie i na syntetycznej siatce 112 x 100.
- Log: `OPBOT stuck` (bot bez postępu > 2,4 s przy ruchu, z szczegółami), `OPBOT learned blocked cell`, `OPBOT round`, `OPBOT plan`, `OPBOT throw impossible`.

Uruchomienie: `UnrealEditor.exe <uproject> -game -RenderOffscreen -windowed -ResX=640 -ResY=360 -unattended -nosplash -nosound -OPBotStats=40 -benchmark -fps=60 -abslog=<plik>`.

## Zacięcia
Bez postępu (90 cm) przez: 0,8 s skok i krok w bok; 1,5 s droga od nowa bez bufora i bez wygładzania; 2,4 s log, ewentualnie nauczenie pola (tylko po prawdziwym uderzeniu w ścianę, do końca rundy), strzał w zniszczalne albo ustąpienie koledze; po 4 s jeszcze raz od początku, potem porzucenie celu: krótki objazd i inny punkt (bombiarz: inne miejsce podłożenia, po dwóch porażkach podkłada tam, gdzie stoi). Od 0,8 s bot najpierw wraca na środek swojego pola (po walce stoi czasem obok i pierwszy odcinek drogi haczy o róg). Walka w miejscu nie liczy się jako zacięcie. Gdy bot stoi bliżej niż 36 cm od zamkniętego pola (ściana, skrzynia), odchyla ruch od niego: kapsuła (34 cm) łapała róg skrzyni przy wejściu na B od środka i stała tam kilka sekund. Na końcu drogi do nieaktualnego celu prosi od razu o nową (wcześniej kręcił się w miejscu do upływu czasu). Główna przyczyna zacięć w biegu to za wczesny skręt na następny punkt drogi (ścięcie rogu), naprawione.

## Zawieszony bot (dawna przyczyna)
Zob. raport: stary `WalkTo` przy nieudanym A\* dodawał prostą linię do celu, a `RandomNear` wybierał cele tylko po `IsWalkable`, więc bot szedł w ścianę. Dodatkowo cel w zamkniętej kieszeni był nieosiągalny. Teraz: nieosiągalny cel = bot uznaje rozkaz za wykonany i loguje `OPBOT unreachable`; brak postępu 0,8 s skok i krok w bok, 1,5 s koszt komórki przed nosem i nowa ścieżka, 2,4 s log `OPBOT stuck` plus nauczenie się zablokowanej komórki (siatka mówiła „przejście”, kolizja nie), strzał w zniszczalną ścianę przed nosem, albo ustąpienie koledze. Trzymanie pozycji celowo nie liczy się jako zawieszenie.

## Rotacje obrońców
Liczy się żywych obrońców przy site'cie przeciw napastnikom znanym tam z meldunków (widok do 8 s, dźwięk do 5 s, tylko żywi). Jeden widziany albo same dźwięki (od dwóch): idzie tylko gracz ze środka, więc zmyłka działa. Dwóch widzianych albo widziana bomba i obrońców jest mniej niż znanych napastników: środek, potem jeden z drugiego site'u; ostatni zostaje jako kotwica, chyba że wszyscy żywi napastnicy są namierzeni tutaj albo widziano trzech z bombą. Przeniesiony zostaje min. 12 s i wraca tylko na nowszy meldunek. Ok. 1,3 rotacji na rundę.

## Poziom przeciw poziomowi
`-OPBotLevelAtk=0|1|2 -OPBotLevelDef=0|1|2` (tylko do pomiarów, razem z `-OPBotStats=`). Po 60 rund na każdą stronę (23.12.2026), wygrane silniejszego:

| Para | przed | po | po: w ataku / w obronie |
| --- | --- | --- | --- |
| normalny z łatwym | 68:12 (85 %) | 81:39 (68 %) | 41/60 i 40/60 |
| trudny z normalnym | 77:3 (96 %) | 79:41 (66 %) | 38/60 i 41/60 |

Normalny bez zmian. Łatwy trochę lepszy (szybsza reakcja, mniejszy błąd, `FireSlop` 1,75), trudny wyraźnie słabiej strzela (reakcja 0,22-0,40 s zamiast 0,16-0,30, większy błąd, wolniejszy obrót, rzadszy pre-aim), taktyka trudnego bez zmian. Wynik jest bardzo czuły na te liczby i waha się o ok. 10 punktów procentowych między seriami. Czy trudny jest nadal trudny dla dobrego człowieka, nie sprawdzone.

## Celowanie
Obrót pełną prędkością poziomu daleko od celu, przy celu zwalnia: `AimEase` (1/s) razy pozostały kąt. Łatwy 17, normalny 22, trudny 27.

## Wyniki (23.12.2026, gałąź `boty6`, `-benchmark -fps=60 -nullrhi`)
| | przed (c054131) | po |
| --- | --- | --- |
| Wygrane ataku | 51 % (840 rund; 49 % i 53 % w dwóch pomiarach) | 58 % (720 rund; 54 % i 62 %) |
| Rundy z podłożeniem | 63-64 % | 66 % (61 % i 71 %) |
| Wymiany w statystykach | 20-22 % zabójstw | 22 % |
| Atak: kolegów przy wchodzącym (z nim / żywych), samotne wejścia | 2,53 / 3,56, 24 % | 2,70 / 3,46, 18 % |
| Plan split / wolny z podłożeniem | 50 % / 37 % | 67 % / 50 % |
| Zacięcia | 0 | 1 na ok. 600 rund |
| Rundy przegrane na czas | 0 | 4 na ok. 600 (ostatni napastnik ratuje broń) |
| Czas botów na klatkę | ok. 0,040 ms | ok. 0,040 ms (porównanie 24 + 24 rund) |

Poziomy (po 120 rund na parę): normalny z łatwym 77 % wygranych, trudny z normalnym 72 %; pasmo 65-70 % nieznacznie przekroczone, nie strojone (rozrzut serii większy niż różnica).

Mecz z oknem poza ekranem (`-OPWatch`): bez błędów gry (cztery linie `Error` z EnhancedInput i zajętego portu serwera MCP).

Rundy bez podłożenia to głównie przegrane strzelaniny (ok. 80 % kończy się śmiercią całego ataku), często już na site'cie.

## Wymiana: dlaczego stoi (boty6)
Linia `OPDEATH` w statystykach opisuje każde zabójstwo. Miara: zabójca ginie w ciągu 5 s (ok. 2400 śmierci). Kolega widzi zabójcę tylko przy 31 % śmierci (wtedy wymiana 57 %, inaczej 13 %). Obrót nie przeszkadza (prawie zawsze poniżej 45°). Odległość: kolega do 4 m daje 51 %, ponad 30 m 1 %, a w 21 % śmierci najbliższy jest dalej niż 30 m, głównie obrona rozstawiona po mapie. Żeby dojść do 30 %, trzeba by trzymać obronę parami z linią na to samo miejsce. Próba „pozycji krzyżowych” pogorszyła wymiany obrony i została wycofana. Celowania nie ruszałem.

## Pomiary zależą od szybkości komputera
`FOPNav::Pump` (`OPPath.cpp`) zanika mapy tłoku i niebezpieczeństwa co sekundę **zegara**, nie gry. W meczu to to samo, ale w `-benchmark` symulacja biegnie szybciej, więc wynik zależy od obciążenia. Nie poprawione (plik spoza zakresu zadania). Serie po 60 rund wahają się od 43 do 72 % wygranych ataku.

## Otwarte
- Wygrane ataku powyżej pasma 45-55 % (patrz wyniki).
- Wymiana poniżej 30 %.
- Plan na B podkłada rzadziej niż pozostałe.
- Rozbrajanie przez człowieka (boty kryją) nie sprawdzone w grze; nikt nie ocenił zachowań na oko w oknie.
- Skrót przez zniszczalną ścianę (breach) nie występuje w meczach (0 w testach).
- Brak wyboru poziomu w menu.
