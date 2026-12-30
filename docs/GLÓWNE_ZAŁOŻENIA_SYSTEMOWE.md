# Główne założenia systemowe VGK

**Status dokumentu: wersja odtworzona — robocza, niekompletna.**  
**Data sporządzenia:** 30 grudnia 2026 r.  
**Źródło:** potwierdzone decyzje właściciela projektu zapisane w dostępnej historii rozmów oraz dokumentacji repozytorium.  
**Ważne:** ten plik nie jest odzyskanym oryginałem i nie może być uznany za kompletny wykaz. Nie wolno uzupełniać brakujących punktów domysłami ani przedstawiać streszczeń jako dosłownego brzmienia zatwierdzonych zasad.

## 1. Cel i nadrzędność

„Główne założenia systemowe VGK” stanowią nadrzędny punkt odniesienia dla projektowania, rozwijania, aktualizowania, testowania i wydawania VGK. Wszystkie prace muszą być z nimi zgodne.

Dokument jest przeznaczony do odczytu. Zwykłe aplikacje, procesy systemowe, IOS ani mechanizm aktualizacji nie mogą samodzielnie zmieniać, usuwać, zastępować, przemianowywać ani obchodzić jego punktów. Zmiana założeń wymaga wyraźnej decyzji właściciela projektu i kontrolowanej zmiany dokumentacji.

Nie przyspieszamy kosztem bezpieczeństwa. Każda zmiana musi mieć uzasadnienie, testy i ocenę ryzyka.

## 2. Zasady prowadzenia dokumentu

1. Zachować rozdział między wymaganiem zatwierdzonym, propozycją, implementacją, testem i potwierdzeniem na fizycznym sprzęcie.
2. Nie uznawać funkcji za wdrożoną tylko dlatego, że została opisana lub zatwierdzona.
3. Nie usuwać ani nie zmieniać zatwierdzonych punktów w ramach zwykłej aktualizacji.
4. Przed każdą zmianą VGK sprawdzić jej zgodność z pełnym, obowiązującym wykazem założeń.
5. Brak pełnego tekstu punktu lub brak dowodu zgodności oznacza, że nie wolno deklarować pełnej zgodności.
6. Zmiany w repozytorium prowadzić na osobnej gałęzi i przez pull request. Nie scalać pull requestu ani nie zmieniać gałęzi głównej bez wyraźnej zgody właściciela projektu.

## 3. Odzyskane informacje o numerowanych punktach

### 3.1. Punkty 1–59

Właściciel projektu potwierdził 25 listopada 2026 r., że punkty 1–59 były wcześniej uzgodnione. Nie odzyskano jednak ich pełnego literalnego brzmienia, kolejności ani kompletnego źródłowego wykazu. Nie wolno odtwarzać ich treści z samych skrótów lub domysłów.

**Status:** istnienie wcześniejszego uzgodnienia potwierdzone; tekst i kolejność wymagają odzyskania lub ponownego potwierdzenia.

### 3.2. Punkt 18 — test Inteligentnego Opiekuna Systemu

Potwierdzone wymaganie:
- przy pierwszym uruchomieniu VGK ma być przeprowadzany obowiązkowy wewnętrzny test AI/IOS;
- testu nie można pominąć;
- do czasu pozytywnego wyniku pulpit nie jest udostępniany;
- użytkownik widzi wyłącznie komunikat „Test sztucznej inteligencji”, a treść pytań pozostaje ukryta;
- dokładne zdania testowe i kryterium odpowiedzi są określone w odrębnej dokumentacji testu Inteligentnego Opiekuna Systemu i nie mogą być parafrazowane ani zmieniane.

Dokument powiązany: `docs/INTELIGENTNY_OPIEKUN_TEST_DWÓCH_PYTAŃ.md` (obecnie na gałęzi `docs/intelligent-guardian-two-question-test`).

### 3.3. Punkt 60 — ochrona przed kopiowaniem składników

Tytuł zatwierdzony przez właściciela projektu 25 listopada 2026 r.:

**„Ochrona przed nieautoryzowanym kopiowaniem składników systemu”.**

Pełne brzmienie punktu wymaga odzyskania z historii rozmów.

### 3.4. Punkt 61 — ochrona oficjalnych wydań

Tytuł zatwierdzony przez właściciela projektu 25 listopada 2026 r.:

**„Ochrona oficjalnych wydań VGK”.**

Pełne brzmienie punktu wymaga odzyskania z historii rozmów.

### 3.5. Punkty 62–64

Zachowane zapisy wskazują, że zakres obejmuje mechanizm uruchamiania VGK, integralność i ochronę systemu. Dokładne tytuły, numeracja szczegółowa i literalna treść poszczególnych punktów wymagają ponownego sprawdzenia. Powyższy opis nie jest tekstem zatwierdzonych punktów.

### 3.6. Punkt 65 — uprawnienia właściciela i odzyskiwanie dostępu

Zachowane ustalenia projektowe:
- przewidziane są dokładnie dwa klucze USB właściciela: podstawowy i zapasowy;
- klucze nie są kosztownymi sprzętowymi kluczami kryptograficznymi;
- nie wymaga się uwierzytelniania właściciela przed logowaniem, w trybie awaryjnym ani w wierszu poleceń;
- przywracanie kopii na tym samym urządzeniu nie wymaga ponownego uwierzytelnienia właściciela;
- utrata obu kluczy uruchamia procedurę odzyskiwania z użyciem jednorazowego kodu wysłanego na główny adres e-mail, hasła odzyskiwania i dwóch odpowiedzi;
- zapasowy adres e-mail jest kanałem odzyskiwania, a nie dodatkowym czynnikiem uwierzytelniania;
- okno na wprowadzenie kodu ma wynosić co najmniej 30 minut;
- biometria i rozpoznawanie twarzy nie są wymagane;
- tożsamość właściciela ma być zachowana po ponownej instalacji;
- nowe urządzenie wymaga sprawdzenia zaufania; sama zmiana TPM lub BIOS nie może automatycznie ustanawiać zaufania;
- szyfrowanie danych prywatnych ma być domyślnie włączone.

To jest odtworzony zapis ustaleń, a nie potwierdzenie wdrożenia. Dokładny tekst punktu 65 i jego podpunktów wymaga weryfikacji.

### 3.7. Punkty 69–71

Zachowane zapisy wiążą te punkty z tożsamością wydań VGK, językiem i historią wydań. Dokładne brzmienie, kolejność i granice poszczególnych punktów wymagają odzyskania.

### 3.8. Punkt 73

Zachowane zapisy wskazują na wymagania dotyczące bezpieczeństwa aktualizacji. Dokładne brzmienie punktu i jego podpunktów wymaga odzyskania.

## 4. Tożsamość projektu i karta z logo

Pierwsza karta z logo VGK ma zawierać widoczny adres strony:

**kucgrzegorzch.pl.tl**

Adres jest obowiązkowym elementem identyfikacji na tej karcie. Nie wolno go usuwać ani zmieniać bez wyraźnej zgody właściciela projektu.

W materiałach identyfikacyjnych zachować tekst:

**Twórca i właściciel Grzegorz Kuc**

Nie należy z powyższej zasady wywodzić obowiązku powielania adresu na każdej stronie dokumentacji lub w każdym pliku kodu.

## 5. Rozdzielenie głównych założeń od pakietów wymagań

W projekcie istnieje odrębny strumień zatwierdzania wymagań systemowych w pakietach. Obowiązujący format pakietu to 10 punktów systemowych po 20 wymagań szczegółowych, łącznie 200 wymagań, zatwierdzanych jedną decyzją.

Pakiety i numeracja `2.xxx` są odrębną warstwą dokumentacji. Nie wolno automatycznie utożsamiać ich z pierwotnymi punktami 1–61 ani dopisywać ich do niniejszego dokumentu bez sprawdzenia źródła, kolejności, treści i decyzji właściciela.

Zatwierdzenie pakietu oznacza zatwierdzenie wymagań na etapie specyfikacji. Nie oznacza implementacji, integracji, testów ani weryfikacji bezpieczeństwa.

Zgodnie z decyzją z 28 grudnia 2026 r. należy wstrzymać powtarzanie kolejnych pakietów dziedzin nauki i przemysłu oraz skoncentrować prace na budowie, integracji, testowaniu i przygotowaniu VGK do udostępnienia. Braki można uzupełniać w późniejszych aktualizacjach.

## 6. Otwarte luki — nie uzupełniać bez źródeł

Do odzyskania lub ponownego potwierdzenia pozostają:
- pełny tekst i kolejność punktów 1–17;
- pełny tekst i kolejność punktów 19–59;
- pełne brzmienie punktów 60 i 61;
- dokładna treść punktów 62–64;
- pełne brzmienie punktu 65 i jego podpunktów;
- dokładne brzmienie punktów 66–68;
- pełne brzmienie punktów 69–71;
- pełna treść punktu 72;
- pełne brzmienie punktu 73 i dalszych punktów;
- ewentualne dalsze części pierwotnego dokumentu oraz ich numeracja.

Nie potwierdzono, że dokument miał dokładnie 10 300 punktów. Nie wolno przyjmować tej liczby jako faktu ani mylić numerów pakietów wymagań z numeracją dokumentu nadrzędnego.

## 7. Status końcowy

Ten plik porządkuje wyłącznie informacje, których istnienie lub treść można obecnie potwierdzić w dostępnych zapisach. Jest punktem roboczym do dalszego odzyskiwania i weryfikacji.

**Nie jest kompletnym dokumentem nadrzędnym i nie zastępuje brakującego oryginału.** Nie wolno na jego podstawie deklarować, że odzyskano wszystkie założenia ani że kompletna kontrola zgodności jest możliwa.

Po odzyskaniu kolejnych oryginalnych zapisów należy uzupełniać ten jeden plik, zachowując pochodzenie każdej treści, status zatwierdzenia i historię zmian. Właściciel projektu zatwierdza każdą zmianę dokumentu.
