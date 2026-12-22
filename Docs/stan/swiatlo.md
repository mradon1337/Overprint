# Swiatlo (22.12.2026) — gałąź `swiatlo`, kopia `Saved/Wk_swiatlo`

## Wniosek
Rekomendacja: **wariant A (własny wolumen irradiancji)**. GPU Lightmass (B) działa headless, ale wymaga zmiany całego projektu
(RayTracing, AllowStaticLighting, skin cache), nie obejmuje zniszczalnych ani postaci i wymaga mapy jako `.umap` ze statycznymi aktorami.

## 1. Dlaczego SkyLight był czarny (naprawione)
`SkyDistanceThreshold` domyślnie 150000 cm. Kopuła nieba jest 600 m (60000 cm) od światła, więc przechwytywanie traktowało ją jako geometrię,
a nie niebo → czarny cubemap. Poprawka: `Sky->SkyDistanceThreshold = 20000` (`-OPSkyOldThreshold` przywraca stare). Zrzuty: `Saved/Cmp/S_g0_2.png` (czarny),
`S_g0cube_2.png` (cubemap silnika działał), `S_g0fix_2.png` (po poprawce). Sam SkyLight daje płaską, jasną poświatę bez okluzji (cienie giną), więc
nie wystarcza; w wariancie A jest wyłączony (nie tworzony; `-OPSkyOn` / `-OPSky=cube|boost` do testów).

## 2. Wariant A — jak działa
`OPLight.h/.cpp` (`UOPLightSubsystem`, podsystem świata, nie na dedykowanym serwerze).
- Scena: voxele 25 cm (to samo co klocki zniszczalnych), 4 m wysokości, ściany `#` 4 m, skrzynie 1/2 m, zniszczalne `w`/`k` jak w `AOPMap::SpawnBreakables`.
  Podłoga to płaszczyzna Z=0. Albedo per komórka z callbacka (`AOPEnv::BuildLighting` używa `LookOf`).
- Sondy co 50 cm (120x96x8 dla małej mapy), 256 promieni Fibonacciego (losowy obrót na sondę), ścieżka do 3 odbić, słońce z NEE + cień,
  niebo gradientem. Wynik: SH L1 na kanał koloru (`a0 + 2*mean(L w)·n`), 3 tekstury wolumenowe RGBA16F (`LightVolR/G/B`).
- Ochrona przed przeciekiem: sonda w całkowicie litych voxelach jest nieważna i wypełniana sąsiadami (dylatacja 6 przejść);
  sonda przy ścianie startuje ze środka wolnych voxeli; materiał próbkuje w `P + N*20 cm`; lekkie wygładzanie tylko ważnych sąsiadów.
  Poza wolumenem (skyline) materiał wraca do starej półkuli, więc nic nie jest czarne.
- Materiał: `light_volume_ambient()` w `Scripts/make_materials.py` (jeden węzeł: UVW + 3 odczyty + SH → `base * E`).
  `M_Paint` już ją woła. **M_Suit / M_Prop**: dodać wywołanie `light_volume_ambient(mat, base_rgb_expr, normal_expr, world_pos_expr)` w miejsce własnej półkuli
  (w C++ `OPLightBind` jest już wywołane przy tworzeniu MID postaci, broni w ręku i `OPPaint`; inne miejsca tworzące MID z tych materiałów muszą je wołać).
  Parametr `LightGain` (skalar) = siła; `-OPLightGain=0..` do testów.
- Cache: `Saved/OPLight/light_<hash>.bin` (hash voxeli+parametrów+albedo). Na paczce pierwszy start liczy (1,5 s), kolejne czytają plik (3 ms).
- Zniszczalne: `AOPMap::OnBreakableChanged` → `NotifyBreakable`; w `Tick` (gdy brak zadania) aktualizowane voxele tej ściany, potem
  re-bake sond w promieniu 6 m (wątek roboczy, `Async`), po skończeniu upload 3 tekstur (ok. 2–3 ms w wątku gry, co najwyżej co 0,1 s, scalane).
  Zmierzone: 320–520 ms w tle na ruszone ściany; wygląda dobrze po przebiciu (zrzut `B2_7.png`).

### Jak przebudować
Nic ręcznie: bake przy starcie (albo cache). Wymuszenie: `-OPLightRebake`. Materiały: `bash Scripts/materials.sh` (tworzy też `M_Cloud`, `M_PaintHemi` do A/B).
Parametry (kolory nieba, gain, promienie, odbicia): `FOPLightParams` w `OPLight.h`. Duża mapa: `Build()` zakłada `GW/GH` z `AOPMap` i podłogę Z=0 / ściany 4 m;
przy wysokościach 0–3 m trzeba w `UOPLightSubsystem::Build` (stempel sceny) wstawić wysokości podłogi/ścian z nowej siatki i podnieść `VZ` (teraz 16 voxeli = 4 m, `PZ` = VZ/2).

### Skalowanie (wartości oczekiwane, nie zmierzone na dużej mapie)
Mała: 92k sond, 1,55 s bake (wielowątkowo, ten komputer), 2,1 MB GPU, voxele 0,74 MB, pamięć CPU tymczasowa 4,4 MB.
Duża 112x100 m: ok. 4x → ok. 6–8 s bake, ok. 8,5 MB GPU, voxele ok. 3 MB. Dla słabszych CPU zalecany bake offline i cache wysyłany z grą (`Content/Baked`, trzeba dodać do staged non-UFS).

## 3. Wariant B — GPU Lightmass
Próba: `Scripts/gplm_test.py` (edytor offscreen, mały dziedziniec z 7 StaticMeshActorów + słońce/niebo stationary).
Wymaga: plugin GPULightmass w .uproject, `r.RayTracing=True`, `r.SkinCache.CompileShaders=True` (bez tego fatal), `r.AllowStaticLighting=True`.
Wyniki: bake headless działa (`GPULM` przez `UGPULightmassSubsystem` z Pythona), 1,2 s dla malutkiej sceny, BuiltData 715 kB;
zapis `.umap` + `_BuiltData`; poziom renderuje się w forward z wypalonym światłem (`Saved/Cmp/GPULM_test.png`, jakość niemiarodajna — niska rozdzielczość lightmap, domyślne ustawienia).
Pierwsze uruchomienie z RT skompilowało ok. 3 min shaderów edytora; włączenie RT/skin cache w projekcie powiększa permutacje shaderów całej gry (nie sprawdzano rozmiaru paczki).
Konsekwencje: mapa musiałaby być poziomem `.umap` (dziś budowana kodem z tekstu), zniszczalne i postacie nie mają baked (potrzebny volumetric lightmap/sondy → i tak własny wolumen),
`r.AllowStaticLighting=True` wyłącza część ścieżek (dla stylu nie przeszkadza), czas pieczenia mapy 110x100 m nieznany (nie mierzony), plugin eksperymentalny.
Nie wdrażano dalej: A daje ten sam efekt bez tych kosztów i obsługuje niszczenie.

## 4. Wykończenie obrazu (`OPApplyLook`, poziom `-OPLook=0|1|2`, domyślnie 2; do podpięcia pod menu ustawień)
- 1: bloom 0,22 (próg 1,05), krzywa filmowa (slope .86 / toe .5), nasycenie 1,12, split toning (ciepłe światła / chłodne cienie), winieta 0,25.
- 2: + AO ekranowe (0,55, promień 70) — w forward efekt prawie niewidoczny, do ponownej oceny/pomiaru; chmury (światło-funkcja `M_Cloud`, dryf 0,7 m/s, ~38% przyciemnienia),
  promienie słońca (LightShaftBloom 0,07), mgła z kierunkowym rozpraszaniem (ciepła, przy słońcu).
- Kontakt na małej skali nadal robią statyczne mapy AO w materiałach (podłoga `AOTex`, przyciemnienie przy ziemi). Sonda 50 cm nie daje AO na 10 cm.

## 5. Pomiary
Zrzuty (przed → po), 8 widoków `-OPTour`: `Saved/Cmp/A0_N.png` (stan wyjściowy) → `B2_N.png` (wolumen + poziom 2); pośrednie: `B0` (półkula, look 0), `B1` (wolumen, look 0).
GPU (ms, `-OPPerf`, 1920x1080, 10 s; **komputer współdzielony z innymi budowami/grami agentów → szum 2–3x**):
| konfiguracja | GPU śr. (najlepszy bieg) | mediana najlepsza |
|---|---|---|
| start (stara półkula) | 1,80–2,15 | — |
| półkula, look 0 | 2,51 | 2,56 |
| wolumen, look 0 | 3,16 | 3,04 |
| wolumen, look 1 | 4,39 | 4,45 (zakłócone) |
| wolumen, look 2 | 2,95 | 2,91 |
Wnioski: koszt wolumenu (3 odczyty + ok. 20 instrukcji) i poziomów 1–2 jest w granicy szumu; nie udało się go rzetelnie rozdzielić. Do powtórzenia na pustym komputerze (pętla `Scripts/swrun.sh ... -OPPerf`).
Bake 1,55 s, wczytanie cache 3 ms, tekstury 2,11 MB, re-bake zniszczalnej 320–520 ms w tle.

## Ryzyka / niesprawdzone
- Koszt GPU na nieobciążonym komputerze; paczka (`Overprint.exe`) uruchomiona tylko jako cel budowania.
- M_Suit/M_Prop dalej na starej półkuli (postacie nie dostają odbić) do czasu podpięcia funkcji.
- Skyline poza wolumenem używa półkuli; wolumen nie obejmuje powyżej 4 m (górne piętra dużej mapy).
- Duża mapa: wysokości, gradienty 0–3 m, schody — scena sond zakłada płaską podłogę.
- Klienci liczą wolumen sami (deterministycznie, ten sam hash); klient dołączający w trakcie rundy dostaje zmiany z `OnBreakableChanged`.
