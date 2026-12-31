# Overprint (nazwa robocza) – przekazanie projektu do Claude Code

Rozmawiaj po polsku. Użytkownik (Mateusz) dużo grał w CS:GO, CS2 i Valoranta, na co dzień pisze w C#/.NET.
Kod gry piszesz Ty, on testuje. Chce zagrać jak najszybciej, więc najpierw grywalność, potem ozdoby.

## Stan na 31.12.2026
- **Zacznij od `Docs/stan/PLAN.md`**: gałęzie, co działa, kolejność następnych kroków, na co czekamy.
- Gra działa: mecz 5 na 5 z botami, runda z bombą, ekonomia, bronie, dźwięki, niszczenie, gra sieciowa (sprawdzona na jednym komputerze do 100 ms).
- v0.7.0 (23.12.2026): styl Noc lampionów, własne osłony i malowidła, sylwetki drużyn, głowa zgodna z polem trafienia, sklep jako koło, mądrzejsze boty.
- v0.7.1 (25.12.2026): nowy wygląd całej mapy, osobny wzór odrzutu dla każdej broni, nagrane kroki, postacie bez peleryn, poprawki mapy, równiejsze boty, automatyczny poziom grafiki, F8.
- v0.8.0 (27.12.2026): deathmatch, ćwiczenie odrzutu, edytor detali mapy, nowe stroje postaci, nowa grafika osłon, wody i chmur. Sieci i płynności przed wydaniem nie sprawdzano (prośba użytkownika).
- v0.9.0 (31.12.2026): mapa większa o 50%, ściany i skrzynie do zniszczenia jako modele, nowe domy, zegar obrazu innych graczy, poprawki detali mapy, boty nie przegrywają na czas. Nie próbowano gry przez internet z drugą osobą.
- Specyfikacja (starsza niż decyzje poniżej): https://claude.ai/artifact/KiDDJSHTupr5XCPzxe5P77
- Gdy specyfikacja mówi coś innego niż ten plik, obowiązuje ten plik.

## Praca z projektem
- Budowanie: `bash Scripts/build.sh` (edytor), `bash Scripts/build.sh OPHUD` (jeden plik). Otwarty edytor blokuje pełne budowanie.
- Test bez okna, boty grają same: `bash Scripts/watch.sh 75 5 -OPWatch`, zrzuty w `Saved/Shots`, log w `Saved/Logs/watch.log`.
  Zbiorczy zrzut: `Scripts/sheet.ps1 -Prefix host -Idx '0,5,8' -Out sheet.png`.
- Materiał `M_Flat` powstaje ze skryptu: `bash Scripts/materials.sh`. Kolory palety są w `OPVisuals.h`.
- Paczka do grania: `bash Scripts/package.sh` buduje ostatni commit w osobnej kopii (`Saved/PackSrc`) do `Dist/Windows`.
- Budowanie i testy kilku agentów naraz tylko przez wspólną kolejkę: `bash /d/Overprint/Scripts/kolejka.sh build|test|gpu|cisza <polecenie>` (gpu i cisza czekają, gdy użytkownik gra; cisza = pomiary FPS i sieci).
- Git, commit po każdym działającym etapie. Każdą wersję wgraną do `Dist` wysyłać na GitHub (prośba użytkownika, 22.12.2026):
  `bash Scripts/publish.sh v0.2.0 "opis"`. Repozytorium jest publiczne (decyzja użytkownika): https://github.com/mradon1337/Overprint. Nigdy nie wysyłać zwykłym `git push`: skrypt wycina pliki Epica z całej historii.
  Do każdej wersji dołączyć ZIP z grą w Releases (`gh release create ... --verify-tag`), z `Docs/wydanie/LICENCJA.txt` w środku i bez folderu `Saved`; najpierw rozpakować i uruchomić.
- Test sieci nie przy każdej iteracji (prośba użytkownika, 22.12.2026): tylko gdy zmienia się ruch, trafienia lub replikacja, i wtedy jeden krótki. Reszta: budowanie, mecz botów, wydanie.
- Główna sesja dyryguje i sprawdza, większe zadania piszą agenci na Opusie 5.6, wysiłek niski (prośba użytkownika, 24.12.2026; wcześniej Sonnet 5.6, średni): typ agenta `overprint-dev`, bez skrótów nazw modeli (skrót `sonnet` uruchamiał 5.5).

## Decyzje użytkownika
- Silnik: Unreal Engine (nie Unity).
- Tryb 5 na 5 z bombą. Boty uzupełniają składy.
- Użytkownik ma móc hostować grę dla innych.
- Granaty: na razie tylko smoke jak w CS-ie i flash. Pomysł z farbami odrzucony.
- Anti-cheat: na razie pomijamy.
- Gra ma działać super płynnie. To priorytet.
- Gra i ruch gracza mają być maksymalnie responsywne (22.12.2026): ważniejsze niż grafika. Żadnego wygładzania myszy i kamery ani dodatkowych klatek opóźnienia,
  Reflex domyślnie włączony, ruch na serwer 128 Hz, zero korekt ruchu w sieci. Każdą większą zmianę sprawdzać pod tym kątem.
- Styl graficzny: **Noc lampionów** (wybór użytkownika, 23.12.2026, z trzech prototypów; zastępuje „ciepłe słońce”): to samo miasto nocą w święto lampionów,
  niebieska godzina, ciepłe plamy światła z papierowych lampionów, świecące okna, księżyc. Malowane, stylizowane materiały w jakości Valorant / Overwatch, nierealistycznie.
  Wróg magenta, sojusznik cyjan, obaj świecą; różu i magenty nie ma nigdzie indziej na mapie. Gracz musi być widoczny szybciej niż tło, także w cieniu.
- Mapa ma być duża, porównywalna z mapami Valoranta (22.12.2026; wersja 60 x 48 m była za mała). Skala liczona czasem dojścia:
  atak do site'u 14–17 s, obrona 5–7 s, rotacja 13–17 s. Trzy linie, różne wysokości, jeden poziom chodzenia na pole.
- Grafika ma robić wrażenie: stylizowana, ale jakości filmu 4K (22.12.2026), czyli filmowe światło, bogaty detal, ostre materiały z bliska.
  Płynność nadal jest priorytetem, więc najcięższe efekty da się wyłączyć w ustawieniach.
- Kolory miasta: granatowe niebo, łupek, śliwka, morski, bursztynowe światło (23.12.2026, razem ze stylem; wcześniejsza paleta „chłodne wybrzeże” nieaktualna).
- Mapa ma mieć dużo więcej detali; jej wielkość na razie jest dobra (22.12.2026, po zagraniu).
- Wszystkie modele otoczenia robimy sami, bez gotowych paczek z Fab (22.12.2026, zmiana wcześniejszej zgody).
- Sklep ma być kołem: najpierw kategorie, potem wybór broni (23.12.2026, po zobaczeniu listy w v0.5.0).
- Uwagi po v0.7.0 (23.12.2026): kroki brzmią fatalnie (były jednym sztucznym szumem), detale mapy mają sporo błędów (nakładanie, ucięcia, rzeczy bez podparcia),
  a gra „wygląda za bardzo jak mobilka”. Najpierw poprawność i jakość tego, co jest, dopiero potem nowe ozdoby. Zdjęcia mapy oglądać w pełnej rozdzielczości, nie na arkuszach.
- Nowy wygląd z prototypu (cienie kontaktowe, chłodny cień i bursztynowe światło, odblaski lampionów, zużyte krawędzie) wprowadzić na całą mapę (24.12.2026, po obejrzeniu zdjęć).
- Prośby z 24.12.2026 (wieczór, po graniu w v0.7.0): usunąć peleryny postaci; popracować nad odrzutem i jego wzorami w każdej broni; naprawić błędy tekstur mapy i przenikanie ubrań postaci;
  dodać tryb deathmatch i edytor mapy do ręcznego ustawiania detali; mapa większa o ok. 50% (użytkownik niepewny; przyjęte: 50% powierzchni, czyli ok. 22% na bok, czasy dojścia rosną o tyle samo);
  być bardzo ambitnym w grafice i wyglądzie gry.
- Większa mapa (0.8.0): układ 134 x 119 m zatwierdzony przez użytkownika 24.12.2026 (o 50% więcej miejsca do chodzenia; nowe: Schodki, Przesmyk, Warsztat, Taras).
  Czasy docelowe od tej wersji: atak do site'u 17–20 s (drogi okrężne do 21 s), obrona do bliższego 6–9 s, rotacja 16–20 s. Zastępują wartości z 22.12.2026.
- Niszczenie mapy w stylu Teardowna, „w pewnym sensie” (21.12.2026). Ma nie być odczuwalne w FPS-ach.
  Potwierdzone: tylko wybrane elementy, nie cała mapa, oraz kupowany ładunek wyburzeniowy
  (ok. 600, przyklejany do ściany i odpalany). Bez granatu wybuchowego.

## Środowisko (komputer "hipo", Windows x64)
- Unreal Engine 5.9.0 w `D:\UE_5.9` (wersja z launchera).
- Visual Studio 2026 Community: `C:\Program Files\Microsoft Visual Studio\18\Community`.
- Windows SDK 10.0.26100.0.
- Folder na projekt: `D:\Overprint` (użytkownik miał go utworzyć). Nie ruszaj `D:\VS Projekty`.

### Kompilator (rozwiązane)
Używany jest MSVC z serii 14.50 (potrzebne 14.50.35723 lub nowsze, składnik `Microsoft.VisualStudio.Component.VC.14.50.18.0.x86.x64`).
`D:\UE_5.9\Engine\Config\Windows\Windows_SDK.json` zakazuje serii 14.51 (błąd optymalizatora psujący pamięć), a 14.52 jest spoza listy zalecanych.
Nie obchodź blokady przez edycję tego pliku JSON.

## Propozycje techniczne (moje, do zmiany, gdy coś nie działa)
- Projekt C++; `BuildSettingsVersion.V8`, `EngineIncludeOrderVersion.Unreal5_9`.
- Ruch: podklasa `UCharacterMovementComponent`, szybkie zatrzymanie po kontrze, cichy chód, kucanie.
  Predykcja klienta z CMC. Mover jest nadal eksperymentalny, więc go nie używać.
- Serwer 128 Hz (`NetServerMaxTickRate`), `SetNetUpdateFrequency` zamiast bezpośredniego pola (przestarzałe od 5.5).
- W API ruchu używać `FMovementBaseInterfaceData`; wersje z `UPrimitiveComponent*` są przestarzałe od 5.8.
- Pozostali gracze: własny bufor migawek z czasem serwera i interpolacja zamiast wygładzania CMC.
- Strzał: klient wysyła czas renderowanego świata, pozycję i kierunek. Serwer sprawdza dane,
  cofa hitboksy do tego czasu (limit ok. 200 ms) i decyduje o trafieniu.
- Mapa: siatka w tekście budowana z instancjonowanych brył; ta sama siatka służy botom do A*.
  Dzięki temu nie trzeba navmesha ani ręcznego układania poziomu.
- Niszczenie (projekt, niesprawdzony pomiarami): zniszczalne są cienkie ściany, drzwi, skrzynie i barykady;
  podłogi i grube mury nie. Klocek ok. 25 cm. Siatka mapy ma to uwzględniać od kroku 2.
  - Nietknięta ściana to jedna bryła i jedna kolizja. Na klocki dzieli się dopiero po pierwszym trafieniu,
    a sąsiednie całe klocki są łączone w większe bryły. Przebudowa tylko trafionej ściany.
  - Duże wybuchy rozłożone na kilka klatek: kolizja od razu, wygląd z limitem czasu na klatkę.
  - Klocki bez Chaos Destruction, bez Ticka i bez osobnych aktorów. Odłamki to efekt lokalny z pulą i twardym limitem,
    nie blokują ruchu ani strzałów.
  - Serwer decyduje i wysyła numery usuniętych klocków (dołączający gracz dostaje cały stan).
    Pamięta czas usunięcia klocka, żeby cofanie czasu przy strzale widziało ścianę taką jak strzelec.
  - Boty: po zniszczeniu aktualizacja tylko zmienionych pól siatki A* i widoczności. Reset mapy co rundę.
  - Próg odbioru: w teście najgorszego przypadku (10 graczy strzela w ściany + wybuch) niszczenie kosztuje
    najwyżej 0,5 ms na klatkę i nie powoduje widocznych przycięć. Gdy nie mieści się w progu, zmniejszyć zakres.
- Hitboks ma się pokrywać z widoczną postacią.
- Obraz: renderowanie forward z MSAA, jeden księżyc z cieniami kaskadowymi, światło lampionów wypalone w objętości światła (`OPLight`), proceduralne „malowane” materiały.
  Kolor przeciwnika zarezerwowany tylko dla przeciwnika. Bez Lumena, Nanite, VSM, TAA i rozmycia ruchu.
  Kierunek do sprawdzenia: mapa zapisana skryptem jako poziom .umap ze światłem wypalonym w GPU Lightmass (odbite światło prawie bez kosztu
  w grze), a słońce i cienie postaci dynamiczne. Zniszczalne elementy muszą wyglądać dobrze także po usunięciu.
- Modele postaci (Manny/Quinn), broni (karabin, pistolet) i animacje pochodzą z szablonów silnika: `D:\UE_5.9\Templates\TemplateResources`.
- HUD: celownik, HP, amunicja, pieniądze, czas, wynik, lista zabójstw, menu kupowania, FPS, ping, strata pakietów.

## Zasady gry (wartości startowe)
- Runda: 12 s kupowania, 100 s gry, 35 s do wybuchu, 6 s rozbrajania. Gra do 13, zmiana stron po 12.
- Start 800, wygrana 3000, przegrana 1900 + 400 za każdą kolejną z rzędu (maks. 3100), zabójstwo 300, podłożenie 300.
- Smoke ok. 18 s, zasłania widok także botom. Flash zależy od odległości, kierunku patrzenia i linii widoku.

| Broń | Cena | Tułów | Głowa | Strz./min |
| --- | --- | --- | --- | --- |
| Pistolet | 0 | 28 | 98 | 400 |
| Ciężki pistolet | 600 | 45 | 135 | 200 |
| Pistolet maszynowy | 1400 | 22 | 66 | 900 |
| Karabin cichy | 2700 | 30 | 105 | 660 |
| Karabin ciężki | 2700 | 36 | 144 | 600 |
| Snajperka | 4500 | 115 | 115 | 40 |

Stały wzór odrzutu, celny pierwszy strzał z miejsca, rozrzut w ruchu liczony na serwerze.

## Kolejność pracy
1. Sprawdź kompilator (wyżej) i to, że pusty projekt C++ się buduje.
2. Mapa, ruch, jedna broń, 1 gracz. Uruchom i sprawdź.
3. Trafienia z cofaniem czasu, test z dwoma klientami i sztucznym opóźnieniem (`Net PktLag`).
4. Runda z bombą, ekonomia, zakupy, wszystkie bronie.
5. Niszczenie mapy, z pomiarem wydajności przed i po.
6. Boty do 5 na 5.
7. Smoke i flash.
8. Menu: gra z botami, hostowanie, dołączanie po IP (UDP 7777).
9. Styl graficzny, dźwięki, paczka `.exe` dla znajomych.

Po każdym kroku skompiluj, uruchom i napraw błędy, zanim zaczniesz następny.
