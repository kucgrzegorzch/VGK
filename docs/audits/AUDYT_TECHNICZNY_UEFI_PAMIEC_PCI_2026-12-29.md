# Audyt techniczny VGK — UEFI, pamięć, stronicowanie i PCI

**Data audytu:** 29 grudnia 2026  
**Repozytorium:** `kucgrzegorzch/VGK`  
**Audytowany kod:** commit `4fb798610c7f08990db96e24965ec76aa560fab6` (gałąź PR #98: `fix/uefi-map-physical-address-width`)  
**Powiązany PR:** [#98 — Ogranicz mapę UEFI do fizycznej przestrzeni adresowej CPU](https://github.com/kucgrzegorzch/VGK/pull/98)  
**Status tego dokumentu:** dokumentacja wyników przeglądu; nie jest zgodą na scalenie, nie oznacza wdrożenia poprawek ani potwierdzenia gotowości systemu.

## 1. Zasada nadrzędna i zakres

Wyniki należy oceniać względem nadrzędnego dokumentu **„Główne założenia systemowe VGK”**. Oryginał znajduje się pod ścieżką `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` na gałęzi `design/main-system-principles`, w otwartym, niescalonym PR #80. Dokument nadrzędny pozostaje nietknięty i tylko do odczytu. Nie wolno go zastępować kopią ani zmieniać w ramach tego audytu.

Audyt rozróżnia:
- potwierdzone zachowanie kodu;
- testy jednostkowe i automatyczne;
- testy QEMU/OVMF;
- brak pokrycia testami;
- niepotwierdzone ryzyko lub lukę projektową;
- testy na fizycznym sprzęcie.

Sukces CI/QEMU nie jest dowodem działania na fizycznym komputerze. Przygotowanie struktur nie jest ich aktywacją. Brak testu nie jest sam w sobie dowodem exploita.

## 2. Stan PR #98

PR #98 pozostaje otwarty jako Draft i niescalony. Zmiana ogranicza zakresy mapy pamięci UEFI do fizycznej przestrzeni adresowej wykrytej przez CPUID (obsługiwane 32–52 bity), odrzucając deskryptory zaczynające się poza limitem albo przekraczające jego granicę.

Opis PR wskazuje udany przebieg GitHub Actions UEFI Stage 0 (run `52329014749`). Jest to wynik CI, obejmujący automatyczne testy i QEMU/OVMF, a nie test sprzętowy. Zmiana nie aktywuje CR3 i nie przełącza tablic stron.

## 3. Mapa UEFI i alokator pamięci

Potwierdzone w kodzie i testach:
- normalizator mapy UEFI sortuje i waliduje deskryptory, w tym przepełnienia, nakładanie, wyrównanie i fizyczny limit CPU;
- alokator udostępnia obszary sklasyfikowane jako używalne, a rezerwuje m.in. segmenty jądra, mapę pamięci, strukturę startową, pulę tablic stron, framebuffer i ACPI RSDP;
- pula tablic stron musi mieścić się w obszarze LoaderData;
- testy obejmują granice limitu fizycznego, brak pamięci, rezerwację RSDP i podstawowe przypadki alokatora.

Braki pokrycia:
- fragmentacja i wyczerpanie limitu zakresów;
- długie cykle alokacji/zwalniania;
- wiele małych, rozdzielonych obszarów;
- integracyjne sprawdzenie wszystkich kolizji obiektów startowych i zakresów firmware/MMIO.

Nie stwierdzono, by alokator udostępniał jako wolną pamięć obszary jawnie zarezerwowane. Nie jest to jednak dowód kompletności wszystkich przypadków brzegowych.

## 4. Stronicowanie i mapowania

Potwierdzone:
- builder kontroluje wyrównanie, kanoniczność adresów, fizyczny limit, NX i W^X;
- wykrywa sprzeczne aliasy fizyczne oraz konflikty atrybutów cache;
- waliduje wpisy pośrednie tablic, odrzucając m.in. duże strony, wskaźniki poza pulę, samoodwołania i cykle;
- mapowanie zakresu odbywa się strona po stronie; błąd późniejszej strony może pozostawić wcześniejsze wpisy w nieaktywnym zestawie;
- ścieżka jądra odrzuca cały nieaktywny zestaw po błędzie budowania;
- testy obejmują częściowe mapowanie, wyczerpanie puli, aliasy, W^X, MMIO UC i granice PML4.

**Istotne ograniczenie:** VGK przygotowuje nieaktywne tablice stron. Zwykła ścieżka nie ładuje ich do CR3 i nie zmienia aktywnego mapowania. Test odczytu/stabilności CR0/CR3/CR4/EFER w QEMU nie dowodzi aktywacji tablic VGK.

## 5. Kolizje obiektów startowych, framebuffer i APIC/MMIO

Walidacja struktury startowej sprawdza m.in. nakładanie puli tablic stron z jądrem, mapą pamięci, strukturą startową i framebufferem. Brakuje analogicznego, kompletnego walidatora wszystkich istotnych par: framebuffer–segment jądra, framebuffer–mapa, framebuffer–boot info, framebuffer–ACPI, framebuffer–APIC oraz ACPI–pula.

`vgk_paging_ranges_build()` dodaje zakresy obiektów do planu mapowania, ale nie porównuje każdego nowego obiektu ze wszystkimi wcześniej dodanymi zakresami. Późniejsze sprawdzanie aliasów może wykryć część konfliktów i przerwać budowanie, lecz nie zastępuje wczesnego walidatora kolizji obiektów.

APIC/MMIO:
- walidacja MADT i APIC_BASE MSR sprawdza zgodność adresów, limity, wyrównanie, duplikaty i nakładanie zakresów APIC;
- zakresy APIC muszą być sklasyfikowane w mapie pamięci jako MMIO albo RESERVED, a nie zwykły RAM;
- mapowania APIC są planowane jako RW, NX i UC;
- istnieją testy negatywne m.in. dla adresu poza limitem, RAM zamiast MMIO, niepełnego deskryptora i konfliktów cache.

Brakuje pełnych testów integracyjnych kolizji APIC z framebufferem, ACPI, segmentami jądra, pulą i odziedziczonymi mapowaniami firmware. Nie potwierdzono błędu aktywnego mapowania; nowe tablice nie są aktywowane.

## 6. PAT/MTRR i efektywne typy pamięci

Kod odczytuje IA32_PAT i sprawdza, czy wpis PAT index 3 ma typ UC dla mapowań MMIO. Nie sprawdza analogicznie, czy index 0 ma oczekiwany typ WB, mimo że zwykłe mapowania RAM bez PCD/PWT wybierają index 0. MTRR nie jest odczytywany ani walidowany.

To luka walidacji założeń o efektywnym typie pamięci, a nie potwierdzony błąd aktywnego mapowania. Przed aktywacją nowych tablic należy określić i przetestować współdziałanie PAT/MTRR dla RAM, framebufferu i MMIO.

## 7. GDT, IDT, TSS, IST i odziedziczony stan firmware

VGK przygotowuje własne GDT, TSS, IDT, IDTR i cztery oddzielne stosy IST (po 16 KiB): dla double fault, NMI, machine check i page fault. Segment ELF RW obejmuje własne struktury, a builder mapuje segmenty jądra z uprawnieniami wynikającymi z ELF. Testy struktur sprawdzają m.in. selektory, deskryptory, wyrównanie, rozmiary i brak nakładania stosów.

W zwykłej ścieżce nie stwierdzono wykonania `LGDT`, `LTR` ani `LIDT`; własne struktury pozostają nieaktywne. Nie znaleziono również odczytu aktywnych GDTR/IDTR/TR przez `SGDT`, `SIDT`, `STR`.

Przed aktywacją CR3 należy:
- odczytać i zweryfikować aktywne GDTR, IDTR i selektor TR;
- zweryfikować deskryptor aktywnego TSS oraz zakresy wszystkich stron;
- pamiętać, że SGDT/SIDT podają adresy liniowe, które trzeba bezpiecznie przetłumaczyć przez aktualne tablice;
- zachować dostępność struktur firmware aż do bezpiecznego przełączenia;
- uwzględnić NMI i wyjątki, których samo CLI nie wyłącza.

Brak tych funkcji jest luką implementacyjną przed przyszłą aktywacją, nie błędem już wykonywanego przejścia.

## 8. Dostęp do pamięci firmware i czas życia danych startowych

Alokator stron fizycznych nie zapewnia sam z siebie liniowego mapowania dowolnego adresu fizycznego. Nie wolno zakładać, że dowolny adres fizyczny można bezpiecznie dereferencjonować po ExitBootServices ani że firmware mapuje całą pamięć tożsamościowo.

Po ExitBootServices VGK nie może korzystać z usług startowych UEFI. Przed przyszłą aktywacją CR3 trzeba jawnie wykazać dostępność wszystkich potrzebnych danych i struktur przez aktualne mapowania. Gdy dostępność nie jest potwierdzona, przygotowanie przejścia ma zakończyć się kontrolowanym błędem.

Lądownik zmienia stos na własny stos jądra. Pełne mapowanie obrazu lądownika nie jest potrzebne, jeśli jego kod nie jest już używany, ale dane startowe i mapa pamięci muszą pozostać dostępne zgodnie z kontraktem. Brakuje pełnego, jawnego kontraktu czasu życia wszystkich danych lądownika po przekazaniu sterowania.

## 9. PCI — wynik kontynuowanego audytu

### 9.1 Co istnieje

- `VGK_PCI_DEVICE` przechowuje segment, magistralę, urządzenie, funkcję, identyfikatory producenta i urządzenia, rewizję, klasę, podklasę, interfejs programowy i typ nagłówka.
- `vgk_pci_device_is_valid()` odrzuca rekord pusty, numer urządzenia większy niż 31, funkcję większą niż 7 i identyfikator producenta `0xFFFF`.
- Klasyfikator rozpoznaje m.in. pamięć masową, sieć, obraz, multimedia, mostki, magistrale szeregowe i USB.
- Lądownik UEFI lokalizuje uchwyty protokołu PCI I/O i odczytuje przestrzeń konfiguracji przez metodę `Pci.Read`; pobiera też segment/BDF przez `GetLocation`.
- Odczytywane jest 16 DWORD-ów (pierwsze 64 bajty) przestrzeni konfiguracji. Kod wyodrębnia identyfikatory i podstawowe pola nagłówka.
- Inwentarz ma limit 128 rekordów. Przy przekroczeniu pojemności zwracany jest stan obcięcia; uchwyty firmware są zwalniane przez FreePool.
- Do jądra trafiają wyłącznie znormalizowane rekordy. Uchwytów i wskaźników protokołu UEFI nie przekazuje się do jądra.
- `VGK_BOOT_INFO` sprawdza liczbę i rozmiar rekordów, BDF, nieobecny identyfikator, powtórzone adresy funkcji, flagę obcięcia i wyzerowanie niewykorzystanych rekordów.
- Jądro raportuje obecność lub brak inwentarza PCI; w sprawdzonej ścieżce nie konfiguruje urządzeń ani nie uruchamia sterowników.

### 9.2 Granica po ExitBootServices i czego obecny etap nie robi

- Enumeracja jest wykonywana w lądowniku przed ExitBootServices. Do protokołu startowego trafiają wyłącznie rekordy znormalizowane; uchwyty i wskaźniki protokołu firmware nie są przekazywane.
- W sprawdzonych modułach ACPI (`src/acpi.c`, `include/vgk_acpi.h`) nie znaleziono obsługi tabeli MCFG ani mapowania ECAM. W jądrze (`src/kernel_native.c`) inwentarz jest jedynie raportowany diagnostycznie; nie znaleziono własnego mechanizmu dostępu do przestrzeni konfiguracji PCI po ExitBootServices.
- W konsekwencji obecny etap nie zapewnia jądru bieżącego odczytu ani konfiguracji PCI po wyjściu z usług startowych UEFI. To ograniczenie zakresu, zgodne z planem etapowania, a nie potwierdzony błąd.

Obecny etap celowo:
- nie zapisuje do rejestrów konfiguracyjnych PCI;
- nie zmienia BAR, MSI/MSI-X ani ustawień zasilania;
- nie mapuje BAR jako MMIO;
- nie uruchamia DMA;
- nie odczytuje łańcucha rozszerzonych możliwości PCI Express;
- nie dopasowuje i nie uruchamia sterowników.

To jest zgodne z planem wykrywania PCI: pierwszy etap ma być inwentaryzacją tylko do odczytu. Samo odczytanie 16 DWORD-ów obejmuje bajty, w których znajdują się podstawowe rejestry BAR, ale aktualny kod nie dekoduje ich ani nie używa do mapowania.

### 9.3 Testy i luka wymagająca poprawy

Workflow `.github/workflows/uefi-stage0.yml` jawnie uruchamia zarówno `make pci-test`, jak i `make uefi-pci-test`. Zatem oba zestawy testów są częścią automatycznej ścieżki UEFI Stage 0, a nie tylko istniejącymi, niepodłączonymi celami Makefile. Test UEFI obejmuje odczyt tożsamości, dekodowanie BDF, enumerację dwóch urządzeń, limit pojemności, zwolnienie bufora uchwytów i błąd FreePool.

Nie znaleziono w tym teście przypadków błędu `HandleProtocol` ani błędu `Pci.Read` dla pojedynczej funkcji, które potwierdzałyby bezpieczne raportowanie niepełnego skanowania.

W `vgk_uefi_pci_enumerate()` błędy `HandleProtocol` albo odczytu tożsamości pojedynczego urządzenia są pomijane przez `continue`. Jeśli pozostałe urządzenia zostaną odczytane poprawnie, funkcja może zwrócić sukces bez oznaczenia, że inwentarz jest niepełny. Odróżnia to od jawnego obcięcia listy z powodu limitu 128 rekordów.

Zalecenie: w osobnym zadaniu określić jawny status niepełnego skanowania i liczbę pominiętych funkcji. Nie wolno przedstawiać niepełnego inwentarza jako kompletnego. Dodać testy błędu HandleProtocol, błędu Pci.Read, błędnej lokalizacji i mieszanych wyników.

### 9.4 Szczegółowa ocena dostępu do BAR

Odczytane 16 DWORD-ów konfiguracji obejmuje pierwsze 64 bajty standardowej przestrzeni konfiguracji, w tym rejestry BAR, ale `vgk_uefi_pci_read_identity()` wykorzystuje wyłącznie DWORD-y z identyfikatorami, klasą i typem nagłówka. Wartości BAR nie są zapisywane do inwentarza ani walidowane.

Nagłówek `VGK_EFI_PCI_IO_PROTOCOL` deklaruje tylko metodę `Pci.Read`, metodę `Pci.Write` oraz `GetLocation`. Zachowuje sześć nieinterpretowanych slotów pomiędzy `Pci` a `GetLocation`, z asercjami ABI dla offsetów 32 i 96. Nie deklaruje ani nie wywołuje `GetBarAttributes`. Nie ma też w strukturze startowej VGK pól na znormalizowane zasoby BAR.

W konsekwencji obecny kod nie ustala baz, rozmiarów ani atrybutów przydzielonych BAR. Nie można na jego podstawie stwierdzić, że jakikolwiek zakres BAR jest bezpieczny do mapowania. Nie należy ustalać rozmiaru BAR przez zapis all-ones do rejestru — byłaby to modyfikacja konfiguracji urządzenia i wykracza poza etap tylko do odczytu.

**Zalecana bezpieczna droga:** rozszerzyć odczyt ABI protokołu UEFI o prawidłowo zweryfikowaną metodę `GetBarAttributes` i użyć jej do odczytu przydzielonych zasobów, bez wywoływania `Pci.Write` ani metod DMA. Zweryfikować deskryptory zasobów, zwolnienie buforów zwróconych przez firmware, indeksy BAR dozwolone dla danego typu nagłówka oraz wszystkie przepełnienia i granice fizyczne. Jeśli firmware nie udostępnia wiarygodnych atrybutów/zakresu, oznaczyć BAR jako nierozpoznany i nie mapować go. Samo odczytanie surowego rejestru BAR nie daje długości zasobu.

### 9.5 Uściślenie statusu niepełnego skanowania

Kod enumeracji pomija funkcję, gdy `HandleProtocol` zawiedzie, wskaźnik protokołu jest pusty albo `vgk_uefi_pci_read_identity()` zwróci błąd. W takich przypadkach nie ustawia osobnej flagi ani licznika pominiętych funkcji. Jeżeli pozostałe funkcje zostaną odczytane, funkcja może zwrócić sukces z niepełnym inwentarzem. Obecny test `tests/test_uefi_pci.c` sprawdza poprawne odczyty dwóch urządzeń, ograniczenie pojemności i błąd `FreePool`, ale nie symuluje błędu `HandleProtocol` ani `Pci.Read`. Zatem ryzyko niepełnego skanu jest potwierdzone inspekcją kodu, natomiast zachowanie tych konkretnych ścieżek nie ma testu negatywnego.

### 9.6 Następny etap PCI

Przed jakąkolwiek obsługą urządzeń zaprojektować osobny, tylko do odczytu etap dekodowania przydzielonych BAR:
1. rozpoznawanie nagłówków typu 0 i 1 oraz prawidłowych BAR 32-bit/64-bit;
2. kontrola wyrównania, zakresu, przepełnienia i limitu fizycznego;
3. klasyfikacja I/O, MMIO i prefetchable bez zapisywania do konfiguracji;
4. kontrola kolizji z mapą UEFI, RAM, firmware, framebufferem, APIC, ACPI, pulą stron i segmentami jądra;
5. jawny status zakresów nieznanych lub niejednoznacznych.

Ustalanie rozmiaru BAR przez zapis wzorca do rejestru jest operacją modyfikującą konfigurację i nie należy do etapu tylko do odczytu. Wymaga odrębnej decyzji projektowej, kontroli bezpieczeństwa i testów; nie wykonywać tego w ramach obecnego skanera.

## 10. Wnioski i kolejność prac

1. Zachować obecny skaner PCI jako ograniczoną inwentaryzację tylko do odczytu.
2. Poprawić raportowanie niepełnego skanowania PCI i dodać testy błędów pojedynczych funkcji.
3. Dodać wspólny walidator zakresów obiektów startowych, z jawną polityką dozwolonego współdzielenia.
4. Uzupełnić kontrole framebuffer–mapa UEFI oraz testy kolizji framebuffer/APIC/ACPI/kernel/pula.
5. Uzupełnić walidację PAT/MTRR i efektywnych typów pamięci przed aktywacją nowych mapowań.
6. Dodać odczyt i bezpieczną walidację odziedziczonych GDTR/IDTR/TR oraz zakresów TSS.
7. Dopiero po spełnieniu kontraktu przejścia rozważać aktywację własnego CR3.
8. Dopiero po osobnym audycie BAR/MMIO projektować sterowniki i dostęp urządzeń.

## 11. Status końcowy

- Audyt źródeł na wskazanym SHA: wykonano w zakresie opisanym powyżej.
- Testy jednostkowe: istnieją wskazane testy; niniejszy przegląd źródeł nie oznacza, że wszystkie zostały ponownie uruchomione lokalnie.
- CI/QEMU PR #98: raportowane jako sukces.
- Test na fizycznym sprzęcie: nie wykonano / brak potwierdzenia.
- Aktywacja własnych tablic stron CR3: nie wykonano.
- BAR/MMIO/DMA i sterowniki PCI: niezaimplementowane w tym etapie.
- Potwierdzony exploit wynikający z opisanych luk: nie wykazano.
- Wymagane dalsze prace: jak w sekcji 10.
- PR #98 i ten dokument wymagają osobnego przeglądu zgodności z nadrzędnymi „Głównymi założeniami systemowymi VGK” oraz decyzji właściciela przed scaleniem.

**Zasada ciągłości pracy:** kolejne wyniki audytu należy dopisywać do dokumentacji w repozytorium wraz z datą, dokładnym SHA audytowanego kodu, plikami źródłowymi, dowodami testów i otwartymi kwestiami. Nie opierać trwałości ustaleń wyłącznie na historii rozmowy.
