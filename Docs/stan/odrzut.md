# Odrzut (gałąź `odrzut`, 24.12.2026)

Pliki: `OPRecoil.h/.cpp` (tabele, stan, powrót, zegar), `OPRecoilDev.cpp` (testy), `OPWeaponComponent.cpp` (strzał u klienta i na serwerze), `OPCharacter.cpp` (broń w dłoniach).

## Jak to działa
- **Tabela na broń**: `GHeavyRifle` itd. w `OPRecoil.cpp`. Punkt = przesunięcie celu w stopniach (w prawo, w górę) dla kolejnego strzału. Zawsze Mag + 1 punktów: ostatni to widok po ostatnim naboju. Wzór zmienia się przez wpisanie liczb.
- **Kop** to zawsze następny krok tabeli dodany do tego, co jeszcze zostało. Seria oddana przed końcem powrotu idzie dalej ze środka wzoru.
- **Powrót**: zaczyna się po `RecoilGrace` (dłużej niż przerwa między strzałami serii), trwa `RecoilBack` + `RecoilBackPerDeg` na stopień, najwyżej `RecoilBackMax`, wygładzony na początku i końcu. Zachowuje poprawkę z 20da91a (powrót 0,05-0,25 s po strzale, bez skoku). Zmiana broni nie zeruje już widoku skokiem.
- **Ściąganie zostaje przy graczu** (`FPull`): gdy kop schodzi, do kierunku patrzenia dodawana jest ta część, którą gracz sam ściągnął, osobno w poziomie i pionie. Mysz nie jest filtrowana. Wcześniej po opanowanym sprayu widok zjeżdżał o cały ściągnięty kąt poniżej celu.
- **Jeden zegar**: klient wysyła ze strzałem kierunek patrzenia bez odrzutu i swój czas (0,1 ms, `uint32`). Serwer sam liczy punkt wzoru z tych samych liczb, więc opóźnienie i FPS nic nie zmieniają. `FClock` pilnuje, żeby zegar strzelca nie wyprzedzał dostarczenia o więcej niż 0,25 s.
- **Rozrzut**: `SpreadStand` + `SpreadPerShot` na strzał, najwyżej `SpreadShotMax`. Celownik dynamiczny pokazuje dokładnie ten stożek.
- **Broń w dłoniach**: `HandBack`, `HandUp`, `HandRoll`, `HandSpeed` na broń; połowa ruchu w klatce strzału, sprężyna liczona wzorem, taka sama przy każdym FPS. Tylko wygląd.

## Testy (wersje deweloperskie)
- `-OPRecoilTest`: klient i serwer strzał po strzale, 30/60/144/360 FPS, opóźnienie do 150 ms ± 60 i zatory 200 ms, fałszywy zegar, powrót po ściągniętym sprayu.
- `-OPRecoilDump`: `Saved/Recoil/wzory_po.csv`, `skupienia_po.csv`; z `-OPRecoilOld` to samo dla liczb z v0.7.0 (`_przed`). Wykresy: `Scripts/recoil_plot.ps1 -In Saved/Recoil -Out <folder>`.
- `-OPRecoilWall` (z `?Bots=0`): prawdziwe strzały w ścianę nad mapą, każda broń, 10 i 25 m, bez ściągania i z idealnym; zdjęcia i pomiar w logu.
- `Scripts/recoilnet.sh`: host i klient z `-PktLag=100 -PktLagVariance=30`, porównanie logów strzał po strzale.
- `Scripts/botserie.sh <nazwa> <rundy> <atak> <obrona> <ziarna...>`: serie botów przez kolejkę.

## Wyniki (25.12.2026)
- `-OPRecoilTest`: 60 104 strzały, różnica klient-serwer 0 (v0.7.0 liczyło powrót na serwerze z czasu dostarczenia, więc rozrzut się rozjeżdżał).
- `recoilnet.sh` (100 ms ± 30): dwa biegi, 22 i 42 strzały, wszystkie takie same, do 29. punktu wzoru.
- Skupienie przy opanowanym odrzucie (model ręki: 60 ms spóźnienia, błąd do 8 %), karabin ciężki, 30 strzałów: 17 cm z 10 m, 42 cm z 25 m (v0.7.0: 20 i 49). Bez ściągania 169 i 423 cm.
- Losowość to 3 % błędu bez ściągania w karabinie ciężkim (v0.7.0 4 %), 4 % w cichym (7 %), 11 % w pistolecie maszynowym (18 %).
- Boty (po 60 rund, różne ziarna): normalny z łatwym 173 z 240 (72 %, było 76,5 % z 200), trudny z normalnym 174 z 240 (72,5 %, było 68 % z 200), atak normalny na normalnego 279 z 480 (58,1 ± 4,4 %; stary odrzut na tej samej mapie 137 z 240, 57,1 ± 6,3 %). Celność normalnych 53,1 % (było 52,4 %). Tabeli poziomów nie ruszano.

## Otwarte
- Odczucie w ręku ocenia tylko gracz. Najłatwiej stroić tabele i `Set(...)` w `OPRecoil::Setup`.
- Snajperka: karą za spam jest tylko czas zamka (1,5 s), kop zawsze zdąży wrócić.

## Ćwiczenie odrzutu (tryb z menu, 0.8.0)
- Menu główne: „Ćwiczenie odrzutu” (`PlayRange`, adres `?Bots=0?Cwiczenie=1`; tylko sam na tym komputerze i tylko nad zwykłym trybem, nigdy przy hostowaniu ani w deathmatchu). Kod: `OPRange.h/.cpp` (aktor `AOPRange`, ściana, wynik, panel HUD), test w `OPRangeTest.cpp`.
- Ściana 12 x 6,8 m wysoko nad miastem, siatka co 1 m, sylwetka z wymiarami pól trafienia stojącego gracza. Gracz nie wyjdzie poza stanowisko.
- Klawisze: B broń (za darmo, bez granatów i ładunku), T odległość 10/15/25 m, G idealny wzór po lewej, V ruch myszy po prawej z prowadzącą kropką, X od nowa, R przeładowanie.
  Gdy gracz ma literę przypisaną do czegoś innego, działa odpowiednio F2, F3, F4, F5; ekran pokazuje właściwy klawisz.
- Próba = jeden magazynek (do ostatniego naboju albo do przeładowania). Wynik: skupienie (największa odległość między dwoma trafieniami), % w sylwetkę i głowę.
  Porównanie z poprzednią próbą tej samej broni i odległości, tylko gdy liczba strzałów jest taka sama. Mniej niż 3 strzały nie liczą się jako próba.
- W zwykłej grze aktora nie ma: zostaje sprawdzenie wskaźnika przy strzale, klawiszu, kole i w klatce HUD.
- Test: `Scripts/runwk.sh 200 2560 1440 range "/Engine/Maps/Entry?Bots=0" -NoLiveCoding -OPRangeTest`, zdjęcia w `Saved/Range`, na końcu `OPRANGETEST done fails=0`.
- `-OPMenuShot`: zdjęcie menu głównego w `Saved/Range/menu_<szer>x<wys>.png` i koniec gry. `-OPRangeTest` sprawdza też wejście z zapisanym deathmatchem, powrót do obu trybów i to, że przy hostowaniu strzelnica się nie włącza.
