# Detale otoczenia (gałąź `detale`)

Warstwa `Source/Overprint/OPDressDetail.cpp` (wywoływana z `OPDress::Build` i `DressUnit`), elementy z `Scripts/make_kit_detail.py`
(43 nowe meshe `SM_*`, tabela w `Docs/stan/detale_tabela.md`). Wszystko własne, deterministyczne, bez kolizji i ticka.

## Co dodano
- **Duże (3–8 m):** wykusz `bay_oriel_a`, galeria `gallery_a`, ślepe arkady `arcade_blind_a`, pilastry, przypory `buttress_a`,
  kominy na fasadzie (`flue_*`), fryzy z płytek pod gzymsem. Plan pasów zajętości (okna, drzwi, balkony, markizy, nisze, medaliony A/B)
  pilnuje, żeby nie nachodziły na siebie. Wykusz i galeria zabierają okna z górnych pięter (`FPlan::Blocked`).
- **Średnie:** odpadnięty tynk (`patchr_*` + cegła/kamień `patchb_*`), łaty `patch_fix_a`, zacieki `stain_a/b`, strefa malowana przy cokole,
  okna okrągłe/lancetowe, kraty, firanki, półotwarte okiennice, drzwi deskowe, daszki nad drzwiami, ściągi, kotwy, kafelki, tabliczki, kable, rury, skrzynki, kwietniki.
- **Podłoga:** rynienki z kamieniami, obrzeża, mech w spoinach, piasek i liście w narożnikach, łatane płyty, wydeptane ścieżki, włazy, ciemne kręgi przy studni/fontannie.
- **Strefa przy ścianie (≤25 cm):** kamienie cokołu, gruz, kępy trawy, wiadro, zwój liny, stos dachówek.
- **Skrzynie:** `crate_e` (pasy), `crate_f` (symbol), `tarp_a` (plandeka) w tej samej bryle kolizji.

## Zasady (wymuszane przez `-OPDressCheck`)
- Nic głębszego niż 15,5 cm przy ścianie (25,5 cm dla listy w `AllowedDepth`), nic na ścianach `w`, skrzyniach, medalionach A/B.
- Palety: tylko `Plaster` dostaje barwę domu; kamień/cegła/drewno dostają biały tint (pułapka: tint Plastra jest mocno niebieski).
- Strefa wzroku 0,8–2,0 m spokojna; mocny kontrast tylko powyżej 2,2 m, w cokole i na podłodze.

## Opcje
- `-OPNoDetail` wyłącza całą warstwę (do pomiarów A-B). Klasy CMid/CSmall podlegają istniejącemu ustawieniu „Szczegóły otoczenia”.
- Log `OPDETSTAT` wypisuje liczbę elementów dużych na starcie.

## Znane ograniczenia / do zrobienia
- Fasady mają gęstą siatkę okien (dwa piętra slotów), więc wykusze i galerie mieszczą się rzadko (kilka na mapę);
  więcej wykuszy wymagałoby usuwania okien na etapie generowania slotów (`OPMap`).
- Brak: lukarna dachowa, zadaszone schody, wnęka sklepowa.
- `-OPDressCheck` nie ma jeszcze osobnego testu pokrycia ścian `w` przez nowe elementy (unika ich przez `NearBr`).

## Pomiary (RTX 4070 Ti, 1080p, `-OPPerf -OPPerfCam=v_rynek_w`, A-B-A-B z `-OPNoDetail`)
- Wywołania rysowania: 1327–1333 → 1765–1772 (**+440**, budżet był +350, przekroczony; cull i większe kawałki nie zmniejszają liczby komponentów, dalsze cięcie = mniej typów elementów w widoku).
- GPU: pomiary bardzo zaszumione (inni agenci dzielą kartę, mediany 1,9–10 ms w obu wariantach); najlepsze serie: z detalami 1,90 ms, bez 1,85 ms (baza z zadania 1,86 ms).
- Wątek gry: 1,2–1,7 ms z detalami, 1,1–1,4 ms bez (szum duży).
- Start: 14 764 elementy zamiast 13 191, komponentów 811 zamiast 599, budowa 13–26 ms + komponenty 180–350 ms (bez pogorszenia względem bazy).
- Kontrole: `-OPDressCheck` PASS (7457 elementów, 0 naruszeń), `-OPMapCheck` PASS, runda botów `-OPWatch` bez błędów.
