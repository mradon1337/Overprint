# Siec / lag compensation - stan (22.12.2026)

## Zrobione
- Sterownik `-OPAuto` (OPPlayerController.cpp: TickAuto, tylko !UE_BUILD_SHIPPING): kupuje karabin/SMG, idzie A* do najblizszego wroga, strafuje co 0.5 s, skacze, kuca, celuje w wyrenderowany srodek ciala, strzela przez Wp->SetTrigger. Logi `OPNET stats` 1/s (ping, corr, maxCorr, jitJump, jitDev, snapGap, fps).
- `-OPNoSpread` (OPWeaponComponent.cpp: OPNoSpread()) zeruje rozrzut i odrzut. `OPNET shot` (klient, FireOne) i `OPNET server` (ServerFire) z n=, clientHit/hit, rewindMs, pozycjami ofiar.
- Liczenie korekcji ruchu: OPMovementComponent.cpp OnClientCorrectionReceived (`OPNET corr`).
- Diagnostyka: `-OPMapDump`, `-OPJitLog`, LagComp::DebugOffset/DbgGap*.

## Bledy znalezione i naprawione
1. OPMovementComponent.h (FNetworkPredictionData_Client_OP): limit 96 zapisanych ruchow konczyl sie przy 500+ fps i 50+ ms ("Hit limit of 96 saved moves", 8x w biegu 50 ms) -> MaxSavedMoveCount = 192. (po poprawce 100 ms: brak ostrzezen w L100b).
2. OPLagCompComponent.cpp OnRep_Snap: pierwszy "snapshot" z Time=0 psul estymacje zegara -> `if (Snap.Time <= 0) return`.
3. OPLagCompComponent.h/.cpp: historia pozycji liczona na klatke (96 wpisow = 0.16 s przy 600 fps) -> wpisy co >= 4 ms, RingSize 160.
4. OPWeaponComponent.cpp ServerFire: limit tempa strzalow (tokeny) odrzucal serie dochodzace paczkami przy jitterze (3-5 odrzuconych na bieg 100 ms) -> zapas 0.25 s zamiast 0.1 s. Po poprawce: 0 odrzuconych.
Nie zmieniono: wygladzanie zegara renderu (probowane, bez efektu, cofniete).

## Pomiar (klient z -PktLag, host bez; ok. 3-5 min kazdy, 1 klient + 9 botow, -OPNoSpread)
| lag | trafienia klienta | potwierdzone serwer | korekcje (max cm) | jitter (60 Hz okno, spokojne sekundy) |
| 0 (fixC0) | 130 | 125 (96.2%) | 25 (37, spawn rundy) | mediana 0, p90 9 cm, max 15 |
| 50+-10, 1% loss (L50) | 106 | 102 (96.2%) | 31 (59, przejscie Buy->Live) | p90 9, max 15 |
| 100+-10, 1% loss (L100e) | 154 | 122 (79.2%); 31 strzalow w juz martwa ofiare | 62 (142, maszyna obciazona) | p90 15, max 71 |
- Niezgodnosci przy 0/50 ms: glownie muskanie rogu skrzyni (kwantyzacja kata RPC), 1 prawdziwe pudlo na 106.
- Korekcje: ~2-5 cm przy przejsciu Buy->Live (GetMaxSpeed/CanJump zalezne od fazy z GameState, klient dostaje faze pozniej) i 22-37 cm przy spawnie pionka. Do rozwazenia, niegrozne.
- Jitter: metryka pokazuje 10-15 cm skokow w "czystych" sekundach (nie wyjasnione do konca; dumpy -OPJitLog pokazuja wspolny dla wszystkich botow rytm 5/13 cm, wiec to zegar renderu lub artefakt pomiaru). NIE potwierdzone wzrokiem.

## Teoria dla 100 ms
Po odjeciu strzalow oddanych w ofiare, ktora serwer juz zabil (klient strzela jeszcze ~100 ms po zabiciu, bo nie wie), zgodnosc = 99.2% (1 inny pudlo na 123). To nie jest blad lag compa, tylko "overkill" (tak samo w CS). Ostrzezenie: probka mala, maszyna byla obciazona (ping 130-190 zamiast 110).

## Nie zmierzone / nie sprawdzone
- Dolaczanie w trakcie: klient dolaczajacy w Live spawnuje sie dopiero w nastepnej rundzie (gra jako widz) - dziala, wg screenshotow HUD (kasa, ammo, wynik, czas, "Obserwujesz") ok; druzyny 5-5.
- Zniszczone sciany przed dolaczeniem: NIE testowane. Smierc/spectate klienta: widac na screenach, nie zweryfikowane dokladnie.
- Lag symetryczny (host tez z PktLag), -PktLag po stronie hosta, 2 klientow, szybkosc 30 Hz serwera: nie testowane.
- Jitter wizualny remote graczy nie ogladany (brak wideo).

## Nastepne kroki
1. Powtorzyc 100 ms kilka razy na nieobciazonej maszynie; test symetryczny.
2. Zbadac metryke jitteru (zegar renderu OPLagCompComponent::GetRenderTime vs artefakt pomiaru).
3. Rozwazyc faze Buy/Live jako czas serwera w GetMaxSpeed (usunie korekcje 2-5 cm).
4. Test zniszczonych scian przed dolaczeniem.

## Naprawa strzelania i trafień (22.12.2026, gałąź `naprawa`)

### Co się zmieniło w sieci
- **Historia pozycji** (`FOPPoseRing`): powyżej 250 FPS hosta miała 1 wpis, więc host nie cofał czasu graczom dołączonym. Teraz co najmniej 0,63 s przy każdej liczbie klatek. Test: `-OPLagSelfTest` (log `OPLAGTEST PASS/FAIL`). Wcześniejsze pomiary z tego pliku robiono prawdopodobnie z hostem poniżej 250 FPS.
- **Rozrzut:** ziarno = licznik strzałów + `PlayerId` + numer rundy. Klient liczy kierunek i śledzi pocisk tą samą funkcją co serwer (`OPTraceShot`, zasięg 100 m). Ślad może się różnić, gdy serwer widzi inną prędkość lub kucnięcie, gdy przerwy między strzałami dojdą nierówno (powrót odrzutu) albo gdy wróg lub ściana są u serwera gdzie indziej.
- **Kolejność w klatce:** mysz (kontroler), ruch, broń, kamera. Przed `ServerFire` klient wysyła czekający ruch (`FlushServerMoves`), więc serwer liczy rozrzut z tej samej prędkości.
- **Broń wymuszona przez serwer:** `Slot` nie jest replikowany do właściciela; zakup, rzut i start rundy idą polem `Forced`, klient odsyła `ServerSelectSlot` z tym, co trzyma.
- **Strzał w czasie kucania** startuje z narysowanej kamery (do 50 cm nad docelowym okiem przez ok. 0,1 s). Serwer przyjmuje to w swojej tolerancji 120 cm.

### Host i gracze dołączeni
Kapsuła gracza dołączonego rusza się tylko, gdy przyjdzie jego ruch (128 razy na sekundę, nierówno), więc host przy wysokim FPS widział go stojącego w 90 % klatek. Teraz host rysuje go (`VisualRoot`) interpolacją między pozycjami oznaczonymi **czasem ruchu klienta**, 30 ms za najnowszą, tak jak klient rysuje innych.
- Kapsuła, historia i trafienia botów oraz innych graczy: bez zmian i bez opóźnienia.
- Strzał hosta w takiego gracza jest sprawdzany wprost na narysowanej pozycji (nie na czasie z historii, bo historia zawiera skoki kapsuły, a rysunek nie).
- Boty są u hosta rysowane bez opóźnienia i tak też sprawdzane.
- Koszt: host widzi przeciwnika dołączonego ok. 30 ms później niż jest na serwerze. To ta sama zasada „liczy się to, co widzi strzelający”, którą mają klienci.
- Klient wysyła w strzale czas świata, który ma na ekranie (`GetShotTime`).

### Pomiar (host bez rysowania 1200–1600 FPS, klient `-PktLag=60`, bez `-OPNoSpread`, po jednym krótkim biegu)
| | przed | po |
| --- | --- | --- |
| trafienia klienta potwierdzone przez serwer | 9 z 18 | 9 z 9 (mała próbka, 13 strzałów) |
| kąt między śladem klienta a pociskiem serwera, mediana / p90 | 1,58° / 4,8° | 0° / 0° |
| klatki hosta, w których biegnący klient stoi w miejscu | 90 % | 4 % (w biegu z kontrami: 0 %) |
| korekty ruchu klienta (większe niż 2 cm) | 5 (1) | 5 (1) |

Trzeci bieg (kontra i klik w miejscu zatrzymania, `Bots=0`): różnica prędkości do rozrzutu bez `FlushServerMoves` mediana 21 cm/s, max 57, z nim 0; korekty 4 (1 większa niż 2 cm, przy starcie rundy). Strzały hosta w klienta: 35 par, 6 trafień na ekranie, 6 potwierdzonych.

## Runda w sieci (22.12.2026)
- **Podkładanie i rozbrajanie** zatrzymuje gracza po stronie tego, kto trzyma klawisz (`bUseHold`, `FLAG_Custom_2` w każdym ruchu), więc bez korekt. Zatrzymanie jest tylko tam, gdzie da się użyć (`AOPCharacter::UseModeHere`: ta sama funkcja dla serwera, przewidywania i podpowiedzi na HUD). Bomba rozbrajana jest ze 150 cm w poziomie, 100 cm w pionie, bez ściany po drodze.
- **Test** (`Bots=0`, host podkłada, klient z `-PktLag=60` rozbraja, obaj `-OPUseTest`): podłożone i rozbrojone, po puszczeniu klawisza ruch i strzał od razu, korekty ruchu klienta 0.
- **Przełączniki testowe** (poza Shipping): `-OPUseTest`, `-OPBombToHuman` (wychodzący gracz liczy się jako niosący bombę), `-OPQuitAfter=sekundy`, `-OPMaxHumans=liczba`.

## Komendy
Skrypt: scratchpad run.sh (host i klient jak w zadaniu, host +12 s do klienta). Host:
`UnrealEditor.exe D:/Overprint/Overprint.uproject "/Engine/Maps/Entry?listen?Bots=1" -game -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nosound -OPNoSpread -abslog=D:/Overprint/Saved/Logs/nethost_X.log`
Klient: to samo z `127.0.0.1`, `-OPAuto -OPShots=5 -PktLag=100 -PktLagVariance=10 -PktLoss=1 -abslog=...netclient_X.log`. Timeout 300 s na proces.
Analiza: `grep OPNET` w logach; pary `OPNET shot n=` (klient) z `OPNET server n=` (host).

## Responsywność (22.12.2026)
- Rozpęd do 90 %: 375 → 185 ms, stop po puszczeniu: 410 → 265 ms, stop z kontrą: 125 → 78 ms (wyliczone z wzorów `CalcVelocity`). Stały podkrok 1/240 s: tak samo przy 60 i 500 FPS.
- Klient wysyła ruch 128 razy/s (było 60), Reflex domyślnie włączony (inne karty: `r.OneFrameThreadLag=0`), stuknięcie krótsze niż klatka liczy się.
- Start rundy: klient rusza według zegara serwera, a każdy ruch niesie flagę „zamrożony” (`FLAG_Custom_1`), więc nie ma szarpnięcia. Bieg 60 ms, 5 min: 0 korekt większych niż 2 cm (było 16).
- Koledzy z drużyny nie kolidują (kanały `OP_PAWN_*`), bez korekt w sieci.

## Zegar innych graczy (24.12.2026, gałąź `migawki`)
### Co było źle
- Zegar obrazu liczył się z czasu świata, który w długiej klatce (wczytywanie, przycięcie) stoi, a paczki z tego czasu są już przetwarzane. Po dołączeniu zegar wyprzedzał serwer o 110–320 ms i wracał kilka sekund.
- Gdy gracz stanął, serwer nie wysyłał już migawki, więc klient niósł ciało dalej przez 50 ms (do 28 cm) i trzymał je tam do następnej migawki (do 250 ms).
- Gdy serwer miał klatkę dłuższą niż 0,4 s, jego czas świata zostawał w tyle na stałe, a zegar klienta schodził do niego nawet 8 s.

### Co jest teraz (`OPLagCompComponent.cpp`)
- Zegar z czasu rzeczywistego (`FPlatformTime`), raz na klatkę. Migawka od razu po zatrzymaniu. Gdy przez pół sekundy każda migawka jest ponad 60 ms poniżej zegara, zegar zaczyna od nowa.
- **Opóźnienie obrazu bez zmian.** Stary zegar przez przypadek rysował innych o jedną klatkę bliżej niż `InterpDelay`; pierwsza wersja poprawki to gubiła (+7 ms przy 144 FPS, +17 ms przy 60). Teraz odejmujemy średni czas klatki, najwyżej 17 ms.
- **Granica 50 ms** za najnowszą migawką, tak jak w `UpdateVisual`. Próba 10 ms powodowała zacinanie: przy paczkach co 70 ms biegnący gracz stał w 36 % klatek.
- Wysłany czas strzału (`GetShotTime`) to nadal czas narysowany w ostatniej klatce. Limit cofania 200 ms bez zmian. Obraz hosta (`UpdateHostVisual`) i ruch własny: kod nietknięty.
- `-OPNetOld` na obu końcach: stare zachowanie na tych samych plikach.

### Model bez gry (`python Scripts/netclock_sim.py`), niezależny od obciążenia; błąd ciała przy ruszaniu i zatrzymaniu w cm, p95 / max
Model odtwarza wzory w Pythonie, nie uruchamia kodu gry.
| | stary | nowy | opóźnienie stary / nowy |
| --- | --- | --- | --- |
| 0 ms | 0,7 / 0,7 | 0,0 / 0,2 | 24,6 / 24,6 ms |
| 20 ± 10 ms w jedną stronę | 0,7 / 2,2 | 0,1 / 0,5 | 38,9 / 39,0 ms |
| 20 ms, 2 % strat | 0,7 / 0,7 | 0,0 / 0,7 | 44,2 / 44,2 ms |
| paczki co 70 ms | 2,7 / 8,5 | 2,7 / 8,3 | 53,0 / 53,1 ms |
| klatka klienta 250 ms co 4 s | 6,6 / 81 | 0,0 / 0,2 | 42,6 / 43,1 ms |
| klatka serwera 250 ms co 4 s | 0,7 / 92 | 0,0 / 5,9 | 43,1 / 43,2 ms |

Dodatkowe migawki: +0,15 %. Krok biegnącego gracza na klatkę: tak samo równy jak dotąd.

### Pomiar w grze (31.12.2026)
Pary stara (`-OPNetOld`) i nowa, po jednej na warunek: bez opóźnienia (c0), opóźnienie 20 ms ±10 (c4), 20 ms i strata 2 % (cl). Procesor przed startem zajęty w 26–59 %, więc wartości bezwzględne są przybliżone.

| | stara | nowa |
| --- | --- | --- |
| opóźnienie obrazu, mediana (c0 / c4 / cl) | 29,3 / 47,7 / 51,1 ms | 29,4 / 47,5 / 50,8 ms |
| błąd ciała w pierwszych 8 s, najgorszy | 82 / 89 / 217 cm | 2,6 / 2,9 / 8,0 cm |
| ruszanie i zatrzymanie, p99 | 12,9 / 9,5 / 7,3 cm | 4,4 / 2,2 / 1,8 cm |
| nierówność kroku w biegu, mediana | 0,13 cm | 0,03 cm |

- Wada znaleziona w tej parze: gdy wszyscy stali, zegar obrazu zatrzymywał się na 75–190 ms do następnego odświeżenia co 0,25 s (59–121 klatek w biegu, w starej 0). Klient zgadywał „ruch” z pozycji, a ostatni krok i zatrzymanie często przychodzą w jednym pakiecie.
  Teraz mówi to serwer (`Flags`, bit 2 = poza jak klatkę wcześniej). Powtórka (c0, c4, deathmatch): takich klatek nie ma poza dołączeniem; ruszanie i zatrzymanie p99 0,3–0,5 cm. Lista takich klatek: `Saved/late.py`.
- Deathmatch, 30 ms w jedną stronę: serwer potwierdził 37 z 38 trafień klienta (jedno w chwili śmierci), korekty ruchu 0; stara wersja 47 z 47, korekty 2 (najwyżej 1,4 cm). Dawne korekty ok. 55 cm nie wróciły.
- Nie sprawdzono: 5 na 5 ze strzelającym klientem na nowym zegarze, internetu z drugą osobą. Głowa przy zmianie kucania po poprawce: p95 2,2 cm (c0) i 2,8 cm (c4).

Powtórka: `bash Scripts/netab_all.sh <nr> c0 c4 cl`, potem `python Scripts/bodylog_an.py <nazwy>` i `python Scripts/headbox_an.py <nazwa>`. Inny tryb: `URL=... bash Scripts/netab.sh`.
Każdy bieg ma własny port. Zapis ciał idzie do `Saved/Logs/*.body`, bo zwykły log przy tej liczbie wierszy spóźniał się o minutę.
