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
