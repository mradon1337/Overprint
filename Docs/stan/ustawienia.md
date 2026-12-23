# Stan: menu ustawień (gałąź `ustawienia`, 22.12.2026)

Kompiluje się (OverprintEditor Development). Standalone `Overprint Win64 Development` NIE był jeszcze budowany (prośba koordynatora) – zrobić przed merge.
Usunięto `T->MipGenSettings = TMGS_NoMipmaps;` z OPEnv.cpp (zgodnie z prośbą).

## Struktura
- `OPSettings.h/.cpp` – `FOPSettings` (singleton `OPS()`, budowany przy pierwszym użyciu), Load/Save w `GameUserSettings.ini` sekcja `[Overprint]`
  (klucze jak dotąd, `Sensitivity` zachowany), tabela akcji `EOPAction` (2 klawisze na akcję, `ActionOf`, `Bind` z odbieraniem klawisza innej akcji),
  presety grafiki, `OPApplyAll/Graphics/World/FpsLimit`, `OPFov` (Hor+ z 16:9), `OPSoundGain`, `OPDebrisScale`, pomocniki wyświetlania (UGameUserSettings).
  `OPSettingsPreload()` z `StartupModule` (Overprint.cpp): domyślnie borderless, bez V-Sync, bez limitu (zapisane do ini przed odczytem przez silnik).
- `OPMenu.h/.cpp` – `FOPMenu` (w `AOPHUD::Menu`): menu główne + 5 kart, rysowane na Canvas, immediate mode, bez Ticka poza rysowaniem.
  Widżety: Choice (segmenty/strzałki), Slider (przeciąganie + wpisywanie wartości), Toggle, Swatches, KeyRows. Modal „Zachować?” 10 s.
  `OPDrawCrosshair` wspólny dla HUD i podglądu. Test `-OPMenuShots` na końcu pliku (nie w Shipping).
- Małe haki: OPHUD (Menu.Draw, celownik, licznik FPS), OPPlayerController (InputKey przez tabelę akcji, mysz: czułość/luneta/Y, menu Esc),
  OPCharacter (jedna linia: `OPFov`), OPSound (`OPSoundGain`), OPBreakable (`OPDebrisScale` w Burst), OPEnv (klasy dekoracji + `SetDecorLevel`, `CountVisibleDecor`),
  Overprint.uproject (plugin Reflex).

## Zrobione i sprawdzone (log `OPSET ok`, 1280x720 / 1920x1080 / 3440x1440, zrzuty w `Saved/Shots/set_*`)
Suwaki (klik, przeciąganie, wpis i clamp), zapis do pliku i odczyt, przełączniki, kolory celownika, rebind + konflikt + Esc + prawy klik + reset,
presety i cvary (skala, AA, anizotropia, cienie słońca), dekoracje (0/65/124 widocznych komponentów), efekty, FOV Hor+ i luneta, gamma (`DisplayGamma`),
V-Sync, limit FPS gra/menu (t.MaxFPS 120 w menu, limit gry po zamknięciu), własny limit, głośności, modal potwierdzenia (timeout cofa, „Zachowaj” zatwierdza).
## Niesprawdzone
- Zmiana trybu okna i rozdzielczości naprawdę (offscreen pomijane celowo, log „window change skipped”), przełączanie monitora.
- Reflex: komenda `ReflexMode=1` jest obsłużona (plugin ładuje się), ale realny efekt opóźnienia nieprzetestowany (RTX 4070 Ti użytkownika to obsługuje).
- Sterowanie ręczne w grze (ruch/strzał po rebindzie) – tylko logika tabeli.
## Niskie opóźnienie
Reflex = plugin `Runtime/Nvidia/Reflex` (ClientOnly), sterowany komendą `ReflexMode=0/1/2`. `r.OneFrameThreadLag=0` / `r.GTSyncType` istnieją, ale nie włączone w menu (bez pomiaru).

## Ekran ładowania grafiki (zrobione, 22.12.2026) – `OPLoading.h/.cpp`
- Rozgrzewka stawia ciała i modele broni także 15 i 40 m od kamery: dalekie kaskady cieni mają własne PSO (23.12.2026). Po załadowaniu w meczu botów (2 rundy) powstaje już tylko jeden stan, compute `MemcpyResource` przy powiększeniu bufora sceny (0,6 ms).
- Sterowniki testów są poza plikami gry: `OPDevDrivers.cpp` (`-OPShots`, `-OPWatch`, `-OPAuto`, `-OPKillProbe`), `OPMenuTest.cpp`, `OPEnvDev.cpp` (`-OPTour`, `-OPPerf`), `OPLagSelfTest.cpp`, `OPFrameLog.cpp`.
- GC: gra prosi o sprzątanie 2 s po rozpoczęciu kupowania (`OPPlayerController::TickSounds`/`PlayerTick`), zegar silnika to 240 s (`DefaultEngine.ini`).
- `OPLoading::Tick(PC)` z `PlayerTick` lokalnego gracza. Liczniki: `PipelineStateCache::NumActivePrecacheRequests` (PSO precache zarejestrowanych komponentów),
  `GetNumActivePipelinePrecompileTasks` (zadania kompilacji w locie), `FShaderPipelineCache::NumPrecompilesRemaining` (precompile z pliku + precache),
  `GetPSORuntimeCreationStats().TotalPSOCreations` (PSO tworzone przez renderer „na żądanie”, czyli to, czego precache nie złapał: globalne, postprocess, wszystko niezarejestrowane),
  w buildach nie-Shipping także `GShaderCompilingManager` (kompilacja shaderów w edytorze). Nie liczą: kompilacji sterownika, której silnik nie śledzi po utworzeniu PSO.
- Gotowe, gdy: jest GameState + mapa + kamera, aktor rozgrzewki żyje >12 klatek, a liczniki są 0 i `TotalPSOCreations` stoi przez 30 klatek i 0,75 s. Limit 120 s (log `OPLOAD ... TIMEOUT`).
- Aktor rozgrzewki (przezroczysty dla gracza, ukryty za ekranem): sześcian/kula/walec × M_Flat/M_Paint/M_Prop × zwykły i instancjonowany mesh, M_Flash, M_Sky, wszystkie modele broni i granatów (TP i FP, `UOPWeaponModel`).
  Dym, odłamki, tracery, bomba, ładunek używają tych samych siatek i materiałów, więc ich PSO są gotowe przed pierwszym strzałem.
- HUD (`AOPHUD::DrawLoading`) maluje pełny nieprzezroczysty ekran zamiast świata i HUD (menu Esc działa nad nim); wejście gracza (ruch, mysz, strzał) wyłączone, Esc i wyjście działają.
- Host / gra solo: `AOPGameMode::Tick` nie startuje pierwszej rundy, dopóki `OPLoading::IsLocalReady`. Klient dołączający widzi ekran, nikogo nie wstrzymuje.
- Zmiana antyaliasingu w menu (inne PSO: FXAA/MSAA 2x) wywołuje `OPLoading::Restart()` – ekran wraca na czas budowy pipeline'ów.
- `-OPNoLoading` pomija ekran (testy innych agentów).
- Test zimny: bez `-clearPSODriverCache`. Cache sterownika jest wspólny i MSAA 8x NIE dało zimnego startu (2 s), więc użyto `-ini:Engine:[SystemSettings]:r.Shaders.Optimize=0`
  (inny DXIL; edytor kompiluje shadery ~13 min przed startem). Wynik: zrzuty co 1 s: 3 klatki LOADING, potem gra, 0 klatek czarnego świata (`Scripts/blackscan.ps1`).
  NIE udało się odtworzyć 45 s sterownikowej kompilacji paczki – to trzeba sprawdzić na świeżej paczce.

## Pomiary opcji grafiki (22.12.2026) – `-OPBench`, `Scripts/benchsum.py`, `Scripts/imgdiff.ps1`
Tabela presetów (min / mediana, ms; 3 rundy po 3 s, maszyna współdzielona, więc mediany zaszumione): 1080p GPU low 0,51/0,65, medium 0,74/1,42, high 0,97/1,91, ultra 1,33/4,79; 4K GPU low 0,97/2,89, medium 1,96/7,61, high 2,93/8,24, ultra 4,45/12,50. Surowe CSV: `Saved/Bench/`. Usunięte: filtrowanie tekstur (Aniso) – różnica obrazu 0,03 % = szum, czas bez zmian.
`-OPBench -OPBenchRounds=3 -OPBenchSecs=3 [-OPBenchOnly=a,b] [-OPBenchTag=_x]` – mecz stoi w rozgrzewce, kamera stała (spawn ataku → site A), HUD ukryty,
wynik w `Saved/Bench/bench_<res>_<tag>.csv`, zrzuty `Saved/Shots/bench_<res>_<opcja>.png`.

## HUD w stylu menu (zrobione)
`OPUi.h` – wspólna paleta (menu, HUD, ładowanie). Panele z akcentem, pigułki żywych graczy, czas do wybuchu, pasek zdrowia i magazynka, klawisze z ustawień na chipach granatów,
sklep i tabela w stylu menu, nazwy kolegów przez ściany (mniejsze i wyblakłe bez linii wzroku), `-OPHudDemo` (kolejne panele do zrzutów), `-OPHudCost` (koszt DrawHUD).

## Poziom grafiki dobierany przy pierwszym starcie (23.12.2026, gałąź `start`) – `OPGfxAuto.h/.cpp`
- Kto: tylko gracz bez żadnych zapisanych ustawień (brak `DisplayInit` i `Preset` w `[Overprint]`) oraz każdy, kto wciśnie „Dobierz automatycznie” na karcie Grafika.
  Kto ma plik ustawień, temu nic się nie zmienia. Ultra nigdy nie jest wybierane samo. Zmiana dowolnej opcji grafiki kasuje znacznik (`GfxAuto=0`).
- `GfxAuto`: 0 własny wybór, 1 czeka na pomiar, 2 dobrane pomiarem (w menu linijka „dobrane automatycznie”).
- Jak: po zbudowaniu pipeline'ów, za ekranem ładowania, świat jest rysowany z dwóch stałych widoków (site A i B w stronę środka), 25 klatek uspokojenia + do 90 próbek
  (najwyżej 3 s na widok), bez limitu FPS. Z próbek brany jest 10. percentyl (inne programy tylko wydłużają klatki), z widoków gorszy.
- Decyzja: czas GPU High = zmierzony / koszt poziomu (Low 0,45, Medium 0,75, High 1); wybierany najwyższy z Low/Medium/High, który mieści się w 0,6 × 6,94 = 4,17 ms.
  Procesor ponad 5,9 ms i wyraźnie wolniejszy od karty obniża o jeden stopień. Zintegrowana grafika zaczyna od Low (bez budowania pipeline'ów dwa razy).
- Test: `-OPGfxAuto` (wymusza pomiar), `-OPGfxAutoScale=N` (udaje N razy wolniejszą maszynę), `-graphicsadapter=1` (zintegrowany Radeon).
  Pomiary `-OPBench`, `-OPPerf`, `-OPTour`, `-OPMenuShots`, `-OPNoLoading` nie dobierają poziomu. Log: `OPGFX`.
- Ograniczenie: pomiar robiony na zajętej karcie (inne gry, kompilacje) wypada za wysoko i daje niższy poziom; na tym komputerze przy 84 % obcego obciążenia wyszło Low,
  przy 12 % High. Gracz może powtórzyć pomiar z menu.
- Zmierzone 23.12.2026 (1440p): RTX 4070 Ti przy wolnej karcie High 3,3–3,7 ms (dostaje High); Radeon zintegrowany High 83, Medium 61, Low 33 ms (dostaje Low).
  Na Radeonie koszt Medium/High 0,74 i Low/High 0,40; na 4070 Ti 0,66 i 0,59. Ze skalą `-OPGfxAutoScale` na Radeonie sprawdzone wszystkie trzy wyniki: 3,67 ms High, 4,76 Medium, 6,63 Low.
- Pierwszy start (ok. 26–61 s zależnie od obciążenia) to prawie wyłącznie kompilacja ok. 2300–2600 pipeline'ów przez sterownik; światło (ok. 2,5 s, na zajętym procesorze dużo więcej)
  liczy się w tym czasie w tle. Zmiana poziomu po pomiarze buduje brakujące pipeline'y jeszcze raz (w próbie 0,8 s).
- Ekran ładowania trzyma 30 FPS (`-OPLoadCap=0` jak dawniej), żeby wątki budujące pipeline'y miały procesor. Zysk niepotwierdzony pomiarem (maszyna była obciążona).

## „Zgłoś błąd” (F8, 23.12.2026) – `OPReport.h/.cpp`
- W meczu, przy obserwowaniu i w czasie zakupów zapisuje do `Saved/Zgloszenia` obraz (`zgloszenie_001.png`, pełna rozdzielczość okna) i linię w `zgloszenia.txt`:
  data, wersja (`ProjectVersion` z DefaultGame.ini, do podbijania przy wydaniu), data budowy, miejsce na mapie, pozycja i obrót kamery, do trzech elementów pod celownikiem
  (siatka, rozmiar, materiał, pozycja; liczone po pudełkach siatek, bo dekoracje nie mają kolizji) i element z kolizją. Na HUD „Zapisano zgłoszenie 1”. Nic nie pauzuje.
  W menu i przy wpisywaniu nie działa. Klawisz zmienia się w ustawieniach jak inne.
- Test (nie w Shipping): `-OPViewAt=x,y,z,pitch,yaw` stawia kamerę dokładnie tam (napis można skopiować z pliku), `-OPReportOnce` naciska klawisz raz.

## Zimny start na próbę
Kopia `Overprint.exe` pod nową nazwą dostaje pusty cache sterownika NVIDII (cache jest per nazwa programu), więc ładowanie trwa jak u nowego gracza, bez czyszczenia czyjegokolwiek cache.

## Następne kroki
1. `bash Saved/runshots.sh 1920x1080` (też 1280x720, 3440x1440) – regresja menu; wszystko powinno dać `ok`.
2. Build standalone: `Build.bat Overprint Win64 Development <uproject> -WaitMutex`.
3. Pomiar opcji grafiki (zrzut przed/po + czas klatki z `-OPPerf`) i wyrzucenie bezskutecznych.
4. Ekran ładowania (wyżej).
Uwaga: pliki źródłowe mają LF; edytować bez konwersji na CRLF.
