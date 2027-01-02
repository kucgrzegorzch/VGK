# Test rzeczywistego odczytu PCI Mechanism 1 w QEMU

**Status:** propozycja implementacyjna w osobnym PR Draft; nie jest częścią zatwierdzonego wydania VGK.  
**Branch:** `test/pci-mech1-qemu-runtime`  
**Baza:** PR #107, branch `feature/pci-config-readonly-mech1`.  
**Zakres:** test wyłącznie w obrazie jądra przeznaczonym do QEMU CI.

## Cel

Dodać pierwszy test, który uruchamia istniejący backend x86-64 CF8/CFC i skaner jednej magistrali na rzeczywistym modelu urządzeń PCI udostępnionym przez QEMU q35. Dotychczasowe testy hostowe korzystają z transportu symulowanego; ten test ma sprawdzić samą ścieżkę uprzywilejowanego I/O.

## Sposób działania

- Osobny obraz jądra jest kompilowany z `VGK_QEMU_PCI_SCAN_TEST`.
- Po inicjalizacji jądra test inicjalizuje callbacki backendu x86-64.
- Skanowana jest wyłącznie magistrala 0, segment 0.
- Skaner wykonuje tylko 32-bitowe odczyty konfiguracyjne przez CF8/CFC.
- Wynik musi być kompletny i zawierać co najmniej jedną funkcję PCI.
- Do portu CFC nie jest wykonywany zapis; nie ma aktywacji urządzeń, zapisu BAR, DMA, bus mastering ani sterowników.
- Wynik i ograniczony wykaz pierwszych 16 wykrytych funkcji są wypisywane na port szeregowy.
- CI sprawdza komunikat `VGK: QEMU PCI MECH1 SCAN PASS`.

## Izolacja

Test jest kompilowany do osobnego pliku ELF i uruchamiany w osobnym obrazie ESP w CI. Nie dodaje wywołania skanera do zwykłej ścieżki startowej VGK. Nie zmienia protokołu startowego, ABI `VGK_BOOT_INFO`, inwentarza przekazywanego przez UEFI ani kodu uruchomieniowego wydania produkcyjnego.

Backend pozostaje BSP-only. Warunek IF=0 nadal musi być spełniony. Test nie jest dowodem bezpieczeństwa równoległego dostępu SMP ani działania na fizycznym sprzęcie.

## Kontrola zgodności

Zmiana jest wąskim testem istniejącego, tylko-odczytowego fundamentu PCI z PR #107. Dokument `docs/implementacja/PCI_CONFIG_READONLY.md` pozostaje dokumentem zakresu i kontroli zgodności dla samego mechanizmu. Nie zmienia się żaden punkt wymagań nadrzędnych, tożsamość VGK, polityka dokumentów, IOS, mechanizm startu, pamięć, mapowania stron ani status pakietów wymagań.

Obszary powiązane: architektura własnego jądra x86-64, kontrolowany dostęp do urządzeń, walidacja błędów, testowanie i rozdzielenie ścieżki testowej od zwykłego uruchamiania. Obszary nietknięte: UI, właścicielstwo, bezpieczeństwo wydania, protokół startowy, firmware PCI UEFI, pamięć i sterowniki urządzeń.

## Uzupełniająca kontrola pełnej listy wymagań

| Zakres listy nadrzędnej | Ocena dla tej zmiany |
|---|---|
| Punkty 1–59 (aneks rekonstrukcyjny) | Związane technicznie pozostają zagadnienia architektury x86-64, własnego jądra, kontrolowanego dostępu do urządzeń, walidacji i testowania. Test nie zmienia treści ani statusu żadnego punktu. Numery aneksu pozostają rekonstrukcyjne. |
| Punkty 60–61 | Nie kopiowano ani nie włączano cudzych komponentów jako nowego wymagania; nie zmieniono zasad oficjalnych wydań. |
| Punkty 62–64 | Nie zmieniono rozruchu, integralności, podpisywania ani ochrony składników startowych. |
| Punkt 65 | Nie zmieniono uprawnień właściciela, autoryzacji ani procedury odzyskiwania. Test nie wprowadza żadnego mechanizmu uwierzytelniania. |
| Punkty 69–71 | Nie zmieniono tożsamości wydania, języka, historii ani oznaczeń projektu. |
| Punkt 73 | Nie zmieniono zasad bezpiecznej aktualizacji ani cyklu wydawniczego. |
| Punkt 2.61 | Zapis kontroli zgodności znajduje się w tym dokumencie i w opisie PR #108; wskazuje zakres dotknięty i obszary pozostające bez zmian. |

**Wynik:** zmiana wpływa wyłącznie na dodatkowy obraz testowy, wykonanie testu PCI w QEMU, log diagnostyczny i CI. Nie ustanawia nowego wymagania systemowego i nie zatwierdza żadnego pakietu wymagań.

## Kryterium ukończenia

Nie uznawać testu za zaliczony na podstawie samej kompilacji. Wymagany jest wynik QEMU CI dla dokładnego SHA, potwierdzający pełny skan magistrali 0 i komunikat PASS. W przypadku FAIL lub INCOMPLETE należy zachować log i naprawić przyczynę przed rozszerzaniem zakresu.
