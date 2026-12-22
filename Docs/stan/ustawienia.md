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
- Pomiary „każda opcja zmienia obraz” (różnica zrzutów) i czasy klatki na preset – NIE zrobione. Do usunięcia, jeśli nic nie zmienia: filtrowanie tekstur (podejrzane, tekstury proceduralne), do sprawdzenia.
- Sterowanie ręczne w grze (ruch/strzał po rebindzie) – tylko logika tabeli.
## Niskie opóźnienie
Reflex = plugin `Runtime/Nvidia/Reflex` (ClientOnly), sterowany komendą `ReflexMode=0/1/2`. `r.OneFrameThreadLag=0` / `r.GTSyncType` istnieją, ale nie włączone w menu (bez pomiaru).

## Ekran ładowania shaderów – NIE ZACZĘTY
Plan: nieprzezroczysty ekran w HUD (zamiast świata i HUD), dopóki `PipelineStateCache::NumActivePrecacheRequests()`, `GetNumActivePipelinePrecompileTasks()`,
`FShaderPipelineCache::NumPrecompilesRemaining()` nie są 0 przez kilka klatek po utworzeniu mapy, postaci, broni, dymu, odłamków (wymusić precache tych materiałów za ekranem);
limit 120 s; serwer listen/solo wstrzymuje rozgrzewkę do gotowości lokalnego gracza; Esc i wyjście działają. Co dokładnie liczą liczniki – przeczytać w źródle RHI/RenderCore.
Zimny stan testować BEZ `-clearPSODriverCache` (czyści współdzielony cache sterownika użytkownika): np. tymczasowa stała w materiale zmieniająca hash shadera, potem cofnąć; gęste zrzuty od startu procesu.

## Następne kroki
1. `bash Saved/runshots.sh 1920x1080` (też 1280x720, 3440x1440) – regresja menu; wszystko powinno dać `ok`.
2. Build standalone: `Build.bat Overprint Win64 Development <uproject> -WaitMutex`.
3. Pomiar opcji grafiki (zrzut przed/po + czas klatki z `-OPPerf`) i wyrzucenie bezskutecznych.
4. Ekran ładowania (wyżej).
Uwaga: pliki źródłowe mają LF; edytować bez konwersji na CRLF.
