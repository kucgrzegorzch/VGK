# Pierwsza implementacja przechodzenia przez mostki PCI

**Status:** implementacja wstępna; PR #110 Draft; nie jest jeszcze gotowa do zatwierdzenia.
**Branch:** `feature/pci-bridge-readonly-enumeration`.
**Baza:** PR #109, branch `design/pci-bridge-readonly-traversal`.

## Co dodano

- `include/vgk_pci_topology.h` udostępnia funkcję `vgk_pci_scan_topology_mech1`.
- `src/pci_topology.c` skanuje magistralę główną, rozpoznaje mostki PCI-PCI i przechodzi do magistral secondary.
- Kolejka ma stały limit 256 zadań, a tablica odwiedzonych magistral ma 256 pozycji.
- Walidowane są primary, secondary, subordinate, zakres nadrzędny, ponowne odwiedzenie numerów magistral oraz nakładanie zakresów mostków rodzeństwa.
- Błędy odczytu i błędne zakresy powodują wynik INCOMPLETE; zachowane urządzenia są wynikiem częściowym.
- Odczyty wykonuje istniejący mechanizm PCI Mechanism 1. Nie ma zapisów do rejestrów konfiguracyjnych urządzeń.

## Granice bezpieczeństwa

Kod nie wykonuje aktywacji urządzeń, zapisu do konfiguracji PCI, BAR sizing, MMIO ani DMA. Nie zmienia ścieżki startowej VGK. Nadal obowiązują ograniczenia transportu: segment 0, BSP-only, IF=0 i serializacja transakcji CF8/CFC.

## Testy wykonane w CI

Dla końcowego commitu tej wersji uruchomiono workflow **VGK PCI bridge traversal tests**, run `53308521774`:
- kompilacja z `-std=c11 -O2 -Wall -Wextra -Werror` — SUCCESS;
- test podstawowej topologii i przypadków błędów — SUCCESS;
- regresja istniejącego skanera pojedynczej magistrali — SUCCESS.

To testy hostowe z fałszywym transportem, nie test fizycznego sprzętu ani test QEMU mostków.

## Brakujące testy

Ta wersja nie zamyka jeszcze listy wymaganej przez kontrakt `PCI_BRIDGE_TRAVERSAL_CONTRACT.md`. Należy dodać testy:
- mostków zagnieżdżonych i wielu mostków rodzeństwa;
- primary niezgodnego z magistralą, secondary równego zero lub primary oraz subordinate mniejszego od secondary;
- cyklu, ponownego odwiedzenia magistrali i nakładania zakresów rodzeństwa;
- błędu odczytu rejestru 0x18 na różnych poziomach;
- granic kolejki, głębokości i pełnego inwentarza;
- urządzeń klasy bridge, które nie są mostkami PCI-PCI.

Dopiero po tych testach oraz przetestowaniu jawnej topologii mostkowej w QEMU można ocenić gotowość enumeratora.

## Kontrola zgodności

**Obszar dotknięty:** tylko-odczytowa enumeracja magistral PCI za mostkami oraz testy hostowe.

**Obszary nietknięte:** rozruch i firmware UEFI, ABI startowe, zarządzanie pamięcią i stronicowanie, APIC, DMA, sterowniki, IOS, UI, identyfikacja projektu, własność, odzyskiwanie i wydawanie systemu.

Nie zmieniono `main`; niczego nie scalono. PR pozostaje Draft.
