# Fundament odczytu konfiguracji PCI — kontrola zgodności i zakres wdrożenia

**Status:** implementacja w osobnym branchu i PR; nie jest zatwierdzonym wydaniem VGK.  
**Data:** 1 stycznia 2027 r.  
**Zakres:** tylko odczyt 32-bitowych rejestrów konfiguracyjnych PCI przez klasyczny mechanizm PCI Configuration Mechanism 1 oraz ograniczona enumeracja pojedynczej magistrali.  
**Branch:** `feature/pci-config-readonly-mech1`  
**Baza:** `fix/pci-incomplete-boot-protocol`, commit bazowy `517eab2aec384b83d90ed018bb214b59f1491c48`.

## 1. Dokumenty nadrzędne sprawdzone przed zmianą

- `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md`, branch `docs/governance-document-registry`, blob SHA `e368539cb21d0145d5e4ed97c17a0a47f54a6719`.
- `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md`, ten sam branch, blob SHA `d6b2c30cdc14f14a74ce9250fb0ca3cac4e274a9`.
- Dokument główny ma status kanonicznego dokumentu roboczego. Aneks 12 jawnie oznacza punkty 1–59 jako rekonstrukcję redakcyjną, a nie potwierdzony dosłowny tekst pierwotnej listy.
- Zasady rozdziału 11 oraz reguły nadrzędności i ochrony dokumentu pozostają obowiązujące dla tej pracy.

## 2. Dokładny zakres zmian

Zmiany obejmują:
- `include/vgk_pci_config.h` — typy wyniku i kontrakt transportu wejścia/wyjścia;
- `include/vgk_pci_scan.h` — jawny kontrakt skanowania jednej magistrali;
- `src/pci_config.c` — walidacja parametrów i tylko-odczytowa transakcja Mechanism 1;
- `src/pci_config_x86.c` — backend x86-64 dla portów CF8/CFC i zachowanie lokalnego stanu IF;
- `tests/test_pci_config.c` — testy z symulowanym transportem;
- `include/vgk_pci_scan.h` i `src/pci_scan.c` — ograniczona enumeracja jednej magistrali, z rozpoznawaniem funkcji wielofunkcyjnych;
- `tests/test_pci_scan.c` — testy enumeracji na symulowanym transporcie;
- `Makefile` — kompilacja modułów w obrazie jądra, nowe cele testowe i dołączenie ich do `native-kernel-test`.

Moduł obsługuje wyłącznie segment PCI 0 oraz wyrównane odczyty 32-bitowe z konwencjonalnego obszaru konfiguracji 256 bajtów (offsety 0x00–0xFC). Odczyt używa zapisu selektora adresu do portu CF8, a następnie odczytu danych z CFC. Nie wykonuje zapisu do rejestrów konfiguracyjnych urządzenia.

Drugi etap dodaje skanowanie **jednej, jawnie wskazanej magistrali**. Skaner sprawdza funkcję 0 każdego z 32 urządzeń; funkcje 1–7 sprawdza tylko wtedy, gdy bit wielofunkcyjności w nagłówku funkcji 0 jest ustawiony. Dla obecnej funkcji pobiera identyfikator producenta/urządzenia, klasę/podklasę/interfejs/revision oraz typ nagłówka. Mostki PCI są jedynie zapisywane jako rekordy — skaner nie przechodzi automatycznie do kolejnych magistral. Wynik rozróżnia pełny skan, niepełny skan (błąd odczytu) i zbyt małą pojemność bufora.

Backend x86 jest inicjalizowany przez wypełnienie tabeli funkcji; sama inicjalizacja nie wykonuje instrukcji wejścia/wyjścia. Funkcje portowe wykonują uprzywilejowane instrukcje x86 i mogą być użyte wyłącznie w odpowiednim kontekście jądra. Moduł nie jest jeszcze wywoływany podczas zwykłego startu VGK i nie skanuje magistrali automatycznie.

## 3. Kontrola zgodności z dokumentem głównym

| Obszar dokumentu | Związek ze zmianą | Ocena i ograniczenia |
|---|---|---|
| Rozdział 1 — nadrzędność dokumentu | Każda zmiana pozostaje podporządkowana dokumentowi głównemu. | Nie zmieniono dokumentu nadrzędnego ani jego reguł. |
| Rozdział 2 — zasady pracy i bezpieczeństwa | Osobny branch/PR, jawny zakres, testy i ocena ryzyka. | Zachowano pracę przez PR. Nie scalono zmian i nie zmieniono `main`. |
| Rozdział 3 — niezależna architektura VGK | Backend jest częścią własnego jądra x86-64 i korzysta z mechanizmu architektury PCI. | Nie dodano zależności od Linuksa, Windows ani systemów Apple. Nie zmieniono mechanizmu rozruchu. |
| Rozdział 4 — IOS | Brak bezpośredniego związku z odczytem PCI. | IOS, jego uprawnienia, test i komunikaty pozostają nietknięte. |
| Rozdział 5 — właścicielstwo i ciągłość | Zachowanie historii zmian i decyzji. | Nie zmieniono autorstwa, własności ani zasad ciągłości. |
| Rozdział 6 — dostęp właściciela i odzyskiwanie | Brak związku funkcjonalnego. | Klucze, odzyskiwanie, szyfrowanie i tożsamość właściciela pozostają nietknięte. |
| Rozdział 7 — ochrona uruchamiania i wydań, punkty 60–65 | Zmiana jest wyłącznie kodem jądrowego odczytu PCI. | Nie zmieniono ani nie osłabiono ochrony składników, oficjalnych wydań, mechanizmu startu ani zakresu punktu 65. |
| Rozdział 8 — identyfikacja wizualna | Brak związku funkcjonalnego. | Nie zmieniono logo, pierwszej karty ani wymogu widocznego adresu projektu. |
| Rozdział 9 — pakiety wymagań | Zmiana implementacyjna nie zmienia statusu pakietów. | Nie zatwierdzono, nie otwarto i nie zmieniono żadnego pakietu wymagań. |
| Rozdział 10 — status odzyskania treści | Wymaga ostrożności przy interpretacji numeracji. | Nie przypisano nowym ustaleniom numerów oryginalnych punktów. |
| Rozdział 11 — polityka nadrzędności i kontroli aktualizacji | Obowiązkowa kontrola zmiany i brak automatycznej zgody. | PR zawiera zakres, ryzyko, testy i kontrolę zgodności. Sam PR, test ani rekomendacja nie zastępują osobistej zgody właściciela na scalenie/wydanie. Nie zmieniono mechanizmu ochrony dokumentu ani przyszłej polityki aktualizacji. |
| Aneks 12.1 — tożsamość i niezależność | Nowy kod jest składnikiem własnego jądra. | Zachowano niezależny charakter VGK. Numery aneksu są rekonstrukcyjne. |
| Aneks 12.2 — sprzęt i procesor | Backend x86-64 wykorzystuje portowe I/O procesora. | Zakres jest zgodny z architekturą x86-64; nie deklaruje uniwersalnej obsługi wszystkich chipsetów i segmentów PCI. |
| Aneks 12.3 — uruchamianie i instalacja | Moduł jest linkowany do obrazu jądra, ale nie zmienia ścieżki startowej. | UEFI/BIOS, instalator, USB i protokół startowy pozostają bez zmian. |
| Aneks 12.4 — jądro, pamięć, urządzenia i stabilność | Bezpośrednio związany obszar: kontrolowany interfejs urządzeń i walidacja. | Odczyt wymaga jawnego transportu, waliduje BDF/segment/offset, serializuje parę CF8/CFC i zwraca jawne kody błędów. Nie uruchamia urządzeń ani sterowników. |
| Aneks 12.5 — interfejs użytkownika | Brak związku funkcjonalnego. | Nie zmieniono UI, języka, komunikatów ani działań użytkownika. |
| Aneks 12.6 — IOS, bezpieczeństwo i prywatność | Zmiana dotyczy uprzywilejowanego dostępu do magistrali. | Nie przyznano IOS żadnych uprawnień. Nie dodano dostępu użytkownika ani sterownika zewnętrznego. Zakres dostępu jest wąski i tylko do odczytu. |
| Aneks 12.7 — wydania i odpowiedzialność | Kod podlega przeglądowi, testom i decyzji właściciela. | Nie wydano oficjalnej wersji, nie zmieniono podpisywania ani procesu wydawniczego. |

### 3.1. Powiązanie z odtworzonymi wymaganiami 1–59

W szczególności merytorycznie powiązane są odtworzone redakcyjnie zagadnienia:
- pkt 2 i 8–10 — własne jądro i architektura x86-64;
- pkt 14–15 — ochrona mapowania pamięci i przyszła obsługa przerwań;
- pkt 26–29 — rozdzielenie uprawnień, ochrona pamięci, kontrola błędów i bezpieczne zatrzymanie;
- pkt 30 — kontrolowane interfejsy obsługi urządzeń;
- pkt 31–32 — inwentaryzacja i jawne rozróżnianie niekompletności;
- pkt 33–34 — ograniczanie awarii i testowanie stabilności.

Numery te należą do aneksu rekonstrukcyjnego i nie są przedstawiane jako potwierdzona numeracja oryginalnych założeń. Nie zmieniają statusu żadnego punktu ani nie stanowią nowej decyzji właściciela.

## 4. Granice bezpieczeństwa tej implementacji

1. **Segment:** każdy segment inny niż 0 jest odrzucany. Mechanism 1 nie jest przedstawiany jako obsługa PCIe ECAM.
2. **Zakres:** dozwolone są wyłącznie wyrównane odczyty 32-bitowe z offsetów 0x00–0xFC.
3. **Zapis:** do portu CF8 zapisywany jest wyłącznie selektor adresu. Nie ma funkcji zapisu do danych konfiguracyjnych urządzenia.
4. **Sekwencja:** CF8 i CFC są używane wewnątrz jednej transakcji. Backend odczytuje RFLAGS i wymaga, aby lokalna flaga IF była już wyzerowana; jeśli przerwania są włączone, odmawia dostępu. Nie wykonuje CLI ani STI i nie zmienia stanu IF.
5. **SMP:** backend jest przeznaczony wyłącznie dla BSP, dopóki VGK nie ma synchronizacji międzyprocesorowej. Kontrola IF nie blokuje innego rdzenia. Nie wolno używać tego backendu równolegle na wielu CPU.
6. **Zakres enumeracji:** skaner bada tylko magistralę wskazaną przez wywołującego. Nie przeszukuje całej przestrzeni magistral, nie podąża za mostkami i nie uruchamia się automatycznie podczas startu. Błąd odczytu oznacza wynik INCOMPLETE, a nie deklarację kompletnego spisu.
7. **Brak automatycznej aktywacji:** zwykła ścieżka startowa nie inicjalizuje backendu i nie odczytuje sprzętu. Nie włącza bus mastering, MSI/MSI-X, DMA, BAR, MMIO ani przerwań urządzeń.
8. **Brak sterowników:** nie dodano enumeratora jądrowego, rejestru urządzeń, sterownika dysku, USB, sieci, audio ani GPU.
9. **Brak ECAM:** rozszerzona przestrzeń PCIe, MCFG i wiele segmentów pozostają poza zakresem.

## 5. Testy i dowody

Dodano testy symulowanego transportu:
- poprawne kodowanie BDF i offsetu, w tym graniczny offset 0xFC;
- dokładny wybór portów CF8/CFC;
- segment niezerowy, urządzenie poza zakresem, funkcja poza zakresem;
- niezgodny offset i próba wejścia do obszaru rozszerzonego;
- błędy zapisu selektora i odczytu danych;
- enumeracja jednej magistrali, urządzeń jednofunkcyjnych i wielofunkcyjnych;
- pomijanie nieobecnych funkcji i zachowanie informacji o numerach BDF;
- jawny wynik niekompletnego skanu po błędzie odczytu;
- jawny wynik przepełnienia bufora wynikowego;
- sprawdzenie, że skaner nie zapisuje do portu danych CFC;
- domknięcie transakcji przy błędach transportu;
- odmowa transakcji, gdy warunek IF=0 nie jest spełniony;
- brak wymaganych callbacków i argumentów.

Cele `pci-config-test` i `pci-scan-test` są dołączone do `native-kernel-test`. Backend x86-64, warstwa odczytu i skaner jednej magistrali są kompilowane i linkowane do zwykłego obrazu jądra. Testy hostowe korzystają z symulowanych callbacków i nie wykonują uprzywilejowanego I/O. Skaner nie jest jeszcze wywoływany podczas zwykłego startu VGK.

**Status testów przy przygotowaniu PR:** nie uruchomiono lokalnej kompilacji ani testów. Automatyczny CI został uruchomiony po otwarciu PR.

**Wynik CI dla kodu na SHA `716c291705dcb23e32884e2a319485ce02163c06`:**
- [VGK Native UEFI Stage 0 — run 53149118692](https://github.com/kucgrzegorzch/VGK/actions/runs/53149118692): **SUCCESS**. Zbudowano zwykły obraz jądra wraz z nowymi modułami; `native-kernel-test` przeszedł, w tym `pci-config-test`; kontrola obrazu jądra nie wykryła zabronionej instrukcji STI ani zapisu do CR0/CR3/CR4; testy istniejących ścieżek QEMU, w tym startu UEFI, odczytu stanu stronicowania oraz kontrolowanych #PF/#DF, przeszły.
- [VGK APIC MMIO integration tests — run 53149118802](https://github.com/kucgrzegorzch/VGK/actions/runs/53149118802): **SUCCESS**.

Pierwszy przebieg CI na wcześniejszym SHA został zatrzymany przez kontrolę obrazu z powodu instrukcji STI w pierwszej wersji backendu. Zmieniono projekt: backend nie zmienia IF, lecz odmawia transakcji, jeśli lokalne przerwania nie są już wyłączone. Kolejny przebieg na wskazanym SHA zakończył się powodzeniem.

**Granica dowodu:** CI potwierdza kompilację, testy symulowanego transportu i zgodność obrazu jądra. QEMU uruchomił istniejące ścieżki jądra, ale nie wywoływał nowego odczytu konfiguracji PCI na urządzeniu. Nie wykonano odczytu PCI na fizycznym sprzęcie. Test symulowany nie jest dowodem działania na fizycznym sprzęcie.

## 6. Wymagane dalsze kroki przed rozszerzeniem

- uzyskać wynik kompilacji i testów CI dla dokładnego SHA PR;
- przejrzeć wynik niezależnie, poprawić ewentualne błędy;
- nie używać backendu na wielu CPU przed dodaniem blokady SMP;
- dopiero w osobnym etapie zaprojektować ECAM/MCFG i odczyt przestrzeni rozszerzonej;
- późniejsze BAR, MMIO, DMA, MSI/MSI-X i sterowniki wymagają osobnych kontraktów i testów;
- przed scaleniem lub wydaniem wymagana pozostaje wyraźna zgoda właściciela.

## 7. Wynik kontroli

Zmiana realizuje ograniczony, zgodny z architekturą x86-64 fundament odczytu konfiguracji PCI, ale nie stanowi kompletnego podsystemu PCI ani sterownika urządzeń. Nie zmienia wymagań nadrzędnych, ABI rozruchowego, danych `VGK_BOOT_INFO`, mechanizmu uruchamiania ani zachowania zwykłej ścieżki startowej.

Kontrola jest oceną statyczną zakresu i zgodności z dostępnym dokumentem. Ponieważ część punktów 1–59 ma status rekonstrukcji redakcyjnej, nie przypisuje się im niepotwierdzonego literalnego brzmienia ani nie deklaruje się pełnego potwierdzenia oryginalnej listy. Zmiana pozostaje propozycją w PR do czasu przeglądu, wyników testów i decyzji właściciela.


## 8. Wyniki CI dla etapu skanowania magistrali

Dla kodu na SHA `8f563f1db9f923be9eb07f6e983c926641de92f5`:
- [VGK Native UEFI Stage 0 — run 53150304286](https://github.com/kucgrzegorzch/VGK/actions/runs/53150304286): krok **Validate native VGK kernel ELF** zakończył się SUCCESS. Krok wykonuje `make native-kernel-test`, a ten cel obejmuje `pci-config-test` i nowy `pci-scan-test`. Pełny workflow nadal wykonuje pozostałe próby QEMU; w chwili zapisu tej notatki nie był jeszcze zakończony.
- [VGK APIC MMIO integration tests — run 53150304347](https://github.com/kucgrzegorzch/VGK/actions/runs/53150304347): SUCCESS.
- Wcześniejszy pełny przebieg [run 53150062595](https://github.com/kucgrzegorzch/VGK/actions/runs/53150062595) zakończył się SUCCESS i w logu potwierdził komunikaty `OK: PCI mechanism-1 read-only addressing, validation and serialization` oraz `OK: bounded PCI bus scan, multifunction discovery and read-only inventory`. Był to SHA `498630374e8e461f3f65de6ee5c5f6adbafa7b77`, przed ostatnią drobną korektą zerowania licznika dla błędnego argumentu.
- Żaden z powyższych przebiegów QEMU nie wywołuje jeszcze nowego skanera magistrali jako testu sprzętowego. Nie wykonano skanowania na fizycznym komputerze.

## 9. Ograniczenia etapu enumeracji magistrali

- Jest to skan pojedynczej magistrali wskazanej przez kod wywołujący, a nie pełna enumeracja całej hierarchii PCI.
- Skaner nie czyta ani nie zmienia BAR, nie oblicza rozmiarów BAR i nie mapuje MMIO.
- Skaner nie aktywuje funkcji, nie ustawia bitu bus mastering, nie konfiguruje MSI/MSI-X i nie uruchamia DMA.
- Nie ma jeszcze blokady SMP; natywny backend odmawia pracy, jeśli lokalne IF jest ustawione, ale nie chroni to przed innym CPU.
- Zwykła ścieżka startowa nie wywołuje skanera. To osobny, jawny interfejs do dalszej integracji po przeglądzie.
