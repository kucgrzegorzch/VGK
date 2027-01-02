# Pierwsza implementacja przechodzenia przez mostki PCI

**Status:** implementacja wstępna; PR #110 Draft; nie jest jeszcze gotowa do zatwierdzenia.
**Branch:** `feature/pci-bridge-readonly-enumeration`.
**Baza:** PR #109, branch `design/pci-bridge-readonly-traversal`.

## Co dodano

- `include/vgk_pci_topology.h` udostępnia funkcję `vgk_pci_scan_topology_mech1`.
- `src/pci_topology.c` skanuje magistralę główną, rozpoznaje mostki PCI-PCI i przechodzi do magistral secondary.
- Kolejka ma stały limit 256 zadań, a tablica odwiedzonych magistral ma 256 pozycji.
- Walidowane są primary, secondary, subordinate, zakres nadrzędny, ponowne odwiedzenie magistrali oraz nakładanie zakresów mostków rodzeństwa.
- Błędy odczytu i błędne zakresy powodują wynik INCOMPLETE; zachowane urządzenia są wynikiem częściowym.
- Odczyty wykonuje istniejący mechanizm PCI Mechanism 1. Nie ma zapisów do rejestrów konfiguracyjnych urządzeń.

## Granice bezpieczeństwa

Kod nie wykonuje aktywacji urządzeń, zapisu do konfiguracji PCI, BAR sizing, MMIO ani DMA. Nie zmienia ścieżki startowej VGK. Nadal obowiązują ograniczenia transportu: segment 0, BSP-only, IF=0 i serializacja transakcji CF8/CFC.

## Testy hostowe wykonane w CI

Najnowszy workflow **VGK PCI bridge traversal tests**, run [53309083606](https://github.com/kucgrzegorzch/VGK/actions/runs/53309083606), dla commitu `68d57a0` zakończył się **SUCCESS**:
- kompilacja z `-std=c11 -O2 -Wall -Wextra -Werror` — SUCCESS;
- testy przechodzenia przez mostki — SUCCESS;
- regresja istniejącego skanera pojedynczej magistrali — SUCCESS.

Zestaw testów obejmuje:
- mostki zagnieżdżone;
- dwa mostki rodzeństwa z rozłącznymi zakresami;
- nakładające się zakresy mostków rodzeństwa;
- cykl/ponowne odwiedzenie magistrali;
- błędny primary, secondary równy zero i subordinate mniejszy od secondary;
- błąd odczytu rejestru mostka na niższej magistrali;
- urządzenie klasy bridge, które nie jest mostkiem PCI-PCI;
- przepełnienie tablicy wyników;
- nieobsługiwany segment.

Mock transportu zlicza próby zapisu do portu danych PCI (CFC), więc kontrola braku zapisów ma rzeczywisty punkt obserwacji. Są to testy hostowe z fałszywym transportem — nie są testem fizycznego sprzętu ani testem QEMU mostków.

## Testy uruchomieniowe QEMU — jawna topologia mostka

Workflow **VGK Native UEFI Stage 0**, run [53310082427](https://github.com/kucgrzegorzch/VGK/actions/runs/53310082427), dla commitu `10177d5` wykonał pomyślnie następujące kroki:
- uruchomienie jądra VGK w QEMU z OVMF — SUCCESS;
- natywny skan magistrali 0 przez PCI Mechanism 1 — SUCCESS;
- przejście jawnej topologii PCI z urządzeniem `pcie-pci-bridge` i kartą `e1000` podłączoną za mostkiem — SUCCESS;
- odczyt stanu stronicowania w QEMU — SUCCESS;
- kontrolowany page fault i double fault — SUCCESS;
- weryfikacja odmowy uruchomienia zmodyfikowanego jądra — SUCCESS.

Krok przechodzenia przez mostek sprawdzał w logu wymagany komunikat `VGK: QEMU PCI BRIDGE TOPOLOGY PASS`. Ponieważ cały krok zakończył się SUCCESS, warunek wykrycia mostka PCI-PCI i co najmniej jednej funkcji na magistrali innej niż 0 został spełniony. Jest to potwierdzenie działania na konkretnej emulowanej topologii QEMU q35 z OVMF, a nie test fizycznego komputera.

W chwili aktualizacji dokumentu cały workflow UEFI nadal wykonywał dalsze, niezwiązane już bezpośrednio z mostkiem kontrole końcowe. Nie należy oznaczać całego workflow jako zakończonego, dopóki GitHub nie pokaże jego końcowego SUCCESS.

## Maksymalna głębokość — test hostowy

Dodano test łańcucha 255 mostków: magistrala główna 0 prowadzi kolejno przez magistrale 1–255, a na magistrali 255 znajduje się urządzenie końcowe. Test wymaga wyniku `VGK_PCI_SCAN_OK`, inwentaryzacji wszystkich 255 mostków i urządzenia końcowego (łącznie 256 wpisów), a także potwierdza brak zapisów konfiguracyjnych i prawidłowe zamykanie transakcji.

Test hostowy dla commitu `08a8f87` zakończył się **SUCCESS** w workflow [53310844751](https://github.com/kucgrzegorzch/VGK/actions/runs/53310844751). Jest to test maksymalnej głębokości ścieżki, nie dowód zapełnienia kolejki wszystkimi 256 zadaniami jednocześnie.

## Granica pojemności kolejki i szerokość magistrali

Dodano test maksymalnej szerokości: magistrala główna zawiera 255 mostków PCI-PCI, rozłożonych na 32 urządzenia z obsługą funkcji wielofunkcyjnych. Każdy mostek prowadzi do innej magistrali podrzędnej (1–255), co wymusza umieszczenie wszystkich 255 zadań podrzędnych w kolejce o pojemności 256 wpisów wraz z początkowym zadaniem magistrali głównej. Test sprawdza poprawny wynik, inwentaryzację 255 mostków oraz brak zapisów konfiguracyjnych.

Test dla commitu `0579d93` zakończył się **SUCCESS** w workflow [53311191670](https://github.com/kucgrzegorzch/VGK/actions/runs/53311191670). Potwierdza to obsługę pełnej kolejki z 255 zadaniami potomnymi i granicy 255 mostków na jednej magistrali. Nie jest to test jednoczesnego zapełnienia wszystkich 256 wpisów kolejki zadaniami potomnymi — jedno miejsce jest używane przez początkowe zadanie skanowania magistrali głównej.

## Weryfikacja typu nagłówka mostka

Implementacja wymaga teraz, aby urządzenie o klasie `06/04` (PCI-to-PCI bridge) miało typ nagłówka konfiguracyjnego Type 1, po odjęciu bitu wielofunkcyjności. Niezgodny typ nagłówka powoduje wynik `INCOMPLETE` i nie powoduje dodania magistrali podrzędnej do kolejki. Testy prawidłowych mostków używają teraz nagłówka Type 1; dodano również przypadek klasy mostka z nagłówkiem Type 0, który musi zostać odrzucony.

Testy hostowe dla commitu `dd79e7d` zakończyły się **SUCCESS** w workflow [53311456906](https://github.com/kucgrzegorzch/VGK/actions/runs/53311456906) oraz [53311454096](https://github.com/kucgrzegorzch/VGK/actions/runs/53311454096). Obejmują one również wcześniejsze przypadki maksymalnej głębokości i pełnej kolejki. Test QEMU i pełny workflow UEFI dla tego commitu pozostają w toku.

## Awaria odczytu i obsługa transakcji

Rozszerzono mock transportu i testy o awarie odczytu identyfikatora na magistrali głównej oraz podrzędnej, nieudane rozpoczęcie transakcji i nieudany zapis selektora adresowego CF8. Testy sprawdzają, że:
- skan zwraca `INCOMPLETE` po błędzie odczytu lub transportu;
- wcześniej znalezione i później poprawnie odczytane urządzenia pozostają w częściowej inwentaryzacji;
- błąd na magistrali głównej nie blokuje przejścia przez poprawnie wykryty mostek do podrzędnej magistrali;
- nieudane rozpoczęcie transakcji nie wywołuje jej zamknięcia, ponieważ nie została otwarta;
- po błędzie zapisu CF8 otwarta transakcja jest zamykana;
- nie występują zapisy do portu danych PCI (CFC).

Testy hostowe dla commitu `1133158` zakończyły się **SUCCESS** w workflow [53311819223](https://github.com/kucgrzegorzch/VGK/actions/runs/53311819223). Pierwsza wersja jednego z asercji nie uwzględniała, że skaner zachowuje poprawnie odczytane urządzenia po pojedynczej awarii; poprawiono oczekiwany wynik częściowej inwentaryzacji, a ponowne CI przeszło pomyślnie.

Dla tego samego commitu workflow UEFI Stage 0 [53311819219](https://github.com/kucgrzegorzch/VGK/actions/runs/53311819219) pozostaje w toku na kroku uruchomienia jądra VGK w QEMU z OVMF. Nie oznaczam go jako zakończonego.

## Testy i ograniczenia nadal otwarte

- Uzupełnić analizę i testy granic kolejki oraz głębokości.
- Rozszerzyć dokładne asercje topologii QEMU o dodatkowe przypadki, w tym zagnieżdżone mostki, jeśli dostępne modele QEMU pozwolą na jednoznaczną konfigurację.
- Przeanalizować zachowanie algorytmu dla wszystkich kombinacji błędnych i częściowych zakresów magistral oraz konfliktów numeracji.
- Przeprowadzić przyszłe testy na fizycznym sprzęcie; obecny wynik QEMU ich nie zastępuje.

## Kontrola zgodności

**Obszar dotknięty:** tylko-odczytowa enumeracja magistral PCI za mostkami oraz testy hostowe.

**Obszary nietknięte:** rozruch i firmware UEFI, ABI startowe, zarządzanie pamięcią i stronicowanie, APIC, DMA, sterowniki, IOS, UI, identyfikacja projektu, własność, odzyskiwanie i wydawanie systemu.

Nie zmieniono `main`; niczego nie scalono. PR pozostaje Draft.


## Granice pojemności inwentaryzacji i kontynuacja po błędnym mostku

Dla commitu `16b3c69f` testy hostowe [53312352219](https://github.com/kucgrzegorzch/VGK/actions/runs/53312352219) zakończyły się **SUCCESS**. Dodano przypadki:
- pojemność wystarczająca na mostek główny, ale niewystarczająca na urządzenie za nim — wynik `CAPACITY`, zachowany wpis mostka;
- dokładne zapełnienie po inwentaryzacji magistrali głównej, po którym wykrycie urządzenia podrzędnego musi zwrócić `CAPACITY`;
- zerowa pojemność dla pustej magistrali — `OK`, licznik zero;
- zerowa pojemność dla magistrali z urządzeniem — `CAPACITY`, licznik zero.

W każdym przypadku sprawdzana jest zachowana inwentaryzacja i poprawne zamknięcie transakcji. Workflow APIC MMIO dla tego samego commitu [53312357328](https://github.com/kucgrzegorzch/VGK/actions/runs/53312357328) również zakończył się **SUCCESS**. UEFI Stage 0 [53312352212](https://github.com/kucgrzegorzch/VGK/actions/runs/53312352212) podczas kontroli był nadal w toku, na uruchomieniu jądra w QEMU z OVMF.

Dla commitu `2425a2f7` dodano test, w którym na magistrali głównej znajduje się błędny mostek obok prawidłowego mostka. Oczekiwany wynik to `INCOMPLETE`, ale urządzenie za prawidłowym mostkiem musi nadal znaleźć się w częściowej inwentaryzacji. Test hostowy [53312413994](https://github.com/kucgrzegorzch/VGK/actions/runs/53312413994) zakończył się **SUCCESS**; integracja APIC MMIO [53312413968](https://github.com/kucgrzegorzch/VGK/actions/runs/53312413968) również **SUCCESS**. UEFI Stage 0 [53312414010](https://github.com/kucgrzegorzch/VGK/actions/runs/53312414010) podczas aktualizacji dokumentu nadal wykonywał krok uruchomienia jądra w QEMU — nie oznaczono go jako zakończonego.

**Kontrola zgodności:** zmieniono wyłącznie testy hostowe przechodzenia przez mostki PCI. Dotknięte obszary: zachowanie wyniku `CAPACITY`, częściowa inwentaryzacja i kontynuacja skanowania niezależnej prawidłowej gałęzi topologii. Nietknięte: ścieżka rozruchowa, firmware UEFI, ABI startowe, zarządzanie pamięcią, stronicowanie, APIC, DMA, sterowniki, IOS, UI, identyfikacja projektu, własność i zasady wydań. Nie dodano zapisów PCI ani aktywacji urządzeń.


## Funkcje wielofunkcyjne — wykrywanie mostków poza funkcją 0

Dodano dwa testy regresyjne dla reguły skanowania funkcji PCI:
- mostek w funkcji 1 jest wykrywany i przechodzony, jeżeli funkcja 0 tego samego urządzenia ma ustawiony bit wielofunkcyjności;
- mostek w funkcji 1 nie może zostać wykryty ani przechodzony, jeżeli funkcja 0 nie deklaruje urządzenia wielofunkcyjnego.

Test hostowy dla commitu `fcea13e`, workflow [53312711035](https://github.com/kucgrzegorzch/VGK/actions/runs/53312711035), zakończył się **SUCCESS** (kompilacja z `-Werror`, testy topologii i regresja skanera). To potwierdza zachowanie kodu dla tych dwóch przypadków w teście hostowym z mockiem, nie na fizycznym sprzęcie.

Workflow UEFI Stage 0 [53312711036](https://github.com/kucgrzegorzch/VGK/actions/runs/53312711036) został uruchomiony dla tego commitu i w chwili zapisu dokumentacji nadal trwał. Nie przypisuję mu wyniku końcowego ani nie uznaję jeszcze za potwierdzenie QEMU dla tego commitu.

**Kontrola zgodności:** dotknięte są reguły enumeracji funkcji PCI i rozpoznawania mostków w urządzeniach wielofunkcyjnych. Nietknięte pozostają rozruch, UEFI, ABI, pamięć i stronicowanie, APIC, DMA, sterowniki, IOS, UI, identyfikacja projektu, własność oraz zasady wydań. Nie dodano zapisów konfiguracyjnych ani aktywacji urządzeń.


## Jawny niezerowy numer magistrali głównej i granica zakresu głównego

Dodano testy dla interfejsu, który przyjmuje jawny numer magistrali głównej i jej maksymalny numer subordinate:
- poprawna topologia rozpoczynająca się od magistrali 10, z mostkiem 10→11 i urządzeniem końcowym na magistrali 11, musi zostać poprawnie zinwentaryzowana;
- mostek na magistrali 10, który deklaruje zakres 11–13 przy limicie głównym 12, musi zostać odrzucony jako niekompletny i nie może spowodować skanowania magistrali poza zakresem.

Test hostowy dla commitu `556e7ac`, workflow [53312888613](https://github.com/kucgrzegorzch/VGK/actions/runs/53312888613), zakończył się **SUCCESS**. Obejmuje kompilację z ostrymi ostrzeżeniami, nowe testy topologii i regresję skanera pojedynczej magistrali. UEFI Stage 0 [53312888515](https://github.com/kucgrzegorzch/VGK/actions/runs/53312888515) podczas aktualizacji nadal wykonywał początkowe kroki instalacji narzędzi; nie ma jeszcze końcowego wyniku dla tego commitu.

**Kontrola zgodności:** dotknięte są parametry jawnego punktu startu enumeracji PCI i ograniczenie zakresu magistral podrzędnych. Nietknięte pozostają UEFI/rozruch, ABI, pamięć i stronicowanie, APIC, DMA, sterowniki, IOS, UI, identyfikacja projektu, własność i zasady wydań. Brak zapisów PCI, aktywacji urządzeń, BAR sizing, MMIO i DMA.


## Jednoczesne błędy w kilku gałęziach i kontynuacja poprawnej gałęzi

Dodano test topologii, w której na magistrali głównej występują dwa niezależne błędne mostki (nieprawidłowy numer primary oraz klasa PCI-to-PCI z nieprawidłowym typem nagłówka). Jednocześnie istnieją dwie poprawne gałęzie potomne: jedna zawiera kolejny błędny mostek i czytelne urządzenie końcowe, druga jest niezależną poprawną gałęzią z własnym urządzeniem końcowym.

Test wymaga wyniku `INCOMPLETE`, zachowania pełnej częściowej inwentaryzacji siedmiu odczytanych urządzeń oraz przejścia przez niezależną poprawną gałąź mimo błędów w pozostałych. Pierwsze uruchomienie ujawniło błąd w konstrukcji samego scenariusza testowego: poprawny endpoint był umieszczony za mostkiem, który celowo odrzucano, więc nie mógł być odwiedzony. Poprawiono topologię tak, aby niezależna poprawna gałąź miała własny prawidłowy mostek. Nie zmieniano algorytmu enumeracji.

Test hostowy dla commitu `05a45f0` zakończył się **SUCCESS** w workflow [53313327540](https://github.com/kucgrzegorzch/VGK/actions/runs/53313327540): kompilacja z `-Werror`, test nowej topologii oraz regresja skanera pojedynczej magistrali — wszystkie kroki zakończone powodzeniem.

**Kontrola zgodności:** dotknięte są wyłącznie testy zachowania częściowej inwentaryzacji i kontynuowania niezależnych gałęzi przy błędach PCI. Nietknięte pozostają rozruch i UEFI, ABI, pamięć i stronicowanie, APIC, DMA, sterowniki, IOS, UI, identyfikacja projektu, własność i zasady wydań. Nie dodano zapisów PCI ani aktywacji urządzeń. PR #110 pozostaje Draft; `main` nie zmieniono.


## Nakładanie zakresów rodzeństwa bez blokowania dalszych poprawnych gałęzi

Dodano dodatkowy przypadek: pierwszy mostek deklaruje zakres 2–4, drugi zakres 4–6 (konflikt na magistrali granicznej), a trzeci niezależny mostek deklaruje rozłączny zakres 7–7. Oczekiwane zachowanie to wynik ogólny `INCOMPLETE`, odrzucenie mostka z nakładającym się zakresem oraz dalsze przejście przez trzeci, prawidłowy mostek. Test wymaga dokładnej liczby pięciu wpisów i obecności urządzeń końcowych na magistralach 2 i 7. Sprawdza też, że nie wystąpiły zapisy do danych konfiguracyjnych i wszystkie transakcje zostały zamknięte.

Zmiana dotyczy wyłącznie testu; nie zmieniono algorytmu enumeracji. Kontrola zgodności: dotknięte — walidacja konfliktów zakresów rodzeństwa i zachowanie niezależnych gałęzi PCI. Nietknięte — rozruch/UEFI, ABI, pamięć i stronicowanie, APIC, DMA, sterowniki, IOS, UI, identyfikacja projektu, własność i zasady wydań. Brak zapisów PCI i aktywacji urządzeń. Wynik CI zostanie odnotowany po zakończeniu workflow dla commitu testowego.


## Konflikt trzech zakresów rodzeństwa — poprawka niezależna od kolejności

Nowy test z trzema zakresami 2–4, 4–6 i 5–7 oraz niezależnym zakresem 8–8 ujawnił rzeczywisty błąd w pierwszej implementacji: algorytm odrzucał późniejszy konfliktujący mostek, ale pozostawiał pierwszy jako zwycięzcę. Przy trzech nakładających się zakresach mogło to prowadzić do skanowania magistrali, której własność była niejednoznaczna.

Poprawiono algorytm w `src/pci_topology.c`: najpierw zbiera lokalnie poprawne zakresy wszystkich mostków rodzeństwa, następnie porównuje je parami i oznacza obie strony każdego konfliktu. Dopiero po tej analizie dodaje do kolejki mostki, których zakresy nie nakładają się na żaden inny zakres rodzeństwa. Dzięki temu wynik nie zależy od kolejności wykrycia mostków, a niezależna magistrala 8 pozostaje dostępna do skanowania.

Pierwsze CI dla testu celowo zakończyło się niepowodzeniem i potwierdziło wadę: dwie asercje wykazały, że konfliktujący zbiór nie został odrzucony w całości, a niezależna gałąź nie została zachowana zgodnie z oczekiwaniem. Poprawka algorytmu została zapisana w commicie `1938421`. Ostateczne potwierdzenie wymaga ponownego CI dla tego commitu.

**Kontrola zgodności:** dotknięte — wyłącznie logika tylko-odczytowej enumeracji mostków PCI i jej testy konfliktów zakresów. Nietknięte — rozruch i UEFI, ABI, pamięć i stronicowanie, APIC, DMA, sterowniki, IOS, UI, identyfikacja projektu, własność i zasady wydań. Nie dodano zapisów do konfiguracji PCI, aktywacji urządzeń, BAR sizing, MMIO ani DMA. Zmiana pozostaje w gałęzi PR #110; `main` nie jest modyfikowany.


Doprecyzowano również wcześniejszy test dwóch nakładających się mostków: po zmianie polityki na odrzucanie wszystkich uczestników konfliktu urządzenie za pierwszym mostkiem nie może już być oczekiwane w inwentaryzacji. Zmieniono asercję tak, aby wymagała pominięcia obu konfliktujących gałęzi i zachowania wyłącznie niezależnej, rozłącznej gałęzi. Jest to korekta oczekiwań testu zgodna z bezpieczniejszą semantyką, a nie osłabienie kontroli.
