# Rewizja Opus 5.6: strzelanie, ruch, trafienia, przebieg rundy
Przeczytane w całości: OPMovementComponent, OPLagCompComponent, OPWeaponComponent, OPCharacter, OPPlayerController, OPGameMode, OPGameState, OPTypes, Config. Z samego kodu, jeszcze bez prób w grze.

| ID | Waga | Miejsce | Błąd | Skutek w grze |
| --- | --- | --- | --- | --- |
| A1 | wysoka | OPWeaponComponent.cpp:232 ApplySlot | zmiana broni ustawia NextFireTime na 0,25-0,4 s i odnawia SvTokens, bez czasu od ostatniego strzału | snajperka: strzał, 2, 1, strzał po 0,4 s zamiast 1,5 s; serwer to przyjmuje |
| A2 | wysoka | :633 ServerFire | bReloading bez tolerancji; RPC przychodzi przed tickiem komponentu, który kończy przeładowanie | u gracza dołączającego pierwszy strzał po przeładowaniu przepada, choć słychać go i widać |
| A3 | wysoka | OPGameMode.cpp:386 | rozbrajanie nie sprawdza ruchu ani strzelania (podkładanie sprawdza tylko ruch) | można rozbrajać, biegając w promieniu 1,5 m i strzelając |
| A4 | średnia | :540 FireOne i :672 | ślad i dziura u strzelającego są bez rozrzutu, serwer losuje rozrzut własnym ziarnem (GetUniqueID różny na maszynach) | w biegu widać trafienie w celownik, a pocisk poszedł do 6-7 stopni obok |
| A5 | średnia | OPCharacter.cpp:243, 651, 676 | kamera przy kucaniu jest wygładzona, a strzał wychodzi od razu z niskiej pozycji (do 50 cm różnicy) | strzał w trakcie kucania idzie niżej niż celownik |
| A6 | średnia | OPCharacter.cpp:651 | CamSmooth zakłada zejście o 50 cm, w powietrzu kapsuła kurczy się wokół środka (25 cm) | skok z kucaniem: kamera podskakuje o 25 cm |
| A7 | średnia | OPLagCompComponent.cpp:151 | na komputerze hosta postacie graczy zdalnych nie są interpolowane | host może widzieć znajomych szarpiących; do zmierzenia |
| A8 | średnia | OPPlayerController.cpp:232 SpectateNext | klik po śmierci przełącza też na przeciwników | martwy gracz podgląda wroga i może podpowiadać |
| A9 | średnia | OPWeaponComponent.cpp:365 ServerGive | ponowny zakup tej samej broni głównej przechodzi | podwójne naciśnięcie zabiera drugie 2700 |
| A10 | średnia | OPWeaponComponent tick | brak zależności od ticka kontrolera; wciśnięcie i puszczenie w jednej klatce kasuje strzał | możliwy celownik sprzed klatki; szybki klik przy przycięciu przepada |
| A11 | niska | Slot replikowany do właściciela | stara wartość z serwera nadpisuje przewidzianą | przy dużym pingu szybkie 1-2-1 miga bronią |
| A12 | niska | :543 i :674 | ślad liczony do 60 m, serwer do 100 m | brak dziury po dalekim strzale |
| A13 | niska | OPCharacter.cpp:675 | kamera obserwowanego gracza nie uwzględnia kucania | zła wysokość widoku po śmierci |
