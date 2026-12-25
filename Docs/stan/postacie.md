# Stan: postacie (branch postacie, kopia D:\Overprint\Saved\Wk_postacie)

Kompiluje sie (edytor, Development). NIE sprawdzono: cel standalone `Overprint Win64 Development` (zrobic przed mergem do main).
Mapa (branch mapa 847fb35) jest zmergowana. Testowe swiatla usuniete (flaga -OPTestLight nie istnieje).

## Jak to dziala
- Animacja: `OPAnim.*`. Natywny `UOPAnimInstance` + `FOPAnimProxy` (bez AnimBP). Probkuje klipy Epic Manny (`Content/Characters/Mannequins/Anims`),
  mieszanie 8 kierunkow walk/jog fazą z dystansu (brak slizgania), idle, jump/fall/land, gorna polowa: reload/equip, additive fire.
  Celowanie: 60% pitch na kregoslup, 40% na obojczyki, szyja/glowa dostaja reszte (glowa patrzy wzdluz celu).
  Kucanie: pelvis w dol (CrouchDrop = 1.8*(90-HH) = 45 cm) + dwustawowe IK nog. Smierc: 6 klipow wg kierunku (DeathVariant, replikowany), ostatnia klatka + dociagniecie przewrotu, bez ragdolla.
  Lewa reka: IK dwustawowe na punkt chwytu broni (`OPLeftGrip` w OPView.cpp, przestrzen modelu broni; tylko SMG i karabiny).
- Wizualna predkosc liczona z ruchu `VisualRoot` (dziala dla zdalnych graczy z interpolacja OPLagComp).
- Widok FP (`OPCharacter::UpdateFirstPerson`): ramiona `FPArms` na kamerze (FirstPerson primitive, FOV 80, skala 0.5). Poza bazowa jedna klatka klipu pistoletowego (rece wyciagniete, tulow za kamera).
  Kotwica: socket HandGrip_R trafia w stala pozycje (`-OPFPOff=x,y,z`, `-OPFPRot=p,y,r`, `-OPFPScale=`). Procedura: sway myszy, bob, oddech, kick, dip skoku, PRZEŁADOWANIE i DOBYCIE proceduralne (bez klipow, wiec nic sie nie rwie). Lewa reka podczas reloadu schodzi do magazynka (LeftExtra).
  Ramiona bez ukrywania kosci (stare zerowanie skali rwalo skore).
- Bron: `OPView.*` `UOPWeaponModel`: 6 modeli z SM_Rifle/SM_Pistol + ksztalty silnika; te same w FP i TP. Blysk: 3 plaszczyzny z materialem M_Flash (gwiazda, addytywny), tylko 0.05 s, bez swiatla.
  Luneta snajperki: tuba + dzwon + szkla (nie czarne dyski).
- Wyposazenie TP (`AOPCharacter::BuildGear`): helm + pas druzyny, kamizelka + panel druzyny, kieszenie, pas, kieszenie ud, ochraniacze kolan, buty, rekawice (FP tez ma rekawice). Czesci doczepione do kosci, ustawione z pozycji ref-pose.
- Materialy: `Scripts/make_char_materials.py` (uruchom `bash Scripts/pyrun.sh Scripts/make_char_materials.py`): M_Suit (dwa tony wg wysokosci, parametr AllTeam dla ramion FP, rim 3.4 potega), M_Prop, M_Flash.
  Ambient polkuli jak w M_Paint (ziemia 0.20,0.16,0.13 -> niebo 0.26,0.36,0.56) w emissive M_Suit i M_Prop.
- Test: `bash Scripts/run.sh 190 300 -OPModelShots -OPShowHit` (bron FP + postac z 3 stron na platformie Z=8000) i `-OPMapShots` (w prawdziwej mapie: 2 miejsca slonce + 2 cien, 5/15/35 m, sojusznik/wrog).
  Zdjecia w Saved/Shots (run.sh czysci). Zbiorczy arkusz: `powershell -File Scripts/sheet.ps1 -Prefix model -Idx '0,3,12' -Out s.png`.
  UWAGA: po zmianie materialu pierwszy bieg ma "Preparing Shaders" -> postacie czarne; powtorzyc bieg.

## Stan po etapie 2 (22.12.2026, commity na branchu postacie)
- Wyposazenie (BuildGear): srednie tony (hełm lupek 0.34, kamizelka 0.30, kieszenie piaskowe, akcenty druzyny), hełm 17.5x21x15 bez daszka (pasek druzyny na czubku + boki), rekawice plaskie 5.6x8x3.6.
  Wszystkie czesci doczepione do kosci. `OPPropMaterial(..., Lift)`: bron i gear maja Lift 1.25 (ambient polkuli jak M_Paint), wiec w cieniu nie sa czarne. Kolory broni rozjasnione.
- FP: obrot przy przeladowaniu/dobyciu jest teraz wokol KAMERY (nie wokol dloni), wiec tors ramion zostaje za kamera. `-OPStudioSeries` robi serie co 0.1 s (dobycie 8 klatek, reload 11) dla 9 przedmiotow,
  `OPFPNEAR` w logu: najblizsza kosc ramion w osi kamery (po zmianie max -1.1 cm, czyli zawsze za kamera). Skala FP 0.74, pistolety wyzej.
- SMG: dodany przedni chwyt (lewa reka trzyma). Pistolet ciezki: pasek zlota dopasowany do skali.
- Kucanie: CrouchDrop = 1.15 * (90-HH) = 29 cm (bylo 45: glowa lądowala 26 cm ponizej boxa). Przesuniecie miednicy do tylu 0.06 (bylo 0.16).
- Pitch celowania: 40% kregoslup, 50% obojczyki, szyja +0.4*0.34 (glowa mniej ucieka przy +-60 st.).
- Smierc: tylko poczatek klipu (6%), potem cale cialo przewraca sie na stopach o 90 st. w strone zalezna od wariantu (przod: na plecy, tyl: na twarz, boki), ulozone na podlodze (min. Z = 12). Bez ragdolla. Klipy Epica konczyly sie w pol upadku.
- Hitbox (OPTypes.h FOPHitShapes): glowa srodek (6,5,HH-20) ekstent 13x13x13 (bylo (4,0,HH-13) 12x11x13), cialo srodek X -3, ekstent X 21 (bylo 0 / 18). Pomiar: `-OPMeasure` (log OPMEAS) w `-OPModelShots`.
  Studio: kucanie naprawde zmienia kapsule (CMC Crouch(true)), kamera FOV 52 z 4.6 m, -OPStudioNoFP, -OPStudioShade (dach nad graczem), -OPStudioPerf=N, -OPNoGear.
- Content: usuniete niereferowane assety (Quinn, rigi CR_*, HitReact, Attack, AIM, SK_* broni, tekstury Manny/Quinn po przestawieniu materialow siatki na M_Suit): 135 MB -> 53 MB. Skrypty: `Scripts/prune_report.py` (raport domkniecia zaleznosci), `prune_apply.py` (kasuje), `prune_mats.py`.
- Koszt (studio 1920x1080, bez innych obciazen: N=0 game 1.33 ms, gpu 2.0-2.1 ms; z N=10 pomiary 6.5-8.5 ms GPU przy 5 edytorach na jednej karcie - NIEWIARYGODNE, do powtorzenia na czystej maszynie; w grze z botami FPS 230-380 offscreen): `bash Scripts/perfchars.sh` (10 manekinow w polu widzenia; N=0, N=10, N=10 bez gearu). Pomiary zaszumione, bo na tej samej karcie pracuja inne kopie edytora.
- Siec: `Scripts/nettest.sh` zaadaptowany do tej kopii; klient widzi zdalnych, strzaly (OPFLASH), smierc, obserwowanie, nowa runde.
- Synchronizacja kroków: faza z dystansu (predkosc klipu mierzona: karabin walk ~300, jog ~600 cm/s; gra: chod 312, bieg 600, kuc. 204), wiec brak slizgania z konstrukcji.

## Stara lista przegladu koordynatora (czesciowo nieaktualna)
1. Ramiona FP rwane / otwarta lewa dlon: DONE w wiekszosci (brak rwania, IK lewej dloni na rifle; pistolet bez IK, 2 rece z klipu). Do sprawdzenia: pozycja reki przy reloadzie, rekawice FP sa czarnymi kulami (za duze).
   Brak "kamera we wnetrzu ramion": nie widac juz na zdjeciach, nie przetestowano po rundzie startu.
2. Os broni na celownik, nisko po prawej: HALF (pistolet OK, karabiny ok, ale ustawienie wymaga dostrojenia -OPFPOff). Blysk: DONE (gwiazda).
3. Luneta: DONE (do oceny wizualnej w TP/FP z bliska).
4. Hitboxy: HALF. Wizualny kucniecie zjezdza 45 cm (bylo 25) zeby glowa weszla w box; boki: glowa/klatka wystaja czesciowo w widoku z boku, nie przemierzone ponownie.
   PROPOZYCJA (OPLagComp nietkniety): glowa srodek (Z=HH-13, przesuniecie do przodu +4 -> 0..+2), ekstent glowy 12x11x13 -> 13x13x13; cialo ekstent 18x27 -> 20x24, kucanie: HH 65 odpowiada widocznej wysokosci ~135 cm (przy 45 cm zjezdzie ok. 135), wiec albo HH kucania 68, albo zjazd 50 cm.
5. Pitch rozlozony: DONE w kodzie (60/40), nie ogladane na zdjeciach po zmianie.
6. Wyposazenie zolnierza: DONE (pierwsza wersja). Zbyt czarne (kamizelka/helm prawie czarne, helm za duzy). Rim zmniejszony (wrog 0.7, sojusznik 0.25).
7. Ramiona FP w seriach TP: DONE (lokalny pionek chowany).
Ambient w materialach (M_Suit, M_Prop): DONE; M_Flash addytywny nie wymaga. Zdjecia z mapy: wrog widoczny w slonce i cieniu na 5/15/35 m (czerwony vs niebieski), ale postaci z gearem sa ciemne w cieniu — rozjasnic Vest/Dark.

## Nastepne kroki
0. Powtorzyc -OPStudioPerf=0/10 na czystej maszynie (cel 0.7 ms CPU i GPU); jesli GPU za duze: mniej czesci gearu (scalic w jedna siatke) i cienie tylko od helmu/kamizelki (juz tak jest).
   Uwaga uzytkownika: "modele gotowe wyrzucic, zrobimy sami" - docelowo wlasne postacie/bron zamiast Manny/SM_Rifle (rozwazyc z koordynatorem).
1. Zbudowac standalone: `"/d/UE_5.9/Engine/Build/BatchFiles/Build.bat" Overprint Win64 Development "D:/Overprint/Saved/Wk_postacie/Overprint.uproject" -WaitMutex`.
2. Rozjasnic gear (Vest 0.09->0.16, helm mniejszy 21x25x18 -> 19x22x15), rekawice FP mniejsze (8.5 -> 6).
3. Przejrzec zdjecia kucania/smierci/celowania po zmianach, dostroic pitch.
4. Dostroic FP pozycje (-OPFPOff) per bron, IK lewej reki dla pistoletow nie potrzebne.
5. Wyczyscic niepotrzebne assety Content/Characters (126 MB: Unarmed, HitReact, Textures, Quinn) i sprawdzic brak ostrzezen o brakujacych referencjach.
6. Pomiar kosztu: `stat anim`/`stat game` przy 10 postaciach; test klienta sieciowego (nie testowane).

## Zdjecia
- D:\Overprint\Saved\Wk_postacie\Saved\Keep\ (sheetF.png FP+TP, sheetMap.png mapa, map_sun_15m_enemy.png, map_sun_35m_enemy.png, map_shade_5m.png, model_3/12/24/27/36/42.png)

## Stan 22.12 (agent postacie): wlasne postacie i bronie
- Postacie: `SKM_Char_Attack/Defend` (jedna siatka skorna na szkielecie Manny, 4 sloty: kombinezon, pancerz, farba druzyny, wizjer), rece FP `SKM_Arms_*`. Generator: `Scripts/make_char.py` (+ `char_design.py`, `char_lib.py`, `char_body.py`), materialy `Scripts/make_char_mat2.py`. Kolor druzyny/wroga ustawia `RefreshColors` (widz decyduje), kolega blizej niz 60 cm od kamery jest ukrywany.
- Bronie i przedmioty: `Scripts/make_weapons.py` (+ `weapon_design.py`, `weapon_lib.py`) -> `/Game/Weapons/Models/SM_W_*` (korpus, `_Mag`, `_Slide`), tabela `Source/Overprint/OPWeaponTable.inc` (luf, lewa dlon, kierunek magazynka, skok zamka, akcent). Material `M_Weapon` (`Scripts/make_weapon_mat.py`). Magazynek wysuwa sie przy przeladowaniu, zamek cofa sie przy strzale (`UOPWeaponModel::SetAnimState`).
- Zdjecia: `Saved/Keep` (bronie 1. osoba, profile broni, obrona w gierze).
- Koszt (perfchars, 1080p, maszyna zaszumiona innymi agentami): n0 gpu 1.10 / game 1.24 ms; 10 postaci gpu 1.39 / game 1.23 ms (min z przebiegow).
- Hitboksy (OPMeasure, pomiar nie zalezy od pozy - patrz nizej): glowa X w ramach 2 cm, tulow X w ramach 2 cm. Glowa wystaje w gore ok. 9 cm ponad box (Z 92 vs 83): to wysokosc samej glowy Manny, nie hełmu - do decyzji: podniesc box glowy o ok. 6 cm.
- Niesprawdzone: standalone `Overprint` zbudowany, ale nie uruchomiony; pomiar hitboxow w skosie/kucaniu daje te same liczby co idle (CPU-skinning w trybie offscreen nie odswieza pozy); trup z bronia obok nie poprawiony; lewa dlon IK dla dwurecznych w biegu/kucaniu nie poprawiana.

## Runda 2 (22.12, wieczor)
- Scalono `scalanie` (ruch, AO_Pistol usuniety) i `swiatlo` (M_Char i M_Weapon czytaja `mat_light.irradiance`, polkula jako minimum; punkt podmiany ambientu = linia `amb` w EMI).
- Pomiar hitboxow (`-OPMeasure`) liczy wlasny skinning CPU z kosci (poprzedni wynik byl nieaktualny). Box glowy: X -9..23, Y -6..22, gora 88 nad srodkiem kapsuly, przesuwa sie z pitchem (`FOPHitShapes::Make(HH, Pitch)`, pitch zapisywany w `FOPHitPose`). Tulow tez przesuniety (X -27..17). Przechylanie tulowia przy celowaniu zmniejszone (OPAnim 0.10 -> 0.05 na kosc).
- Lewa dlon: obrot z gniazda `HandGrip_L` ustawiany na ramke chwytu broni (`OPLeftRoll`: 0 pm/pistolety, 90 karabiny).
- Trup: po 1.1 s mesh opuszczany na podloge (najnizszy wierzcholek), bron odpiety i lezy obok.
- Modele smoke/flash/ladunek/bomba wpiete w `OPGrenade`/`OPBomb`. Kolory akcentow: bez fioletu/rozu/czerwieni.
- Znane: pozy twarza do ziemi (wariant "back") nadal leza na rekach i lekko "wisza"; `OPLight` wywala sie asercja `UpdateTexture3D` (DestX+Width) po zniszczeniu sciany w meczu botow (kod z galezi swiatlo).

## Siec: korekta (22.12, wieczor)
- Commit fd64417 NIE jest poprawka gry. Zmienia tylko dziennik diagnostyczny (blok w `FireOne` pod `#if !UE_BUILD_SHIPPING` i `OPNetLogOn()`): klient liczy tam pitch i predkosc ofiary jak `GetHitPose`. Decyzje o trafieniu podejmuje jak dotad `ServerFire` na wlasnej pozie.
- Wyniki sieci z biegow r1-r7 (-PktLag=30 po obu stronach) nie dowodza niczego o grze: biegi r3-r5 byly przy obciazonej maszynie, r1/r6/r7 wybrane po fakcie. Prawdziwy pomiar jest nadal do zrobienia: widoczna kosc glowy/klatki ofiary na kliencie vs ksztalty serwera z `GetPoseAt(Time)` dla tego samego strzalu.
- Podejrzenie do sprawdzenia: na kliencie pitch i predkosc zdalnego gracza to ostatnie zreplikowane wartosci, a pozycja/yaw z migawki w RenderT; serwer cofa pitch i speed do RenderT. Jesli to widac w liczbach: dodac pitch i speed do bufora migawek i uzywac ich i do animacji, i do logu.
- Korekcje 158-175 cm (r3, r6): nie wyjasnione, brak analizy po czasach z logu.

## Glowa: wspolny model (22.12, noc), commit 4bac61f
Przyczyny z pomiaru koordynatora: (a) kierunek ruchu, (b) wygladzanie animacji vs skok pola na serwerze, (c) crouch/pitch klienta = najnowszy stan, serwer cofa je do czasu renderu.
- `OPHeadModel.h/.cpp`: stale i funkcje wygladzania wspolne dla `OPAnim.cpp` i serwera (`OPHead::StepSpeed/StepAngle/StepDrop/StepPitch`), `OPHead::FSmoother` = lancuch filtrow rysowania liczony co tik serwera, `OPHead::Centre(pose)` = srodek glowy z tabeli `OPHeadTable.inc` (srednia po cyklu klipu, osobno zestaw Unarmed/Rifle/Pistol, 8 kierunkow marsz/trucht, powietrze), wagi z jednej funkcji `OPComputeLoco` (OPAnim.cpp).
- Tabela powstaje z klipow: `bash Scripts/run.sh 170 100 -OPModelShots -OPHeadTable`, potem `python Scripts/headtable.py`.
- Migawka `FOPLagSnap`: + `Pitch` (uint8) + `Flags` (bit 0 = w powietrzu). Klient interpoluje HH, pitch i flage w `UpdateVisual` i uzywa ich w `FillAnimInput` TYLKO dla SimulatedProxy (gracz lokalny bez zmian: zadnego opoznienia ani wygladzania kamery/myszy/ruchu).
- KOREKTA: wczesniejszy wniosek, ze stara gra rysuje kucajacych graczy jako stojacych, byl BLEDNY. Dryl wolal CMC->Crouch(true) zamiast ACharacter::Crouch i dawal inny stan; test koordynatora na prawdziwej sciezce: kapsula proxy ma 65 przy kazdym kucnieciu (284/284). Dryl uzywa teraz Me->Crouch()/UnCrouch(). Tabela 'przed' (hb9) odrzucona.
- Narzedzia: `-OPHeadLog`, `-OPHeadDrill` (skrypt zamiast AI: kucanie, pitch gora/dol, skok, stop-start, 8 kierunkow), `-OPHeadOld` (poprzedni model do porownania), `Scripts/headbox_an.py|headbox_out.py|headbox_dir.py|headbox_pfit.py`.
- Nie osiagniete: cele p95 dla ruchu (patrz raport). Ogony wynikaja z przyspieszania/zatrzymywania i kucania w ruchu.

## Noc lampionow (23.12, agent postacie)
- Postacie: napastnicy = kaptur, polmaska, krotka peleryna, szarfa, dluga tunika; obroncy = kapalin, duze naramienniki, napiersnik z rombem, fartuch. Generator `Scripts/char_design.py` -> `bash Scripts/pyrun.sh Scripts/make_char.py`. Material `make_char_mat2.py` (M_Char): sloty Suit/Armor/Team/Visor, kolor druzyny z `OPNight::EnemyLin/AllyLin`, sila swiecenia i obrysu w `OPCharacter.cpp` (przed RefreshColors).
  Uwaga: gdy `make_char_mat2.py` wywala asercje `!IsRooted()` na istniejacym M_Char, usunac `Content/Materials/M_Char.uasset` i `MI_Char_*.uasset` i uruchomic ponownie.
- Bronie: `weapon_design.py` (ciemny lak, mosiadz, jeden cieply swiecacy akcent), `M_Weapon` z parametrem Key (kamera oswietla bron w widoku z oczu).
- Studio (tylko nie-shipping): `-OPNight` (przyciemnia dzienne miasto, do zdjec), `-OPStudioFP`, `-OPStudioSeries`, `-OPStudioProfiles`, `-OPStudioHands`, `-OPStudioCorpse` (z rzutem z gory), `-OPStudioVis` (5/15/25/35 m), `-OPStudioQuit`. Zdjecia uruchamiac z mapa `/Engine/Maps/Entry?Bots=0`, inaczej runda przestawia kamere (MSYS_NO_PATHCONV=1).
- Zwloki: miejsce sprawdzane w obie strony (glowa 100 cm, stopy 105 cm od bioder).
- Zdjecia: `D:/Overprint/Saved/Podglad/noc_postacie/`.
- Pomiary 23.12: koszt 10 postaci (paczka Development, 1080p, minima z 4 przebiegow na przemian z v0.4.0): GPU 1.04 vs 1.30 ms, game 0.73 vs 0.74 ms.
  Siec (PktLag=60): 44/46 trafien potwierdzonych (2 odrzucone: blok sciany), 8 wpisow OPNET corr (max 22.7 cm; kod ruchu nie zmieniany, bez biegu porownawczego z v0.4.0). Glowa: ogolem 0.7/4.3 cm (mediana/p95), w biegu 3.0/14.2 cm - cel p95 8 cm NIESPELNIONY.


## Runda poprawek po v0.5.0 (23.12, galaz postacie2)
- Przeladowanie (tylko wyglad, czasy bez zmian): wspolna os czasu w `OPReload.h`. Z oczu: bron w gore i obrocona w dloni, swiecacy magazynek wychodzi, lewa reka wnosi nowy, repetowanie. U innych: lufa w gore, lewa reka do pasa (tylko kosci rak, `OPAnim.cpp`).
- Ciezki pistolet: dluga lufa z podlufka, wysoki blok wylotowy, kurek. Magazynki maja swiecacy pasek. Sklep nie rysuje ikon broni (sama nazwa).
- Sylwetki: napastnik ma dluzsza peleryne rozszerzona na boki ze swiecacymi brzegami i swiecacy otok kaptura; obronca swiecaca krawedz kapalina i kwadratowe naramienniki. Zysk na 25-35 m jest maly.
- Studio: nowe `-OPStudioReloadTP` (przeladowanie widziane z 5 i 15 m).
- Glowa (nettest `rel`, PktLag=60): ogolem 0.8/4.1 cm; w rownym biegu 5.1/14.3 cm (40 probek) - cel 3/7 w biegu nadal niespelniony (w poprzedniej rundzie 3.0/14.2).
- Zdjecia: `D:/Overprint/Saved/Podglad/postacie2/zestaw.png`.

## Glowa przy kucaniu i skoku (23.12, galaz glowa)
- Pomiar: `OPHS`/`OPHC` maja teraz na koncu identyfikator sieciowy postaci; `Scripts/headbox_an.py` paruje po nim (dopasowanie "najblizsza postac" mylilo sie w ok. 10% probek).
- Przyczyna 1: ekstrapolacja przez skok wysokosci kapsuly przy kucnieciu (-25 cm w jednym tiku = -3200 cm/s). Teraz pion nie jest ekstrapolowany przez zmiane HH i ladowanie.
- Przyczyna 2: `HalfH` kapsuly (replikowane od razu) i narysowane HH z migawek rozjezdzaly siatke o 25 cm. Siatka jest ustawiana z narysowanego HH i od razu przeliczana.
- Przyczyna 3: migawka po bezruchu byla interpolowana przez cala przerwe (bit bFromRest w Flags).
- Przyczyna 4: klipy ladowania i wybicia ruszaja glowa (do 28-35 cm), a serwer mial jedna wartosc. Tabele w czasie `GHeadTakeoff/GHeadLand` (co 50 ms), `FOPHitPose::AirT/LandT`.
- `bEnableUpdateRateOptimizations` wylaczone na ciele: daleka postac rysowala pose sprzed kilku klatek.
- Przelaczenie broni w trakcie przeladowania: rece u innych wygaszaja sie z zachowana faza (studio `-OPStudioReloadTP`, sekwencja "cut").
- `-OPHeadNoFix` (tylko nie-shipping) wraca do starego zachowania klienta (bez poprawek 1-3).
- `headtable.py`: studio czasem pomija jedna konfiguracje (set2 walk dir7); skrypt zostawia wtedy poprzednia wartosc.

Wyniki (nettest, ten sam drill, PktLag=60, mediana/p95 cm, przed = `-OPHeadNoFix` i stare parowanie z identyfikatorami, po = koncowy build):
ogolem 1.4/28.8 -> 1.0/11.9; zmiana kucania 4.6/78.8 -> 2.9/14.8 (cel mediany spelniony, p95 <= 10 NIE); w powietrzu 3.6/49.7 -> 2.6/32.5 (cel NIE).
"Po" liczy tylko postacie narysowane w ostatnich 30 ms (przed: 100 ms), wiec czesc roznicy moze byc z pomiaru.
Zwykly mecz (bez drilla): 0.6/1.4 cm; 12/12 strzalow potwierdzonych, 0 odrzuconych, 4 `OPNET corr` (max 9.4 cm).
Zostaje: wybicie ma w animacji przeskok ok. 26 cm przy 0.22 s (klip JumpStart -> Fall), tabela co 50 ms go rozmywa; w biegu tabela to srednia po cyklu.

## Glowa w biegu i skoku (23.12, galaz bieg)
- Trzymanie glowy (`OPAnim.cpp`, tylko poza widziana przez innych): po warstwach animacji tulow lekko sie pochyla (do 30 stopni, spine_01..03), a biodra dosuwaja reszte tak, ze glowa stoi dokladnie w `OPHead::Centre()`, czyli tam, gdzie serwer ma hitboks. Stopy zostaja z klipu, bron i glowa trzymaja kierunek. Bez nowych danych w sieci.
- Wybicie: serwer i klient przechodza plynnie (0.2 s) z pozy na ziemi do powietrznej; ladowanie: polowa dawnego przysiadu. `GHeadTakeoff` uzywa juz tylko `-OPHeadFree`.
- `VisibilityBasedAnimTickOption = AlwaysTickPose` (bylo OnlyTickPoseWhenRendered): po wejsciu w kadr poza nie jest przestarzala.
- `-OPHeadFree` (nie w shippingu, na obu koncach): poza i hitboks jak w v0.6.0, do porownan. `-OPStudioRun`: bieg i skok z boku i z przodu z narysowanym hitboksem.
- Nettest z drillem, PktLag 60, mediana/p95 cm (main -> po, dwa biegi po): bezruch 0.7/1.2 -> 0.1/0.4 i 0.3; bieg 2.9/9.9 -> 0.1/11.2 i 2.2; start/stop 3.0/11.2 -> 0.5/7.2 i 6.7; powietrze 1.0/15.2 -> 0.1/3.6 i 1.7; zmiana kucania 2.0/13.2 -> 1.2/13.6 i 0.9/9.2; ogolem 0.8/9.8 -> 0.1/3.9 i 1.3.
- Slabo: p95 zmiany kucania i biegu mocno zalezy od biegu testu (spoznione migawki); "kucanie na stojaco w trakcie zmiany" p95 wyszlo gorzej w obu biegach (15-18 cm wobec 4-7).
- Koszt 9 postaci (studio, 6 par na przemian): niemierzalny (roznice klatki od -0.05 do +0.45 ms, mediana ok. +0.02 ms).
- Obrazy: `D:/Overprint/Saved/Podglad/bieg/zestaw.png`.

## Sylwetki druzyn i poza w ruchu (23.12, galaz postacie5)
- Atakujacy: szpiczasty kaptur (boki sciagniete ku gorze), plaszcz z tylu do kolan rozszerzany w A, przednie poly do kolan. Obroncy: szerszy plaski kapelusz, poziome belki na naramiennikach, skrzynka-latarnia na plecach, jasniejsze sukno i krotszy przod (dwie odsloniete nogi). Trojkaty LOD0: 46074 -> 45864 (atak), 51389 -> 52067 (+1,3 %), LOD1/2 bez zmian, te same 4 materialy.
- Gorne granice siatki (cm od ziemi): atak 188,5 (czubek kaptura, 5,5 cm nad pudlem glowy), obrona 186,3. Brzeg kapelusza wystaje ok. 2-3 cm poza pudlo glowy.
- Przeladowanie pistoletu u innych: prawa reka wychodzi w bok i w gore, lufa do nieba, lewa dalej do pasa; czasy bez zmian, karabin bez zmian.
- Smierc: 0,22 s przejscia z ostatniej zywej pozy do klipu; po smierci w powietrzu cialo opada na podloge (wczesniej wisialo na wysokosci kapsuly).
- Trzymanie glowy: zamiast obojczykow odkrecane sa ramiona, szyja bierze polowe obrotu. Hitboksy i OPHead bez zmian.
- Studio: `-OPStudioMotion` (ruch, cykl biegu, ladowanie, smierc), `-OPMapShots -OPStudioRoles` (obie druzyny na prawdziwej mapie, 5/15/35 m).
- Drill (PktLag 60, p95 cm, ogolem / bieg / zmiana predkosci / powietrze / zmiana kucania): nowy kod trzy biegi 4,0/2,6/8,4/3,4/13,1; 1,7/5,4/9,5/2,6/17,1; 2,1/0,7/6,2/1,3/8,9; kontrolny ze stara animacja 2,1/1,1/6,8/2,8/7,0; dawny "bieg B" 1,3/2,2/6,7/1,7/9,2.
- Slabo: kucanie w chodzie podczas zmiany ma p95 14-23 cm w trzech biegach (kontrolny 2,7; mala proba, ok. 30); widok obserwatora z oczu postaci pokazuje od srodka/tylu jej kaptur (cialo obserwowanego nie jest ukrywane); slizg stop nie byl mierzony.
- Obrazy: `D:/Overprint/Saved/Podglad/postacie5/zestaw.png`, `kierunki.png`.

## Bez peleryn (24.12.2026, gałąź `postacie7`)
- Napastnik nie ma już peleryny. Na plecach: ciasny plecak, świecąca szarfa po skosie, zwinięty koc ze świecącymi końcami. Kaptur domknięty z tyłu (wcześniej czaszka przebijała materiał i była dziura), świecący szew przez czubek.
- Tunika kończy się w połowie uda (było do kolan), rozcięcia z przodu, z tyłu i na biodrach. Obrońca nie miał peleryny.
- **Wagi kości z ciała:** `char_design.skin("thigh", sd="l")` w generatorze; `make_char.py` (`copy_skin`) bierze wagi najbliższych wierzchołków ciała. Tak robione są koszula, rękawy, spodnie, nogawki, pas, poły i cholewy. Sztywne zostają pancerz, plecaki, kaptur i hełm.
- Świecące paski na prawej nodze i prawym przedramieniu były po wewnętrznej stronie (kąt +90 to zawsze strona zewnętrzna kończyny). Poprawione u obu drużyn.
- `python Scripts/char_preview.py <plik.png>`: obie postacie z sześciu stron bez silnika (8 s) i pole świecących elementów w cm² z każdej strony. Drugi argument: folder z inną wersją `char_design.py`.
- Zdjęcia: `-OPMapShots -OPStudioRoles` (2, 5, 15, 35 m), `-OPModelShots -OPStudioNoFP -OPStudioClose` (bieg, kucanie, celowanie w górę i w dół z bliska).
- Zostaje na 0.8.0: pełny pomiar przenikania dla klipów, naramienniki obrońcy przebijają świecące listwy na barkach, ciało leżącego unosi się na plecaku (tak samo było wcześniej).

## Przenikanie, dłonie, materiał (25.12.2026, gałąź `postacie8`)
- **Pomiar przenikania bez okna gry.** `python Scripts/clip_test.py [wynik.json]` liczy w kilka sekund, ile widocznych wierzchołków każdej części stroju wchodzi pod ciało lub sąsiednią część i jak głęboko (szuka do 4 cm, więc „4.0” znaczy „4 cm lub więcej”). 25 klipów, 163 pozy, wagi takie jak w grze.
  - Dane wejściowe (tylko w `Saved/clip`, pochodzą z siatki Epica, nie commitować): `bash Scripts/pyrun.sh Scripts/clip_export.py` (ciało) i gra z `-OPModelShots -OPStudioPoses -OPStudioQuit`, działa z `-nullrhi` (pozy; powtórzyć po zmianie animacji).
  - `--src <folder>`: inna wersja `char_design.py` + `char_lib.py`. `--render <plik.png> <drużyna> <klip:indeks:obrót>`: rysunek pozy, ciało na czerwono.
  - `--cull` zapisuje `char_hidden_<drużyna>.json`: trójkąty niewidoczne w żadnej pozie. `make_char.py` je pomija. **Po każdej zmianie projektu stroju lub animacji: `--cull`, potem `make_char.py`.** Koszula nigdy nie jest wycinana (dziury pod narzutą).
- Wynik, % przebitych wierzchołków, v0.7.1 -> teraz: napastnik 0,20 -> 0,16, obrońca 0,36 -> 0,13.
- **Kolory były złe od początku:** siatka trzyma kolor wierzchołków w sRGB, a materiał czytał go bez przeliczenia, więc pancerz wyglądał jak skóra, a mosiądz jak sukno. Materiał przelicza teraz `VC` z powrotem (`pow(x, 1/2.2)`).
- Materiał `M_Char` (`make_char_mat2.py`): szwy, ściegi, fałdy, ziarno skóry, nity, obita krawędź i linia z mosiądzu; relief zanika do ok. 20 m. Drugi kanał UV = odległość w cm od brzegu części. Od 7 do 25 m pancerz, mosiądz i jasne sukno ciemnieją, żeby z daleka przeważał kolor drużyny.
  Gdy skrypt zgłasza `!IsRooted()`: usunąć `M_Char.uasset` i cztery `MI_Char_*.uasset`, uruchomić ponownie.
- Palce u innych graczy (`OPAnim.cpp`, tablica `Bend`) zginane od pozy spoczynkowej; lewa dłoń przy pistolecie obejmuje prawą.
- Śmierć na plecy: prosty kręgosłup, nogi opuszczone o 7 stopni, plecak nie podpiera ciała (zapada się w podłogę).
- Trójkąty LOD0: napastnik 46 222 -> 52 391, obrońca 52 419 -> 49 868; LOD1/2 bez zmian (ok. 12 000 / 4 500). GPU, 10 postaci w studiu 1920x1080, 3 pary na przemian: 1,24 -> 1,25 ms.
- Zostaje: nakolannik obrońcy gniecie się u góry przy zgiętym kolanie, brzeg narzuty odstaje i faluje na barku przy celowaniu w bok i w dół, poły nachodzą na siebie w biegu i kucaniu (do 4 cm), kołnierz obrońcy w biegu (3 % wierzchołków). Zwłoki leżące na boku nie były fotografowane.
- Nazwy zdjęć `aimup` i `aimdown` w studiu są zamienione (`aimup` pokazuje celowanie w dół).
