# Rewizja całego projektu (22.12.2026, po v0.3.0)
Zrobili ją niezależnie Sonnet 5.6 (cały kod, skrypty i dokumenty, tylko odczyt) i Opus 5.6 (strzelanie, ruch, przebieg rundy). Pełne raporty: `sonnet56_cz1..4.md`, `opus56.md`.
Znaleziska pochodzą z czytania kodu. **S** = główna sesja sprawdziła miejsce w kodzie lub w logu, **R** = tylko raport, sprawdzić przed naprawą. Nic nie było jeszcze odtwarzane w grze.

## Paczka 1: strzelanie i trafienia
| # | Błąd | Miejsce | |
| --- | --- | --- | --- |
| 1 | Historia pozycji nie rośnie, gdy host ma ponad 250 FPS: brak cofania czasu dla graczy dołączonych (symulacja logiki: 160 wpisów przy 240 FPS, 1 wpis przy 300 i 360) | OPLagCompComponent.cpp:157 | S |
| 2 | Ślad i dziura strzelającego bez rozrzutu, serwer losuje inny kierunek | OPWeaponComponent.cpp:540, 672 | S |
| 3 | Pierwszy strzał po przeładowaniu odrzucany u gracza dołączonego | :633 | S |
| 4 | Zmiana broni kasuje czas do następnego strzału (snajperka 0,4 s zamiast 1,5 s) | :232 | S |
| 5 | Odrzut wraca za późno i skokiem, najgorzej w snajperce | :483 | S |
| 6 | Wymuszona zmiana broni (zakup, rzut) nie zeruje stanu u klienta: przybliżenie, przeładowanie, czas strzału | :134, :232 | S |
| 7 | Strzał z innej wysokości niż kamera podczas kucania; w skoku kamera podskakuje o 25 cm | OPCharacter.cpp:651, 676 | S |
| 8 | Klik krótszy niż klatka przepada; kolejność ticków broni i kontrolera nieustalona | OPWeaponComponent.cpp:488 | S |
| 9 | Host widzi graczy dołączonych bez interpolacji | OPLagCompComponent.cpp:176 | S, zmierzyć |
| 10 | Strzał może wyprzedzić ostatni ruch: gorszy rozrzut po zatrzymaniu | :611 | R, zmierzyć |

## Paczka 2: runda, zakupy, obserwowanie
| # | Błąd | Miejsce | |
| --- | --- | --- | --- |
| 11 | Bomba znika, gdy niosący wyjdzie z gry | OPGameMode.cpp:259 | S |
| 12 | Rozbrajanie w ruchu i ze strzelaniem; podpowiedź od 250 cm, serwer od 150 cm | OPGameMode.cpp:386, OPHUD.cpp:329 | S |
| 13 | Ponowny zakup posiadanej broni zabiera pieniądze | OPWeaponComponent.cpp:365 | S |
| 14 | Otwarty sklep nie zamyka się i przejmuje klawisze 1-5 | OPPlayerController.cpp:579 | S |
| 15 | Obserwowanie: pochylenie widoku, kucanie, przełączanie na przeciwników; przybliżenie zostaje po śmierci | OPPlayerController.cpp:232, OPCharacter.cpp:675 | S |
| 16 | Bomba pika po rozbrojeniu | OPGameMode.cpp:439 | R |
| 17 | Brak komunikatu o nieudanym dołączeniu i utracie hosta, brak limitu 10 graczy | cały projekt | S (brak obsługi) |

## Paczka 3: boty
| # | Błąd | Miejsce | |
| --- | --- | --- | --- |
| 18 | Boty z rozkazem pilnowania idą całą drogę wolnym krokiem i patrzą nie tam, gdzie idą | OPBotController.cpp:682 | S |
| 19 | Rozbrajający bot wybierany co klatkę, przerywa rozbrajanie; odchodzi też, gdy nie ma już czasu na drugą próbę | OPBotBrain.cpp:249, OPBotController.cpp:657 | S, R |
| 20 | Zacięty bot dostaje tę samą drogę i po trzech próbach się poddaje; zapamiętane przeszkody nigdy nie znikają | OPPath.cpp:333, OPBotController.cpp:529 | R |
| 21 | Rotacja obrońców nie działa po powtórnym uruchomieniu meczu | OPBotBrain.cpp:262 | R |
| 22 | Bot stoi przy własnym ładunku | OPBotController.cpp:713 | R |

## Paczka 4: obraz i płynność (część zależy od wyboru nowego stylu)
| # | Błąd | Miejsce | |
| --- | --- | --- | --- |
| 23 | Brakujący materiał nadrzędny M_Paint: 12 materiałów (doniczki, skrzynki, pnie, kamień) w kolorze domyślnym | make_materials_nature.py:924 | S (log) |
| 24 | Po drugim wczytaniu mapy (gra z menu, hostowanie) znikają łuki | OPDress.cpp:639 | S |
| 25 | Światło po naprawie ścian liczone jednym wielkim prostokątem na początku rundy | OPLight.cpp:568 | S, zmierzyć |
| 26 | Rośliny na osłonach i pnącza zasłaniają graczy, na niskich ustawieniach ich nie ma | OPDressNature.cpp:198, 227 | S (kod), zmierzyć |
| 27 | Cień przy ścianach na podłodze liczony dla starej mapy 60 x 48 m | make_materials.py:241 | S |
| 28 | Bloom i winieta wyłączone na stałe mimo ustawienia; zmiana efektów nie działa od razu | OPPlayerController.cpp:49 | S, R |

## Paczka 5: porządki
Sterowniki testów, studio i pomiary poza plikami gry; publish.sh z listą dozwolonych folderów zamiast zakazanych; package.sh domyślnie z HEAD i z kontrolą brakujących plików; `pktest.sh` do `Scripts`; usunięcie jednorazowych skryptów; aktualizacja dokumentów; paczka Shipping zamiast Development; błąd w pomiarze szarpania (nawias w komentarzu, OPPlayerController.cpp:346).

Stan 23.12.2026 (gałąź `porzadki`): zrobione poza paczką Shipping (tylko zbadana, patrz `stan/PLAN.md`) i przenoszeniem testów z plików wtedy zajętych. Błąd szarpania był już naprawiony wcześniej (commit d695168).

## Ocena
Podstawa jest do zachowania: ruch, tabela broni, ekonomia, wyszukiwanie dróg, niszczenie i efekty. Żaden plik nie wymaga pisania od nowa.
Uwaga do raportu cz. 4, punkt 5: samo budowanie w package.sh jest sprawdzane, bez kontroli jest tylko pakowanie.
