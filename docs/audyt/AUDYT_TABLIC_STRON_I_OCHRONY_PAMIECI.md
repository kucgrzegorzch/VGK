# Audyt tablic stron i ochrony pamięci — uzupełnienie PR #106

**Data:** 1 stycznia 2027 r.  
**Status:** audyt statyczny; dokumentacja wyłącznie; bez zmian kodu i testów.  
**Badana gałąź:** `fix/pci-incomplete-boot-protocol`, baza PR #106.  
**Zakres:** przygotowanie nieaktywnych tablic stron, kontrola stanu CR0/CR3/CR4/EFER, uprawnienia stron, warunki przyszłego przełączenia CR3.

## 1. Zakres i metoda

Odczytano statycznie następujące pliki:

- `src/paging.c`, `include/vgk_paging.h`;
- `src/kernel_native.c`;
- `src/paging_state.c`, `include/vgk_paging_state.h`;
- `src/paging_preflight.c`, `include/vgk_paging_preflight.h`;
- `src/paging_ranges.c`, `include/vgk_paging_ranges.h`;
- `src/paging_requirements.c`;
- `include/vgk_boot_info.h`, `include/vgk_memory.h`;
- `boot/entry_native.S`;
- `tests/test_paging.c`, `tests/test_paging_state.c`, `tests/test_paging_preflight.c`.

Nie uruchamiano testów, CI ani QEMU. Nie wykonywano prób na fizycznym sprzęcie. Ustalenia odnoszą się do wskazanych plików i badanej gałęzi, a nie do każdej gałęzi repozytorium.

## 2. Co jest już przygotowywane

### 2.1. Budowanie tablic

`vgk_paging_init()` tworzy korzeń czteropoziomowych tablic w przekazanej, wyrównanej i zarezerwowanej puli. Sprawdza szerokość adresu fizycznego, zakres całej puli, wyrównanie i możliwość adresowania jej w przyjętym modelu tożsamościowym.

`vgk_paging_map()` oraz `vgk_paging_map_range()` sprawdzają wyrównanie, kanoniczność adresów wirtualnych, granice adresów fizycznych, przepełnienia, obsługę NX, pojemność puli i konflikty istniejących mapowań. Duże strony i nieprawidłowe wpisy pośrednie są odrzucane.

### 2.2. Uprawnienia i aliasy

Wpisy liściowe są tworzone jako mapowania nadzorcy. Strony niewykonywalne otrzymują NX, strony zapisywalne otrzymują R/W, a kombinacja zapisu i wykonania W+X jest odrzucana. Kontrola aliasów sprawdza, czy ta sama strona fizyczna nie uzyska sprzecznych uprawnień przez różne adresy wirtualne; sprawdzane są również atrybuty pamięci podręcznej.

### 2.3. Zakresy mapowane przez jądro

`vgk_paging_ranges_build()` i `build_inactive_page_tables()` przygotowują mapowania tożsamościowe dla:

- segmentów jądra ELF;
- struktury `VGK_BOOT_INFO`;
- znormalizowanej mapy pamięci;
- zarezerwowanej puli tablic stron;
- zweryfikowanego RSDP;
- framebufferu, gdy potwierdzono bezpieczny typ pamięci UC;
- zweryfikowanych okien MMIO APIC.

Protokół startowy i mapa pamięci są mapowane jako tylko do odczytu i NX. Pula tablic stron pozostaje RW+NX, aby budowniczy mógł z niej korzystać. Segmenty ELF otrzymują uprawnienia wynikające z ich flag. Stos startowy jest sprawdzany pod kątem przynależności do segmentu zapisywalnego i niewykonywalnego.

### 2.4. Kontrola pojemności

Przed alokacją tablic wykonywany jest wspólny preflight. Niezależny kalkulator wymagań zlicza potrzebne poziomy tablic, a test jednostkowy porównuje wynik kalkulatora z rzeczywistym zużyciem budowniczego dla zestawu mapowań testowych. W przypadku późniejszego błędu mapowania dokumentacja modułu nakazuje odrzucić cały nieaktywny zestaw, ponieważ wcześniejsze strony zakresu mogły już zostać zmapowane.

## 3. Kluczowa kwestia: CR0.WP i rzeczywista ochrona stron tylko do odczytu

### 3.1. Ustalenie

`vgk_paging_state_capture()` odczytuje CR0, CR3, CR4 i EFER bez ich zmieniania. Dekoder zapisuje stan `CR0.WP` w polu `write_protect_enabled`. Jądro raportuje ten stan diagnostycznie.

Jednak `vgk_paging_state_allows_four_level_builder()` dopuszcza budowniczego, gdy stronicowanie jest aktywne, tryb jest czteropoziomowy, procesor obsługuje NX i EFER.NXE jest włączone. Funkcja nie wymaga `CR0.WP = 1`. Test `tests/test_paging_state.c` sprawdza odczyt stanu WP=1, ale nie sprawdza, że stan WP=0 blokuje użycie przygotowanych mapowań jako skutecznej ochrony.

### 3.2. Znaczenie architektoniczne

Intel Software Developer’s Manual, Volume 3, sekcja 6.11.3 („Page Type”), wyjaśnia, że przy `CR0.WP = 0` zapisy wykonywane w trybie nadzorcy ignorują ochronę stron tylko do odczytu. Ustawienie `CR0.WP = 1` powoduje respektowanie ochrony R/W również przez kod nadzorcy.

Źródło: [Intel® 64 and IA-32 Architectures Software Developer’s Manual, Volume 3](https://cdrdv2-public.intel.com/922486/325384-092-sdm-vol-3abcd.pdf), sekcja 6.11.3.

Wniosek: same wpisy R/W=0 nie zapewniają ochrony przed zapisem przez kod jądra, jeśli CR0.WP pozostaje wyłączone. Jest to szczególnie istotne dla mapowania `VGK_BOOT_INFO` i mapy pamięci jako tylko do odczytu.

### 3.3. Zalecenie — bez zmiany kodu

Przed uznaniem nowych tablic za aktywną granicę ochrony należy zaprojektować i zatwierdzić osobny warunek aktywacji, który potwierdza `CR0.WP = 1`. Nie należy utożsamiać warunku „można zbudować tablice” z warunkiem „można bezpiecznie aktywować ochronę”.

Wymagane testy przyszłego mechanizmu powinny obejmować co najmniej:
- stan WP=0: aktywacja ochronna musi zostać zablokowana albo kontrolowanie ustawić WP przed uznaniem ochrony za aktywną;
- stan WP=1: można przejść do dalszej walidacji;
- po aktywacji: próba zapisu przez nadzorcę do strony R/O musi wywołać oczekiwany błąd strony;
- strony RW muszą pozostać zapisywalne, a strony NX nie mogą być wykonywane.

Nie proponuje się teraz samodzielnego dopisywania instrukcji zmieniających CR0. Zmiana rejestrów kontrolnych wymaga osobnego projektu kolejności, testów i procedury awaryjnej.

## 4. Przełączenie CR3 — stan obecny i brakujący etap

W badanym `src/kernel_native.c` budowniczy tworzy nieaktywne tablice i raportuje ich gotowość. Kod jawnie stwierdza, że nie ładuje CR3 ani nie zmienia rejestrów ochrony procesora. `src/paging_state.c` zawiera odczyt CR3, ale nie zapisuje go. `boot/entry_native.S` ustawia stos i przekazuje sterowanie do jądra; w badanym pliku nie ma przełączenia CR3.

W badanym zakresie nie potwierdzono więc aktywacji nowego korzenia ani egzekwowania przygotowanych mapowań przez procesor. To zgodne z obecnym etapem diagnostycznym i nie jest samo w sobie błędem.

Przed przyszłym przełączeniem CR3 trzeba odrębnie sprawdzić i udokumentować:
1. czy nowa mapa obejmuje cały kod wykonywany bezpośrednio po przełączeniu oraz aktualny stos;
2. czy dostępne i poprawnie mapowane są potrzebne dane globalne, GDT, IDT, TSS, stosy IST i procedury obsługi wyjątków/przerwań;
3. czy pula tablic i wszystkie struktury używane w trakcie przełączenia pozostają dostępne;
4. czy wszystkie aktywne adresy i zakresy mają zgodną interpretację fizyczną, wirtualną i kanoniczną;
5. czy stan CR0.WP, EFER.NXE, CR4.PAE i tryb czteropoziomowy spełniają warunki docelowej mapy;
6. jak obsłużone zostaną PCID, wpisy globalne i unieważnianie TLB, zgodnie z rzeczywistym stanem CR4 oraz CR3;
7. jak zachowana zostanie bezpieczna obsługa błędu strony podczas i po przełączeniu;
8. jak system wróci do bezpiecznego stanu albo zatrzyma się, jeśli walidacja przed przełączeniem nie powiedzie się.

Nie należy wykonywać przełączenia CR3, dopóki powyższe warunki nie zostaną zweryfikowane i objęte osobnymi testami.

## 5. Pozostałe granice ochrony

- Budowniczy odrzuca W+X i kontroluje aliasy fizyczne, lecz skuteczność ochrony stron R/O w trybie nadzorcy zależy również od CR0.WP.
- NX jest warunkiem dopuszczenia budowniczego: wymagane są obsługa NX przez CPU i włączone EFER.NXE.
- Stan SMEP i SMAP jest odczytywany diagnostycznie, ale badany mechanizm nie włącza tych funkcji. Ich przyszłe użycie wymaga odrębnego sprawdzenia mapowań, dostępu do danych i obsługi kodu jądra.
- Obecne mapowania są tożsamościowe i dotyczą jawnie wymienionych obiektów. Nie są jeszcze pełnym projektem przestrzeni adresowej systemu ani izolacji procesów.
- Obecny alokator pamięci jest przeznaczony dla wczesnego etapu jednordzeniowego; nie wolno zakładać, że zapewnia synchronizację dla SMP.
- Testy jednostkowe sprawdzają strukturę wpisów, uprawnienia, NX, W^X, aliasy, granice i błędy pojemności. Nie dowodzą, że procesor egzekwuje nowe mapowania, ponieważ nowe tablice nie są aktywowane.
- Nie wykonano testów na fizycznym sprzęcie w tej turze.

## 6. Wnioski audytu

1. Budowanie nieaktywnych tablic stron ma rozbudowane kontrole zakresów, pojemności, kanoniczności, NX, W^X i konfliktów aliasów.
2. Jądro przygotowuje odrębne uprawnienia dla segmentów ELF oraz wybranych obiektów startowych i urządzeń.
3. Nieaktywne tablice nie są obecnie przełączane do CR3; ochrona wynikająca z nowych mapowań nie jest jeszcze aktywna.
4. Zidentyfikowano istotny warunek do projektu aktywacji: `CR0.WP` musi być włączone, aby kod nadzorcy respektował strony tylko do odczytu.
5. Obecna funkcja dopuszczająca budowanie nie sprawdza WP. Nie należy jednak bez osobnej decyzji zmieniać jej znaczenia; właściwe jest zaprojektowanie i przetestowanie osobnej bramki aktywacji.
6. Przed przełączeniem CR3 konieczny jest audyt kompletności mapowania kodu, stosów, struktur przerwań i procedury TLB/PCID/global pages.
7. Nie wprowadzono poprawek i nie uruchamiano testów ani CI.

## 7. Kontrola zgodności dokumentacyjnej

**Dokument odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md`, branch `docs/governance-document-registry`, PR #103 Draft; oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md` z tej samej gałęzi.

Sprawdzono cały dostępny dokument głównych założeń i rejestr. Niniejsze uzupełnienie:
- nie zmienia, nie usuwa, nie przemianowuje i nie obchodzi żadnego wymagania nadrzędnego;
- rozdziela stan istniejący, ustalenia audytu, propozycje i testy przyszłe;
- nie przedstawia nieaktywnej ochrony jako wdrożonej;
- zachowuje wymóg pracy przez PR i brak zgody na scalanie bez decyzji właściciela.

**Punkty merytorycznie powiązane:** odtworzone roboczo punkty 14, 26–30, 33, 46, 50, 51 i 58 dotyczące mapowania i ochrony pamięci, rozdzielenia uprawnień, alokacji, urządzeń, izolacji, odmowy niedozwolonych działań, integralności i weryfikacji przed wydaniem. Są to numery aneksu rekonstrukcyjnego 1–59, który sam dokument nadrzędny oznacza jako wymagający potwierdzenia właściciela. Nie przypisuje się im statusu dosłownie potwierdzonych oryginalnych punktów.

**Punkty niezmieniane:** pozostała treść dokumentu nadrzędnego, w tym potwierdzone tytuły punktów 60 i 61 oraz zachowany zakres punktu 65, nie jest zmieniana przez ten audyt. Nie wyciąga się wniosku o pełnej zgodności implementacji systemu na podstawie samego uzupełnienia dokumentacji.

**Wynik:** brak konfliktu dokumentacyjnego wykrytego w zakresie tej zmiany; pełna zgodność całego VGK z wszystkimi założeniami nie jest tym samym potwierdzona.

## 8. Następny etap

Kontynuować audyt statyczny przejścia od przygotowania tablic do bezpiecznej aktywacji: kompletność mapowania struktur CPU, obsługa CR0.WP, CR3/PCID/TLB, GDT/IDT/TSS/IST i testy negatywne. Każda zmiana kodu wymaga osobnej zgody właściciela. PR #106 pozostaje Draft i nie wolno go scalać bez wyraźnej zgody.


## 9. GDT, IDT, TSS i stosy IST — przygotowanie a aktywacja

### 9.1. Co zostało przygotowane

W `src/kernel_native.c` znajdują się statyczne obiekty GDT, TSS, IDT i IDTR. Jądro:
- pobiera adresy czterech oddzielnych stosów IST z `vgk_ist_stacks_get_tops()`;
- inicjalizuje TSS przez `vgk_tss64_init()`, przekazując obecnie `RSP0 = 0`;
- buduje GDT przez `vgk_gdt_build()`;
- przygotowuje pełną tablicę 256 wektorów z `vgk_idt_build_table_with_ist()`;
- przypisuje IST1 do #DF, IST2 do NMI, IST3 do #MC i IST4 do #PF;
- przygotowuje IDTR z limitem 4095 przez `vgk_idtr_build()`.

Stosy IST są czterema oddzielnymi obszarami statycznego BSS o rozmiarze 16 KiB każdy i wyrównaniu do strony. Funkcje sprawdzają kanoniczność, wyrównanie i brak nakładania zakresów. Komentarz modułu jawnie wskazuje, że strony ochronne wokół stosów nie są jeszcze wdrożone.

### 9.2. Co pozostaje nieaktywne w zwykłym przebiegu jądra

Zwykła ścieżka diagnostyczna przygotowuje te struktury w pamięci, ale nie wykonuje `LGDT`, `LTR` ani `LIDT`. Nie należy więc traktować przygotowanej IDT/TSS/GDT jako aktywnej obsługi wyjątków w normalnym przebiegu.

Dedykowane ścieżki kompilowane do obrazów testowych QEMU wykonują `LGDT`, `LTR` i `LIDT`, a następnie wywołują kontrolowane wyjątki. W badanym kodzie te testy nie przełączają CR3 na nowy korzeń tablic stron. Potwierdzają zatem wybrane zachowania GDT/TSS/IDT przy mapowaniach odziedziczonych po firmware, a nie działanie tych struktur po aktywacji nowej mapy VGK.

### 9.3. Konsekwencje dla przyszłego CR3

Przed przełączeniem CR3 należy potwierdzić, że nowe mapowania obejmują:
- obiekty GDT, TSS, IDT i IDTR;
- każdy kod stubów i procedur obsługi wyjątków/przerwań;
- wszystkie cztery stosy IST oraz ich końcowe strony;
- aktualny stos jądra i kod wykonywany podczas przełączenia;
- dane i obiekty potrzebne do raportowania lub kontrolowanego zatrzymania po błędzie.

W badanym zakresie nie potwierdzono jeszcze mapy linkera ani mapy segmentów ELF, która jednoznacznie wykazuje, że niestandardowa sekcja `.bss.ist` i wszystkie stuby wektorów są zawarte w odpowiednich segmentach ładowalnych. Należy to sprawdzić w kolejnym etapie, zanim uzna się kompletność mapowania struktur wyjątków.

### 9.4. RSP0 i przyszły tryb użytkownika

Obecna inicjalizacja TSS przekazuje `RSP0 = 0`. Jest to zgodne z aktualnym ograniczonym etapem, w którym nie wykazano jeszcze przejść z CPL3 do CPL0. Nie jest to gotowa konfiguracja stosu dla przyszłych przejść uprzywilejowania. Przed uruchomieniem kodu użytkownika trzeba przydzielić i zweryfikować osobny stos jądra dla każdego właściwego kontekstu, ustawić RSP0 i przetestować przejścia oraz obsługę wyjątków.

### 9.5. Wniosek

VGK ma przygotowane struktury GDT/TSS/IDT/IDTR i oddzielne stosy IST, a dedykowane obrazy QEMU potrafią aktywować je do testów wyjątków. Zwykły przebieg jądra ich jeszcze nie ładuje, a testy aktywacji nie dowodzą zgodności z nowym CR3. Kompletność mapowania sekcji `.bss.ist`, stubów, GDT/IDT/TSS oraz konfiguracja RSP0 pozostają wymaganiami do sprawdzenia przed przyszłym przełączeniem tablic stron.


## 10. Uzupełnienie: linker i pokrycie stosów IST przez segmenty ELF

### 10.1. Potwierdzenie konfiguracji linkera

Dalsza kontrola plików `linker-native.ld`, `boot/uefi/elf_loader.c` oraz `tests/check_native_kernel.py` pozwala doprecyzować zastrzeżenie z punktu 9.3.

W `linker-native.ld` sekcja:
```ld
.bss (NOLOAD) : ALIGN(0x1000)
{
    *(COMMON)
    *(.bss*)
} :data
```
obejmuje podsekcje zaczynające się od `.bss`, w tym `.bss.ist`, i przypisuje je do programu `PT_LOAD` o uprawnieniach RW (PHDR `data PT_LOAD FLAGS(6)`). Sekcje `.text`, `.rodata` i `.data/.bss` są rozdzielone na osobne PHDR o flagach odpowiednio RX, R i RW.

### 10.2. Potwierdzenie w kontroli ELF

`tests/check_native_kernel.py` zawiera jawne kontrole czterech symboli stosów IST:
- `vgk_ist_double_fault_stack`;
- `vgk_ist_nmi_stack`;
- `vgk_ist_machine_check_stack`;
- `vgk_ist_page_fault_stack`.

Kontrola wymaga dla każdego symbolu typu BSS rozmiaru 16 KiB, wyrównania 4096 bajtów oraz całkowitego zawarcia w końcowej, zerowanej części segmentu `PT_LOAD` z prawami RW i bez X. Ten sam skrypt sprawdza obecność obiektów `vgk_kernel_idt` (4096 bajtów) i `vgk_kernel_idtr` (10 bajtów) w BSS oraz ich wyrównanie. `vgk_kernel_tss` i `vgk_kernel_gdt` również są statycznymi obiektami BSS w `src/kernel_native.c`, zatem zgodnie z regułą linkera należą do segmentu danych RW, NX; skrypt nie ma jednak osobnej asercji symbolicznej dla tych dwóch obiektów.

### 10.3. Zachowanie ładowarki ELF

`boot/uefi/elf_loader.c` alokuje dla każdego segmentu `PT_LOAD` zakres wynikający z `p_memsz`, zeruje cały obszar pamięci segmentu, a następnie kopiuje `p_filesz` bajtów z obrazu. Dzięki temu końcowa część segmentu zawierająca BSS, w tym stosy IST, otrzymuje zerową zawartość przy ładowaniu.

### 10.4. Skorygowany wniosek

Statyczna analiza źródeł potwierdza, że linker włącza `.bss.ist` do RW `PT_LOAD`, a istniejący skrypt kontrolny zawiera jawne asercje dla położenia, rozmiaru i wyrównania czterech stosów IST oraz obiektów IDT/IDTR. W związku z tym wcześniejsze zastrzeżenie o niepotwierdzonym objęciu stosów IST segmentami ładowalnymi zostaje zawężone: **układ jest potwierdzony na poziomie konfiguracji linkera i kodu testu, ale nie wykonano w tej sesji kompilacji ani testu ELF, więc nie przedstawiamy wyniku wykonania jako zaliczonego.**

Nadal trzeba osobno potwierdzić, że wszystkie te zakresy zostaną poprawnie odwzorowane przez nową tablicę stron. W aktualnej ścieżce budowniczy mapuje każdy segment jądra na podstawie `VGK_BOOT_INFO.kernel_segments[]` i jego flag ELF; jest to spójne z objęciem BSS segmentem RW+NX, ale nie jest dowodem aktywnej ochrony, ponieważ nowe CR3 pozostaje niezaładowane.


## 11. Stan rejestrów kontrolnych — zakres istniejącej diagnostyki i luka testowa WP

### 11.1. Co odczytuje diagnostyka

`src/paging_state.c` odczytuje CR0, CR3, CR4 i EFER, a następnie dekoduje między innymi:
- CR0.WP;
- CR4.PAE, PGE, LA57, PCIDE, SMEP i SMAP;
- EFER.LME, LMA i NXE;
- fizyczną szerokość adresową CPU;
- bieżący PCID i fizyczny adres korzenia CR3.

Dekoder odrzuca niespójny stan długiego trybu, nieobsługiwane aktywne funkcje, nieprawidłowe bity CR3 i adres korzenia wykraczający poza zgłoszoną szerokość fizyczną. Odczyt nie zmienia rejestrów.

### 11.2. Warunek budowania a warunek aktywacji

`vgk_paging_state_allows_four_level_builder()` sprawdza aktywne stronicowanie, tryb czteropoziomowy oraz obsługę i włączenie NX. Nie wymaga CR0.WP=1. Jest to warunek dopuszczenia przygotowania nieaktywnych struktur, a nie zatwierdzenie skutecznej ochrony stron R/O.

Test `tests/test_paging_state.c` sprawdza poprawne odczytanie flagi WP=1. W pokazanym zestawie nie ma jednak testu, który jednoznacznie wymaga odrębnej bramki aktywacji, aby odrzucała WP=0. Drugi przypadek z WP=0 jednocześnie ma NXE=0, więc odmowa budowania wynika z braku NXE i nie izoluje zachowania WP.

### 11.3. Wniosek i zalecenie

Nie należy zmieniać warunku budowania tylko po to, aby zastąpił przyszłą bramkę aktywacji. Przed aktywacją CR3 należy dodać osobny, testowalny warunek wymagający WP=1 (lub jawnie zatwierdzoną sekwencję bezpiecznego ustawienia WP przed uznaniem ochrony za aktywną). Testy powinny rozdzielić przypadki WP=0 i WP=1 przy identycznym, poprawnym stanie NXE oraz pozostałych rejestrów.

### 11.4. PCID, PGE i LA57

Istniejący dekoder rozpoznaje PCID, bieżący PCID, global pages i LA57 oraz sprawdza część warunków zgodności CR3. Nie jest jednak implementacją polityki przełączenia CR3 ani unieważniania TLB. Nie wykonuje INVPCID, nie zmienia PGE/PCIDE/LA57 i nie testuje skutków przejścia między dwoma korzeniami. Obowiązuje zatem pełny kontrakt aktywacji z `docs/architecture/paging-activation-contract.md`; samo poprawne zdekodowanie stanu nie oznacza, że przełączenie jest bezpieczne.


## 12. Ciągłość mapowania po przyszłym przełączeniu CR3

### 12.1. Segmenty jądra jako wspólna podstawa mapowania

W `src/kernel_native.c` funkcja `build_inactive_page_tables()` przechodzi po wszystkich wpisach `VGK_BOOT_INFO.kernel_segments[]`. Dla każdego segmentu mapuje zakres `physical_base` o długości `memory_size` tożsamościowo, a prawa R/W/X wyprowadza z flag segmentu ELF. `vgk_paging_map_range()` zaokrągla zakres do stron, więc obejmuje także końcową stronę zawierającą końcówkę `p_memsz`.

To ważne, ponieważ linker umieszcza kod, dane, BSS, stos startowy, GDT, TSS, IDT, IDTR i stosy IST w segmentach ładowalnych jądra. Jeśli metadane segmentów przekazane w `VGK_BOOT_INFO` wiernie opisują wszystkie segmenty `PT_LOAD`, mapowanie segmentów obejmuje te obiekty, a nie tylko bajty obecne w pliku ELF.

### 12.2. Stos startowy

`boot/entry_native.S` ustawia RSP na `vgk_boot_stack_top`; sam stos `vgk_boot_stack` ma 16 KiB i znajduje się w sekcji BSS. `build_inactive_page_tables()` sprawdza, czy cały zakres od `vgk_boot_stack` do `vgk_boot_stack_top` mieści się w jednym segmencie oznaczonym jako zapisywalny i niewykonywalny. Dopiero po tym mapuje wszystkie segmenty jądra.

Wniosek statyczny: nowa mapa obejmuje stos używany przez zwykły przebieg jądra, o ile przekazane segmenty ELF są kompletne i prawidłowe. To nie dowodzi jednak, że mapa odziedziczona po firmware oraz nowa mapa są zgodne w chwili przełączenia; nie wykonano takiego przełączenia.

### 12.3. Kod, dane globalne i obsługa wyjątków

Ponieważ mapowane są całe segmenty ELF według `memory_size`, mapowanie obejmuje także obiekty statyczne w BSS (w tym GDT/TSS/IDT/IDTR i IST) oraz kod należący do segmentu wykonywalnego (w tym stuby wyjątków, jeżeli linker umieścił je w tym segmencie). Dane globalne i stos startowy pozostają w segmentach RW+NX, a kod w RX, zgodnie z flagami ELF i kontrolą W^X.

Ograniczenie: audyt nie potwierdził przez wykonanie narzędzi ELF, że konkretne adresy wszystkich stubów, procedur obsługi i obiektów globalnych mieszczą się w oczekiwanych segmentach wynikowego pliku. Statyczna reguła linkera i źródło budowniczego wskazują taki zamiar, lecz pełny dowód wymaga uruchomienia kontroli ELF na zbudowanym obrazie oraz testów.

### 12.4. Ważna granica: ciągłość starej i nowej mapy

Nowy budowniczy tworzy mapowania tożsamościowe dla segmentów jądra, a więc zachowuje te same wartości adresów wirtualnych i fizycznych dla tych zakresów. Kontrakt CR3 wymaga jednak, by instrukcja wykonywana bezpośrednio po zapisie CR3, stos i wszystkie niezbędne dane były dostępne również pod starym korzeniem w momencie przejścia.

W tej turze nie ustalono pełnej zawartości aktywnej mapy firmware dla wszystkich tych adresów ani nie porównano jej z nową mapą. Nie można zatem stwierdzić, że warunek ciągłości obu map jest już dowiedziony. Sam fakt, że kod obecnie działa pod mapą firmware, nie dowodzi, że nowa mapa obejmuje wszystkie zależności wywołania w chwili przełączenia.

## 13. Ocena gotowości do przełączenia CR3

### 13.1. Elementy potwierdzone statycznie

- Nowa mapa obejmuje wszystkie segmenty wymienione w `VGK_BOOT_INFO.kernel_segments[]`, z długością `memory_size` i uprawnieniami wynikającymi z flag ELF.
- Kod startowy wskazuje stos w BSS, a jądro sprawdza, czy cały zakres stosu należy do segmentu RW+NX.
- Obiekty GDT/TSS/IDT/IDTR i stosy IST znajdują się w BSS, które reguła linkera włącza do segmentu danych RW.
- Segmenty ELF są walidowane pod kątem W+X, nakładania zakresów i współdzielenia stron przez różne segmenty; adres wejścia musi należeć do segmentu wykonywalnego.
- Przełączenie CR3 nadal nie występuje w badanej ścieżce jądra; przygotowane tablice pozostają nieaktywne.

### 13.2. Warunki nadal nieudowodnione

1. Kompletność i poprawność rzeczywistych wpisów `kernel_segments[]` względem wynikowego obrazu ELF w uruchomionym teście.
2. Dostępność wszystkich wymaganych zakresów pod aktywną mapą firmware i pod nową mapą w całym krytycznym oknie przejścia.
3. Pełna lista zależności kodu wykonywanego bezpośrednio po zapisie CR3, w tym odwołań do danych, stałych i procedur pomocniczych.
4. Zachowanie prawidłowej obsługi NMI i machine-check podczas przejścia; samo `CLI` nie wyłącza tych zdarzeń.
5. Poprawność polityki TLB/PCID/PGE oraz rzeczywiste unieważnianie wpisów — nadal brak implementacji i testu przełączenia.
6. Skuteczna ochrona R/O przez CR0.WP=1 oraz testy naruszeń uprawnień po aktywacji.

### 13.3. Decyzja audytowa

**Nie ma podstaw do uznania VGK za gotowy do przełączenia CR3.** Potwierdzono istotną część kompletności nowej mapy na poziomie źródeł: segmenty ELF są mapowane w całości, a stos startowy jest sprawdzany pod kątem przynależności do segmentu RW+NX. Nie dowiedziono jednak ciągłości starej i nowej mapy, zachowania wyjątków w krytycznym oknie ani polityki TLB/PCID/PGE.

Nie wprowadzać kodu aktywacji i nie zmieniać rejestrów kontrolnych w ramach tego audytu. Następny etap powinien zweryfikować konstrukcję metadanych `kernel_segments[]` po stronie ładowacza, wynikowy obraz ELF oraz pełną listę zależności stubu przełączenia. Wymaga to osobnych testów; nie należy ich deklarować jako wykonanych w tej sesji.

## 14. Kontrola zgodności dokumentacyjnej — uzupełnienie

Uzupełnienie punktów 12–13 nie zmienia kodu, kontraktu startowego ani wymagań nadrzędnych. Doprecyzowuje jedynie zakres mapowania istniejącego budowniczego i wyraźnie oddziela potwierdzenie statyczne od warunków nieudowodnionych. Zachowano zasadę, że aktywacja CR3 wymaga osobnego projektu, testów i zgody właściciela. Nie stwierdza się pełnej zgodności implementacji VGK z całym dokumentem głównych założeń na podstawie tego audytu.


## 15. Tworzenie planu ładowania ELF i walidacja segmentów

### 15.1. Walidacja nagłówka i tablicy programów

W `boot/uefi/elf_loader.c` funkcja `vgk_elf64_make_load_plan()` sprawdza format ELF64 little-endian, wersję, typ wykonywalny, architekturę x86-64, rozmiar nagłówka i wpisu nagłówka programu. Weryfikuje także granice tablicy nagłówków względem rozmiaru wczytanego pliku oraz ogranicza liczbę segmentów do `VGK_ELF_MAX_LOAD_SEGMENTS`.

Dla segmentów `PT_LOAD` sprawdzane są m.in. relacje `p_filesz <= p_memsz`, granice danych w pliku, niezerowy rozmiar pamięci, zgodność adresu wirtualnego z fizycznym, dozwolone flagi R/W/X, brak W+X, wyrównanie adresu fizycznego do strony, ograniczone okno adresów oraz brak nakładania segmentów. Dodatkowo odrzucane są segmenty, które dzieliłyby stronę z innym segmentem, ponieważ UEFI przydziela całe strony.

Adres wejścia musi należeć do segmentu wykonywalnego. Wniosek: plan ładowania nie jest tworzony na podstawie samych niezweryfikowanych pól; jego zakres i prawa są ograniczone przed alokacją.

### 15.2. Ponowna walidacja planu przed ładowaniem

Funkcja `vgk_elf64_load_image()` ponownie buduje plan z obrazu ELF i porównuje z planem dostarczonym przez wywołującego: adres wejścia, liczbę segmentów oraz offset, adres fizyczny, rozmiary, wyrównanie i flagi każdego segmentu. Odrzuca rozbieżność. Ogranicza to ryzyko użycia zmodyfikowanego lub ręcznie skonstruowanego planu.

Dla każdego segmentu oblicza liczbę stron po zaokrągleniu `p_memsz` w górę do strony, prosi alokator o dokładny zakres fizyczny, zeruje całe `p_memsz`, a następnie kopiuje `p_filesz`. W ten sposób końcówka BSS jest zerowana, a zakres pamięci ładowany i później mapowany ma tę samą długość `p_memsz`.

### 15.3. Dokładna alokacja fizyczna

`boot/uefi/uefi_elf_allocator.c` używa żądania UEFI `AllocateAddress` i sprawdza, czy firmware zwrócił dokładnie żądany adres. Zwrócony wskaźnik jest adresem identity-accessible w środowisku UEFI x64 przed zmianą mapy wirtualnej. Nie jest akceptowana alokacja pod innym adresem.

### 15.4. Granica tego potwierdzenia

Kod ładowacza dowodzi statycznie, że plan segmentów, alokowane zakresy i późniejsze wpisy `VGK_BOOT_INFO.kernel_segments[]` pochodzą z tego samego, ponownie zweryfikowanego planu. Nie dowodzi to jeszcze, że konkretny zbudowany obraz ELF przeszedł te kontrole w uruchomionym CI lub teście — w tej sesji nie uruchamiano kompilacji ani testów.

## 16. Przekazanie segmentów do VGK_BOOT_INFO

W `boot/uefi/bootx64.c` po udanym załadowaniu obrazu wyznaczane są minimalny i maksymalny adres fizyczny segmentów. Następnie:
- `kernel_physical_base` otrzymuje najmniejszy adres segmentu;
- `kernel_size` otrzymuje zakres obejmujący od minimum do maksimum (może zawierać luki między segmentami);
- `kernel_entry` otrzymuje zweryfikowany adres wejścia z planu;
- `kernel_segment_count` otrzymuje liczbę segmentów planu;
- każdy wpis `kernel_segments[i]` otrzymuje dokładnie `physical_address`, `memory_size` i flagi z odpowiedniego segmentu planu.

Walidator `vgk_boot_info_is_valid()` ponownie sprawdza liczbę wpisów, wyrównanie, flagi, brak W+X, przepełnienia, przynależność segmentów do obwiedni jądra, brak nakładania stron oraz obecność adresu wejścia w segmencie wykonywalnym. Wpisy nieużywane muszą być wyzerowane.

Wniosek: istnieje spójny statyczny łańcuch danych: zweryfikowany ELF → ponownie zweryfikowany plan → dokładna alokacja i załadowanie `p_memsz` → skopiowanie parametrów segmentów do protokołu startowego → ponowna walidacja protokołu → mapowanie segmentów przez jądro.

## 17. Zaktualizowana ocena pewności

### Potwierdzone na podstawie kodu

1. Metadane segmentów przekazywane w `VGK_BOOT_INFO` są kopiowane z planu ELF, a nie odtwarzane niezależnie z przybliżonych granic.
2. Ładowacz ponownie waliduje plan przed użyciem i sprawdza zgodność wszystkich pól segmentów.
3. Dla każdego segmentu alokuje dokładny adres fizyczny, zeruje `p_memsz` i kopiuje `p_filesz`.
4. Protokół startowy waliduje przekazane zakresy i prawa, w tym brak W+X i nakładania stron.
5. Nowy budowniczy tablic stron używa tych samych adresów i długości `memory_size` przekazanych w protokole.

### Nadal niepotwierdzone wykonawczo lub poza zakresem źródeł

1. Nie uruchomiono testu na rzeczywistym wynikowym ELF w tej sesji; nie potwierdzono aktualnego zestawu segmentów z konkretnego artefaktu.
2. Nie sprawdzono fizycznego zachowania UEFI `AllocateAddress` na sprzęcie ani w nowym uruchomieniu QEMU.
3. Nie przeprowadzono porównania aktywnej mapy firmware z nową mapą ani próby przełączenia CR3.
4. Nie dowiedziono pełnej obsługi NMI/MCE, polityki TLB/PCID/PGE ani warunku CR0.WP=1 w ścieżce aktywacji.

**Wniosek:** łańcuch przekazywania metadanych segmentów ELF jest spójny w badanym kodzie. To wzmacnia statyczne uzasadnienie, że nowa mapa obejmuje zakresy segmentów jądra, ale nie zmienia wcześniejszej decyzji: VGK nie jest jeszcze gotowy do aktywacji nowego CR3.

## 18. Kontrola zgodności dokumentacyjnej — uzupełnienie

Rozdziały 15–17 dokumentują istniejącą walidację ELF i przepływ metadanych. Nie wprowadzają zmian w kodzie ani nie rozszerzają zakresu autoryzacji. Rozróżniają dowód wynikający z przeglądu źródeł od dowodu wykonawczego. Nie zastępują obowiązkowej kontroli zgodności każdej przyszłej zmiany z pełnym dokumentem „Główne założenia systemowe VGK”.


## 19. Pamięć ładowacza UEFI i czas życia danych po ExitBootServices

### 19.1. Bufory i obiekty używane przez ładowacz

W `boot/uefi/bootx64.c` zidentyfikowano statyczne obiekty o trwałym czasie życia obrazu ładowacza:
- `firmware_memory_map[512 KiB]` — bufor surowych deskryptorów UEFI;
- `vgk_memory_map[16384]` — znormalizowana mapa VGK;
- `boot_info` — struktura przekazywana jądru;
- przy włączonym kluczu zaufania także bufory manifestu i podpisu.

Są to obiekty statyczne, a nie zmienne lokalne na stosie. Ich pamięć należy do obrazu ładowacza UEFI. Nie są zwalniane przed `ExitBootServices`. Bufor surowej mapy, manifest i podpis służą wyłącznie w ładowaczu; jądro otrzymuje adres znormalizowanej mapy oraz `VGK_BOOT_INFO`, a nie wskaźnik do surowego bufora.

`load_plan`, `loaded_image`, `allocator`, `memory_map_size`, `map_key` i pozostałe zmienne lokalne funkcji `start_verified_kernel()` znajdują się na stosie ładowacza. Po pomyślnym `ExitBootServices` nie są przekazywane jako dane potrzebne jądru. W szczególności nie są używane po skoku do jądra.

### 19.2. Dane przekazywane jądru

Ładowacz zapisuje w `VGK_BOOT_INFO`:
- adres `vgk_memory_map` jako wartość 64-bitową;
- rozmiar i rozmiar wpisu znormalizowanej mapy;
- fizyczne adresy segmentów jądra i puli tablic stron;
- adres RSDP pobrany z tabel konfiguracyjnych firmware;
- wartości liczbowe i znormalizowane rekordy PCI, bez uchwytów UEFI i wskaźników protokołów.

Nagłówek `include/vgk_boot_info.h` definiuje wspólny protokół liczbowy. Nie przechowuje wskaźników do usług UEFI, uchwytów protokołów ani obiektów `Loaded Image`. Jest to prawidłowy kierunek oddzielenia protokołu VGK od struktur firmware.

Wyjątkiem wymagającym osobnego traktowania jest `acpi_rsdp_address`: jest to adres fizyczny obiektu firmware, którego zawartość ma pozostać dostępna po wyjściu z usług rozruchowych. Jądro później waliduje RSDP względem znormalizowanej mapy i przygotowuje jego mapowanie.

### 19.3. Zachowanie po ExitBootServices

Kod zamyka wolumin przed pobraniem końcowej mapy pamięci. Następnie pobiera mapę, normalizuje ją, sprawdza `VGK_BOOT_INFO`, oblicza wymagany rozmiar puli, a dopiero potem wywołuje `ExitBootServices`. Jeśli wywołanie zwróci `EFI_INVALID_PARAMETER`, ładowacz ponawia pobranie mapy i próbę. Po pierwszej nieudanej próbie nie wykonuje już zwalniania stron ani innych operacji usług firmware; po błędzie innym niż `EFI_INVALID_PARAMETER` zatrzymuje procesor.

Po sukcesie wykonywany jest wyłącznie most asemblerowy `vgk_uefi_enter_kernel`: przenosi adres wejścia z RCX do RAX, wskaźnik `VGK_BOOT_INFO` z RDX do RDI i skacze do jądra. Nie wywołuje usług UEFI. `boot/entry_native.S` natychmiast ustawia własny stos jądra `vgk_boot_stack_top` przed wywołaniem funkcji C. Stos UEFI nie jest więc używany jako stos jądra po wejściu do natywnego punktu startowego.

### 19.4. Istotna granica mapowania

W `build_inactive_page_tables()` jądro mapuje:
- cały obiekt `VGK_BOOT_INFO` przez `sizeof(*boot_info)`;
- cały znormalizowany bufor mapy przez `memory_map_size`;
- całą pulę tablic stron przez `page_table_pool_pages * VGK_BOOT_PAGE_SIZE`.

Obiekt protokołu i mapa pamięci otrzymują mapowanie tylko do odczytu i NX. Pula tablic stron otrzymuje RW+NX. Funkcja mapująca zakres zaokrągla zakres do stron, zatem nie ogranicza mapowania do jednej strony, jeśli obiekt przekracza jej granicę.

### 19.5. Ograniczenia walidacji protokołu

`vgk_boot_info_is_valid()` sprawdza niezerowy adres i rozmiar mapy, zgodność rozmiaru wpisu, podzielność rozmiaru, wyrównanie adresu do 8 bajtów oraz przepełnienie dodawania adresu i rozmiaru. Sprawdza też kolizje mapy i puli tablic stron oraz kolizje puli z obiektem `VGK_BOOT_INFO`.

Nie sprawdza jednak samodzielnie, czy cały zakres mapy pamięci mieści się poniżej fizycznego limitu adresowania CPU ani czy zakres jest objęty konkretnym deskryptorem mapy firmware. Walidator normalizacji `vgk_uefi_normalize_memory_map()` sprawdza granice fizyczne każdego deskryptora i nakładanie deskryptorów, ale nie jest to bezpośrednia walidacja adresu bufora wyjściowego mapy jako obiektu pamięci. Z kolei budowniczy tablic sprawdza zakresy podczas mapowania, lecz jest to etap późniejszy niż wstępna walidacja protokołu.

Wniosek nie oznacza wykazanego błędu działania: adresy statycznych obiektów ładowacza są nadawane przez środowisko UEFI, a ich rzeczywiste rozmieszczenie zależy od konkretnego obrazu i firmware. Jest to jednak luka w kompletności samodzielnej walidacji kontraktu: walidator protokołu nie dowodzi wprost fizycznej poprawności całego zakresu `memory_map_address..memory_map_address+memory_map_size`.

### 19.6. Granica aktywacji nowej mapy

Most UEFI i kod punktu wejścia jądra wykonują się przed ewentualnym przyszłym przełączeniem CR3. Obecnie nowa mapa jest nieaktywna, więc nie powstaje tu bieżąca awaria z powodu braku mapowania kodu ładowacza. Jednak przed wdrożeniem przełączenia CR3 trzeba zagwarantować, że instrukcje wykonywane od chwili zapisu CR3 do momentu przejścia na kod i stos objęte nową mapą mają ciągłe mapowanie. Należy osobno przeanalizować adres mostu `vgk_uefi_enter_kernel`, punkt wejścia jądra, bieżący stos oraz kolejność przejścia. Sam fakt, że stos jądra jest ustawiany natychmiast po wejściu, nie dowodzi jeszcze bezpieczeństwa przyszłego przełączenia CR3 w dowolnym miejscu ścieżki.

### 19.7. Wnioski i dalsze działania

1. Dane wymagane przez jądro są przekazywane jako adresy i wartości protokołu VGK; nie stwierdzono przekazywania uchwytów UEFI ani wskaźników usług firmware w `VGK_BOOT_INFO`.
2. Bufory statyczne `VGK_BOOT_INFO` i znormalizowanej mapy są zachowywane przez ładowacz do przekazania sterowania, a jądro mapuje pełne zakresy obu obiektów.
3. Lokalne dane planu ELF i obiekty pomocnicze pozostają na stosie ładowacza i nie są wymagane przez jądro po skoku.
4. Most UEFI nie korzysta z usług firmware po `ExitBootServices`; natywny punkt wejścia jądra przełącza stos na własny.
5. Protokół waliduje przepełnienia zakresu mapy, lecz nie dowodzi samodzielnie, że zakres bufora mapy mieści się w fizycznej przestrzeni adresowej CPU ani w odpowiednim obszarze mapy firmware.
6. Przed aktywacją CR3 trzeba potwierdzić ciągłość mapowania kodu mostu i punktu wejścia w krytycznym oknie przejścia.
7. Nie wykonywano kompilacji, testów, CI ani prób QEMU/sprzętowych. Nie zmieniano kodu.

**Zalecany następny etap:** prześledzić fizyczne rozmieszczenie statycznych obiektów ładowacza, mostu UEFI i stosów w wynikowym obrazie PE/COFF oraz porównać je z deskryptorami końcowej mapy UEFI. Następnie sprawdzić, czy kontrakt startowy jawnie wymaga tych zakresów do czasu przejścia na stos jądra.


## 20. Obraz PE/COFF ładowacza UEFI i granice kontroli strukturalnej

### 20.1. Sposób budowania obrazu

Reguły w `Makefile` pokazują, że ładowacz jest kompilowany przez Clang dla celu `x86_64-pc-win32-coff`, a następnie łączony przez `lld-link` jako aplikacja EFI x64 (`/subsystem:efi_application`, punkt wejścia `efi_main`, bez bibliotek systemowych). Most `uefi_kernel_entry.S` jest osobnym obiektem COFF dołączanym do tego samego obrazu `BOOTX64.EFI`.

Nie znaleziono w regułach łączenia generowania mapy linkera ani raportu zawierającego kompletne adresy RVA, rozmiary i atrybuty wszystkich sekcji. Nie ma więc w samym repozytorium tekstowego artefaktu, który na podstawie statycznego przeglądu pozwalałby przypisać każdy globalny obiekt ładowacza do konkretnego zakresu PE/COFF.

### 20.2. Co sprawdza test obrazu EFI

`tests/check_uefi_image.py` odczytuje nagłówki PE i sprawdza:
- sygnaturę DOS i PE;
- maszynę x86-64 oraz obecność sekcji;
- format nagłówka PE32+;
- niezerowy punkt wejścia i rozmiar obrazu;
- podsystem EFI Application;
- czy punkt wejścia mieści się w sekcji oznaczonej jako wykonywalna;
- czy dane surowe każdej sekcji mieszczą się w pliku.

To są użyteczne kontrole strukturalne. Skrypt nie sprawdza jednak pełnej spójności wszystkich zakresów pamięci sekcji: ich nakładania, wyrównania RVA i adresów surowych, zgodności zakresów wirtualnych z `SizeOfImage`, atrybutów odczytu/zapisu dla poszczególnych sekcji ani położenia wskazanych obiektów globalnych i stosu. Nie analizuje też końcowej mapy UEFI z rzeczywistego uruchomienia.

### 20.3. Obiekty ładowacza i mapa firmware

W trybie z kluczem zaufania bufor manifestu, podpisu, surowej mapy firmware, znormalizowanej mapy VGK i `boot_info` są statycznymi obiektami w obrazie EFI. Stosowane są również zmienne lokalne funkcji startowej, w tym plan ładowania ELF, opis załadowanego obrazu, stan alokatora i dane obsługi `ExitBootServices`.

Końcowa mapa UEFI jest pobierana dopiero po zamknięciu woluminu. Następnie normalizator przepisuje deskryptory do osobnego bufora VGK. W konsekwencji końcowa mapa firmware opisuje również pamięć przydzieloną na potrzeby obrazu ładowacza i jego danych, zgodnie z typami i zakresami raportowanymi przez firmware. Kod jądra nie próbuje jednak mapować całego obrazu EFI: mapuje jawnie `VGK_BOOT_INFO`, znormalizowaną mapę, segmenty ELF jądra, pulę tablic stron i wybrane obszary urządzeń.

Jest to spójne z aktualnym przepływem sterowania, ponieważ po skoku do natywnego jądra ładowacz nie jest już wywoływany. Nie stanowi jednak dowodu, że wszystkie adresy obiektów ładowacza są prawidłowe w każdej implementacji firmware; takiego dowodu nie dostarcza obecny test PE.

### 20.4. Stos i most startowy

`vgk_uefi_enter_kernel` jest częścią obrazu EFI i wykonuje jedynie przygotowanie rejestrów oraz skok do adresu wejścia jądra. Następnie `vgk_kernel_entry` ustawia RSP na `vgk_boot_stack_top`, wyrównuje go do 16 bajtów i dopiero potem wywołuje `vgk_kernel_main`. Stos jądra jest osobnym obiektem BSS w obrazie ELF jądra, a nie stosem obrazu EFI.

Nie stwierdzono w analizowanym kodzie powrotu do stosu EFI po wejściu do natywnego jądra. W przyszłym projekcie aktywacji CR3 trzeba jednak ustalić dokładny punkt aktywacji względem tego przełączenia stosu i wykazać, że kod oraz stos używane bezpośrednio po zapisie CR3 są już objęte nową mapą.

### 20.5. Ocena i brakujące dowody

1. Sposób budowania PE/COFF oraz test punktu wejścia są jawne i możliwe do prześledzenia w repozytorium.
2. Test obrazu EFI nie jest pełnym audytem układu pamięci PE/COFF i nie dowodzi lokalizacji wszystkich statycznych obiektów.
3. Nie ma obecnie zapisanego raportu mapy linkera PE/COFF, który łączyłby symbole/obiekty z sekcjami i zakresami RVA.
4. Nie wykonano w tej sesji budowania obrazu EFI, analizy rzeczywistego pliku PE ani uruchomienia firmware; nie należy traktować kontroli źródłowej jako wyniku takiego testu.
5. Brak pełnego raportu PE/COFF nie dowodzi sam w sobie błędu rozruchu. Oznacza ograniczenie dostępnych dowodów i testów strukturalnych.
6. Nie ma potrzeby mapowania całego obrazu EFI przez przyszłe CR3, jeśli kod jądra po przejściu nie wraca do ładowacza. Wymagane jest natomiast zachowanie mapowania wszystkich obiektów jądra i protokołu, które są nadal używane.

**Zalecany następny etap:** opracować listę konkretnych obiektów i zakresów, które muszą być dostępne w chwili ewentualnego przełączenia CR3, a następnie sprawdzić, czy obecne testy ELF i protokołu startowego weryfikują je kompletnie. Osobno można rozszerzyć test PE/COFF o kontrolę spójności sekcji, bez zmieniania ścieżki rozruchowej.


## 21. Pokrycie testami obiektów startowych i warunków przyszłego CR3

### 21.1. Test protokołu VGK_BOOT_INFO

`tests/test_boot_info.c` tworzy poprawny przykładowy protokół i sprawdza liczne przypadki błędne. Wśród nich są:
- niepoprawny znacznik i wersja protokołu;
- pusta, niewyrównana, zbyt mała lub zbyt duża pula tablic stron;
- przepełnienia zakresów puli, jądra, mapy pamięci i framebufferu;
- kolizje puli z jądrem, mapą, strukturą startową i framebufferem;
- niepoprawny punkt wejścia i segmenty ELF, w tym W+X, nakładanie stron i dane w nieużywanych wpisach;
- błędne flagi i rekordy PCI;
- niepoprawny opis framebufferu i ACPI.

Jest to szeroki zestaw testów walidacji struktury. Nie należy jednak utożsamiać go z dowodem, że każdy przekazany adres jest dostępny i poprawny w rzeczywistej mapie fizycznej.

### 21.2. Granice walidacji mapy pamięci

Funkcja inline `vgk_boot_info_is_valid()` sprawdza, czy `memory_map_address` i `memory_map_size` są niezerowe, rozmiar jest wielokrotnością rozmiaru wpisu, adres jest wyrównany, a dodawanie końca zakresu nie przepełnia 64 bitów.

Nie otrzymuje jednak szerokości fizycznego adresowania CPU ani zawartości mapy pamięci. Nie może zatem samodzielnie potwierdzić:
1. że cały bufor mapy mieści się poniżej fizycznego limitu adresowania procesora;
2. że cały bufor jest objęty właściwym deskryptorem końcowej mapy firmware;
3. że zakres nie przecina obszaru, którego typ lub własność wyklucza używanie go jako bufora;
4. że adres przekazany przez ładowacz odpowiada rzeczywistemu obiektowi w pamięci, a nie tylko arytmetycznie poprawnemu przedziałowi.

Test `test_boot_info.c` sprawdza przepełnienie, ale nie zawiera przypadków testowych obejmujących powyższe własności. To ograniczenie zakresu testu i walidatora protokołu, nie dowód, że aktualny ładowacz przekazuje nieprawidłowy bufor.

### 21.3. Testy kalkulatora mapowań

`tests/test_paging_preflight.c` sprawdza kalkulację liczby stron potrzebnych do mapowania segmentów jądra, obiektu `VGK_BOOT_INFO`, mapy pamięci, puli tablic, opcjonalnego RSDP, framebufferu i dodatkowych okien MMIO. Sprawdza również błędne argumenty, niepoprawne zakresy i zachowanie wyniku po błędzie.

`src/paging_ranges.c` buduje listę tych obiektów i sprawdza arytmetykę zaokrąglania zakresów do stron. Właściwe mapowanie jest później wykonywane przez `vgk_paging_map_range()`, które sprawdza fizyczną szerokość adresu i poprawność zakresu.

Test preflight potwierdza zatem logikę obliczania zapotrzebowania i odrzucania niepoprawnych zakresów. Nie dowodzi jednak, że każdy obiekt istnieje w pamięci pod przekazanym adresem ani że nowy korzeń CR3 został aktywowany.

### 21.4. Zakresy i prawa mapowań

W `src/paging_ranges.c` jawnie dodawane są segmenty jądra, cały obiekt `VGK_BOOT_INFO`, cała znormalizowana mapa, cała pula tablic stron, opcjonalny RSDP i — po potwierdzeniu właściwego typu pamięci — framebuffer.

W `src/kernel_native.c`:
- segmenty ELF są mapowane zgodnie z prawami R/W/X wynikającymi z flag segmentu;
- `VGK_BOOT_INFO` i mapa pamięci są mapowane jako tylko do odczytu i NX;
- pula tablic stron jest mapowana jako RW+NX;
- RSDP jest mapowany jako tylko do odczytu i NX;
- framebuffer i zatwierdzone okna MMIO otrzymują prawa RW+NX oraz odpowiednią politykę pamięci urządzeń.

Funkcja `map_identity_object()` uwzględnia przesunięcie obiektu względem początku strony, a następnie przekazuje cały zakres do mapowania stron. Nie ogranicza obiektu do pierwszej strony.

### 21.5. Czego testy nie dowodzą

Testy jednostkowe buildera sprawdzają tworzenie wpisów, uprawnienia, konflikty aliasów, błędne zakresy i wyczerpanie puli. Test skryptowy ELF sprawdza segmenty PT_LOAD, punkt wejścia, W^X, a także symbole IST i obiekty IDT/IDTR. Testy QEMU wybranych struktur wyjątków aktywują GDT/IDT/TSS w osobnych obrazach testowych.

Nie znaleziono jednak testu, który w jednej kontrolowanej ścieżce:
- sprawdza kompletność mapowania kodu wykonywanego bezpośrednio po zapisie CR3;
- sprawdza pełny zakres aktualnie używanego stosu w obu korzeniach;
- sprawdza mapowanie GDT, IDT, TSS i wszystkich stosów IST w obu korzeniach;
- sprawdza wszystkie dane i obiekty odczytywane przez stub przejścia;
- wykonuje rzeczywiste przełączenie CR3 i weryfikuje dalsze wykonanie.

Dokument `docs/architecture/paging-activation-contract.md` wymienia te warunki jako wymagania przed aktywacją. Obecne testy przygotowania tablic nie zastępują testów samego przejścia.

### 21.6. Wnioski

1. Testy protokołu, zakresów, preflight i buildera obejmują istotną część walidacji arytmetycznej oraz uprawnień.
2. Pełne zakresy protokołu, mapy i puli są uwzględniane w planie mapowań; ich prawa są odpowiednio ograniczone.
3. Brakuje bezpośredniej walidacji, że bufor mapy przekazany przez ładowacz mieści się w fizycznej przestrzeni adresowej CPU i w odpowiednim deskryptorze końcowej mapy firmware.
4. Brakuje testu integracyjnego, który potwierdza kompletność mapowania całego kontekstu przejścia i wykonuje rzeczywistą zmianę CR3.
5. Obecne testy nie dają podstaw do uznania aktywacji CR3 za gotową. Zgodnie z kontraktem aktywacji przygotowane tablice muszą pozostać nieaktywne.

**Zalecany następny etap:** przeprowadzić audyt dokładnego zestawu danych i instrukcji używanych przez przyszły stub przełączenia CR3. Należy określić, które adresy muszą być mapowane równocześnie przez stary i nowy korzeń oraz jak testy będą dowodziły tej ciągłości. Dopiero po takim projekcie można przygotować osobny zakres testów integracyjnych; nie należy jeszcze wdrażać aktywacji.


## 22. Audyt rzeczywistej ścieżki przejścia i przyszłego stubu CR3

### 22.1. Czy istnieje już stub aktywacji CR3?

W przejrzanych źródłach nie znaleziono implementacji stubu, który ładowałby nowy korzeń do CR3. Nie znaleziono też funkcji aktywującej przygotowane tablice ani kompletnego deskryptora aktywacji przekazywanego do takiej funkcji. Dokument `docs/architecture/paging-activation-contract.md` pozostaje specyfikacją projektową i wprost zabrania traktowania przygotowanych tablic jako aktywnych.

Wyszukiwanie symboli i wzorców związanych z `vgk_paging_activate`, deskryptorem aktywacji oraz zapisem CR3 nie zwróciło implementacji w repozytorium. To jest zgodne z analizowanymi plikami, ale samo wyszukiwanie tekstowe nie jest dowodem formalnym nieistnienia każdej możliwej instrukcji zapisu CR3 w całym repozytorium.

### 22.2. Co wykonuje obecny kod

`src/paging_state.c` odczytuje CR0, CR3, CR4 i EFER oraz odpowiednie możliwości CPU. Funkcja `vgk_paging_state_capture()` wykonuje odczyty rejestrów i CPUID; nie zapisuje rejestrów sterujących i nie unieważnia TLB. `vgk_paging_state_decode()` dekoduje stan i sprawdza m.in. aktywny tryb long mode, PAE, obsługę PCID/LA57 oraz poprawność pól CR3.

`vgk_paging_state_allows_four_level_builder()` dopuszcza budowniczego czteropoziomowego tylko wtedy, gdy stronicowanie jest aktywne, LA57 jest wyłączone, a NX jest obsługiwane i włączone. Nie jest to kontrola gotowości do przełączenia CR3: nie sprawdza ciągłości mapowań przejścia, stosu ani tablic deskryptorów.

W `src/kernel_native.c` przygotowywane są obiekty GDT, IDT, IDTR i TSS w BSS. Komentarze oraz ścieżka kodu wskazują, że nie są jeszcze ładowane przez LGDT/LIDT/LTR. Odczyt stanu firmware jest diagnostyczny. Zatem istnienie tych struktur w pamięci nie oznacza, że są aktywnymi strukturami obsługi wyjątków VGK.

### 22.3. Obecne wejście jądra i stos

`boot/uefi/uefi_kernel_entry.S` jest mostem przekazującym sterowanie z ładowacza UEFI. Przyjmuje adres wejścia jądra w RCX i adres `VGK_BOOT_INFO` w RDX, przenosi je odpowiednio do RAX i RDI, czyści RBP i wykonuje skok. Nie zapisuje CR3 i nie ustanawia nowej mapy stron.

`boot/entry_native.S` na wejściu jądra wyłącza maskowalne przerwania, czyści kierunek operacji łańcuchowych, ustawia RSP na `vgk_boot_stack_top`, wyrównuje stos i wywołuje `vgk_kernel_main`. Stos ma 16 KiB i jest zarezerwowany w BSS obrazu jądra.

To rozdziela stos ładowacza UEFI od stosu jądra. Nie rozwiązuje jednak jeszcze problemu przyszłego przełączenia CR3: trzeba ustalić dokładne miejsce takiego przełączenia względem ustanowienia stosu jądra i udowodnić, że kod, bieżący stos oraz wszystkie dane używane od instrukcji zapisu CR3 są mapowane w obu korzeniach.

### 22.4. Elementy, które przyszły stub musi zachować

Na podstawie kontraktu aktywacji i obecnego przepływu sterowania minimalny zestaw obejmuje:

1. **Kod przejścia:** instrukcję zapisującą CR3, instrukcje bezpośrednio po niej i cały kod stubu muszą być wykonywalne pod tym samym adresem w starym i nowym korzeniu.
2. **Stos:** cały zakres bieżącego stosu, który może zostać odczytany lub zapisany podczas przejścia. Jeżeli stub zmieni stos, także cały stos docelowy musi być dostępny przed użyciem.
3. **Dane i argumenty:** deskryptor aktywacji, nowa wartość CR3, wskaźniki i dane odczytywane po zmianie korzenia muszą mieć stabilne adresy i odpowiednie prawa mapowania. Stub nie może polegać na wskaźniku do obiektu, który istnieje tylko w starej mapie.
4. **Struktury deskryptorów:** aktywne GDT/GDTR, IDT/IDTR, TSS oraz wszystkie zakresy stosów IST muszą być dostępne w obu mapach. Samo przygotowanie nowych struktur VGK w BSS nie dowodzi, że zostały załadowane ani że można je bezpiecznie aktywować.
5. **Obsługa wyjątków:** ścieżki kodu i stosy dla wyjątków mogących wystąpić w oknie przejścia, w szczególności NMI, machine-check, page fault i double fault, muszą pozostać dostępne. Wyłączenie maskowalnych przerwań przez CLI nie wyłącza NMI ani machine-check.
6. **Dane pomocnicze:** wszystkie globalne dane, stałe, tablice i obiekty odczytywane przez stub lub jego bezpośrednią ścieżkę muszą być mapowane. Należy wykluczyć niejawne odwołania generowane przez kompilator, w tym dostęp do danych globalnych lub stosu przez kod pomocniczy.

Wymóg „mapowane w obu korzeniach” dotyczy adresów wirtualnych używanych w krytycznym oknie. Dla każdej pozycji trzeba osobno określić fizyczny obiekt, zakres stron, prawa R/W/X i ewentualne wymagania cache.

### 22.5. Co jest już egzekwowane, a co pozostaje projektem

**Potwierdzone w kodzie:**
- odczyt i dekodowanie bieżącego stanu CR0/CR3/CR4/EFER oraz cech CPU;
- blokowanie czteropoziomowego buildera przy aktywnym LA57 lub braku aktywnego NXE;
- przygotowanie własnego stosu jądra w punkcie wejścia;
- przygotowanie obiektów GDT/IDT/IDTR/TSS, bez ich aktywowania w analizowanej ścieżce.

**Opisane w kontrakcie, ale nieegzekwowane przez obecny stub:**
- niezmienny i zweryfikowany deskryptor aktywacji;
- ciągłość mapowania kodu, stosu, danych i struktur deskryptorów;
- poprawne zbudowanie wartości CR3 z uwzględnieniem PCID;
- polityka unieważniania TLB, w tym wpisów globalnych przy PGE;
- kontrolowane zachowanie dla NMI, machine-check i wyjątków;
- rzeczywisty zapis CR3 i weryfikacja dalszego wykonania.

**Brakujący dowód:**
- test integracyjny wykonujący rzeczywiste przejście na nowy korzeń;
- sprawdzenie pełnego zestawu obiektów używanych w krytycznym oknie;
- testy kontrolowanego wystąpienia wyjątków i sprawdzenie polityki TLB po zmianie korzenia.

### 22.6. Wnioski i bezpieczna granica

1. Obecny kod przechwytuje stan stronicowania, przygotowuje struktury i buduje nieaktywne tablice; nie wykazano implementacji stubu aktywującego nowy CR3.
2. Most UEFI i natywny punkt wejścia jądra nie są stubem przełączenia CR3. Ich zadaniem jest przekazanie sterowania i ustanowienie stosu jądra.
3. Struktury GDT/IDT/TSS istnieją jako przygotowane obiekty, lecz w badanej ścieżce nie są jeszcze aktywowane.
4. Przyszły projekt musi ustalić konkretny punkt przełączenia oraz spis wszystkich adresów i zakresów, które muszą być równocześnie dostępne pod starą i nową mapą.
5. Nie ma podstaw do wdrażania zapisu CR3. Należy zachować obecny stan: nowe tablice pozostają nieaktywne.

Nie zmieniano kodu i nie uruchamiano kompilacji, testów, CI ani QEMU/sprzętu. Jest to audyt statyczny badanych źródeł i kontraktu, a nie dowód wykonawczy.

**Zalecany następny etap:** przygotować tabelę inwentarza obiektów przejścia — symbol, zakres, źródło adresu, prawa wymagane oraz sposób weryfikacji obecności w obu mapach. Dopiero po jej zatwierdzeniu można zaprojektować osobny test integracyjny i stub; nie należy jeszcze aktywować CR3.


## 23. Inwentarz obiektów wymaganych przy przyszłym przełączeniu CR3

### 23.1. Zasada mapowania zastosowana obecnie

`build_inactive_page_tables()` mapuje każdy segment ELF jądra jako cały zakres `physical_base..physical_base+memory_size`, zgodnie z prawami segmentu. Obejmuje to również obiekty BSS znajdujące się wewnątrz segmentu RW+NX. Funkcja dodatkowo mapuje osobno `VGK_BOOT_INFO`, znormalizowaną mapę pamięci, pulę tablic stron i opcjonalne obiekty ACPI/framebuffer/MMIO.

W konsekwencji obecny plan mapowań nie wymienia osobno każdego symbolu globalnego jądra. Obiekty należące do segmentów ELF są objęte mapowaniem przez zakres segmentu. Jest to korzystne dla kompletności, ale oznacza też, że sam przegląd listy zakresów z `paging_ranges.c` nie pokazuje osobno GDT, TSS, IDT ani stosów IST — ich pokrycie wynika z zakresów segmentów ELF.

### 23.2. Inwentarz obiektów i wymagań

| Obiekt | Źródło / rozmiar znany z kodu | Obecny stan i wymaganie dla obu korzeni |
|---|---|---|
| Kod jądra i przyszłego stubu | Segmenty ELF PT_LOAD; rozmiary z `memory_size` | Segmenty są mapowane według praw ELF. Przyszły stub musi znajdować się w segmencie wykonywalnym i zachować ten sam adres wirtualny po zmianie CR3. |
| Bieżący stos jądra | `vgk_boot_stack..vgk_boot_stack_top`, 16 KiB | Cały stos jest sprawdzany pod kątem przynależności do segmentu RW+NX. Mapowanie całego segmentu obejmuje stos. Musi pozostać dostępny przez całe przejście. |
| `VGK_BOOT_INFO` | `sizeof(*boot_info)` | Mapowany osobno jako RO+NX. Wskaźnik przekazany w RDI musi pozostać ważny, jeśli będzie używany po przełączeniu. |
| Znormalizowana mapa pamięci | `memory_map_address`, `memory_map_size` | Mapowana w całości jako RO+NX. Musi pozostać dostępna, jeśli przyszła ścieżka przejścia lub kod po przejściu odczytuje jej dane. |
| Pula tablic stron | `page_table_pool_base` × liczba stron | Mapowana w całości RW+NX. Nowy korzeń i wszystkie osiągalne strony tablic muszą pozostać dostępne; pula nie może zostać zwolniona. |
| GDT | `vgk_kernel_gdt[VGK_GDT_ENTRY_COUNT]`, 5 wpisów po 8 bajtów | Statyczny obiekt BSS. Cały segment BSS/RW+NX obejmuje go w mapowaniu segmentowym. Kod przygotowuje GDT, lecz zwykła ścieżka nie wykonuje LGDT. |
| TSS | `vgk_kernel_tss`, 104 bajty | Statyczny obiekt BSS, wypełniany adresami IST. Musi być dostępny po załadowaniu TR i przez cały czas używania TSS. |
| IDT | `vgk_kernel_idt`, 256 × 16 = 4096 bajtów | Statyczny obiekt BSS, przygotowywany z adresami stubów. Test strukturalny sprawdza jego rozmiar i wyrównanie. Musi pozostać dostępny, jeśli zostanie załadowany przez LIDT. |
| IDTR | `vgk_kernel_idtr`, 10 bajtów | Statyczny obiekt BSS; test sprawdza rozmiar 10 bajtów i wyrównanie. Po LIDT procesor używa wartości bazowej i limitu zapisanych w rejestrze IDTR, natomiast sama tablica IDT musi być mapowana. |
| Stosy IST1–IST4 | Cztery tablice BSS, każda 16 KiB i wyrównana do 4 KiB | Wszystkie są weryfikowane pod względem rozmiaru, wyrównania, kanoniczności i braku nakładania. Test ELF potwierdza ich położenie w końcówce BSS segmentu RW+NX. Każdy stos musi być mapowany, zanim odpowiedni wpis IST może być użyty. |
| Stub-y wyjątków i wektorów | `boot/exception_stubs.S`, kod w sekcji tekstowej | Adresy są umieszczane w przygotowywanej IDT. Kod stubów musi być mapowany jako wykonywalny, jeżeli IDT zostanie aktywowana. |
| Dane statyczne używane przez stub | Zależne od przyszłej implementacji | Nie istnieje jeszcze stub CR3, więc nie ma kompletnej listy jego odwołań. Przyszły audyt musi objąć także literały, tablice, dane globalne i ewentualne odwołania generowane przez kompilator. |

### 23.3. Ważne rozróżnienie: zwykła ścieżka i obrazy testowe

W zwykłej ścieżce jądra GDT, TSS, IDT i IDTR są przygotowywane, ale nie są ładowane. Skrypt `tests/check_native_kernel.py` sprawdza, że w badanym zwykłym obrazie nie ma instrukcji LGDT, LTR, LIDT, zapisu CR0/CR3/CR4, WRMSR ani instrukcji zmiany TLB.

Istnieją jednak odrębne obrazy QEMU do testowania wyjątków. W ścieżce `vgk_qemu_trigger_page_fault()` i odpowiednim teście double fault wykonywane są LGDT, LTR i LIDT, aby przetestować obsługę kontrolowanych wyjątków. Nie wolno więc uogólniać stwierdzenia „VGK nigdzie nie ładuje GDT/IDT/TSS” na wszystkie obrazy testowe. Poprawne stwierdzenie brzmi: produkcyjna/normalna ścieżka natywnego jądra nie aktywuje tych struktur; dedykowane obrazy QEMU mają osobną ścieżkę testową, która je aktywuje.

### 23.4. Granice obecnych dowodów

1. Test `check_native_kernel.py` potwierdza obecność i położenie czterech stosów IST oraz rozmiar i wyrównanie IDT/IDTR w konkretnym wynikowym ELF, jeśli test zostanie uruchomiony na tym artefakcie. W tej analizie nie uruchamiano go ponownie.
2. Test nie sprawdza wprost symboli `vgk_kernel_gdt` i `vgk_kernel_tss` ani nie dowodzi kompletnego zestawu ich adresów w dwóch korzeniach.
3. Mapowanie całych segmentów ELF daje statyczną podstawę do objęcia obiektów BSS, ale nie zastępuje testu, który porówna konkretne adresy i zakresy obiektów z wpisami obu rzeczywistych korzeni.
4. Nie istnieje jeszcze stub CR3, więc nie można wiarygodnie podać jego końcowej listy odwołań, argumentów, rejestrów i danych pomocniczych.
5. Obecny kod sprawdza położenie zwykłego stosu w segmencie RW+NX. Nie ma jeszcze wspólnej kontroli przejścia, która w jednym miejscu potwierdziłaby mapowanie stosu, kodu, deskryptorów i wszystkich IST w starym oraz nowym korzeniu.

### 23.5. Wniosek i wymaganie dla przyszłego testu

Na obecnym etapie można sporządzić inwentarz obiektów znanych z kodu i wskazać, że większość obiektów jądra jest obejmowana przez mapowanie całych segmentów ELF. Nie można jednak uznać tego za dowód gotowości do CR3: nie istnieje jeszcze implementacja przejścia, a obecne testy nie porównują pełnego inwentarza z oboma korzeniami.

Przyszły test integracyjny powinien otrzymać jawny opis obiektów (adres początkowy, długość, wymagane prawa, rodzaj obiektu) i sprawdzić każdy zakres w obu korzeniach. Powinien objąć także kod stubu, cały aktywny stos, GDT, TSS, IDT, IDTR jako dane źródłowe, wszystkie cztery IST, stub-y wyjątków oraz dane pomocnicze. Test musi odrzucać brak strony, niezgodne prawa, niekanoniczny adres, przepełnienie zakresu i różne adresy wirtualne dla tego samego obiektu w oknie przejścia.

Nie zmieniano kodu i nie uruchamiano testów, kompilacji, CI ani QEMU. Jest to dalszy audyt statyczny; nowe tablice pozostają nieaktywne.


## 24. Audyt pokrycia testami inwentarza i przyszłego przełączenia CR3

### 24.1. Testy zakresów i obliczania tablic

Przeanalizowano:
- `tests/test_paging_ranges.c`;
- `tests/test_paging_preflight.c`;
- `tests/test_paging.c`;
- odpowiednie cele w `Makefile`.

Test zakresów sprawdza listę obiektów wynikającą z `VGK_BOOT_INFO`: segmenty ELF, strukturę startową, mapę pamięci, pulę tablic, opcjonalny RSDP i framebuffer. Sprawdza rozmiary, zaokrąglanie do stron, limity liczby zakresów, nieprawidłowe i przepełnione zakresy oraz kalkulację zapotrzebowania na poziomy tablic. Test preflight sprawdza dodatkowe zakresy, w tym okna MMIO, przypadki błędne i brak częściowego wyniku po błędzie.

Te testy operują na przykładowych strukturach i zakresach wejściowych. Nie odczytują symboli GDT/TSS/IDT/IST z rzeczywistego ELF, nie porównują pełnego inwentarza obiektów z wpisami dwóch korzeni i nie wykonują zmiany CR3. Testy buildera w `tests/test_paging.c` sprawdzają tworzenie wpisów i prawa pojedynczego, budowanego zestawu mapowań; nie są testem ciągłości starego i nowego korzenia.

### 24.2. Testy ELF zwykłego jądra

`tests/check_native_kernel.py` wykonuje analizę wynikowego ELF i jego symboli. W szczególności:
- sprawdza format ELF64 x86-64, tablicę programów, zakres punktu wejścia i granice segmentów PT_LOAD;
- odrzuca segment W+X i wymaga rozdzielenia segmentów RX, R oraz RW;
- wymaga czterech nazwanych stosów IST, każdy w BSS, o rozmiarze 16 KiB, wyrównaniu 4 KiB i całkowicie zawarty w zerowanym ogonie segmentu RW, NX;
- wymaga symboli `vgk_kernel_idt` (4096 bajtów) i `vgk_kernel_idtr` (10 bajtów) w BSS z określonym wyrównaniem;
- wymaga wybranych symboli przygotowania APIC i odczytu stanu stronicowania;
- analizuje rozkodowane instrukcje i odrzuca LGDT/LTR/LIDT, WRMSR, STI, INVLPG/INVPCID oraz zapisy CR0/CR3/CR4 w zwykłym obrazie.

To wartościowa kontrola rozmieszczenia IST i IDT/IDTR oraz bezpiecznej granicy zwykłego obrazu. Nie sprawdza jednak osobno symboli GDT i TSS, nie bada każdej relokacji ani odwołania stubu przejścia (którego jeszcze nie ma), a przede wszystkim nie sprawdza obecności tych obiektów w obu korzeniach.

### 24.3. Testy GDT, TSS, IDT, IDTR i IST

Zestaw testów rozdziela kilka odpowiedzialności:

- `tests/test_gdt.c` sprawdza inicjalizację TSS, wartości pól IST, budowę deskryptora TSS w GDT, bazę i limit TSS, wyrównanie, kanoniczność oraz odrzucanie niepoprawnych argumentów.
- `tests/test_ist_stacks.c` sprawdza cztery wierzchołki stosów IST, rozmiar i granice stosów, kanoniczność, wyrównanie i brak nakładania zakresów.
- `tests/test_idtr.c` sprawdza tworzenie deskryptora IDTR dla tabeli 32 i 256 wpisów, limity, bazę, wyrównanie i odrzucanie nieprawidłowych zakresów.
- `tests/test_gdt_idt_contract.c` sprawdza współdziałanie GDT, TSS, IST i IDT: rzeczywiste adresy stubów, selektor kodu, przypisania IST dla #DF/NMI/#MC/#PF, deskryptor TSS oraz pełną tablicę 256 wektorów.

Są to testy struktur, wartości i wzajemnych odwołań. Nie sprawdzają, czy obszary pamięci tych struktur są mapowane z wymaganymi prawami w starym i nowym korzeniu CR3. Testy jednostkowe nie zastępują zatem testu aktywacji i ciągłości mapowań.

### 24.4. Osobne obrazy QEMU dla wyjątków

Skrypty `tests/check_qemu_pf_test_kernel.py` i `tests/check_qemu_df_test_kernel.py` kontrolują obrazy testowe pod kątem obecności LGDT/LTR/LIDT, pełnej IDT i wybranych symboli ścieżek #PF/#DF. Jawnie odrzucają zapis nowego CR3. Konfiguracja workflow `.github/workflows/uefi-stage0.yml` przewiduje uruchomienie obrazów QEMU z OVMF i sprawdzenie komunikatów potwierdzających obsługę kontrolowanego page fault oraz double fault na odpowiednich stosach IST.

Te testy sprawdzają wybrane ścieżki wyjątków z aktywowanymi strukturami deskryptorów, ale **nie testują przełączenia na nowe tablice VGK**. Skrypty wręcz pilnują, aby obraz testowy nie zapisywał CR3. To właściwe ograniczenie obecnego etapu, a nie brak, który należy naprawiać przez przypadkowe dodanie zapisu CR3.

### 24.5. Co rzeczywiście uruchamia konfiguracja CI

W `.github/workflows/uefi-stage0.yml` zdefiniowano między innymi:
- budowę natywnego jądra i kontrolę ELF przez `make native-kernel-test`;
- testy buildera, kalkulatora wymagań, zakresów i preflight (cel `paging-ranges-test zależy od `paging-preflight-test`);
- test odczytu stanu stronicowania;
- test współdziałania GDT/TSS/IST/IDT;
- testy QEMU dla kontrolowanego #PF i #DF, a także osobny test odczytu stanu stronicowania.

Cel `native-kernel-test` w Makefile uruchamia również test GDT, IST i IDTR oraz skrypty kontroli ELF i stubów wyjątków. W workflow nie znaleziono jednak celu, który testowałby mapowanie pełnego inwentarza w dwóch korzeniach lub rzeczywistą aktywację CR3. Sama obecność kroków w pliku workflow nie oznacza, że zostały wykonane dla aktualnego SHA; w tej sesji nie uruchamiano CI ani nie weryfikowano nowego wyniku przebiegu.

### 24.6. Macierz pokrycia i brakujący dowód

| Obszar | Istniejące pokrycie | Czego nadal nie potwierdza |
|---|---|---|
| Segmenty ELF, zakresy, arytmetyka | Testy zakresów, preflight i ELF | Obecności wszystkich obiektów inwentarza w obu korzeniach |
| Prawa R/W/X, NX, W^X i aliasy | Testy buildera i zakresów | Skuteczności ochrony po przyszłej aktywacji oraz zgodności obu map |
| Cztery stosy IST | Test jednostkowy i kontrola symboli ELF | Mapowania całego stosu w obu korzeniach w chwili przejścia |
| GDT i TSS | Test budowy deskryptora i współdziałania | Mapowania GDT/TSS po przełączeniu |
| IDT i IDTR | Test budowy, rozmiaru, limitu i wyrównania | Mapowania tablicy IDT i kodu handlerów w obu korzeniach |
| Stub-y #PF/#DF | Testy strukturalne i obrazy QEMU | Zachowania tych ścieżek po zmianie CR3 |
| CR3 i TLB | Odczyt/dekodowanie stanu; testy QEMU zakazują zapisu CR3 | Bezpiecznego przełączenia, PCID/PGE i wymaganej polityki TLB |
| Pełny kontekst przejścia | Kontrakt dokumentacyjny i inwentarz | Automatycznej kontroli wszystkich obiektów oraz wykonania przejścia |

### 24.7. Wnioski i bezpieczna granica

1. VGK posiada istotny zestaw testów jednostkowych i strukturalnych dla zakresów pamięci, preflight, buildera, ELF, GDT/TSS/IDT/IDTR i IST.
2. Konfiguracja CI przewiduje uruchamianie tych testów oraz odrębnych prób QEMU dla kontrolowanych wyjątków. Nie oznacza to, że testy zostały uruchomione w tej sesji ani że aktualny SHA ma potwierdzony wynik CI.
3. Testy QEMU #PF/#DF celowo nie zmieniają CR3; sprawdzają obsługę wyjątków w odrębnym obrazie, nie ciągłość mapowań po przejściu.
4. Nie znaleziono testu, który w sposób automatyczny porównuje każdy obiekt inwentarza z mapowaniami starego i nowego korzenia, kontroluje prawa dla każdego zakresu i wykonuje rzeczywiste przełączenie.
5. Najważniejsza luka jest zatem precyzyjna: brakuje testu integracyjnego kompletności kontekstu przejścia, a nie ogólnego braku testów pamięci czy wyjątków.
6. Nie ma podstaw do dopisywania instrukcji zapisu CR3 ani do zmiany kodu w ramach tego etapu. Tablice pozostają nieaktywne.

**Zalecany następny etap:** opracować specyfikację testu inwentarza dwóch korzeni bez wykonywania przełączenia: jawna lista obiektów, adresów i długości, wymagane prawa, kontrola każdej strony w obu korzeniach oraz testy negatywne usunięcia mapowania lub zmiany praw. Dopiero po zatwierdzeniu tej specyfikacji można osobno zaprojektować test wykonawczy CR3.

**Zakres i ograniczenia tej aktualizacji:** wyłącznie dokumentacyjny audyt statyczny plików źródłowych, testów, Makefile i workflow. Nie zmieniano kodu, nie uruchamiano kompilacji, testów, CI ani QEMU/sprzętu. Nie scalono PR; `main` pozostaje nietknięty.


## 25. Specyfikacja testu kompletności inwentarza w dwóch korzeniach — bez aktywacji CR3

### 25.1. Cel i granica

Celem przyszłego testu jest wykazanie, że każdy obiekt potrzebny podczas przejścia istnieje w wymaganym zakresie i ma odpowiednie mapowanie zarówno w korzeniu dotychczasowym, jak i w przygotowanym korzeniu VGK. Test ma działać jako test offline na strukturach tablic przekazanych przez test harness; nie zapisuje CR3, nie zmienia CR0/CR4/EFER, nie wykonuje LGDT/LTR/LIDT i nie aktywuje przerwań.

Test nie może symulować sukcesu przez samo sprawdzenie, że funkcja budująca zakresy zwróciła VGK_PAGING_RANGES_OK. Musi odczytać rzeczywiste wpisy tablic obu korzeni i przejść je dla każdej strony wymaganego obiektu.

### 25.2. Jawny manifest obiektów

Test powinien otrzymać jawny manifest obiektów, a nie odtwarzać go z niejawnych założeń. Każdy wpis manifestu zawiera co najmniej:
- stabilną nazwę obiektu;
- początek adresu wirtualnego;
- początek adresu fizycznego;
- długość w bajtach;
- wymagane uprawnienia: odczyt, zapis, wykonanie;
- klasę obiektu (kod, dane, stos, struktura deskryptorów, tablice stron, dane startowe, MMIO);
- informację, czy obiekt musi być mapowany w obu korzeniach.

Manifest ma obejmować co najmniej:
1. instrukcje i dane stubu przejścia;
2. stos używany w chwili przejścia oraz docelowy stos, jeżeli przejście je rozdziela;
3. segmenty ELF i wymagane dane globalne, w tym BSS;
4. VGK_BOOT_INFO i znormalizowaną mapę pamięci;
5. pulę tablic stron oraz strony zawierające aktywny i docelowy korzeń;
6. GDT, obiekt TSS i IDT;
7. IDTR oraz inne deskryptory lub dane odczytywane przez stub;
8. wszystkie stosy IST1–IST4;
9. stuby i procedury obsługi wyjątków używane w czasie przejścia;
10. dane pomocnicze, stałe i obszary, do których odwołuje się kod przejścia;
11. dodatkowe obiekty architektury, jeżeli późniejszy projekt stubu będzie ich wymagał.

Adresy, długości i prawa muszą pochodzić z rzeczywistych symboli ELF, struktur startowych albo jawnego deskryptora aktywacji. Test nie może wpisywać na stałe adresów zależnych od konkretnego linkowania.

### 25.3. Walidacja manifestu przed przejściem po tablicach

Przed sprawdzeniem wpisów tablic test odrzuca manifest, gdy:
- nazwa lub wymagany wskaźnik jest pusty;
- długość wynosi zero;
- dodanie długości do adresu przepełnia typ;
- początek lub koniec zakresu nie jest kanoniczny dla obsługiwanego trybu czteropoziomowego;
- zakres nie mieści się w obsługiwanej szerokości adresu fizycznego;
- wymagane prawa zawierają jednocześnie zapis i wykonanie;
- występują sprzeczne opisy tego samego zakresu;
- obiekt wymagany do przejścia nie został oznaczony jako wymagany w obu korzeniach.

Test powinien normalizować sprawdzanie do stron 4 KiB: początek zaokrąglać w dół, koniec w górę, z uprzednią kontrolą przepełnienia. Nie wolno pominąć pierwszej ani ostatniej strony częściowo zajętej przez obiekt.

### 25.4. Odczyt wpisów i sprawdzenie praw efektywnych

Należy przygotować niezależny, testowy czytnik tablic czteropoziomowych. Nie powinien korzystać z prywatnych funkcji statycznych modułu buildera ani zakładać, że sam fakt utworzenia mapowania oznacza jego poprawność.

Dla każdej strony obiektu czytnik:
1. rozpoczyna od fizycznego adresu korzenia wskazanego przez badany zestaw;
2. przechodzi wpisy PML4, PDPT, PD i PT;
3. sprawdza obecność każdego wymaganego wpisu;
4. odrzuca wpisy z niedozwolonymi bitami zarezerwowanymi, nieprawidłowym adresem tabeli lub nieobsługiwanym dużym liściem;
5. wylicza fizyczny adres strony wynikowej i porównuje go z oczekiwanym adresem fizycznym;
6. oblicza prawa efektywne z uwzględnieniem wszystkich poziomów: R/W jest ograniczane przez wpisy pośrednie, a NX wynika z odpowiednich bitów na całej ścieżce;
7. porównuje efektywne prawa z manifestem, nie tylko prawa wpisu liściowego;
8. potwierdza, że wszystkie strony całego zakresu są obecne i ciągłe tam, gdzie manifest wymaga ciągłości.

Dla obecnego buildera czteropoziomowego należy jawnie testować wpisy liściowe 4 KiB; duże strony powinny być odrzucane, dopóki VGK nie wprowadzi ich osobnego, przetestowanego kontraktu. Czytnik musi być odporny na cykle, odwołania do stron spoza przekazanego obszaru tablic oraz nieprawidłowe indeksy.

### 25.5. Porównanie dwóch korzeni

Dla każdego obiektu oznaczonego jako wymagany w obu korzeniach test sprawdza niezależnie:
- mapowanie w korzeniu dotychczasowym;
- mapowanie w korzeniu VGK;
- ten sam wymagany adres wirtualny;
- oczekiwany adres fizyczny dla każdej strony;
- zgodność efektywnych praw z manifestem.

Wyniki należy raportować oddzielnie dla każdego korzenia. Równość samych wartości CR3 lub podobieństwo struktur nie jest kryterium poprawności. Korzenie mogą mieć różną organizację tabel, o ile zapewniają wymagane mapowanie i prawa.

Jeżeli obecny korzeń firmware nie jest dostępny jako bezpieczny, stabilny obiekt do odczytu w środowisku testowym, test nie może udawać, że go sprawdził. W takim przypadku test offline powinien używać jawnie zbudowanego modelu korzenia dotychczasowego, a raport musi oznaczyć go jako model, nie pomiar rzeczywistych tablic firmware.

### 25.6. Testy negatywne obowiązkowe

Dla każdego krytycznego rodzaju obiektu należy wykonać mutację kopii testowych tablic i oczekiwać jednoznacznego odrzucenia:
- brak mapowania pierwszej, środkowej lub ostatniej strony;
- wskazanie innej strony fizycznej;
- usunięcie bitu Present;
- odebranie zapisu obiektowi wymagającemu RW;
- nadanie zapisu obiektowi wymagającemu RO;
- usunięcie NX obiektowi wymagającemu NX;
- próba W+X;
- nieprawidłowy wpis pośredni lub adres tabeli poza pulą;
- nieobsługiwany wpis dużej strony;
- niekanoniczny zakres i przepełnienie końca;
- konflikt mapowania aliasu fizycznego;
- pominięcie obiektu w manifeście;
- niezgodność adresu wirtualnego lub fizycznego między opisem obiektu i mapą.

Testy mutacyjne muszą pracować na kopiach struktur. Nie mogą modyfikować aktualnie używanych tablic firmware ani aktywnego korzenia procesora.

### 25.7. Wynik i raport

Dla każdego obiektu raport zawiera nazwę, zakres, wymagane prawa, wynik dla korzenia dotychczasowego i wynik dla korzenia VGK. Błąd powinien wskazywać konkretną stronę, poziom tablicy i przyczynę: brak wpisu, niezgodny adres fizyczny, niezgodne prawa, wpis zarezerwowany lub zakres poza pulą.

Wynik całego testu jest pozytywny wyłącznie wtedy, gdy wszystkie obiekty wymagane w obu korzeniach przejdą kontrolę. Brak danych o którymkolwiek korzeniu daje wynik NIEZWERYFIKOWANY, a nie PASS.

### 25.8. Rozdzielenie etapów walidacji

Test należy wprowadzać etapami:
1. **Test manifestu:** walidacja zakresów i praw bez tablic.
2. **Test czytnika:** sprawdzanie pojedynczego, kontrolowanego korzenia z mapowaniami pozytywnymi i negatywnymi.
3. **Test dwóch korzeni modelowych:** porównanie manifestu z dwoma niezależnymi zestawami tablic testowych.
4. **Integracja z rzeczywistym builderem:** utworzenie korzenia VGK i sprawdzenie każdego obiektu z rzeczywistego ELF.
5. **Integracja z rzeczywistym źródłem korzenia dotychczasowego:** tylko wtedy, gdy sposób bezpiecznego odczytu i czas życia tych tablic zostaną osobno określone.
6. **Test wykonawczy CR3:** odrębny projekt, odrębna zgoda, kontrolowane obrazy QEMU/OVMF i testy na sprzęcie; nie jest częścią niniejszej specyfikacji.

### 25.9. Kryteria akceptacji specyfikacji

Specyfikację można uznać za gotową do implementacji testów, gdy:
- manifest obejmuje wszystkie odwołania stubu i wszystkie obiekty wymagane w chwili przejścia;
- adresy i długości pochodzą z rzeczywistych danych builda, a nie z ręcznie wpisanych stałych;
- czytnik weryfikuje pełną ścieżkę wpisów i efektywne prawa;
- oba korzenie są sprawdzane niezależnie;
- wszystkie wymienione testy negatywne wykrywają uszkodzenia;
- raport odróżnia PASS, FAIL i NIEZWERYFIKOWANY;
- żaden test nie zapisuje CR3 ani nie zmienia stanu procesora.

**Status:** jest to projekt kontraktu testowego, nie zaimplementowany test. Nie zmieniono kodu ani testów, nie uruchamiano kompilacji, CI, QEMU ani prób sprzętowych. Nie daje on zgody na aktywację CR3.

### 25.10. Kontrola zgodności dokumentacyjnej

Zmiana rozwija wyłącznie dokumentację audytu. Nie zmienia wymagań nadrzędnych, nie usuwa ograniczenia nieaktywnego CR3 i nie nadaje testom statusu wykonanych. Zachowuje rozdział między przygotowaniem, walidacją statyczną, testem offline i przyszłym testem wykonawczym. Kontrola jest dokumentacyjna; nie stanowi deklaracji pełnej zgodności implementacji VGK z całym dokumentem głównym.


## 26. Projekt niezależnego czytnika tablic stron i walidacji wpisów

### 26.1. Zgodność z aktualnym builderem

Analiza `include/vgk_paging.h` i `src/paging.c` potwierdza następujące cechy aktualnego buildera:
- tworzy czteropoziomowe tablice x86-64;
- używa stron tablic o rozmiarze 4 KiB i wpisów liściowych PT dla mapowanych stron 4 KiB;
- odrzuca adresy wirtualne niekanoniczne według bieżącej kontroli 48-bitowej;
- ogranicza adresy fizyczne wykrytą szerokością, maksymalnie do 52 bitów;
- nie obsługuje dużych wpisów liściowych 2 MiB/1 GiB i odrzuca bit PS na ścieżce pośredniej;
- tworzy wpisy pośrednie Present+Write, a prawa zapisu i NX umieszcza w liściu;
- utrzymuje pulę tablic jako zarezerwowany obszar i rozwiązuje adres wpisu do wskaźnika tylko wtedy, gdy strona należy do już wykorzystanej części puli;
- nie zapisuje CR3 i nie zmienia rejestrów sterujących.

Czytnik testowy ma sprawdzać format generowany przez ten builder, ale nie może po prostu powtarzać jego wewnętrznych funkcji ani uznawać stanu `VGK_PAGE_TABLES` za dowód poprawności wpisów. Ma być niezależną implementacją odczytu.

### 26.2. Oddzielenie adresu fizycznego od wskaźnika testowego

W środowisku jądra builder obecnie zakłada, że pula tablic jest dostępna pod adresem identycznym z adresem fizycznym. Niezależny test hostowy nie powinien bezwarunkowo rzutować dowolnego adresu fizycznego na wskaźnik procesu testowego.

Projekt czytnika powinien otrzymać jawny interfejs rozwiązywania strony tablic:
- wejście: fizyczny adres strony i długość 4096 bajtów;
- wynik: wskaźnik do odpowiadającej strony w buforze testowym albo błąd;
- warunek: cała strona musi należeć do dozwolonego obszaru tablic i być wyrównana;
- brak translacji, niepełna strona lub zakres poza pulą oznacza FAIL.

W teście modelowym fizyczne adresy stron mogą być identyfikatorami w syntetycznej puli. W integracji z builderem należy dostarczyć mapowanie zgodne z rzeczywistym położeniem puli. Nie wolno mieszać fizycznego adresu z adresem wskaźnika hostowego ani zakładać, że przypadkowy adres procesu jest adresem fizycznym.

### 26.3. Algorytm przejścia po czterech poziomach

Dla adresu wirtualnego czytnik wylicza indeksy:
- PML4: bity 47–39;
- PDPT: bity 38–30;
- PD: bity 29–21;
- PT: bity 20–12;
- offset strony: bity 11–0.

Czytnik rozpoczyna od wyrównanego korzenia fizycznego. Na poziomach PML4, PDPT i PD:
1. odczytuje dokładnie jeden wpis pod wyliczonym indeksem;
2. wymaga Present;
3. odrzuca PS, ponieważ bieżący kontrakt buildera nie dopuszcza dużych stron;
4. sprawdza dozwolone bity wpisu pośredniego i fizyczny adres następnej strony;
5. sprawdza wyrównanie oraz przynależność całej strony tablicy do puli;
6. rozwiązuje adres fizyczny przez jawny interfejs z punktu 26.2;
7. odrzuca ponowne odwiedzenie strony tablicy w tej samej ścieżce.

Na poziomie PT czytnik wymaga Present, sprawdza bity wpisu liściowego, wyznacza adres fizyczny strony i oblicza prawa efektywne. Dla zakresu obiektu algorytm powtarza kontrolę dla każdej strony, również pierwszej i ostatniej strony po zaokrągleniu zakresu.

### 26.4. Maska adresu i bity zarezerwowane

Czytnik musi otrzymać szerokość adresu fizycznego jako jawny parametr walidacji. Nie może przyjmować stałej 52 bitów dla każdego procesora, jeżeli rzeczywista szerokość jest mniejsza.

Dla każdego wpisu należy rozdzielić:
- bity adresu fizycznego dozwolone przez wykrytą szerokość;
- bity flag dozwolone na danym poziomie;
- bity zarezerwowane, których ustawienie oznacza FAIL;
- bity opcjonalne, których użycie wymaga potwierdzonej obsługi CPU i osobnego kontraktu.

W bieżącym formacie buildera wpis pośredni ma wyłącznie adres następnej strony, Present i Write. Liść ma adres fizyczny oraz Present, opcjonalnie Write, NX i PWT/PCD dla polityki pamięci. Czytnik nie powinien bezwarunkowo akceptować U/S, Global, PAT, dużych stron, bitów protection-key ani innych flag, których builder i kontrakt VGK obecnie nie ustanawiają.

Bit NX może być interpretowany jako ochrona tylko wtedy, gdy przekazana konfiguracja potwierdza obsługę NX i stan EFER.NXE wymagany przez architekturę. Jeżeli NX nie jest aktywne, nie wolno uznać wpisu NX za poprawnie egzekwowaną ochronę. W bieżącym builderze mapowanie nie-wykonywalne jest odrzucane, gdy NX nie jest obsługiwane.

### 26.5. Prawa efektywne i klasy obiektów

Prawa nie mogą być wyznaczane wyłącznie z wpisu PT. Dla ścieżki czteropoziomowej:
- zapis jest dozwolony tylko wtedy, gdy bit Write jest ustawiony na wszystkich wymaganych poziomach;
- wykonanie jest dozwolone tylko wtedy, gdy NX nie blokuje wykonania na żadnym poziomie, przy aktywnej obsłudze NX;
- odczyt jest dozwolony dla obecnego mapowania x86, ale obiekt nieobecny lub wpis bez Present nie jest dostępny;
- U/S musi pozostać wyłączony dla obiektów jądra, zgodnie z kontraktem supervisor-only.

Manifest powinien określać oczekiwane prawa dla całego obiektu, a w razie potrzeby dzielić obiekt na podzakresy o różnych prawach. Przykładowo segmenty ELF muszą zachować swoje prawa, a pula tablic stron ma być zapisywalna i niewykonywalna. IDT/GDT/TSS oraz mapa pamięci wymagają odrębnych, jawnych decyzji RO/RW; nie wolno zgadywać ich praw na podstawie samej nazwy symbolu.

Wynik powinien zawierać zarówno prawa wymagane, jak i rzeczywiste prawa efektywne. Każde nadmiarowe prawo (np. RW zamiast RO albo możliwość wykonania danych) jest błędem, a nie tylko ostrzeżeniem.

### 26.6. Bezpieczeństwo czytnika i zakończenie błędem

Czytnik działa na danych testowych i musi zakładać, że wpisy mogą być uszkodzone. Przed dereferencją strony następnego poziomu sprawdza adres, wyrównanie, zakres i wynik resolvera. Nie może odczytywać pamięci poza pulą w celu „sprawdzenia, co tam jest”.

Oprócz wykrywania cyklu w pojedynczej ścieżce należy ograniczyć maksymalną liczbę kroków do czterech poziomów oraz kontrolować ponowne użycie strony tablicy. Wszelkie błędy arytmetyczne, brak strony, nieprawidłowy indeks, wpis zarezerwowany, nieobsługiwane PS lub niezgodność praw kończą sprawdzanie danego obiektu jednoznacznym błędem. Nie wolno kontynuować na podstawie częściowo odczytanej ścieżki.

### 26.7. Rozdzielenie walidacji struktury od walidacji obiektu

Czytnik powinien udostępniać dwa poziomy raportowania:
1. **Walidacja strukturalna korzenia:** kontrola korzenia i wszystkich osiągalnych wpisów w dozwolonym zakresie, bez dereferencji poza pulę, z wykrywaniem cykli, błędnych flag i adresów.
2. **Walidacja manifestu:** dla każdego obiektu sprawdzenie translacji każdej wymaganej strony, zgodności fizycznego adresu, praw efektywnych i ciągłości zakresu.

Samo poprawne przejście strukturalne nie dowodzi kompletności obiektów. Z kolei poprawne mapowanie wybranych obiektów nie dowodzi, że pozostałe osiągalne wpisy tablic są prawidłowe. Raport powinien pokazywać te wyniki oddzielnie.

### 26.8. Ograniczenia i decyzje pozostawione do implementacji

Przed implementacją należy ustalić:
- dokładny format i pochodzenie manifestu;
- model resolvera adresów fizycznych dla testów hostowych i integracyjnych;
- czy skan strukturalny ma obejmować wszystkie osiągalne wpisy, czy tylko ścieżki manifestu (zalecane oba tryby);
- politykę flag cache dla zwykłej pamięci i MMIO;
- sposób rozpoznawania aliasów fizycznych oraz sprawdzania ich zgodności praw i typu pamięci;
- źródło potwierdzenia EFER.NXE i aktualnego trybu stronicowania;
- sposób przekazania rzeczywistych symboli ELF bez ręcznego kodowania adresów.

Nie należy rozstrzygać tych kwestii przez arbitralne stałe w teście. Każda decyzja ma zostać zapisana w kontrakcie i pokryta testami pozytywnymi oraz negatywnymi.

### 26.9. Kryterium gotowości

Projekt czytnika jest gotowy do implementacji dopiero wtedy, gdy:
- niezależnie dekoduje cztery poziomy zgodnie z formatem aktualnego buildera;
- rozdziela adresy fizyczne od wskaźników hostowych;
- kontroluje bity dozwolone, zarezerwowane i opcjonalne;
- wyznacza prawa efektywne z całej ścieżki;
- nie dereferencjonuje adresów spoza zatwierdzonego obszaru;
- raportuje błędy z nazwą obiektu, adresem wirtualnym, poziomem i przyczyną;
- ma testy dla wszystkich poziomów, granic puli, cykli, PS, NX, W/R, błędnych adresów i niekompletnych mapowań.

**Status:** projekt algorytmu i wymagań dla czytnika; nie zaimplementowano go i nie uruchomiono. Nie dokonano zmian w kodzie, nie wykonano kompilacji, testów, CI, QEMU ani prób sprzętowych. CR3 pozostaje nieaktywne.

### 26.10. Kontrola zgodności dokumentacyjnej

Rozdział dokumentuje wymagania dla przyszłego, niezależnego czytnika. Nie zmienia buildera, nie aktywuje tablic i nie rozszerza bieżącego zestawu obsługiwanych flag. Zachowuje czteropoziomowy, 4-KiB format aktualnej implementacji oraz odrzucanie dużych stron. Jest to kontrola zgodności samego projektu dokumentacyjnego, nie potwierdzenie zgodności implementacji całego VGK z pełną listą założeń nadrzędnych.

## 27. Katalog testów negatywnych niezależnego czytnika

### 27.1. Cel i granice

Rozdział przekłada wymagania z rozdziałów 25–26 na katalog przypadków testowych. Każdy test negatywny ma pracować na osobnej, kontrolowanej kopii syntetycznych tablic albo kopii tablic wytworzonych przez builder. Test nie może uszkadzać aktywnego korzenia procesora, tablic firmware ani pamięci używanej przez działające jądro.

Wszystkie przypadki opisane poniżej są **projektem testów**. Nie zostały zaimplementowane ani uruchomione. Nie oznacza to, że aktualny builder wykrywa wszystkie te uszkodzenia: jego zadaniem jest tworzenie mapowań, a niezależny czytnik dopiero ma kontrolować ich wynik.

Testy muszą zwracać wynik jednoznaczny i rozróżniać co najmniej:
- **PASS** — badany przypadek spełnił oczekiwane kryterium;
- **FAIL** — wykryto błąd danych lub mapowania;
- **NIEZWERYFIKOWANY** — brakuje wiarygodnych danych, konfiguracji CPU, korzenia albo resolvera, więc nie wolno ogłaszać sukcesu.

W teście negatywnym PASS oznacza, że czytnik poprawnie odrzucił celowo uszkodzone dane. Nie oznacza, że uszkodzone mapowanie jest poprawne.

### 27.2. Zasady przygotowania mutacji

1. Najpierw należy zbudować znany, poprawny zestaw tablic testowych i sprawdzić go testami pozytywnymi.
2. Każda mutacja zmienia dokładnie jeden wskazany warunek, o ile przypadek nie opisuje jawnie kombinacji błędów.
3. Dla każdej mutacji należy zachować niezmienioną kopię bazową i zapisać identyfikator mutacji.
4. Czytnik musi zakończyć kontrolę bezpiecznie: nie może dereferencjonować niezweryfikowanego adresu ani kontynuować ścieżki po błędzie.
5. Raport powinien zawierać: identyfikator testu, korzeń, obiekt, adres wirtualny, oczekiwany adres fizyczny, poziom tablicy, zmieniony warunek, oczekiwany kod błędu i wynik.
6. Jeśli jednocześnie występuje kilka błędów, test podstawowy ma wskazywać jeden błąd kontrolowany. Dodatkowe testy kombinowane mogą sprawdzać, czy czytnik pozostaje bezpieczny, ale nie powinny wymagać jednej kolejności zgłaszania błędów, dopóki kontrakt jej nie ustali.
7. Indeksy wpisów muszą wynikać z badanego adresu wirtualnego. Nie wolno „naprawiać” nieprawidłowego indeksu przez odczyt innej strony.

### 27.3. Macierz negatywnych testów strukturalnych

| ID | Mutacja kopii tablic | Miejsce wykrycia | Oczekiwany wynik |
|---|---|---|---|
| STR-01 | Wyzerowanie Present we wpisie PML4 używanym przez obiekt | PML4 | FAIL: brak wpisu |
| STR-02 | Wyzerowanie Present we wpisie PDPT | PDPT | FAIL: brak wpisu |
| STR-03 | Wyzerowanie Present we wpisie PD | PD | FAIL: brak wpisu |
| STR-04 | Wyzerowanie Present we wpisie PT | PT / liść | FAIL: brak mapowania strony |
| STR-05 | Wpis pośredni wskazuje stronę nieosiągalną przez resolver | Poziom wskazujący następną tablicę | FAIL: brak translacji strony tablicy |
| STR-06 | Wpis pośredni wskazuje adres poza dozwoloną pulą | Poziom wskazujący następną tablicę | FAIL: strona poza pulą |
| STR-07 | Adres strony tablicy nie jest wyrównany do 4 KiB | PML4/PDPT/PD | FAIL: błędne wyrównanie |
| STR-08 | Resolver zwraca błąd albo mapuje tylko część wymaganych 4096 bajtów | Przed odczytem tablicy | FAIL: niepełna strona |
| STR-09 | Ustawienie PS na poziomie PDPT | PDPT | FAIL: nieobsługiwany duży liść |
| STR-10 | Ustawienie PS na poziomie PD | PD | FAIL: nieobsługiwany duży liść |
| STR-11 | Ustawienie bitu zarezerwowanego w wpisie pośrednim | Poziom wpisu | FAIL: bit zarezerwowany |
| STR-12 | Ustawienie bitu zarezerwowanego w liściu PT | PT | FAIL: bit zarezerwowany |
| STR-13 | Ustawienie bitu adresu powyżej wykrytej szerokości fizycznej | Dowolny wpis z adresem | FAIL: adres poza MAXPHYADDR |
| STR-14 | Korzeń nie jest wyrównany do 4 KiB | Przed pierwszym odczytem | FAIL: nieprawidłowy korzeń |
| STR-15 | Korzeń leży poza dozwolonym obszarem albo resolverem | Przed pierwszym odczytem | FAIL: korzeń niedostępny |
| STR-16 | Wpis pośredni tworzy powrót do przodka tej samej ścieżki | Podczas przejścia | FAIL: cykl |
| STR-17 | Wpisy różnych gałęzi legalnie współdzielą tę samą stronę tablicy | Kontrola całego grafu | PASS: współdzielenie bez cyklu, jeśli kontrakt na to pozwala |
| STR-18 | Ten sam adres tablicy jest osiągany w sposób tworzący cykl w grafie | Kontrola całego grafu | FAIL: cykl osiągalnych tablic |
| STR-19 | Zmiana wpisu pośredniego na adres strony już użytej jako tablica na innym poziomie, z niezgodną interpretacją | Kontrola struktury | FAIL: niezgodna struktura / cykl lub konflikt poziomów |
| STR-20 | Uszkodzenie strony tablicy powoduje niezgodny indeks albo odczyt poza 512 wpisami | Odczyt wpisu | FAIL: nieprawidłowy indeks; bez odczytu poza stroną |

Test STR-17 wymaga ważnego rozróżnienia: samo współdzielenie strony tablicy przez różne ścieżki nie jest automatycznie cyklem. Czytnik nie może odrzucać poprawnego grafu tylko dlatego, że ta sama strona jest osiągalna z więcej niż jednego miejsca. Musi natomiast wykryć powrót do przodka bieżącej ścieżki oraz niezgodną interpretację poziomu. Kontrakt powinien określić, czy współdzielenie stron przez różne gałęzie jest dopuszczone przez format VGK.

### 27.4. Macierz adresów i kompletności mapowania

| ID | Mutacja lub błąd wejścia | Obiekt / zakres | Oczekiwany wynik |
|---|---|---|---|
| MAP-01 | Usunięcie mapowania pierwszej strony obiektu | Pierwsza strona po zaokrągleniu zakresu | FAIL: brak początku obiektu |
| MAP-02 | Usunięcie mapowania strony środkowej | Wnętrze obiektu | FAIL: luka w zakresie |
| MAP-03 | Usunięcie mapowania ostatniej strony | Ostatnia strona po zaokrągleniu zakresu | FAIL: brak końca obiektu |
| MAP-04 | Zmiana adresu fizycznego liścia na inną stronę | Dowolna strona obiektu | FAIL: niezgodny adres fizyczny |
| MAP-05 | Zmiana adresu wirtualnego w manifeście | Wpis manifestu | FAIL: opis nie odpowiada sprawdzanej mapie |
| MAP-06 | Zmiana oczekiwanego adresu fizycznego w manifeście | Wpis manifestu | FAIL: konflikt opisu z translacją |
| MAP-07 | Zakres kończy się dokładnie na granicy strony | Obiekt testowy | PASS: kontrola nie dodaje niepotrzebnej strony |
| MAP-08 | Obiekt zaczyna się wewnątrz strony i kończy w innej części strony | Pierwsza i ostatnia strona | PASS tylko po sprawdzeniu obu stron |
| MAP-09 | Zakres obejmuje przejście przez granicę indeksu PT/PD/PDPT/PML4 | Strony po obu stronach granicy | PASS dla poprawnych mapowań; FAIL po usunięciu dowolnej strony |
| MAP-10 | Dodanie długości do adresu powoduje przepełnienie | Manifest | FAIL: przepełnienie zakresu |
| MAP-11 | Początek lub koniec zakresu nie jest kanoniczny dla trybu czteropoziomowego | Manifest | FAIL: adres niekanoniczny |
| MAP-12 | Długość obiektu wynosi zero | Manifest | FAIL: pusty zakres |
| MAP-13 | Strona końcowa po zaokrągleniu wykracza poza obsługiwany zakres fizyczny | Manifest / translacja | FAIL: zakres poza limitem |
| MAP-14 | Dwa obiekty opisują ten sam zakres sprzecznymi adresami fizycznymi | Manifest | FAIL: konflikt manifestu |

Zakres częściowo zajmujący stronę musi być sprawdzany po zaokrągleniu początku w dół i końca w górę. Kontrola musi uwzględniać każdą stronę pomiędzy nimi, a nie tylko początek i koniec.

### 27.5. Macierz uprawnień efektywnych

| ID | Mutacja | Klasa obiektu | Oczekiwany wynik |
|---|---|---|---|
| PER-01 | Usunięcie Write z liścia lub poziomu pośredniego | Obiekt wymagający RW | FAIL: brak wymaganego zapisu |
| PER-02 | Dodanie Write do liścia | Obiekt wymagający RO | FAIL: nadmiarowe prawo zapisu |
| PER-03 | Dodanie Write do poziomu pośredniego, który rozszerza prawa ścieżki | Obiekt RO | FAIL, jeżeli efektywne prawa przekraczają manifest |
| PER-04 | Usunięcie NX z liścia | Dane wymagające NX | FAIL: dane stają się wykonywalne |
| PER-05 | Dodanie NX na poziomie pośrednim | Kod wymagający wykonania | FAIL: wykonanie zablokowane na ścieżce |
| PER-06 | Wpis liściowy ma jednocześnie Write i brak NX | Dowolny obiekt | FAIL: W+X |
| PER-07 | Ustawienie U/S w którymkolwiek wpisie ścieżki obiektu jądra | Obiekt supervisor-only | FAIL: niedozwolony dostęp użytkownika |
| PER-08 | Prawa liścia są poprawne, ale prawa efektywne ścieżki są zbyt szerokie | Obiekt RO lub NX | FAIL: nadmiarowe prawa efektywne |
| PER-09 | NX ustawione, ale konfiguracja nie potwierdza obsługi NX lub EFER.NXE | Każdy obiekt zależny od NX | NIEZWERYFIKOWANY albo FAIL konfiguracji; nigdy PASS ochrony NX |
| PER-10 | Konfiguracja wymaga NX, ale CPU nie obsługuje NX | Cały zestaw | FAIL warunku wstępnego |
| PER-11 | Manifest wymaga RW+NX dla puli tablic, a odczyt wykazuje RO albo wykonywalność | Pula tablic | FAIL: prawa niezgodne |
| PER-12 | Manifest wymaga praw kodu RX, a odczyt wykazuje NX lub Write | Segment kodu | FAIL: prawa niezgodne |

Czytnik musi wyliczać prawa efektywne z całej ścieżki. Nie wolno zakładać, że prawidłowy wpis PT wystarcza, jeśli wpis nadrzędny ogranicza dostęp albo rozszerza go ponad wymagania manifestu. Dokładna lista flag dopuszczonych na każdym poziomie musi być zatwierdzona w kontrakcie formatu VGK; test nie może arbitralnie akceptować flag tylko dlatego, że procesor je zna.

### 27.6. Macierz aliasów fizycznych i atrybutów pamięci

| ID | Mutacja | Oczekiwany wynik |
|---|---|---|
| ALS-01 | Ta sama strona fizyczna występuje pod dwoma adresami wirtualnymi z różnymi prawami Write | FAIL: konflikt praw aliasu |
| ALS-02 | Ta sama strona fizyczna jest jednocześnie wykonywalna i zapisywalna przez różne aliasy | FAIL: naruszenie W^X przez alias |
| ALS-03 | Ta sama strona ma różne atrybuty PCD/PWT w aliasach | FAIL: konflikt typu pamięci, jeśli kontrakt zabrania takiej kombinacji |
| ALS-04 | Dwa aliasy mają identyczne prawa i identyczne atrybuty pamięci | PASS, jeśli jawny kontrakt dopuszcza taki alias |
| ALS-05 | Dwa obiekty manifestu nakładają się fizycznie, lecz deklarują różne klasy lub prawa | FAIL: konflikt manifestu / aliasu |
| ALS-06 | Alias wskazuje tę samą stronę, ale poza dozwolonym zakresem obiektów | FAIL: nieautoryzowany alias albo NIEZWERYFIKOWANY, jeśli brak kompletnego skanu |

Samo porównanie praw W/R/X nie wystarcza do zatwierdzenia aliasu. Atrybuty pamięci podręcznej i klasy zwykłej pamięci/MMIO muszą być rozpatrywane zgodnie z osobnym kontraktem. Nie należy automatycznie przenosić zasad zwykłego RAM na framebuffer ani okna MMIO.

### 27.7. Macierz manifestu

| ID | Mutacja manifestu | Oczekiwany wynik |
|---|---|---|
| MAN-01 | Pominięcie obiektu wymaganego do przejścia | FAIL: brak wymaganego obiektu |
| MAN-02 | Pusta nazwa lub brak wymaganego identyfikatora obiektu | FAIL: niekompletny manifest |
| MAN-03 | Długość równa zero | FAIL: pusty zakres |
| MAN-04 | Duplikat tego samego obiektu z identycznymi danymi | FAIL albo jawnie zdefiniowana deduplikacja; polityka musi być ustalona przed implementacją |
| MAN-05 | Duplikat obiektu z różnymi prawami lub adresami | FAIL: konflikt wpisów |
| MAN-06 | Obiekt wymagany w obu korzeniach oznaczony tylko dla jednego | FAIL: niepełny zakres porównania |
| MAN-07 | Wymagane prawa zawierają jednocześnie Write i Execute | FAIL: manifest narusza W^X |
| MAN-08 | Adres lub długość nie pochodzi z dozwolonego źródła builda | FAIL: niewiarygodne pochodzenie danych |
| MAN-09 | Brak symbolu albo segmentu ELF, z którego manifest ma pobrać zakres | NIEZWERYFIKOWANY lub FAIL danych wejściowych; nie wolno zastępować go zgadywaną stałą |
| MAN-10 | Obiekt ma kilka podzakresów o różnych prawach, ale manifest opisuje je jako jeden sprzeczny zakres | FAIL: niejednoznaczne prawa |

Przed implementacją trzeba rozstrzygnąć politykę identycznych duplikatów. Najbezpieczniejszym wariantem jest odrzucanie duplikatów, dopóki jawny kontrakt nie określi kontrolowanej deduplikacji.

### 27.8. Testy pozytywne i kontrolne

Testy negatywne nie mogą być jedyną miarą jakości czytnika. Każda grupa mutacji musi mieć odpowiadający jej zestaw poprawnych przypadków, aby uniknąć czytnika, który odrzuca wszystko.

Minimalny zestaw pozytywny:
1. Poprawny korzeń z pojedynczym mapowaniem 4 KiB.
2. Poprawny zakres wielostronicowy z ciągłymi adresami fizycznymi.
3. Poprawny zakres zaczynający się i kończący wewnątrz stron.
4. Poprawne mapowania przecinające każdą granicę poziomu tablic.
5. Poprawne prawa RX, RW+NX i RO+NX, zgodne z manifestem.
6. Poprawny korzeń z wieloma obiektami i współdzielonymi stronami tablic, jeśli współdzielenie zostanie dopuszczone w kontrakcie.
7. Poprawny alias fizyczny z identycznymi prawami i atrybutami, jeśli aliasy zostaną dopuszczone.
8. Poprawne dwie niezależne struktury korzeni, które mapują ten sam obiekt zgodnie z manifestem.
9. Poprawny przypadek, w którym brak danych o rzeczywistym korzeniu firmware skutkuje NIEZWERYFIKOWANY, a nie fałszywym PASS.
10. Poprawny raport wskazujący osobno wynik walidacji strukturalnej i manifestu.

### 27.9. Podział zestawów testowych i kolejność wdrażania

Testy należy rozdzielić, aby awaria jednej warstwy nie ukrywała błędu innej:

1. **Testy manifestu** — walidują nazwy, zakresy, przepełnienia, kanoniczność, źródła adresów, prawa i duplikaty; nie odczytują tablic.
2. **Testy strukturalne czytnika** — używają syntetycznego korzenia i kontrolowanego resolvera; sprawdzają poziomy, flagi, wyrównanie, pulę, cykle i bezpieczne zakończenie.
3. **Testy translacji pojedynczego obiektu** — przechodzą wszystkie strony zakresu i porównują adresy fizyczne oraz prawa efektywne z manifestem.
4. **Testy dwóch korzeni modelowych** — sprawdzają niezależnie każdy korzeń i porównują oba wyniki z tym samym manifestem.
5. **Integracja z rzeczywistym builderem VGK** — czyta tablice utworzone przez builder i weryfikuje je niezależnym algorytmem; nie zmienia rejestrów CPU.
6. **Integracja z rzeczywistym źródłem korzenia dotychczasowego** — dopiero po określeniu bezpiecznego dostępu i czasu życia tych tablic; model syntetyczny nie może być raportowany jako pomiar firmware.
7. **Test wykonawczy aktywacji CR3** — pozostaje odrębnym projektem wymagającym osobnej zgody, procedury odzyskiwania i testów QEMU/OVMF oraz sprzętowych. Nie jest objęty tym katalogiem.

### 27.10. Kryteria akceptacji katalogu i raportu

Katalog będzie gotowy do implementacji, gdy:
- każdy test ma stabilny identyfikator, pojedynczą mutację bazową i jednoznaczny oczekiwany wynik;
- błędy strukturalne, adresowe, uprawnień, aliasów i manifestu są rozdzielone;
- współdzielenie stron tablic jest odróżnione od cyklu;
- wszystkie poziomy PML4, PDPT, PD i PT są objęte testami;
- sprawdzane są pierwsza, środkowa i ostatnia strona zakresu;
- testy pozytywne potwierdzają akceptację poprawnych mapowań;
- testy działają na kopiach i nie zapisują CR3 ani rejestrów kontrolnych;
- raport odróżnia PASS, FAIL i NIEZWERYFIKOWANY oraz wskazuje korzeń, obiekt, adres i poziom;
- nie ma niejawnych założeń co do MAXPHYADDR, NXE, cache, aliasów i pochodzenia manifestu.

**Status:** katalog testów negatywnych i pozytywnych — projekt dokumentacyjny, niezaimplementowany. Nie zmieniono kodu ani testów. Nie uruchamiano kompilacji, testów, CI, QEMU ani prób na sprzęcie. Nie aktywowano i nie przełączano CR3.

### 27.11. Kontrola zgodności dokumentacyjnej

Zmiana rozwija wyłącznie dokumentację audytu i opisuje przyszłe testy odporności czytnika. Nie zmienia zachowania buildera, nie rozszerza obsługiwanych poziomów ani flag, nie uznaje ochrony pamięci za aktywną i nie daje zgody na przełączenie CR3.

**Punkty merytorycznie powiązane:** kontrola dotyczy roboczo wymagań mapowania, ochrony i izolacji pamięci, integralności danych, walidacji przed użyciem oraz bezpiecznego odrzucania nieprawidłowych operacji. Numery aneksu rekonstrukcyjnego 1–59 pozostają niepotwierdzone jako oryginalne numery punktów nadrzędnych; nie przypisuje się im statusu zatwierdzonych oryginałów.

**Punkty niezmieniane:** pozostałe wymagania dokumentu nadrzędnego, w tym potwierdzone tytuły punktów 60 i 61 oraz zachowany zakres punktu 65, nie są zmieniane przez ten rozdział. Kontrola zgodności jest dokumentacyjna i nie stanowi dowodu pełnej zgodności implementacji całego VGK.

**Wynik:** w zakresie tej zmiany nie wprowadzono konfliktu z udokumentowanymi ograniczeniami projektu. Pełna zgodność systemu z całym dokumentem głównym pozostaje niepotwierdzona.

## 28. Kontrakt kodów błędów i raportowania niezależnego czytnika

### 28.1. Oddzielenie wyników buildera od wyników czytnika

Aktualny interfejs `include/vgk_paging.h` definiuje wynik operacji buildera `VGK_PAGING_RESULT`: OK, INVALID_ARGUMENT, BAD_ADDRESS, UNSUPPORTED, NO_MEMORY i ALREADY_MAPPED. Są to wyniki tworzenia lub modyfikowania nieaktywnego zestawu tablic. Nie opisują wszystkich możliwych błędów odczytu i walidacji istniejących wpisów.

Przyszły niezależny czytnik musi mieć osobną przestrzeń kodów wynikowych. Nie wolno:
- zmieniać znaczenia istniejących wartości `VGK_PAGING_RESULT`;
- używać ogólnego `VGK_PAGING_UNSUPPORTED` jako zamiennika każdego błędu czytnika;
- uznawać `VGK_PAGING_OK` za dowód, że wynikowe tablice są poprawne;
- uzależniać niezależnego czytnika od prywatnych funkcji lub wewnętrznych statusów buildera.

Wartości i nazwy poniżej są projektem kontraktu. Nie są jeszcze typem C ani gotowym API.

### 28.2. Zasady kodowania błędów

Każdy wynik walidacji ma zawierać:
1. ogólny rezultat: PASS, FAIL albo NIEZWERYFIKOWANY;
2. stabilny kod przyczyny z poniższego katalogu;
3. etap kontroli: konfiguracja, manifest, korzeń, struktura, translacja, prawa, aliasy lub porównanie korzeni;
4. poziom tablicy: brak poziomu, PML4, PDPT, PD albo PT;
5. identyfikator korzenia i obiektu, jeśli są znane;
6. badany adres wirtualny oraz oczekiwany i rzeczywisty adres fizyczny, jeżeli ich odczyt był bezpieczny;
7. numer strony w zakresie obiektu albo indeks elementu manifestu;
8. krótki opis oczekiwania i zaobserwowanego stanu.

Kod błędu ma być stabilnym identyfikatorem maszynowym. Tekst opisu może być tłumaczony na język użytkownika, ale nie może być jedynym nośnikiem znaczenia błędu.

### 28.3. Katalog kodów błędów — warunki wejściowe i resolver

| Kod projektowy | Znaczenie | Kiedy zgłosić |
|---|---|---|
| CFG-001 | Nieprawidłowa konfiguracja walidacji | Brak wymaganych parametrów lub sprzeczna konfiguracja |
| CFG-002 | Nieznana szerokość adresu fizycznego | Brak wiarygodnego MAXPHYADDR |
| CFG-003 | Brak potwierdzenia obsługi NX | Nie wiadomo, czy CPU obsługuje NX |
| CFG-004 | Brak potwierdzenia aktywnego NXE | Nie można potwierdzić EFER.NXE, a wynik ma oceniać ochronę NX |
| CFG-005 | Nieobsługiwany format tablic | Format wykracza poza jawny kontrakt czytnika |
| RES-001 | Nieprawidłowy adres korzenia | Korzeń nie jest wyrównany lub ma niedozwolony adres |
| RES-002 | Korzeń poza dozwolonym obszarem | Cała strona korzenia nie należy do zatwierdzonego zakresu |
| RES-003 | Resolver nie znalazł strony | Brak odwzorowania adresu fizycznego na stronę testową |
| RES-004 | Resolver zwrócił niepełny zakres | Nie można bezpiecznie uzyskać całych 4096 bajtów |
| RES-005 | Niespójny resolver | Ten sam adres fizyczny daje sprzeczne wyniki w ramach jednego przebiegu |

Brak danych o CPU lub resolverze nie może być przedstawiany jako poprawność mapowania. Jeżeli nie da się rozstrzygnąć warunku zależnego od NXE lub MAXPHYADDR, wynik całej zależnej kontroli ma być NIEZWERYFIKOWANY, chyba że stwierdzono już niezależny, jednoznaczny błąd.

### 28.4. Katalog kodów błędów — struktura tablic

| Kod projektowy | Znaczenie | Kiedy zgłosić |
|---|---|---|
| STR-001 | Brak wpisu Present | Wymagany wpis poziomu nie jest obecny |
| STR-002 | Błędne wyrównanie strony tablicy | Adres następnej tablicy nie jest wyrównany do 4 KiB |
| STR-003 | Adres tablicy poza pulą | Strona nie mieści się w zatwierdzonym obszarze |
| STR-004 | Niedozwolony bit wpisu | Wpis ustawia flagę nieobjętą kontraktem |
| STR-005 | Bit zarezerwowany ustawiony | Wpis narusza ograniczenia architektury lub wykrytej szerokości |
| STR-006 | Adres fizyczny przekracza MAXPHYADDR | Ustawione są niedozwolone bity adresu |
| STR-007 | Nieobsługiwany duży wpis | PS ustawiono w miejscu, w którym kontrakt wymaga tablicy niższego poziomu |
| STR-008 | Cykl w ścieżce tablic | Przejście wraca do strony będącej przodkiem bieżącej ścieżki |
| STR-009 | Niezgodny poziom współdzielonej tablicy | Ta sama strona jest interpretowana w sposób sprzeczny z poziomem grafu |
| STR-010 | Nieprawidłowy indeks wpisu | Indeks nie mieści się w 512 wpisach strony |
| STR-011 | Niebezpieczny lub niekompletny odczyt strony | Nie można odczytać całej strony w granicach resolvera |
| STR-012 | Uszkodzona struktura osiągalnego wpisu | Skan strukturalny wykrył wpis sprzeczny z formatem |

Współdzielenie strony tablic przez różne gałęzie nie powinno samo w sobie powodować STR-008. Kod cyklu dotyczy powrotu do przodka bieżącej ścieżki. Zasady dopuszczania współdzielenia między gałęziami i kod STR-009 wymagają jawnego kontraktu.

### 28.5. Katalog kodów błędów — zakres, translacja i prawa

| Kod projektowy | Znaczenie | Kiedy zgłosić |
|---|---|---|
| RNG-001 | Niekanoniczny adres wirtualny | Adres nie jest kanoniczny dla obsługiwanego trybu |
| RNG-002 | Przepełnienie zakresu | Obliczenie końca zakresu przekracza typ |
| RNG-003 | Pusty zakres | Długość obiektu wynosi zero |
| RNG-004 | Brak strony w zakresie | Nie ma mapowania jednej z wymaganych stron |
| RNG-005 | Nieciągłość zakresu | Zakres wymagający ciągłości zawiera lukę |
| MAP-001 | Niezgodny adres fizyczny | Translacja nie wskazuje oczekiwanej strony |
| MAP-002 | Nieprawidłowa translacja | Nie można wyznaczyć poprawnego wyniku przejścia |
| MAP-003 | Sprzeczne mapowania korzeni | Korzenie nie spełniają wspólnego manifestu |
| PER-001 | Brak wymaganego zapisu | Obiekt RW jest efektywnie tylko do odczytu |
| PER-002 | Nadmiarowe prawo zapisu | Obiekt RO jest efektywnie zapisywalny |
| PER-003 | Brak wymaganej ochrony NX | Dane wymagające NX są wykonywalne |
| PER-004 | Wykonanie zablokowane | Kod wymagający wykonania ma efektywne NX |
| PER-005 | Naruszenie W^X | Strona jest jednocześnie zapisywalna i wykonywalna |
| PER-006 | Niedozwolony dostęp użytkownika | U/S dopuszcza dostęp użytkownika do obiektu supervisor-only |
| PER-007 | Nie można potwierdzić ochrony NX | Stan NXE lub obsługa NX nie są potwierdzone |
| PER-008 | Prawa efektywne niezgodne z manifestem | Łączne prawa całej ścieżki różnią się od wymaganych |

Kody PER-001–PER-008 muszą opisywać prawa efektywne całej ścieżki. Nie wolno zgłaszać poprawności tylko na podstawie flag liścia PT. Jeżeli jednocześnie występuje brak Present, czytnik najpierw zgłasza błąd strukturalny i nie wylicza praw dla nieistniejącego mapowania.

### 28.6. Katalog kodów błędów — manifest, aliasy i raport

| Kod projektowy | Znaczenie | Kiedy zgłosić |
|---|---|---|
| MAN-001 | Brak wymaganego obiektu | Manifest pomija obiekt niezbędny do przejścia |
| MAN-002 | Niekompletny wpis manifestu | Brakuje nazwy, zakresu lub wymaganych praw |
| MAN-003 | Duplikat wpisu | Identyfikator obiektu występuje więcej niż raz w niedozwolony sposób |
| MAN-004 | Konflikt wpisów manifestu | Duplikaty lub nakładające się opisy są sprzeczne |
| MAN-005 | Niewiarygodne źródło zakresu | Adresy nie pochodzą z zatwierdzonego źródła builda |
| MAN-006 | Nieprawidłowe wymagane prawa | Manifest zawiera niedozwoloną kombinację praw |
| ALS-001 | Konflikt praw aliasu fizycznego | Ta sama strona ma sprzeczne prawa przez różne aliasy |
| ALS-002 | Konflikt W^X przez alias | Jeden alias pozwala pisać, a inny wykonywać |
| ALS-003 | Konflikt atrybutów pamięci aliasu | Aliasy mają sprzeczne atrybuty cache lub klasy pamięci |
| ALS-004 | Alias poza dozwolonym zakresem | Wykryto alias nieobjęty zatwierdzonym opisem |
| CMP-001 | Brak wyniku dla korzenia | Jeden z wymaganych korzeni nie został zweryfikowany |
| CMP-002 | Niezgodność obiektu między korzeniami | Jeden z korzeni nie spełnia manifestu |
| RPT-001 | Niekompletny raport | Brakuje wymaganych pól diagnostycznych |
| RPT-002 | Sprzeczny status raportu | Raport oznacza PASS mimo błędu lub braku wymaganych danych |

Lista jest katalogiem identyfikatorów projektowych, nie gotową numeracją ABI. Przed implementacją należy zatwierdzić dokładną listę, reguły rozszerzeń i sposób zachowania zgodności wstecznej.

### 28.7. Priorytet błędów i bezpieczne zakończenie

Czytnik powinien stosować następującą kolejność zależności:
1. sprawdzenie parametrów i konfiguracji;
2. sprawdzenie korzenia i dostępności strony przez resolver;
3. sprawdzenie wpisu bieżącego poziomu przed użyciem jego adresu;
4. dopiero potem rozwiązanie adresu i odczyt następnej strony;
5. po uzyskaniu kompletnej ścieżki — obliczenie translacji i praw efektywnych;
6. na końcu — porównanie z manifestem i innymi korzeniami.

Nie należy ustanawiać jednej globalnej kolejności wszystkich kodów, jeżeli błędy są niezależne. Należy natomiast zagwarantować, że błąd bezpieczeństwa odczytu zatrzymuje dalsze dereferencje. Raport może zawierać dodatkowe błędy znalezione w innych, bezpiecznie dostępnych gałęziach, ale nie może kontynuować przez uszkodzony wskaźnik.

Jeżeli walidacja strukturalna i manifestowa są oddzielnymi etapami, raport powinien zachować oba wyniki. PASS dla manifestu nie może maskować FAIL struktury; PASS struktury nie może maskować brakującego obiektu.

### 28.8. Format pojedynczego raportu

Każdy raport powinien zawierać co najmniej następujące pola logiczne:
- identyfikator przebiegu;
- wersję kontraktu czytnika;
- źródło korzenia: model testowy, builder VGK lub rzeczywiste źródło firmware;
- status źródła: dostępny, modelowy, niedostępny lub niezweryfikowany;
- identyfikator obiektu i zakres wirtualny;
- oczekiwane prawa oraz rzeczywiste prawa efektywne, jeżeli zostały bezpiecznie obliczone;
- oczekiwany i rzeczywisty adres fizyczny, jeżeli są znane;
- poziom tablicy i indeks wpisu;
- kod błędu oraz krótki opis;
- status PASS/FAIL/NIEZWERYFIKOWANY;
- informację, czy wynik pochodzi z testu pozytywnego, negatywnego, manifestu, czy porównania korzeni.

Adresy fizyczne i wirtualne w raporcie muszą być wartościami z kontrolowanego środowiska testowego. Nie należy dołączać nieograniczonego zrzutu pamięci ani zawartości stron tablic. Raport ma wskazywać lokalizację problemu, nie publikować niepotrzebnych danych pamięci.

### 28.9. Reguły statusu całego przebiegu

Status całego przebiegu ustala się następująco:
- **FAIL**, jeśli co najmniej jeden wymagany warunek został jednoznacznie naruszony;
- **NIEZWERYFIKOWANY**, jeśli nie stwierdzono FAIL, ale brakuje choć jednego wymaganego źródła, konfiguracji lub wyniku;
- **PASS**, wyłącznie gdy wszystkie wymagane kontrole zakończyły się powodzeniem, wszystkie wymagane obiekty i korzenie zostały sprawdzone, a żaden warunek nie pozostał nierozstrzygnięty.

FAIL ma pierwszeństwo przed NIEZWERYFIKOWANY, ponieważ znany błąd nie może zostać ukryty przez brak innych danych. W raporcie należy mimo to pokazać także braki weryfikacji.

### 28.10. Kryteria akceptacji kontraktu raportowania

Kontrakt będzie gotowy do implementacji, gdy:
- kody buildera i czytnika są odrębne;
- każdy kod ma stabilne znaczenie i warunek użycia;
- błąd resolvera zatrzymuje dereferencję;
- brak danych CPU lub firmware nie jest raportowany jako PASS;
- prawa są raportowane jako efektywne prawa całej ścieżki;
- raport odróżnia modelowy korzeń od rzeczywistego korzenia firmware;
- PASS, FAIL i NIEZWERYFIKOWANY są wyliczane według reguł z 28.9;
- raport wskazuje obiekt, zakres, korzeń, poziom i przyczynę;
- testy rozdzielają błąd czytnika od błędu wejściowego i błędu manifestu.

**Status:** projekt katalogu kodów i formatu raportu; nie zaimplementowano API, nie dodano kodu ani testów. Nie uruchamiano kompilacji, testów, CI, QEMU ani prób na sprzęcie. CR3 pozostaje poza zakresem tej zmiany.

### 28.11. Kontrola zgodności dokumentacyjnej

Rozdział porządkuje przyszłe raportowanie błędów i nie zmienia zachowania buildera ani jądra. Zachowuje dotychczasowe kody `VGK_PAGING_RESULT` bez zmiany ich znaczenia i wymaga niezależnej przestrzeni kodów dla czytnika. Nie przyznaje statusu PASS żadnemu nieuruchomionemu testowi i nie upoważnia do aktywacji tablic.

**Punkty merytorycznie powiązane:** roboczo bezpieczeństwo pamięci, walidacja wejścia przed użyciem, integralność struktur, kontrola uprawnień, diagnostyka i bezpieczne odrzucanie błędnych operacji. Numery aneksu rekonstrukcyjnego 1–59 nie są przedstawiane jako potwierdzone oryginalne numery punktów nadrzędnych.

**Punkty niezmieniane:** rozdział nie zmienia zatwierdzonych zakresów punktów 60, 61 i 65 ani pozostałych wymagań dokumentu głównego. Nie deklaruje pełnej zgodności całej implementacji VGK z dokumentem nadrzędnym.

**Wynik:** w granicach tej zmiany dokumentacyjnej nie stwierdzono konfliktu z udokumentowanym ograniczeniem nieaktywnego CR3. Pełna zgodność systemu pozostaje niepotwierdzona.



## 29. Niezależna kontrola kompletności obiektów pamięci przed przyszłym przełączeniem korzenia

### 29.1. Cel i granice

Celem jest określenie, jakie obiekty muszą być dostępne przed, w trakcie i po ewentualnym przyszłym przełączeniu CR3, oraz jak niezależnie sprawdzić ich obecność i prawa w korzeniu bieżącym i docelowym.

Ten rozdział rozwija inwentarz z rozdziału 23 oraz specyfikację testu dwóch korzeni z rozdziału 25. Nie stwierdza, że wszystkie wymienione obiekty są już mapowane w obu korzeniach. Nie wprowadza aktywacji CR3, nie zmienia kodu i nie tworzy gotowego API.

Kontrole należy rozdzielić na cztery niezależne wyniki:
1. **kompletność manifestu** — czy lista wymaganych obiektów i ich źródeł jest pełna i spójna;
2. **kompletność zakresów** — czy każdy obiekt ma prawidłowy, niepusty i bezpiecznie wyliczony zakres;
3. **weryfikacja rzeczywistych tablic** — czy wskazany korzeń faktycznie mapuje wymagane strony i nadaje im właściwe prawa;
4. **gotowość do aktywacji** — osobna, przyszła bramka obejmująca również stan CPU, kod przejścia, stos, obsługę wyjątków i politykę TLB.

PASS na wcześniejszym etapie nie oznacza PASS na etapach późniejszych. W szczególności poprawny manifest nie dowodzi, że mapowania istnieją, a poprawne mapowania nie upoważniają do zapisania CR3.

### 29.2. Ustalenia źródłowe z badanego kodu

W badanej gałęzi potwierdzono następujące źródła obiektów i metadanych:

- `VGK_BOOT_INFO` opisuje segmenty jądra ELF, mapę pamięci, pulę tablic stron, framebuffer, RSDP i znormalizowane dane PCI. Struktura jest statycznym obiektem ładowacza UEFI.
- Ładowacz tworzy znormalizowaną mapę pamięci w statycznej tablicy `vgk_memory_map`, a przed `ExitBootServices` ponownie pobiera mapę i jej klucz.
- Pula tablic stron jest przydzielana przed `ExitBootServices`; jej adres i liczba stron są przekazywane w `VGK_BOOT_INFO`.
- Segmenty ELF są opisywane przez `kernel_segments[]`, z osobnymi flagami odczytu, zapisu i wykonania. Walidator odrzuca segment W+X.
- Punkt wejścia jądra ustanawia prywatny stos startowy. Badany kod jądra przechowuje w BSS obiekty GDT, TSS, IDT i IDTR.
- Stosy IST1–IST4 są statycznymi obszarami BSS, każdy o rozmiarze 16 KiB i wyrównaniu do strony. Ich przeznaczenie obejmuje #DF, NMI, #MC i #PF.
- `boot/exception_stubs.S` zawiera kod stubów wyjątków. Komentarze wskazują, że nie wszystkie ścieżki są jeszcze podłączone do aktywnej IDT.
- Zwykła ścieżka jądra przygotowuje część struktur deskryptorowych, ale nie wykonuje `LGDT`, `LTR` ani `LIDT`. Nie wolno więc traktować ich jako aktywnych tylko dlatego, że istnieją w pamięci.
- Przed `ExitBootServices` ładowacz korzysta z buforów i usług firmware. Po pomyślnym wyjściu nie może polegać na wskaźnikach do usług, protokołów ani uchwytów UEFI.

Powyższe ustalenia identyfikują źródła obiektów. Nie stanowią pomiaru rzeczywistych mapowań bieżącego korzenia firmware ani potwierdzenia, że każdy zakres jest już kompletnie mapowany w korzeniu docelowym VGK.

### 29.3. Wymagany format wpisu manifestu

Każdy wpis manifestu powinien zawierać co najmniej:

| Pole | Znaczenie i reguła |
|---|---|
| `object_id` | Stabilny, unikalny identyfikator obiektu. |
| `object_class` | Klasa: kod, dane, stos, protokół, mapa, tablice, deskryptory, wyjątki, urządzenie lub diagnostyka. |
| `source_kind` | Źródło zakresu: ELF/linker, symbol, `VGK_BOOT_INFO`, mapa pamięci, alokator, deskryptor CPU lub jawny opis. |
| `source_id` | Nazwa symbolu, segmentu, pola protokołu albo identyfikator alokacji, z którego pochodzi zakres. |
| `virtual_base` | Początkowy adres wirtualny; brak wiarygodnej wartości oznacza NIEZWERYFIKOWANY. |
| `physical_base` | Początkowy adres fizyczny; nie wolno wyprowadzać go z VA bez dowodu mapowania. |
| `byte_length` | Rzeczywista długość obiektu w bajtach, większa od zera. |
| `page_count` | Liczba stron obejmujących pełny zakres po bezpiecznym zaokrągleniu. |
| `required_permissions` | Wymagane efektywne prawa: R/W/X oraz U/S; W+X jest zabronione. |
| `memory_class` | RAM jądra, RAM ładowacza, pula tablic, firmware, ACPI, MMIO, framebuffer lub inna jawnie zatwierdzona klasa. |
| `cache_policy` | Wymagana polityka pamięci podręcznej, jeśli ma zastosowanie. |
| `source_evidence` | Referencja do artefaktu builda, symboli, protokołu lub pomiaru; sama nazwa nie jest dowodem. |
| `criticality` | Krytyczny dla przejścia, wymagany po starcie, opcjonalny albo diagnostyczny. |
| `lifetime_phase` | Faza życia: przed ExitBootServices, po ExitBootServices, podczas przejścia, po przejściu lub długotrwała. |
| `required_in_old_root` | Czy obiekt musi być dostępny w korzeniu bieżącym. |
| `required_in_new_root` | Czy obiekt musi być dostępny w korzeniu docelowym. |
| `same_va_in_both_roots` | Czy ten sam adres wirtualny musi wskazywać ten sam obiekt w obu korzeniach. |
| `contiguity_required` | Czy zakres musi być ciągły w VA, PA, czy w obu przestrzeniach; nie wolno domyślnie utożsamiać tych wymagań. |
| `guard_policy` | Wymagane strony ochronne lub jawne stwierdzenie, że nie są jeszcze wdrożone. |
| `verification_status` | PASS, FAIL albo NIEZWERYFIKOWANY dla konkretnej kontroli i konkretnego korzenia. |
| `verification_source` | Czy wynik pochodzi z modelu, buildera, niezależnego czytnika, firmware czy testu sprzętowego. |
| `notes` | Ograniczenia i zależności, bez zastępowania nimi pól maszynowych. |

Manifest musi przechowywać długość bajtową i liczbę stron jako odrębne wartości. Ostatnia strona może zawierać bajty spoza logicznej długości obiektu; walidator musi jednak sprawdzić cały zakres stron, prawa sąsiednich obiektów i brak niezamierzonego współdzielenia strony.

Każde pole adresowe musi mieć jawnie określoną przestrzeń adresową. Adres symbolu linkera, adres wirtualny, adres fizyczny i wskaźnik używany przez testowy resolver nie są zamienne.

### 29.4. Minimalny inwentarz obiektów

Poniższa tabela jest wymaganym szkieletem manifestu. Konkretne adresy i rozmiary muszą być pobierane z artefaktów właściwego wydania lub wiarygodnych danych startowych. Nie wolno wpisywać przykładowych adresów jako wartości rzeczywistych.

| Identyfikator | Obiekt i źródło zakresu | Wymagane prawa / klasa | Wymaganie dla korzeni |
|---|---|---|---|
| `KERNEL.TEXT.*` | Każdy wykonywalny segment ELF; `VGK_BOOT_INFO.kernel_segments[]` i artefakt ELF | R-X, RAM jądra | W obu korzeniach podczas przejścia; identyczny VA, jeśli kod jest wykonywany przed i po zmianie |
| `KERNEL.RODATA.*` | Każdy segment tylko do odczytu ELF | R-O, NX, RAM jądra | W obu, jeżeli jest używany w ścieżce przejścia |
| `KERNEL.DATA.*` | Każdy segment danych ELF | R-W, NX, RAM jądra | W obu, jeśli kod przejścia lub obsługa błędu korzysta z tych danych |
| `KERNEL.BSS.*` | BSS w segmentach ELF, symbole i mapa linkera | R-W, NX, RAM jądra | W obu dla aktywnych obiektów; nie zakładać, że BSS jest osobnym segmentem |
| `KERNEL.ENTRY` | Adres wejścia przekazany w protokole i planie ELF | R-X | W obu do chwili zakończenia wejścia; zgodność z wykonywalnym segmentem obowiązkowa |
| `KERNEL.STACK` | `vgk_boot_stack`, `vgk_boot_stack_top`, mapa linkera | R-W, NX, RAM jądra | W obu przez cały kod wykonywany na tym stosie; ciągłość VA wymagana |
| `BOOT.INFO` | Obiekt `boot_info` / adres przekazany w RDI | R-O po przekazaniu, NX, RAM ładowacza/boot | W obu do zakończenia ostatniego odczytu; nie może zniknąć w trakcie przejścia |
| `BOOT.MEMORY_MAP` | `memory_map_address`, `memory_map_size` | R-O, NX, RAM ładowacza/boot | W obu, dopóki jądro lub przejście odczytuje mapę; pełny zakres wszystkich wpisów |
| `BOOT.PAGE_TABLE_POOL` | `page_table_pool_base`, `page_table_pool_pages` | R-W, NX, RAM zarezerwowany | W korzeniu, w którym builder lub czytnik używa puli; w obu, jeśli jest dotykana podczas przejścia |
| `CPU.GDT` | Symbol obiektu GDT i limit GDTR | R-O po zbudowaniu, NX, RAM jądra | W korzeniu, w którym może nastąpić lub trwać użycie GDT; oba przy zmianie w trakcie przejścia |
| `CPU.GDTR` | Obiekt wskaźnika GDTR i jego zakres | R-O, NX, RAM jądra | W korzeniu, w którym wykonywana jest instrukcja ładowania GDT |
| `CPU.IDT` | Tablica 256 bram IDT | R-O po zbudowaniu, NX, RAM jądra | W korzeniu aktywnej IDT; przy przejściu musi pozostać dostępna bez przerwy |
| `CPU.IDTR` | Obiekt IDTR i limit tablicy | R-O, NX, RAM jądra | Jak dla IDT; pełny zakres limitu musi być mapowany |
| `CPU.TSS` | Obiekt TSS i deskryptor TSS w GDT | R-W podczas inicjalizacji, później według użycia, NX | W korzeniu, w którym TSS jest załadowany i używany |
| `CPU.IST1`–`CPU.IST4` | Cztery obszary BSS, po 16 KiB według obecnego nagłówka | R-W, NX, RAM jądra | W każdym korzeniu, w którym aktywna IDT może skierować wyjątek na dany IST |
| `EXC.STUBS` | Zakresy kodu z `boot/exception_stubs.S` i symbole linkera | R-X, RAM jądra | W każdym korzeniu, w którym odpowiadające im bramki IDT mogą zostać wywołane |
| `EXC.DISPATCH` | Funkcje i dane wywoływane przez stuby | R-X dla kodu; R-W/NX dla danych | W każdym korzeniu obsługującym dany wyjątek |
| `EXC.STACKS` | Stosy używane przez ścieżki wyjątków poza IST, jeśli istnieją | R-W, NX | W każdym korzeniu, w którym ścieżka może z nich korzystać |
| `TRANSITION.CODE` | Przyszły, jawnie oznaczony stub przełączenia CR3 | R-X | Obowiązkowo w obu korzeniach pod tym samym VA przez cały moment przełączenia |
| `TRANSITION.STACK` | Stos używany przez stub przejścia | R-W, NX | Obowiązkowo w obu pod tym samym VA; pełny stos i obszar zapasowy |
| `TRANSITION.DATA` | Deskryptor przejścia, parametry CR3 i tymczasowe dane | R-O lub R-W zależnie od fazy, NX | W obu, jeżeli są odczytywane po zmianie CR3 |
| `FAULT.PATH` | Kod, dane i stos awaryjnego zatrzymania/raportowania | R-X dla kodu; R-W/NX dla danych i stosu | W obu korzeniach aż do osiągnięcia bezpiecznego stanu |
| `ACPI.RSDP` | Adres RSDP z protokołu startowego | R-O, NX, ACPI/firmware | W korzeniu, w którym następuje odczyt; nie jest automatycznie wymagany po zakończeniu parsowania |
| `ACPI.TABLES` | Tabele ACPI faktycznie używane przez jądro | R-O, NX, ACPI/firmware | Zależnie od czasu życia parsera i późniejszego użycia |
| `DEVICE.MMIO.*` | Zweryfikowane okna MMIO, np. APIC | R-W, NX, MMIO, zatwierdzona polityka UC | W korzeniu, w którym następuje dostęp do urządzenia; samo przygotowanie mapy nie oznacza dostępu |
| `FRAMEBUFFER` | Zakres i parametry framebufferu z protokołu | R-W, NX, MMIO/UC lub zatwierdzona klasa | Tylko jeśli ścieżka przejścia lub diagnostyka rzeczywiście z niego korzysta |
| `UEFI.RUNTIME.*` | Wyłącznie usługi runtime, jeśli VGK zdecyduje się z nich korzystać | Zależne od jawnego kontraktu UEFI | Nie zakładać, że wszystkie usługi UEFI są potrzebne ani że boot services pozostają dostępne |
| `DIAG.SERIAL.*` | Kod i dane wyjścia diagnostycznego, jeśli są używane w ścieżce awaryjnej | R-X dla kodu; właściwe prawa danych/MMIO | W obu tylko wtedy, gdy raportowanie ma działać podczas i po przejściu |

Tabela nie oznacza, że każdy opcjonalny obiekt, taki jak framebuffer lub ACPI, musi być mapowany zawsze. Wymaganie wynika z zależności konkretnej ścieżki wykonania. Manifest musi oznaczyć obiekt opcjonalny jako niewymagany tylko wtedy, gdy udokumentowano, że dana ścieżka nie może go użyć.

### 29.5. Macierz dwóch korzeni

Walidator ma rozpatrywać dwa odrębne korzenie:

- **OLD** — korzeń rzeczywiście aktywny przed przełączeniem. Może pochodzić ze środowiska firmware lub wcześniejszego etapu VGK. Jego rzeczywista zawartość nie jest znana tylko dlatego, że procesor wykonuje kod.
- **NEW** — korzeń docelowy zbudowany przez VGK, który ma zostać zweryfikowany przed ewentualną aktywacją.

Dla każdego obiektu manifest określa wymaganie niezależnie:

| Wymaganie | OLD | NEW | Reguła |
|---|---|---|---|
| Obiekt używany przed zapisem CR3 | Wymagany | Nie zawsze | OLD musi mapować go przez cały czas użycia |
| Kod/stos stubu przejścia | Wymagany | Wymagany | Ten sam VA i zgodne prawa w obu korzeniach |
| Dane odczytywane po zapisie CR3 | Wymagany, jeśli odczyt zaczyna się przed zmianą | Wymagany | Żadna instrukcja po zmianie nie może odwołać się do nieobecnego obiektu |
| Aktywna IDT/TSS/IST | Wymagany, jeśli wyjątek może wystąpić przed zmianą | Wymagany, jeśli wyjątek może wystąpić po zmianie | Należy uwzględnić NMI i #MC; samo wyłączenie przerwań maskowalnych nie wystarcza |
| Obiekt używany wyłącznie po przejściu | Nie zawsze | Wymagany | OLD może go nie zawierać |
| Obiekt nieużywany w danej konfiguracji | Nie | Nie | Wyłączenie musi być udowodnione konfiguracją i grafem zależności |

Weryfikator nie może automatycznie uznać OLD za zweryfikowany. Jeżeli nie ma bezpiecznego, wiarygodnego źródła umożliwiającego odczyt aktywnych tablic firmware, wynik dla OLD pozostaje NIEZWERYFIKOWANY. Zrzut stanu CR3 lub sam odczyt rejestrów kontrolnych nie dowodzi kompletności mapowań.

Test modelowy może używać sztucznego korzenia OLD, lecz musi oznaczyć go jako `MODEL`, a nie `FIRMWARE`. Wyniku testu modelowego nie wolno przedstawiać jako pomiaru rzeczywistego komputera.

### 29.6. Zasady ciągłości i praw

Dla każdego obiektu należy określić, czy wymaga:
- ciągłości logicznego zakresu VA;
- ciągłości zakresu PA;
- zgodności VA→PA w obu korzeniach;
- identycznych praw w obu korzeniach;
- jedynie dostępności wszystkich stron, bez ciągłości PA.

Minimalne reguły bezpieczeństwa:

1. Kod wykonywany bezpośrednio po zapisie CR3 musi mieć mapowanie wykonywalne pod adresem, z którego procesor kontynuuje wykonanie.
2. Stos musi być mapowany jako RW+NX w całym zakresie, którego może dotknąć aktywna ścieżka; jego VA i położenie wskaźnika stosu muszą pozostać poprawne.
3. Dane, deskryptory i struktury wyjątków muszą być dostępne w momencie ich użycia, z prawami zgodnymi z ich rolą.
4. Strony kodu nie mogą być zapisywalne; strony danych i stosów nie mogą być wykonywalne. W+X jest niedozwolone również wtedy, gdy wynika z aliasów.
5. Obiekty wymagające identycznego VA w obu korzeniach muszą wskazywać oczekiwany PA w obu, a nie tylko mieć podobny zakres liczbowy.
6. Wpisy nadrzędne tablic mogą ograniczać prawa liścia. Weryfikator musi oceniać prawa efektywne całej ścieżki, nie tylko flagę końcowego wpisu.
7. Zakresy muszą być sprawdzone pod kątem przepełnienia, kanoniczności, MAXPHYADDR, wyrównania, nakładania i niezamierzonych aliasów.
8. Stos IST musi obejmować wszystkie strony, których może użyć procesor i procedura obsługi; końcówki stosu i ewentualne strony ochronne wymagają osobnego kontraktu.
9. Współdzielenie fizycznych stron między obiektami jest dozwolone wyłącznie wtedy, gdy manifest jawnie opisuje wspólny obiekt i prawa nie są sprzeczne.
10. Obiekty MMIO i framebuffer wymagają osobnej klasyfikacji oraz zgodnej polityki cache. Nie wolno traktować ich jak zwykłego RAM.

### 29.7. Zależności i kolejność kontroli

Kompletność obiektów nie może być oceniana przez samodzielne sprawdzenie listy nazw. Wymagany jest graf zależności:

- punkt wejścia → kod wykonywany → dane i stałe używane przez kod;
- kod przejścia → stos przejścia → deskryptor nowego korzenia;
- aktywna IDT → tablica IDT → bramki → stuby → procedury → dane i stosy;
- TSS → deskryptor TSS w GDT → obiekty IST → zakresy stosów;
- diagnostyka awaryjna → kod raportowania → dane → urządzenie/port, jeśli jest używany;
- builder → pula tablic → dane wejściowe buildera → protokół i mapa pamięci.

Walidator powinien wykonać kontrole w kolejności:
1. walidacja wersji manifestu i kompletności pól;
2. sprawdzenie unikalności identyfikatorów oraz poprawności źródeł;
3. sprawdzenie arytmetyki zakresów i liczby stron;
4. sprawdzenie kolizji, nakładania i aliasów;
5. rozwinięcie zależności kodu, stosów, wyjątków i danych;
6. weryfikacja mapowań OLD;
7. weryfikacja mapowań NEW;
8. porównanie wymagań obu korzeni;
9. raport końcowy z rozdzieleniem statusu manifestu, każdego korzenia i całości.

Błąd źródła zakresu albo brak strony musi zatrzymać dalszy odczyt zależny od niezweryfikowanego adresu. Nie wolno dereferencjonować wskaźnika tylko dlatego, że jego wartość mieści się w oczekiwanym przedziale liczbowym.

### 29.8. Statusy i brakujące dane

Każdy obiekt i każdy korzeń otrzymują osobny status:

- **PASS** — zakres i wszystkie wymagane strony zostały potwierdzone, translacja i prawa odpowiadają manifestowi, źródło jest wiarygodne;
- **FAIL** — stwierdzono brak strony, niezgodną translację, naruszenie praw, nakładanie lub inny jednoznaczny błąd;
- **NIEZWERYFIKOWANY** — brakuje źródła, symboli, danych firmware, konfiguracji CPU, resolvera albo wyniku potrzebnego do rozstrzygnięcia.

Reguły agregacji:
- FAIL ma pierwszeństwo przed NIEZWERYFIKOWANY;
- brak danych nie może zostać zamieniony na wartość domyślną, która daje PASS;
- PASS manifestu nie jest PASS korzenia;
- PASS NEW nie jest PASS OLD;
- PASS obu korzeni nie jest jeszcze zgodą na aktywację CR3;
- wynik testu modelowego nie jest wynikiem z rzeczywistego firmware;
- brak potwierdzenia NX/NXE, MAXPHYADDR, aktywnego trybu stronicowania lub wymaganych praw oznacza NIEZWERYFIKOWANY albo FAIL, zależnie od tego, czy wykryto sprzeczność.

Raport musi pokazywać liczbę obiektów PASS, FAIL i NIEZWERYFIKOWANY oddzielnie dla manifestu, OLD i NEW. Nie wolno ukrywać braków w podsumowaniu zbiorczym.

### 29.9. Testy pozytywne i negatywne

Przyszły zestaw testów powinien zawierać co najmniej:

**Testy pozytywne**
1. Pełny manifest z prawidłowymi zakresami i wszystkimi wymaganymi obiektami.
2. Segmenty ELF R-X, R-O+NX i R-W+NX zgodne z flagami źródłowymi.
3. Stos jądra i stos przejścia mapowane ciągle pod wymaganym VA.
4. GDT, IDT, IDTR, TSS i wszystkie używane IST obecne w odpowiednich korzeniach.
5. Stub wyjątku, jego procedura, dane i stos dostępne w korzeniu, w którym wyjątek może wystąpić.
6. Obiekt wymagany tylko w NEW poprawnie oznaczony jako niepotrzebny w OLD.
7. Obiekt wymagany w obu korzeniach wskazuje ten sam PA pod tym samym VA.
8. Legalne współdzielenie strony opisane jawnie w manifeście.
9. Opcjonalny framebuffer pominięty w konfiguracji, w której żadna ścieżka go nie używa.
10. Test modelowy dwóch korzeni z jednoznacznym oznaczeniem MODEL.

**Testy negatywne**
1. Brak dowolnego obiektu krytycznego: manifest nie może uzyskać PASS.
2. Brak segmentu, BSS lub zakresu stosu wymaganego przez ścieżkę przejścia.
3. Nieobecny albo niepełny zakres `VGK_BOOT_INFO` lub mapy pamięci.
4. Pula tablic stron z błędnym rozmiarem, wyrównaniem, zakresem lub nakładaniem.
5. Brak jednej strony w środku lub na końcu obiektu.
6. Zmiana VA→PA między OLD i NEW dla obiektu wymagającego identycznego mapowania.
7. Kod bez prawa wykonania albo dane/stos z prawem wykonania.
8. W+X wprost lub przez alias.
9. Brak GDT/IDT/TSS/IST lub stubu dla aktywnej ścieżki wyjątku.
10. Stos nie obejmuje pełnego obszaru używanego przez procedurę.
11. Brak danych o rzeczywistym OLD: wynik OLD pozostaje NIEZWERYFIKOWANY, nie PASS.
12. Manifest wskazuje firmware, ale dane pochodzą wyłącznie z modelowego korzenia.
13. Duplikat identyfikatora, konflikt zakresów lub nieznane źródło.
14. Przepełnienie obliczenia końca zakresu albo liczby stron.
15. Nieprawidłowa klasyfikacja RAM/MMIO lub sprzeczne atrybuty cache.
16. Błąd resolvera: czytnik zatrzymuje dereferencję.
17. Brak danych CPU wymaganych do oceny praw: wynik nie może być PASS.
18. Raport końcowy próbuje oznaczyć PASS mimo któregokolwiek braku lub błędu.

Testy muszą oddzielnie sprawdzać walidator manifestu, niezależny czytnik strukturalny, translację i prawa efektywne, porównanie korzeni oraz agregację raportu. Żaden test jednostkowy nie może samodzielnie deklarować, że rzeczywisty procesor przeszedł na nowy CR3.

### 29.10. Kryteria akceptacji przed implementacją

Projekt można uznać za gotowy do osobnego przeglądu implementacyjnego dopiero wtedy, gdy:
- wszystkie obiekty krytyczne dla konkretnej ścieżki mają wpisy manifestu;
- każdy zakres ma wiarygodne źródło i jednoznaczne VA/PA;
- zależności kodu, stosu, deskryptorów i wyjątków są jawne;
- wymagania OLD i NEW są określone osobno;
- modelowy OLD jest odróżniony od rzeczywistego firmware;
- ciągłość i prawa są zdefiniowane dla każdego obiektu;
- nie ma niejawnych założeń o czasie życia buforów UEFI;
- testy pozytywne i negatywne obejmują braki, konflikty i dane nieznane;
- statusy PASS/FAIL/NIEZWERYFIKOWANY są wyliczane bez maskowania braków;
- manifest, czytnik, porównanie korzeni i aktywacja CR3 pozostają odrębnymi etapami.

Nawet spełnienie tych kryteriów nie oznacza, że aktywacja jest dozwolona. Wymaga ona osobnego projektu kodu przejścia, bramki CPU, procedury obsługi wyjątków, polityki TLB/PCID/PGE i testów na właściwym poziomie.

### 29.11. Kontrola zgodności dokumentacyjnej

Rozdział rozszerza dokumentację audytu i nie zmienia kodu, ABI, protokołu startowego ani zachowania jądra. Nie zmienia wymagań Głównych założeń systemowych i nie ustanawia nowych uprawnień do aktywacji CR3.

**Punkty merytorycznie powiązane:** roboczo bezpieczeństwo pamięci, integralność danych startowych, walidacja zakresów i uprawnień, bezpieczne przejście, ochrona przed niekompletnymi danymi oraz kontrola przed uruchomieniem. Numery aneksu rekonstrukcyjnego 1–59 nie są przedstawiane jako potwierdzone oryginalne numery punktów nadrzędnych.

**Punkty niezmieniane:** rozdział nie zmienia potwierdzonych zakresów punktów 60, 61 i 65 ani pozostałych wymagań dokumentu głównego. Nie deklaruje pełnej zgodności całej implementacji VGK z dokumentem nadrzędnym.

**Wynik:** w zakresie tej zmiany dokumentacyjnej nie stwierdzono konfliktu z zasadą nieaktywnego CR3 i rozdzielenia przygotowania od uruchomienia. Rzeczywista kompletność mapowań obu korzeni pozostaje NIEZWERYFIKOWANA do czasu wykonania odrębnego, wiarygodnego pomiaru.

**Status prac:** specyfikacja dokumentacyjna. Nie dodano API, kodu ani testów. Nie uruchamiano kompilacji, testów, CI, QEMU ani prób na fizycznym sprzęcie. CR3 pozostaje nieaktywowany.


## 30. Zamknięcie zależności pamięciowych ścieżek wyjątków i awaryjnego zatrzymania

### 30.1. Cel

Rozdział określa minimalny zestaw kodu, danych, stosów i urządzeń, które muszą pozostać dostępne, gdy procesor dostarcza wyjątek albo gdy jądro przechodzi do awaryjnego zatrzymania. Rozwija rozdziały 23–29: sam wpis w manifeście nie wystarcza, jeśli nie opisuje pełnego łańcucha wykonania od bramki IDT do ostatniej instrukcji procedury awaryjnej.

Kontrola obejmuje:
- zwykłą ścieżkę VGK, w której własne GDT/TSS/IDT są przygotowywane, ale nie są ładowane;
- odrębne obrazy testowe QEMU, które ładują struktury i wywołują kontrolowane #PF albo #DF;
- przyszły scenariusz przejścia CR3, w którym wyjątek może wystąpić zarówno przed, jak i po zmianie korzenia.

Nie jest to projekt kompletnego menedżera wyjątków ani zgoda na aktywację struktur. Nie zmienia kodu i nie deklaruje, że wszystkie wektory są obecnie obsługiwane.

### 30.2. Potwierdzone fakty z kodu

W badanej gałęzi potwierdzono:

1. `boot/exception_stubs.S` definiuje stuby dla wektorów wyjątków 0–31 oraz awaryjne stuby wektorów 32–255. Stub bez kodu błędu dokłada na stos zero i numer wektora; stub wyjątków, dla których procesor dostarcza kod błędu, zachowuje ramkę sprzętową.
2. #PF ma osobny stub, który zapisuje pierwotny RAX, odczytuje CR2 przed dalszymi operacjami i zachowuje CR2 w odrębnym slocie ramki.
3. Wspólny punkt `vgk_exception_fatal_entry` wyłącza maskowalne przerwania instrukcją CLI, zachowuje rejestry ogólnego przeznaczenia i kończy w pętli HLT. W zwykłej ścieżce nie wraca do przerwanego kodu.
4. Tablice wskaźników stubów wyjątków i wektorów są umieszczone w sekcji danych tylko do odczytu. Ich istnienie nie oznacza, że IDT jest aktywna.
5. `src/ist_stacks.c` definiuje cztery oddzielne obszary BSS: #DF, NMI, #MC i #PF. Każdy ma obecnie 16 KiB, wyrównanie 4096 bajtów i jest sprawdzany pod kątem kanoniczności, nakładania i prawidłowego końca.
6. Kod IST celowo nie tworzy jeszcze stron ochronnych wokół stosów. Jest to znane ograniczenie, a nie cecha już zapewniona przez mapowanie.
7. `src/kernel_native.c` przygotowuje w BSS GDT, TSS, IDT i IDTR. W zwykłej ścieżce wykonuje budowę struktur, ale jawnie nie wykonuje LGDT, LTR ani LIDT.
8. Zwykła ścieżka buduje tablicę 256 wektorów: 32 wektory wyjątków oraz 224 awaryjne stuby. Stub awaryjny dla IRQ nie jest równoważny obsłudze IRQ ani potwierdzeniu i zakończeniu przerwania kontrolera PIC/APIC.
9. W konfiguracji testowej QEMU kod ładuje GDT, TSS i IDT, a następnie może wywołać kontrolowany #PF. Odrębna konfiguracja #DF celowo usuwa bramkę #PF, aby sprawdzić ścieżkę podwójnego błędu z użyciem IST1.
10. Obserwatory testowe #PF i #DF najpierw sprawdzają, czy pełna ramka mieści się w granicach odpowiedniego stosu IST, i dopiero potem odczytują ją do kontekstu diagnostycznego.
11. Obserwatory testowe używają wyjścia szeregowego i kończą zatrzymaniem CPU. Nie stanowią produkcyjnego mechanizmu odzyskiwania ani kontynuacji działania.
12. W kodzie jądra komunikat diagnostyczny mówi o „trzech odrębnych stosach IST”, chociaż funkcja i tablice rzeczywiście przygotowują cztery stosy IST1–IST4. To rozbieżność tekstu diagnostycznego, którą należy poprawić w osobnej zmianie kodu, nie w tym dokumencie.

### 30.3. Łańcuch zależności dla każdego wyjątku

Dla każdego aktywnego wektora należy zbudować jawny łańcuch:

`IDT gate → selector/code descriptor → stub → stack frame → fatal/capture entry → helper/observer (jeśli występuje) → dane diagnostyczne → wyjście lub zatrzymanie`

Każdy element łańcucha musi mieć własny wpis manifestu lub jawne wskazanie, że jest częścią większego, zweryfikowanego zakresu.

Minimalne obiekty:

| Identyfikator | Zakres | Wymagane prawa | Warunek dostępności |
|---|---|---|---|
| `FAULT.IDT` | Pełna tablica bramek i jej limit | R-O, NX | W korzeniu, w którym IDTR wskazuje tę tablicę |
| `FAULT.IDTR` | Obiekt pseudo-deskriptora IDTR | R-O, NX | W chwili wykonania LIDT; po załadowaniu baza IDTR nadal musi wskazywać dostępny zakres |
| `FAULT.GDT` | Deskryptory kodu i TSS | R-O, NX po przygotowaniu | W korzeniu, w którym używane są selektory bramek i TSS |
| `FAULT.TSS` | TSS z polami RSP i IST | R-W podczas inicjalizacji, później zgodnie z architekturą użycia; NX | W korzeniu, w którym procesor korzysta z TSS |
| `FAULT.STUBS` | Kod stubów wektorów | R-X | W każdym korzeniu, w którym bramka może do nich skoczyć |
| `FAULT.STUB.TABLES` | Tablice adresów stubów | R-O, NX | W fazie budowania IDT; po zbudowaniu tylko jeśli są dalej odczytywane |
| `FAULT.FATAL.CODE` | Wspólny punkt awaryjny | R-X | W korzeniu aktywnym przy dostarczeniu wyjątku i podczas całego zatrzymania |
| `FAULT.GPR.FRAME` | Ramka rejestrów i pól procesora | R-W, NX | Cały zakres musi mieścić się na aktywnym stosie |
| `FAULT.IST1` | Stos #DF | R-W, NX | W korzeniu, w którym bramka #DF używa IST1 |
| `FAULT.IST2` | Stos NMI | R-W, NX | W korzeniu, w którym bramka NMI używa IST2 |
| `FAULT.IST3` | Stos #MC | R-W, NX | W korzeniu, w którym bramka #MC używa IST3 |
| `FAULT.IST4` | Stos #PF | R-W, NX | W korzeniu, w którym bramka #PF używa IST4 |
| `FAULT.CONTEXT.MAP` | Funkcje normalizacji ramki #PF/#DF | R-X | W konfiguracji, w której observer lub obsługa wywołuje te funkcje |
| `FAULT.CONTEXT.DATA` | Rekord kontekstu i bufory lokalne | R-W, NX | W korzeniu, w którym kontekst jest tworzony i odczytywany |
| `FAULT.SERIAL.CODE` | Funkcje serial_init/write/hex | R-X | Tylko gdy awaryjna ścieżka faktycznie wywołuje wyjście szeregowe |
| `FAULT.SERIAL.STATE` | Stos, dane lokalne i stałe wyjścia szeregowego | R-W/NX lub R-O/NX według obiektu | Przez cały czas raportowania |
| `FAULT.HALT` | Instrukcje CLI/HLT i pętla zatrzymania | R-X | Muszą pozostać mapowane aż do zatrzymania |

Nie należy automatycznie wymagać mapowania kodu observera QEMU w obrazie produkcyjnym. Manifest powinien rozróżniać profile kompilacji: zwykły kernel, test #PF i test #DF. Każdy profil ma własny graf zależności i własne obiekty aktywne.

### 30.4. Ramki sprzętowe i zakresy stosów

Walidator musi uwzględniać różne formaty ramek, a nie zakładać jednego stałego układu dla wszystkich wyjątków:

- wyjątki bez kodu błędu mają inny układ niż wyjątki z kodem błędu;
- #PF ma dodatkowy slot CR2 tworzony przez stub;
- #DF ma kod błędu sprzętowy i nie ma slotu CR2;
- zmiana stosu przez IST wpływa na miejsce umieszczenia ramki;
- pełna ramka może zawierać RIP, CS, RFLAGS, RSP i SS, a procedura zapisuje dodatkowo rejestry ogólnego przeznaczenia.

Dla obecnych ścieżek testowych kod oczekuje ramki #PF o rozmiarze 23 słów 64-bitowych i ramki #DF o rozmiarze 22 słów. Te liczby są kontraktem konkretnych ścieżek testowych, nie uniwersalnym rozmiarem wszystkich ramek wyjątków.

Przed dereferencją ramki należy:
1. zweryfikować niepusty wskaźnik i rozmiar;
2. sprawdzić przepełnienie obliczeń końca;
3. potwierdzić, że cały zakres ramki mieści się w odpowiednim IST;
4. dopiero wtedy odczytać pola i sprawdzić numer wektora oraz strukturę ramki.

Samo sprawdzenie początku ramki nie wystarcza. Nie wolno odczytać ostatniego pola poza granicą stosu. W przypadku niezgodności ścieżka testowa ma zatrzymać CPU bez próby dalszego parsowania.

### 30.5. Mapowanie dwóch korzeni podczas dostarczenia wyjątku

Wyjątek może wystąpić w najgorszym możliwym momencie: przed zapisem CR3, bezpośrednio po nim albo podczas wykonywania kodu przejścia. Dlatego:

1. Kod aktualnie wykonywany oraz jego następny cel skoku muszą być mapowane pod poprawnym VA w obu korzeniach, jeżeli przejście może nastąpić między tymi instrukcjami.
2. Aktywna IDT musi być dostępna przez cały czas, w którym procesor może dostarczyć wyjątek. Jeżeli IDTR wskazuje tę samą tablicę przed i po zmianie, jej VA i PA muszą być spójne w obu korzeniach.
3. Deskryptor kodu wskazany przez bramkę musi pozostać prawidłowy w aktywnej GDT. Jeżeli GDT jest zmieniana, kolejność i punkt przełączenia muszą być jawnie zaprojektowane.
4. TSS i wybrany stos IST muszą być dostępne przed użyciem przez procesor. Samo przygotowanie wartości IST w strukturze TSS nie oznacza, że TSS został załadowany.
5. Stos IST, kod stubu, wspólny punkt awaryjny i wszystkie dane używane przez tę ścieżkę muszą być mapowane w korzeniu, w którym następuje dostarczenie wyjątku.
6. NMI i #MC nie mogą być uznane za wykluczone wyłącznie przez CLI. Plan przejścia musi zakładać możliwość wystąpienia zdarzenia niezamaskowanego.
7. Jeżeli observer używa wyjścia szeregowego, trzeba zmapować także kod, stos i dane tego wyjścia oraz potwierdzić, że dostęp do portu jest dozwolony w danej fazie.
8. Awaryjne zatrzymanie bez raportu wymaga mniej zależności niż raportowanie. Kontrakt powinien określić, czy priorytetem jest minimalne, niezawodne zatrzymanie, czy pełny raport diagnostyczny.

Weryfikacja NEW bez wiarygodnego odczytu OLD nie dowodzi ciągłości obsługi wyjątku przez moment przełączenia. W takim przypadku wynik dla OLD pozostaje NIEZWERYFIKOWANY, a aktywacja CR3 nie może być uznana za gotową.

### 30.6. Różnice między ścieżką zwykłą a obrazami QEMU

| Element | Zwykła ścieżka jądra | Obrazy testowe QEMU |
|---|---|---|
| Budowa GDT/TSS/IDT/IDTR | Tak | Tak |
| LGDT | Nie | Tak |
| LTR | Nie | Tak |
| LIDT | Nie | Tak |
| Kontrolowane #PF | Nie w zwykłym profilu | Tak, w profilu #PF |
| Kontrolowane #DF | Nie w zwykłym profilu | Tak, w odrębnym profilu #DF |
| Observer C | Nie jest normalną ścieżką awaryjną | Wywoływany w dedykowanych testach |
| Końcowe zachowanie | Stub awaryjny zatrzymuje CPU | Observer raportuje wynik i zatrzymuje CPU |

Wynik testu QEMU potwierdza wyłącznie zakres sprawdzony przez dany obraz i konkretną konfigurację. Nie potwierdza aktywacji IDT w zwykłym jądrze, działania wszystkich 256 wektorów, poprawności każdego rodzaju wyjątku ani zachowania po przełączeniu CR3.

### 30.7. Znane luki i niezgodności wymagające osobnego rozstrzygnięcia

1. **Brak stron ochronnych IST.** Źródło stosów wyraźnie odracza guard pages. Manifest musi oznaczać ich brak jako ograniczenie; nie może raportować ochrony przed przepełnieniem stosu.
2. **Nieaktywna IDT w zwykłym profilu.** Przygotowane bramki nie oznaczają, że procesor korzysta z IDT VGK.
3. **Nieaktywne GDT/TSS w zwykłym profilu.** Wartości IST nie będą użyte przez procesor, dopóki właściwy TSS nie zostanie załadowany i poprawnie skonfigurowany.
4. **Brak produkcyjnego observera.** Wspólny stub awaryjny zachowuje rejestry i zatrzymuje CPU; nie tworzy pełnego `VGK_EXCEPTION_CONTEXT` i nie uruchamia ogólnego raportowania C.
5. **Brak obsługi IRQ.** Stub dla wektora 32–255 jest ścieżką fail-stop, nie dispatcherem. Brakuje kontraktu potwierdzania przerwań i bezpiecznego powrotu.
6. **Różne formaty ramek.** Nie wolno używać mappera #PF do #DF ani ogólnego mappera do ramki z inną liczbą pól.
7. **Komunikat o trzech stosach.** Źródło przygotowuje cztery stosy; komunikat należy poprawić w osobnym PR kodowym.
8. **Brak pomiaru dwóch korzeni.** Testy ramek i IST nie są testami kompletności mapowania OLD/NEW.
9. **Brak testu po przełączeniu CR3.** Nie istnieje potwierdzona ścieżka aktywacji nowego korzenia, na której można byłoby ocenić zachowanie wyjątków.
10. **Wyjście szeregowe nie jest gwarantowane.** Awaria kontrolera, brak mapowania lub brak gotowości urządzenia może uniemożliwić raport. Ostatnia ścieżka zatrzymania nie może zależeć od powodzenia serializacji.

### 30.8. Testy wymagane przed przyszłą aktywacją

**Testy manifestu i zależności**
1. Każdy aktywny wektor wskazuje istniejącą bramkę, poprawny selector i właściwy stub.
2. Każdy stub wskazuje kompletne zakresy kodu i wszystkie dane, które odczytuje.
3. Każdy używany IST ma osobny zakres, prawidłową długość, wyrównanie, brak nakładania i mapowanie każdej strony.
4. Każdy łańcuch awaryjny kończy się mapowaną pętlą zatrzymania.
5. Profil produkcyjny nie wymaga obiektów istniejących wyłącznie w profilach QEMU.
6. Profil #PF i profil #DF mają osobne grafy zależności i odrębne ramki.
7. Jeżeli raport szeregowy jest włączony, manifest obejmuje kod, stos, stałe, dane i urządzenie.
8. Brak jakiegokolwiek obiektu krytycznego blokuje PASS manifestu.

**Testy negatywne**
1. Brak strony kodu stubu lub wspólnego punktu awaryjnego.
2. Brak strony IDT, GDT lub TSS w korzeniu, w którym struktura jest aktywna.
3. IST wskazuje zakres nieobecny, za krótki, niekanoniczny lub nakładający się.
4. Ramka #PF ma mniej niż 23 słowa dostępnego obszaru albo wykracza poza IST4.
5. Ramka #DF ma mniej niż 22 słowa dostępnego obszaru albo wykracza poza IST1.
6. Mapper #PF otrzymuje wektor inny niż 14 lub mapper #DF otrzymuje wektor inny niż 8.
7. Kod awaryjny próbuje wywołać funkcję C, której kod/stos/dane nie są mapowane.
8. Test zakłada, że CLI blokuje NMI albo #MC.
9. Test przypisuje PASS zwykłemu profilowi na podstawie samego testu QEMU.
10. Test przypisuje PASS OLD na podstawie modelowego korzenia.
11. Raport szeregowy jest wymagany, ale port lub jego ścieżka kodowa nie jest dostępna.
12. Brak guard pages jest błędnie raportowany jako ochrona stosu.
13. Komunikat diagnostyczny deklaruje trzy stosy, a manifest zawiera cztery; niespójność danych opisowych musi być wykryta.
14. Awaryjny stub próbuje wrócić do przerwanego kodu mimo kontraktu fail-stop.

**Testy integracyjne**
- test obrazu #PF sprawdza bramkę, TSS, IST4, pełną ramkę, CR2 i zatrzymanie;
- test obrazu #DF sprawdza brak dostarczenia #PF, bramkę #DF, IST1, pełną ramkę i zatrzymanie;
- testy nie mogą być utożsamiane z testem aktywacji CR3;
- przyszły test przejścia musi osobno sprawdzić dostarczenie kontrolowanego wyjątku przed i po zmianie korzenia, bez pomijania NMI/#MC i bez deklarowania bezpieczeństwa sprzętowego na podstawie samego modelu.

### 30.9. Kryteria akceptacji

Projekt ścieżek awaryjnych można uznać za kompletny do osobnego przeglądu implementacyjnego, gdy:
- każdy aktywny wektor ma jawny i zweryfikowany łańcuch zależności;
- profile zwykły, #PF i #DF są rozdzielone;
- formaty ramek są opisane osobno;
- zakres każdego używanego stosu i całej ramki jest weryfikowany przed odczytem;
- GDT, IDT, TSS i IST mają jawny stan przygotowania/aktywacji;
- kod, dane, stos i urządzenia wymagane przez raport są ujęte w manifeście;
- znany brak guard pages jest jawnie raportowany;
- IRQ nie są przedstawiane jako obsługiwane przez sam stub fail-stop;
- testy QEMU nie są przedstawiane jako dowód działania po CR3;
- oba korzenie mają osobne wyniki, a brak rzeczywistych danych OLD daje NIEZWERYFIKOWANY;
- istnieje minimalna ścieżka zatrzymania, która nie zależy od powodzenia raportowania.

### 30.10. Kontrola zgodności dokumentacyjnej

Zmiana dotyczy wyłącznie audytu. Nie zmienia kodu, tablicy IDT, TSS, GDT, ABI, mapowania ani zachowania awaryjnego. Nie aktywuje struktur i nie wprowadza obsługi wyjątków do zwykłego profilu.

**Punkty merytorycznie powiązane:** roboczo bezpieczeństwo pamięci, ciągłość wykonywania, ochrona stosów, integralność ścieżki startowej, kontrola wyjątków i awaryjne zatrzymanie. Nie przypisuje się im niepotwierdzonych numerów oryginalnego dokumentu nadrzędnego.

**Punkty niezmieniane:** brak zmiany zatwierdzonych wymagań dokumentu głównego, protokołu startowego i reguły nieaktywnego CR3. Rozbieżność komunikatu o liczbie stosów IST została odnotowana jako zadanie dla osobnej zmiany kodowej; nie została naprawiona w tym PR.

**Wynik:** specyfikacja dokumentacyjna wskazuje konkretne zależności i luki. Zwykła ścieżka jądra nie ma obecnie aktywnej własnej IDT/TSS/GDT, a kompletność mapowania obu korzeni dla wyjątków pozostaje NIEZWERYFIKOWANA.

**Status prac:** tylko dokumentacja. Nie zmieniono kodu ani testów. Nie uruchamiano kompilacji, testów, CI, QEMU ani prób na fizycznym sprzęcie. CR3 pozostaje nieaktywowany.


## 31. Ochrona stosu jądra i stosów IST — strony ochronne, przepełnienie i granice mapowania

### 31.1. Cel i zakres

Celem jest określenie, jak wykrywać i ograniczać wyjście zapisu poza zakres stosu jądra oraz stosów IST. Rozdział rozróżnia:
- kontrolę arytmetyczną zakresu stosu;
- kontrolę mapowania i praw stron;
- fizyczną ochronę granicy przez nieobecną stronę (guard page);
- wykrycie przepełnienia i bezpieczną reakcję;
- dowód, że strony ochronne nie są przypadkowo mapowane przez większy segment ELF lub sąsiedni obiekt.

Samo wyrównanie do strony, sprawdzenie rozmiaru 16 KiB, brak nakładania stosów i test położenia ramki wyjątku nie tworzą ochrony przed przepełnieniem. Ochrona wymaga, aby strona lub strony graniczne nie miały mapowania Present w aktywnym korzeniu, a ich nieobecność była sprawdzona niezależnie.

Rozdział jest specyfikacją audytową. Nie wprowadza guard pages w kodzie i nie aktywuje tablic stron ani IDT.

### 31.2. Stan potwierdzony w źródłach

W aktualnej gałęzi potwierdzono:

1. `VGK_IST_STACK_SIZE` wynosi 16 KiB, `VGK_IST_STACK_ALIGNMENT` wynosi 4096 bajtów, a `VGK_IST_STACK_COUNT` wynosi 4.
2. `src/ist_stacks.c` definiuje cztery statyczne tablice BSS: #DF, NMI, #MC i #PF. Każda jest wyrównana do 4096 bajtów i umieszczona w `.bss.ist`.
3. Funkcja `vgk_ist_stacks_get_tops` sprawdza długość, wyrównanie, kanoniczność i brak nakładania zakresów, a następnie zwraca cztery końce stosów dla TSS.
4. Funkcje granic #DF i #PF udostępniają przedziały półotwarte `[base,end)`. Nie ma analogicznych publicznych funkcji granic NMI i #MC w badanym nagłówku.
5. Komentarz w źródle jawnie stwierdza, że guard pages są odroczone do czasu, gdy builder będzie umiał pozostawiać niezamapowane luki wokół zakresów.
6. `boot/entry_native.S` ustanawia stos startowy o wielkości 16 KiB przez `vgk_boot_stack` i `vgk_boot_stack_top`. Nie definiuje osobnej strony ochronnej.
7. `linker-native.ld` umieszcza `.bss` jako jeden obszar NOLOAD w zapisywalnym segmencie PT_LOAD; `.bss.ist` trafia do niego przez wzorzec `*(.bss*)`.
8. `src/kernel_native.c` sprawdza, czy stos startowy mieści się w zapisywalnym, niewykonywalnym segmencie ELF. Następnie builder mapuje każdy cały segment ELF jako zakres tożsamościowy, według flag segmentu.
9. Zatem w obecnym modelu stos startowy i statyczne stosy IST znajdują się w obszarze BSS należącym do mapowanego segmentu RW+NX. Samo dodanie symbolu „guard” do BSS nie utworzyłoby nieobecnej strony.
10. Obecny test `tests/test_ist_stacks.c` sprawdza rozmiar, wyrównanie, kanoniczność, brak nakładania, końce stosów i argumenty NULL. Nie sprawdza nieobecności stron ochronnych w tablicach stron ani zachowania procesora przy przepełnieniu.
11. Obecny builder odrzuca W+X i mapuje BSS wraz z segmentem danych. Nie ma w badanym kontrakcie oddzielnego manifestu stron ochronnych ani reguły wycinania luk z segmentu.
12. Nie potwierdzono osobnego guard page dla stosu startowego, IST1–IST4 ani żadnego innego stosu awaryjnego.

### 31.3. Rozróżnienie czterech poziomów ochrony

| Poziom | Co sprawdza | Czego sam nie zapewnia |
|---|---|---|
| Arytmetyczny | Poprawny początek, koniec, długość, brak przepełnienia i nakładania | Nie zatrzymuje zapisu poza granicą |
| Mapowania | Wszystkie wymagane strony są obecne i mają RW+NX | Nie wykrywa przejścia poza stos, jeśli sąsiednia strona też jest mapowana |
| Guard page | Graniczna strona nie ma Present w aktywnym korzeniu | Nie gwarantuje bezpiecznej obsługi wyjątku, który sam został wywołany przepełnieniem |
| Reakcja awaryjna | Określa, jak zatrzymać system po wykryciu przepełnienia | Nie zastępuje poprawnego mapowania i zapasu stosu awaryjnego |

Wynik PASS na jednym poziomie nie może być przedstawiany jako PASS pozostałych poziomów. W szczególności aktualne testy IST potwierdzają układ statycznych buforów, a nie skuteczność guard pages.

### 31.4. Model wymaganej ochrony stosu

Dla każdego stosu manifest musi opisywać co najmniej:

- `stack_id` i rolę (boot, kernel, IST1/#DF, IST2/NMI, IST3/#MC, IST4/#PF, ewentualny stos awaryjny);
- `usable_base` i `usable_end` — dokładny przedział użyteczny;
- `usable_size` — rozmiar bajtowy;
- `guard_low_base` i `guard_low_size` — nieobecny zakres poniżej stosu, jeżeli jest wymagany;
- `guard_high_base` i `guard_high_size` — nieobecny zakres powyżej stosu, jeżeli jest wymagany;
- `virtual_base`, `physical_base`, VA i PA każdego zakresu osobno;
- `required_permissions` dla stron użytecznych (RW+NX);
- `guard_present_expected=false` oraz oczekiwany wynik niezależnego czytnika;
- `alignment`, `page_size`, `growth_direction` i `initial_stack_pointer`;
- `maximum_frame_size` i uzasadniony zapas dla najgłębszego dopuszczonego łańcucha wywołań;
- `owner_root` oraz informację, czy stos musi istnieć w OLD, NEW, czy obu;
- `lifetime_phase` i wszystkie ścieżki kodu mogące użyć stosu;
- `verification_status` oddzielnie dla zakresu użytecznego i każdej strony ochronnej.

Domyślny kierunek wzrostu stosu x86-64 jest w dół. Dlatego podstawową guard page jest strona bezpośrednio poniżej najniższego użytecznego adresu. Górna strona ochronna może być wymagana dla wykrywania błędnych zapisów poza końcem, ale nie zastępuje dolnej guard page. Projekt musi określić obie strony jawnie, zamiast zakładać, że wystarczy jedna.

Rozmiar guard page powinien być co najmniej jedną stroną bazową 4 KiB, jeśli mapowanie korzysta z 4-KiB liści. Jeżeli w przyszłości użyte zostaną większe strony, builder musi umieć rozdzielić mapowanie tak, aby strona ochronna nie była przypadkowo objęta większym liściem. Nie wolno deklarować guard page, jeżeli nieobecność jest tylko logiczna w manifeście, a wpis nadrzędny/duży liść nadal mapuje zakres.

### 31.5. Wymagania dla stosu startowego jądra

Stos startowy jest używany zanim jądro przejdzie na jakikolwiek przyszły stos zarządzany przez własny scheduler. Jego ochronę trzeba traktować jako krytyczną dla samego wejścia do jądra.

Wymagania:
1. Linker musi wyznaczać dokładny zakres stosu użytecznego i oddzielne symbole stron ochronnych albo równoważne metadane.
2. Zakres stosu nie może być przypadkowo scalony z większym mapowanym obszarem, który obejmuje guard page.
3. Jeżeli stos pozostaje częścią jednego segmentu PT_LOAD RW, builder musi umieć wyciąć stronę ochronną z mapowania tego segmentu lub kontrakt ELF musi zostać zmieniony tak, aby zakresy były rozdzielone.
4. Początkowy RSP musi wskazywać wyrównany, prawidłowy koniec stosu użytecznego, a nie stronę ochronną.
5. Pełny zakres stosu, w tym obszar używany przez `call`, lokalne zmienne, zapisane rejestry i najgłębszy dopuszczony łańcuch wywołań, musi pozostać w granicach.
6. Przed przejściem na inny stos kod musi potwierdzić jego mapowanie, prawa i zapas.
7. Kod uruchomiony przed inicjalizacją własnego mechanizmu stron nie może polegać na guard page nowego korzenia. Dla OLD trzeba osobno ustalić, jakie mapowanie faktycznie istnieje.
8. Nie wolno używać stosu, którego dolna granica nie została zweryfikowana w aktywnym korzeniu.

### 31.6. Wymagania dla IST1–IST4

Każdy z czterech stosów IST musi otrzymać osobne strony ochronne i osobny wpis manifestu. Nie wolno umieszczać czterech stosów w jednym dużym, niepodzielonym obszarze, jeśli uniemożliwia to ochronę ich sąsiadujących granic.

Minimalne wymagania:
- IST1/#DF: musi być najbardziej niezależną ścieżką obsługi podwójnego błędu; jego własny guard fault nie może prowadzić do nieograniczonej rekurencji #DF.
- IST2/NMI: nie może zakładać, że NMI jest blokowane przez CLI; jego zakres musi być dostępny podczas krytycznego przejścia.
- IST3/#MC: obsługa błędu maszyny wymaga szczególnie ostrożnej ścieżki fail-stop; nie wolno zakładać, że normalne usługi jądra są bezpieczne.
- IST4/#PF: jest używany przy błędzie strony, więc nie może polegać na zwykłym mapowaniu lub stosie, którego brak mógł wywołać ten sam #PF.

Wymagane są osobne kontrole dolnej i górnej strony ochronnej, zakresu użytecznego, top-of-stack, zgodności TSS.ISTn z końcem zakresu oraz mapowania każdego bajtu potencjalnej ramki sprzętowej i ramki zapisywanej przez stub.

**Szczególne ograniczenie:** guard page stosu IST4 może sama wywołać #PF, a guard page IST1 może doprowadzić do kolejnego #DF. Dlatego wykrycie przepełnienia stosu awaryjnego nie może zależeć od użycia tego samego, już uszkodzonego stosu. Wymaga to osobnej, minimalnej polityki zatrzymania albo sprzętowo/architektonicznie uzasadnionej ścieżki awaryjnej. Do czasu zaprojektowania tej polityki nie wolno deklarować pełnej ochrony przed przepełnieniem IST.

### 31.7. Wymagania dla buildera i niezależnego czytnika

Builder musi obsłużyć jawne zakresy nieobecne. Dla każdej strony ochronnej powinien:
1. sprawdzić kanoniczność VA i poprawność PA (jeśli PA jest w ogóle przypisany);
2. sprawdzić wyrównanie do strony i brak przepełnienia;
3. potwierdzić, że zakres ochronny nie należy do żadnego wymaganego zakresu użytecznego;
4. wykryć, czy inny segment ELF, obiekt boot, pula tablic, MMIO lub mapowanie tożsamościowe nie pokrywa tego samego VA;
5. odrzucić konflikt zamiast po cichu tworzyć mapowanie;
6. pozostawić wpisy liści nieobecne i nie tworzyć dużego liścia obejmującego guard page;
7. zachować rozdzielenie praw RW+NX dla stosu i braku Present dla guard page;
8. sprawdzić wszystkie korzenie, w których stos może być używany.

Niezależny czytnik powinien potwierdzić:
- brak Present dla każdej strony ochronnej w każdym wymaganym korzeniu;
- obecność wszystkich stron użytecznych;
- efektywne RW+NX dla stron użytecznych;
- brak aliasu, który udostępnia stronę ochronną pod innym VA w sposób sprzeczny z celem ochrony;
- brak mapowania większą stroną, które obejmuje obszar ochronny;
- brak niezamierzonego sąsiedztwa z obiektem, który może nadpisać guard page;
- zgodność zakresów z linkerem, segmentami ELF i manifestem.

Jeżeli czytnik nie potrafi udowodnić braku Present, wynik strony ochronnej to NIEZWERYFIKOWANY, nie PASS. Brak strony w manifeście nie jest dowodem braku mapowania w tablicach.

### 31.8. Zapas stosu, limity i wykrywanie użycia

Rozmiar 16 KiB jest aktualną stałą implementacyjną, a nie dowodem, że każdy stos jest wystarczająco duży dla wszystkich przyszłych ścieżek. Każdy stos wymaga osobnego uzasadnienia maksymalnego zużycia.

Wymagane mechanizmy projektowe:
- analiza najgłębszego łańcucha wywołań i największych ramek;
- uwzględnienie ramek sprzętowych, stubów assembly, zapisanych rejestrów i wyrównania ABI;
- uwzględnienie przerwania/asynchronicznego wyjątku w najgorszym momencie;
- określenie, czy funkcje używane na stosie mogą rekurencyjnie wywoływać diagnostykę;
- opcjonalny znacznik/kanarek lub wzorzec wypełnienia jako diagnostyka maksymalnego zużycia, nigdy jako zamiennik guard page;
- określenie minimalnego zapasu, poniżej którego system nie powinien rozpoczynać operacji;
- rozdzielenie limitów stosu normalnego i awaryjnego.

Kanarek może zostać nadpisany bez natychmiastowego wyjątku, a jego kontrola następuje dopiero wtedy, gdy kod wykona kontrolę. Nie może więc być przedstawiany jako równoważny stronie ochronnej. Wskaźnik RSP i pomiar „high-water mark” są informacją diagnostyczną, nie dowodem bezpieczeństwa.

### 31.9. Testy pozytywne i negatywne

**Testy pozytywne**
1. Stos startowy ma dokładny zakres użyteczny i dolną stronę ochronną nieobecną w docelowym korzeniu.
2. Każdy IST ma osobny zakres użyteczny oraz nieobecną dolną stronę ochronną.
3. Wszystkie strony użyteczne są obecne jako RW+NX.
4. Guard page nie jest pokryta żadnym liściem 4 KiB ani większym mapowaniem.
5. Dwa sąsiednie stosy mają odrębne guard pages i nie nakładają się.
6. Początkowy RSP i wszystkie TSS.IST wskazują właściwe końce zakresów użytecznych.
7. Niezależny czytnik potwierdza brak Present w OLD i NEW, jeżeli oba są wymagane i rzeczywiście dostępne do kontroli.
8. Test modelowy oznacza korzeń jako MODEL i nie udaje pomiaru firmware.
9. Test high-water mark prawidłowo mierzy zużycie bez zmiany praw mapowania.
10. Wyłączenie stosu opcjonalnego z profilu jest poparte grafem zależności.

**Testy negatywne**
1. Guard page ma Present w jednym z wymaganych korzeni.
2. Duży liść PD/PT obejmuje stronę ochronną.
3. Inny segment ELF lub zakres identity map pokrywa guard page.
4. Stos użyteczny nie ma wszystkich stron albo ma stronę z prawem X.
5. Stos jest mapowany jako W+X.
6. Guard page jest wyrównana nieprawidłowo lub jej zakres przepełnia arytmetykę.
7. Dolna guard page jest pominięta, a manifest twierdzi, że stos rośnie w dół i jest chroniony.
8. RSP lub TSS.IST wskazuje do guard page albo poza zakresem użytecznym.
9. Stosy dwóch IST nakładają się lub dzielą stronę bez jawnego kontraktu.
10. Kanarek jest traktowany jako jedyny dowód ochrony.
11. Brak danych OLD zostaje błędnie przedstawiony jako PASS.
12. Czytnik nie potrafi sprawdzić większych stron i mimo to deklaruje brak mapowania guard page.
13. #PF na IST4 powoduje próbę raportowania na tym samym uszkodzonym stosie.
14. #DF na IST1 wywołuje rekurencyjną ścieżkę wymagającą ponownego użycia IST1.
15. Nie wykazano wystarczającego zapasu dla pełnej ramki sprzętowej i stubu.
16. Błąd resolvera lub nieznany wpis jest traktowany jako nieobecność Present bez dowodu.
17. Raport agreguje pozytywne kontrole rozmiaru z brakiem guard page i zwraca PASS.

**Testy integracyjne**
- test mapowania segmentu ELF z wyciętymi stronami ochronnymi;
- test braku Present po przejściu niezależnego czytnika po całym korzeniu;
- test celowego dostępu do guard page w izolowanym obrazie testowym, z osobną, bezpieczną ścieżką obserwacji;
- test braku rekurencji w awaryjnej obsłudze #PF/#DF;
- test granic stosu startowego przed przejściem na dalszy stos;
- test profili produkcyjnego, #PF i #DF, bez przenoszenia wyniku jednego profilu na drugi.

Celowe wywołanie błędu strony w obrazie testowym nie jest dowodem, że produkcyjna ścieżka może bezpiecznie obsłużyć przepełnienie. Test musi jasno określić, czy bada jedynie brak Present, czy także skuteczne zatrzymanie bez rekurencji.

### 31.10. Kryteria akceptacji

Projekt ochrony stosów jest gotowy do osobnego przeglądu implementacyjnego dopiero wtedy, gdy:
- stos startowy i każdy używany IST mają jawne zakresy użyteczne oraz ochronne;
- linker, segmenty ELF i builder nie mapują przypadkowo guard pages;
- builder potrafi zachować nieobecne strony także przy większych mapowaniach;
- niezależny czytnik potwierdza brak Present i efektywne prawa stron;
- każdy stos ma uzasadniony rozmiar i zapas;
- RSP oraz TSS.IST wskazują wyłącznie zakres użyteczny;
- awaryjna reakcja na przepełnienie nie wymaga użycia stosu, którego granica została przekroczona;
- testy obejmują OLD/NEW i nie utożsamiają modelu z rzeczywistym firmware;
- znane braki pozostają jawnie oznaczone jako NIEZWERYFIKOWANE.

Do spełnienia tych kryteriów nie należy włączać guard pages jako rzekomo działającej ochrony w opisie wydania. Nie należy też aktywować nowego CR3 tylko po to, aby sprawdzić nieukończony kontrakt stosów.

### 31.11. Kontrola zgodności dokumentacyjnej

Zmiana wyłącznie opisuje wymagania bezpieczeństwa stosów i luki istniejącej implementacji. Nie zmienia kodu, linker script, segmentów ELF, buildera, testów, ABI ani zachowania CPU.

**Punkty merytorycznie powiązane:** roboczo bezpieczeństwo pamięci, ochrona stosów, granice obiektów, odporność na błędy i bezpieczny rozruch. Nie przypisuje się im niepotwierdzonych numerów oryginalnego dokumentu nadrzędnego.

**Punkty niezmieniane:** brak zmiany zatwierdzonych wymagań dokumentu głównego, reguły W^X i zasady nieaktywnego CR3. W szczególności rozdział nie stwierdza, że guard pages już istnieją.

**Wynik:** w obecnym kodzie potwierdzono statyczne stosy 16 KiB i kontrolę ich układu, ale nie potwierdzono stron ochronnych ani testów przepełnienia. Ochrona przed przepełnieniem stosu pozostaje NIEZWERYFIKOWANA i wymaga osobnego projektu zmian linkera, buildera, czytnika i ścieżek awaryjnych.

**Status prac:** tylko dokumentacja. Nie zmieniono kodu, linkera ani testów. Nie uruchamiano kompilacji, testów, CI, QEMU ani prób na fizycznym sprzęcie. CR3 pozostaje nieaktywowany.


## 32. Granice segmentów ELF a strony ochronne — audyt kontraktu linkera, ładowacza i buildera

### 32.1. Cel

Rozdział sprawdza, czy obecny format obrazu ELF, linker, ładowacz UEFI, protokół `VGK_BOOT_INFO` i builder tablic stron potrafią zachować strony ochronne stosów jako rzeczywiście nieobecne mapowania.

Najważniejszy wniosek: **obecny przepływ nie przenosi jawnej informacji o stronach ochronnych**. Segmenty ELF są walidowane i przydzielane całymi stronami, a builder mapuje zaokrąglony zakres segmentu. Nie istnieje w tym kontrakcie osobny typ zakresu „ma pozostać nieobecny”. Z tego powodu samo dopisanie stron ochronnych w linker script albo w symbolach nie wystarczy.

### 32.2. Potwierdzone fakty — linker i ELF

1. `linker-native.ld` definiuje trzy klasy PT_LOAD: `text` z flagami 5 (R+X), `rodata` z flagą 4 (R) oraz `data` z flagami 6 (R+W).
2. Sekcje `.text`, `.rodata` i `.data` są wyrównywane do 4 KiB.
3. Sekcja `.bss` jest oznaczona jako NOLOAD, ale należy do zapisywalnego segmentu `data`; obejmuje `*(COMMON)` i `*(.bss*)`. W konsekwencji obejmuje również `.bss.ist`.
4. Linker nie definiuje osobnego segmentu PT_LOAD dla guard pages ani symboli rezerwujących nieobecne strony wokół stosów.
5. Walidator `boot/uefi/elf_loader.c` akceptuje ograniczony zestaw PT_LOAD, wymaga zgodności VA=PA, baz fizycznych wyrównanych do 4 KiB, poprawnych zakresów, znanych flag i zakazuje W+X.
6. Walidator odrzuca nakładające się segmenty oraz segmenty, których przydziały stronowe kolidują. Wymaga też, aby punkt wejścia znajdował się wewnątrz segmentu wykonywalnego.
7. Plan ładowania zawiera dla każdego segmentu: offset pliku, adres fizyczny, rozmiar danych pliku, rozmiar pamięci, wyrównanie i flagi. Nie ma pola dla strony ochronnej, zakresu nieobecnego ani granicy stosu.
8. `vgk_elf64_load_image` ponownie tworzy plan z obrazu ELF, porównuje go z planem dostarczonym przez wywołującego, przydziela strony, zeruje `p_memsz` i kopiuje `p_filesz`.
9. Rozmiar przydziału jest zaokrąglany w górę do wielokrotności 4096 bajtów. Adapter UEFI używa `AllocatePages(AllocateAddress, EfiLoaderData, ...)` dla dokładnego adresu fizycznego.
10. Struktura `VGK_KERNEL_SEGMENT` przekazywana w `VGK_BOOT_INFO` zawiera wyłącznie `physical_base`, `memory_size`, `flags` i pole zarezerwowane. Nie opisuje zakresów wyłączonych z mapowania.
11. Walidator `VGK_BOOT_INFO` sprawdza wyrównanie segmentów, zakresy, flagi, brak W+X i kolizje po zaokrągleniu do stron. Nie ma w nim manifestu stron ochronnych.
12. `src/kernel_native.c` przechodzi po segmentach z `VGK_BOOT_INFO` i mapuje każdy pełny zakres segmentu jako tożsamościowy. Prawa wynikają z flag segmentu.
13. `vgk_paging_map_range` zaokrągla długość w górę do całych stron i mapuje każdą stronę zakresu. Nie przyjmuje listy wyłączeń.
14. Publiczny nagłówek `vgk_paging.h` udostępnia inicjalizację, mapowanie pojedynczej strony, mapowanie zakresu i mapowanie MMIO. Nie udostępnia funkcji usuwania mapowania ani kontraktu jawnego nieobecnego zakresu.
15. Builder pracuje na nieaktywnych czteropoziomowych tablicach. Po błędzie mapowania części zakresu dokumentacja API nakazuje odrzucić cały zestaw tablic, a nie próbować go ponownie używać.

### 32.3. Konsekwencja dla stosów i stron ochronnych

Aktualny przepływ jest spójny dla segmentów ELF jako obszarów do załadowania i mapowania, ale nie wystarcza do wyrażenia ochrony stosów przez guard pages.

Jeżeli stos i jego potencjalna strona ochronna znajdą się wewnątrz tego samego PT_LOAD, obecny builder zmapuje cały zaokrąglony zakres segmentu. Jeżeli guard page zostanie umieszczona poza segmentem, obecny protokół nie przekazuje informacji, że ta strona ma pozostać nieobecna, a sam fakt braku przydziału fizycznego nie dowodzi braku mapowania VA w innym miejscu.

Nie należy zatem:
- dodawać guard page jako zwykłego bajtowego wypełnienia w `.bss`;
- zakładać, że `NOLOAD` oznacza nieobecny wpis strony;
- traktować wolnej strony fizycznej jako dowodu braku mapowania w tablicach;
- zakładać, że rozdzielenie symboli w linkerze automatycznie rozdzieli PT_LOAD;
- przedstawiać samej walidacji niepokrywających się segmentów jako walidacji stron ochronnych.

### 32.4. Wymagany kontrakt obrazu w przyszłej zmianie

Przed implementacją guard pages trzeba wybrać i formalnie zatwierdzić jeden model obrazu. Co najmniej dwa modele są możliwe:

**Model A — osobne, jawne zakresy mapowane i nieobecne**
- linker emituje dokładne granice segmentów użytecznych i rezerwowanych luk;
- manifest wydania zawiera zakresy VA/PA, rozmiary, prawa i oczekiwany stan Present;
- ładowacz weryfikuje brak kolizji między segmentami i lukami;
- `VGK_BOOT_INFO` otrzymuje wersjonowane metadane zakresów, których nie wolno mapować;
- builder mapuje segmenty użyteczne, a zakresy ochronne pozostawia bez Present;
- niezależny czytnik sprawdza brak Present w każdym wymaganym korzeniu.

**Model B — wydzielone obszary stosów poza segmentami ogólnymi**
- stosy otrzymują osobne, jawne rekordy przydziału i mapowania;
- ogólne segmenty ELF nie mogą obejmować stron stosów ani ich guard pages;
- loader/builder zarządza stosami jako odrębnymi obiektami;
- manifest i walidator wykrywają kolizje z segmentami, mapą pamięci, pulą tablic, MMIO i innymi obiektami;
- niezależny czytnik sprawdza zarówno strony użyteczne, jak i nieobecne strony graniczne.

Wybór modelu musi uwzględnić wspólny protokół UEFI/BIOS, zgodność wsteczną wersji `VGK_BOOT_INFO`, podpisywanie i walidację wydania oraz możliwość audytu bez zaufania do samego linkera. Nie należy teraz arbitralnie wybierać modelu ani zmieniać ABI.

### 32.5. Wymagania dla linkera

- Każdy stos ma otrzymać osobne symbole początku, końca i granic ochronnych.
- Symbole muszą być kontrolowane przez asercje linkera: rozmiar, wyrównanie, kolejność i brak niezamierzonego nakładania.
- Sekcje stosów nie mogą być automatycznie włączane do ogólnego zakresu BSS, jeśli powoduje to mapowanie guard pages.
- Asercje muszą sprawdzać, czy zakresy ochronne nie należą do żadnego PT_LOAD po zaokrągleniu do stron.
- Rozmieszczenie musi być weryfikowane na gotowym ELF, a nie wyłącznie na podstawie tekstu skryptu linkera.
- Raport linkera lub niezależny analizator ELF powinien podawać dla każdego PT_LOAD: VA, PA, offset, `p_filesz`, `p_memsz`, flagi, `p_align`, zakres po zaokrągleniu do stron i sąsiednie luki.
- Weryfikator powinien odrzucać lukę ochronną pokrytą choćby częściowo przez segment po zaokrągleniu do 4 KiB.

### 32.6. Wymagania dla ładowacza i protokołu startowego

Ładowacz musi sprawdzać spójność manifestu zakresów z rzeczywistym ELF przed alokacją:
1. każdy segment jest poprawny, nie nakłada się i ma dozwolone prawa;
2. każdy stos i każda strona ochronna mają jeden, jednoznaczny właścicielski rekord;
3. żaden przydział stron segmentu nie obejmuje zakresu ochronnego;
4. każda strona ochronna jest wyrównana i nie koliduje z żadnym innym obiektem;
5. arytmetyka zaokrąglania do stron nie przepełnia się;
6. po alokacji dokładny zakres przydzielonych stron jest zgodny z planem;
7. błąd lub brak rekordu oznacza odrzucenie obrazu, nie domyślne mapowanie;
8. wszystkie dane przekazane jądru są trwałe po `ExitBootServices` i nie zależą od wskaźników firmware.

Zmiana struktury `VGK_BOOT_INFO` wymaga podniesienia wersji protokołu, walidacji rozmiaru i pól zarezerwowanych, testów zgodności UEFI/BIOS oraz aktualizacji dokumentu nadrzędnego. Nie wolno po cichu zmieniać znaczenia obecnego pola `reserved` bez jawnego kontraktu wersji.

### 32.7. Wymagania dla buildera i niezależnej kontroli

Builder musi mieć możliwość wyrażenia trzech odrębnych stanów:
- zakres wymagany jako Present z określonymi prawami;
- zakres wymagany jako nieobecny (Present=0);
- zakres nieznany lub poza zakresem kontroli (NIEZWERYFIKOWANY).

Dla zakresu nieobecnego builder powinien wykrywać wcześniejsze mapowanie, kolizję z segmentem, mapowanie tożsamościowe i pokrycie większym liściem. Jeśli konfliktu nie można usunąć w bezpieczny sposób, builder ma odrzucić nieaktywne tablice.

Niezależny czytnik musi odczytać gotowe tablice, a nie tylko powtórzyć listę wejściową buildera. Dla każdej strony ochronnej musi potwierdzić brak Present na wszystkich poziomach liścia, brak większego mapowania obejmującego zakres i brak alternatywnego aliasu naruszającego kontrakt. Sam brak wpisu w manifeście albo brak alokacji UEFI nie wystarcza.

### 32.8. Testy wymagane przed uznaniem kontraktu

**Testy ELF/linkera**
- PT_LOAD obejmuje guard page po zaokrągleniu do 4 KiB — odrzucenie;
- dwa PT_LOAD dzielą stronę — odrzucenie;
- guard page jest poza segmentami i ma jednoznaczny rekord manifestu — akceptacja planu;
- brak rekordu, niezgodny adres, długość, prawa lub wersja manifestu — odrzucenie;
- p_memsz kończy się przed granicą strony, a zaokrąglony przydział obejmuje stronę ochronną — odrzucenie;
- symbol guard page istnieje, lecz nie odpowiada faktycznej luce w ELF — odrzucenie.

**Testy ładowacza/protokołu**
- dokładny przydział stron nie obejmuje ochronnych stron;
- przydział zwrócony pod innym adresem jest zwalniany i kończy się błędem;
- częściowa awaria alokacji zwalnia wszystkie wcześniejsze zakresy;
- manifest i `VGK_BOOT_INFO` są wzajemnie zgodne;
- nieznana wersja lub niezerowane pole zarezerwowane jest odrzucane.

**Testy buildera/czytnika**
- mapowanie segmentu obok guard page pozostawia ją nieobecną;
- późniejsze mapowanie innego obiektu na guard page powoduje konflikt;
- większy liść obejmujący guard page jest odrzucany;
- czytnik wykrywa Present na guard page w dowolnym wymaganym korzeniu;
- brak dostępu do rzeczywistego OLD daje NIEZWERYFIKOWANY;
- błąd resolvera nie jest interpretowany jako brak Present;
- po niepowodzeniu buildera nieaktywne tablice są odrzucane jako całość.

### 32.9. Ograniczenia i decyzje pozostawione na przyszłość

- Nie wybrano jeszcze modelu A ani B.
- Nie zmieniono wersji `VGK_BOOT_INFO`.
- Nie dodano manifestu guard pages do ELF ani protokołu.
- Nie dodano funkcji mapowania zakresów nieobecnych ani niezależnego audytora gotowego ELF.
- Nie dodano funkcji usuwania mapowania w builderze; obecny publiczny interfejs jej nie deklaruje.
- Nie wykazano guard pages dla stosu startowego ani IST1–IST4.
- Nie wykonano pomiaru gotowego obrazu ELF w tej sesji; ustalenia pochodzą z treści skryptu linkera i źródeł walidatora/ładowacza/buildera.
- Nie uruchomiono istniejących testów ELF ani testów tablic stron.

### 32.10. Kryteria akceptacji

Kontrakt obrazu może zostać uznany za gotowy do implementacji dopiero wtedy, gdy:
1. wybrany model zakresów ochronnych jest zatwierdzony i wersjonowany;
2. gotowy ELF ma niezależnie zweryfikowane granice PT_LOAD i luki;
3. loader nie przydziela stron należących do zakresów ochronnych;
4. `VGK_BOOT_INFO` przekazuje kompletne i trwałe metadane;
5. builder mapuje zakresy wymagane i zachowuje zakresy nieobecne;
6. niezależny czytnik sprawdza faktyczne tablice i większe mapowania;
7. testy negatywne dowodzą, że przypadkowe mapowanie guard page blokuje gotowość;
8. UEFI i przyszły BIOS stosują ten sam jawny kontrakt;
9. raport rozróżnia PASS, FAIL i NIEZWERYFIKOWANY.

### 32.11. Kontrola zgodności dokumentacyjnej

Rozdział opisuje zależności między ELF, linkerem, ładowaczem, protokołem startowym i builderem. Nie zmienia kodu, linkera, formatu ELF, ABI, `VGK_BOOT_INFO`, tablic stron ani zachowania CPU.

**Powiązanie merytoryczne:** bezpieczeństwo pamięci, ochrona stosów, integralność obrazu startowego, walidacja zakresów i bezpieczne przekazanie sterowania. Nie przypisuje się niepotwierdzonych numerów punktów oryginalnego dokumentu nadrzędnego.

**Bez zmian:** zasada W^X, brak aktywacji CR3, obecne prawa segmentów, wersja protokołu startowego i wymaganie jawnego zatwierdzania zmian. Rozdział nie zatwierdza jeszcze implementacji guard pages.

**Wynik audytu:** obecny przepływ ELF poprawnie ogranicza i przydziela segmenty stronami oraz przekazuje jądru zakresy segmentów, ale nie przenosi semantyki nieobecnych stron ochronnych. Ochrona stosów wymaga osobnego, wersjonowanego kontraktu obrazu i zmian w linkerze, loaderze, protokole, builderze oraz niezależnym czytniku.

**Status prac:** tylko dokumentacja. Nie zmieniono kodu, linkera, ELF, ABI ani testów. Nie uruchamiano kompilacji, testów, CI, QEMU ani prób na fizycznym sprzęcie. CR3 pozostaje nieaktywowany.

## 33. Zgodność obiektów startowych z mapą pamięci firmware UEFI

### 33.1. Zakres kontroli

Sprawdzono przepływ od alokacji pamięci w ładowaczu UEFI do przekazania mapy jądru:
- `boot/uefi/bootx64.c`;
- `boot/uefi/uefi_memory_map.c`;
- `boot/uefi/uefi_elf_allocator.c`;
- `boot/uefi/uefi_page_table_pool.c`;
- `include/vgk_boot_info.h`;
- `src/memory.c`;
- ścieżkę budowania nieaktywnych tablic stron w `src/kernel_native.c`.

Jest to analiza statyczna kodu na badanej gałęzi. Nie uruchamiano kompilacji, testów, CI, QEMU ani prób na sprzęcie.

### 33.2. Co ładowacz robi prawidłowo

1. Obraz jądra jest ładowany do pamięci przez `AllocatePages(AllocateAnyPages, EfiLoaderData, ...)`.
2. Każdy segment ELF jest przydzielany pod dokładnym adresem przez `AllocatePages(AllocateAddress, EfiLoaderData, ...)`. Adapter sprawdza, czy firmware zwróciło dokładnie żądany adres.
3. Początkowa pula tablic stron jest przydzielana jako `EfiLoaderData`. Jej ewentualne powiększenie odbywa się przed udaną próbą `ExitBootServices`.
4. Ładowacz zamyka wolumin przed pobraniem końcowej mapy pamięci.
5. Bezpośrednio przed próbą `ExitBootServices` pobiera mapę przez `GetMemoryMap`, zapamiętuje `MapKey`, normalizuje deskryptory, aktualizuje rozmiar mapy i waliduje protokół startowy.
6. Jeśli preflight wymaga większej puli, alokacja i zwolnienie stron zmieniają mapę, więc kod wraca do początku pętli i pobiera mapę ponownie.
7. Po błędzie `ExitBootServices` z kodem `EFI_INVALID_PARAMETER` ładowacz ponawia pobranie mapy. Po rozpoczęciu prób nie wykonuje już zwalniania stron, zamykania protokołów ani powrotu do usług firmware; przy błędzie niekontynuowalnym zatrzymuje procesor.
8. Po sukcesie `ExitBootServices` przekazuje sterowanie do jądra. W badanej ścieżce nie widać późniejszego użycia usług Boot Services.

Ten przebieg ogranicza ryzyko użycia nieaktualnego klucza mapy. Nie stanowi jednak samodzielnego dowodu, że każdy fizyczny zakres VGK jest poprawnie sklasyfikowany i zajęty.

### 33.3. Normalizacja typów UEFI

`uefi_memory_map.c` rozpoznaje:
- Loader Code/Data i Boot Services Code/Data jako `VGK_MEMORY_BOOTLOADER`;
- Runtime Services Code/Data jako `VGK_MEMORY_FIRMWARE`;
- Conventional Memory jako `VGK_MEMORY_USABLE`;
- Unusable Memory jako `VGK_MEMORY_BAD`;
- ACPI Reclaim i ACPI NVS jako osobne kategorie;
- Reserved, MMIO i MMIO Port Space jako obszary nieprzeznaczone do zwykłej alokacji.

Nieobsługiwane typy, w tym PAL Code, Persistent Memory i Unaccepted Memory, trafiają zachowawczo do `VGK_MEMORY_RESERVED`. Normalizator sprawdza wersję i rozmiar deskryptora, wyrównanie, liczbę stron, przepełnienia, fizyczną szerokość adresową, pojemność bufora, sortuje wpisy i odrzuca nakładające się deskryptory.

Jest to właściwa zasada ostrożności: nieznany typ nie może zostać uznany za pamięć wolną. Sama normalizacja nie określa jednak, czy konkretny obiekt VGK leży w deskryptorze dozwolonego typu.

### 33.4. Kontrole istniejące po stronie jądra

`vgk_memory_init()`:
- wymaga poprawnego protokołu i niepustej mapy;
- odrzuca wpisy o zerowej długości, błędnym wyrównaniu, przepełnieniu i nakładaniu;
- dopuszcza do zwykłego alokatora wyłącznie wpisy `VGK_MEMORY_USABLE`;
- wyłącza z alokacji obszary protokołu, mapy, puli tablic, segmentów jądra, framebufferu i ograniczony zakres wokół RSDP;
- sprawdza, czy cała pula tablic stron znajduje się w zakresie oznaczonym `VGK_MEMORY_BOOTLOADER`.

W efekcie obszary Reserved, MMIO, Runtime/Firmware, ACPI Reclaim, ACPI NVS, Bad oraz nieznane typy nie trafiają do zwykłego alokatora. ACPI Reclaim nie jest przedwcześnie traktowana jako pamięć wolna. Jej ewentualne późniejsze odzyskanie wymaga osobnego, jawnego etapu po zakończeniu używania danych ACPI.

### 33.5. Luki: przydział obiektu a zgodność z deskryptorem

W obecnym kontrakcie występuje ważna asymetria. Pula tablic stron ma kontrolę przynależności do obszaru Loader, lecz analogiczna, pełna kontrola mapy firmware nie jest widoczna dla wszystkich pozostałych obiektów.

W szczególności:
1. Segmenty ELF są przydzielane przez UEFI jako `EfiLoaderData`, ale walidator `VGK_BOOT_INFO` sprawdza ich arytmetykę, flagi i kolizje między segmentami, a nie potwierdza ich pełnego pokrycia deskryptorami właściwego typu w końcowej mapie.
2. Walidator sprawdza adres i rozmiar bufora mapy oraz rozłączenie części zakresów, ale nie dowodzi, że cały obszar `VGK_BOOT_INFO` i cały bufor znormalizowanej mapy są pokryte przez deskryptory, które pozostają ważne po `ExitBootServices`.
3. Pula tablic jest sprawdzana jako Loader Memory, ale analogiczny test nie jest wspólną, ogólną kontrolą wszystkich przydziałów i obiektów.
4. Framebuffer jest walidowany pod kątem parametrów obrazu, a późniejszy builder wymaga bezpiecznej klasy pamięci podręcznej UC. Nie jest to to samo co pełny dowód zgodności jego fizycznego zakresu z deskryptorem firmware.
5. RSDP przechodzi odrębną walidację względem mapy i zawartości, a alokator wyłącza ograniczony zakres stron wokół jego adresu. Należy zachować rozróżnienie między samym RSDP a innymi tabelami ACPI, do których prowadzą jego wskaźniki; ich cykl życia i zasięg wymagają osobnego inwentarza.
6. `VGK_BOOT_INFO` nie zawiera obecnie jednolitego manifestu wszystkich zakresów fizycznych wraz z typem źródłowym, właścicielem, fazą życia i dowodem zgodności z deskryptorem.

Wniosek nie brzmi, że wykazano nielegalną alokację. Brzmi: dla wymienionych obiektów pełny dowód zgodności nie jest obecnie zapewniony przez sprawdzony kontrakt i nie powinien być oznaczany jako PASS bez dodatkowej kontroli.

### 33.6. Wymagany przyszły kontrakt inwentarza pamięci

Przed uznaniem mapy pamięci za podstawę bezpiecznej alokacji należy wprowadzić projekt wspólnego inwentarza zakresów. Każdy rekord powinien zawierać co najmniej:
- fizyczny początek i długość w postaci bezpiecznego przedziału półotwartego;
- nazwę obiektu i jego właściciela;
- typ deskryptora firmware, z którego pochodzi przydział;
- fazę życia: przed `ExitBootServices`, po nim, podczas działania jądra albo po zwolnieniu;
- źródło przydziału: UEFI `AllocatePages`, obszar firmware, urządzenie lub jawny zakres protokołu;
- informację, czy obszar może być zwykłą pamięcią RAM, pamięcią tylko do odczytu, pamięcią urządzenia czy obszarem nieużywalnym;
- wskazanie deskryptora lub deskryptorów, które w całości pokrywają zakres;
- status kontroli kolizji z innymi rekordami.

Inwentarz powinien obejmować co najmniej: segmenty ELF i ich zaokrąglone zakresy stron, pulę tablic, strukturę `VGK_BOOT_INFO`, bufor mapy firmware i mapę znormalizowaną, stos startowy i stosy IST, RSDP oraz używane tabele ACPI, framebuffer, okna MMIO oraz wszystkie dodatkowe bufory ładowacza, których zawartość lub adres jest potrzebny po przekazaniu sterowania.

Nie należy utożsamiać trzech odrębnych kwestii:
- fizyczny zakres jest legalnie przydzielony;
- zakres jest zarezerwowany przed ponowną alokacją;
- zakres jest mapowany pod określonym adresem wirtualnym i z określonymi prawami.

Każda z nich wymaga osobnego dowodu. Samo mapowanie tożsamościowe nie legalizuje użycia fizycznego obszaru Reserved lub MMIO jako RAM.

### 33.7. Wymagania dla typów i cyklu życia

1. Zwykła alokacja jądra może korzystać wyłącznie z jawnie dozwolonych zakresów pamięci RAM. Nie wolno alokować z Reserved, MMIO, Runtime Services, ACPI NVS, Unusable, Unaccepted ani nieznanych typów.
2. Loader Code/Data i Boot Services Code/Data mogą być używane jako przydziały ładowacza w trakcie startu, ale po `ExitBootServices` nie wolno wywoływać usług Boot Services. Zakresy nadal zajęte przez jądro lub protokół muszą pozostać zarezerwowane.
3. Runtime Services nie mogą być uznane za wolne. Jeżeli VGK zamierza korzystać z usług runtime, ich pamięć, mapowanie i przejście do `SetVirtualAddressMap` muszą mieć odrębny kontrakt. Jeżeli nie zamierza z nich korzystać, nadal nie oznacza to automatycznego prawa do nadpisania tych obszarów.
4. ACPI Reclaim pozostaje zarezerwowane do chwili, gdy wszystkie wymagane tabele i dane zostaną poprawnie odnalezione, zweryfikowane i skopiowane do pamięci kontrolowanej przez VGK. ACPI NVS pozostaje zarezerwowane.
5. MMIO i framebuffer wymagają osobnej klasyfikacji, kontroli rozmiaru, atrybutów pamięci podręcznej i braku kolizji z RAM. Nie wolno dodawać ich do puli zwykłych stron.
6. Każdy nieznany typ, niekompletny zakres lub brak dowodu pokrycia musi prowadzić do odmowy użycia obszaru albo statusu NIEZWERYFIKOWANY, nigdy do domyślnego PASS.

### 33.8. Końcowa mapa UEFI i ponawianie ExitBootServices

Obecna pętla ponownie pobiera mapę po zmianie puli oraz po `EFI_INVALID_PARAMETER`. To ważna właściwość, którą należy zachować. Przyszłe zmiany nie mogą wprowadzać alokacji ani zwalniania stron pomiędzy pobraniem mapy, uzyskaniem `MapKey` i próbą `ExitBootServices`, chyba że kontrolowana ścieżka retry od początku pobierze nową mapę i ponownie zweryfikuje wszystkie zależności.

Po sukcesie `ExitBootServices` nie wolno wywoływać Boot Services. Mapa przekazana jądru musi być kompletna, stabilna, nieuszkodzona i obejmować wszystkie przydziały, które nadal istnieją. Kontrola powinna wykazać zgodność `VGK_BOOT_INFO`, bufora mapy i zakresów obiektów z tą samą końcową wersją mapy, której klucz został zaakceptowany przez firmware.

### 33.9. Projekt testów przyszłych

Testy powinny obejmować:
- pełne pokrycie zakresu obiektu jednym deskryptorem dozwolonego typu;
- pokrycie przez kilka sąsiadujących deskryptorów tego samego dozwolonego typu;
- lukę jednego bajtu lub jednej strony w pokryciu;
- zakres wykraczający poza deskryptor;
- segment ELF w Reserved, MMIO, Runtime, ACPI NVS, Unusable i nieznanym typie;
- pulę tablic w Loader Data oraz celowo błędną pulę w innym typie;
- strukturę protokołu i bufor mapy poza dozwolonym zakresem;
- framebuffer i MMIO błędnie zaklasyfikowane jako zwykła RAM;
- ACPI Reclaim przed i po zakończeniu kopiowania wymaganych tabel;
- nakładanie się obiektów, także po zaokrągleniu do stron;
- zmianę mapy między pobraniem a `ExitBootServices`, prawidłowy retry oraz wyczerpanie prób;
- nieznany typ deskryptora, błędną wersję, niekompletny bufor i przepełnienie zakresu.

Testy muszą rozróżniać PASS, FAIL i NIEZWERYFIKOWANY. Brak danych, nieznany typ lub niepełne pokrycie nie mogą zostać zaliczone jako poprawna alokacja.

### 33.10. Kontrola zgodności dokumentacyjnej

**Dokument odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md` w gałęzi dokumentacyjnej PR #103.

Uzupełnienie opisuje istniejące mechanizmy, ujawnia granice dowodów i formułuje wymagania przyszłe. Nie zmienia wymagań nadrzędnych, nie zatwierdza nowego ABI, nie zmienia typu ani cyklu życia pamięci w kodzie i nie przyznaje prawa do używania obszarów zarezerwowanych.

**Punkty merytorycznie powiązane:** roboczo dotyczą obszarów alokacji i ochrony pamięci, integralności startu, bezpieczeństwa firmware, urządzeń i kontroli przed uruchomieniem. Numery aneksu rekonstrukcyjnego 1–59 pozostają niepotwierdzone przez właściciela; nie przypisuje się im statusu oryginalnych, zatwierdzonych numerów.

**Punkty niezmieniane:** pozostała treść Głównych założeń systemowych, w tym potwierdzone punkty 60, 61 i 65, nie jest zmieniana przez ten audyt. Nie wyciąga się wniosku o pełnej zgodności całego systemu z samego przeglądu dokumentacji.

**Wynik:** brak konfliktu dokumentacyjnego wykrytego w zakresie tej zmiany. Zgodność wszystkich fizycznych przydziałów z mapą firmware pozostaje niepotwierdzona do czasu wdrożenia i wykonania wspólnej kontroli.

### 33.11. Wniosek

Ładowacz prawidłowo korzysta z mechanizmu alokacji UEFI, normalizuje typy pamięci zachowawczo i odświeża mapę przed ponawianą próbą `ExitBootServices`. Jądro dopuszcza do zwykłej alokacji wyłącznie obszary oznaczone jako używalne i sprawdza położenie puli tablic stron w pamięci ładowacza.

Brakuje jednak wspólnej kontroli dowodzącej, że wszystkie fizyczne obiekty startowe VGK są w całości pokryte właściwymi deskryptorami końcowej mapy. To pozostaje zadaniem projektowym przed rozszerzeniem alokatora i przed uznaniem ochrony pamięci za gotową. Nie zmieniono kodu, protokołu, ABI ani testów.


## 34. Wczesny alokator stron fizycznych — rezerwy, zwalnianie i granice własności

### 34.1. Zakres kontroli

Przeprowadzono statyczny przegląd:
- `src/memory.c` i `include/vgk_memory.h`;
- `include/vgk_boot_info.h`;
- `tests/test_memory.c`;
- `boot/uefi/uefi_memory_map.c`;
- `boot/uefi/uefi_page_table_pool.c` i `tests/test_uefi_page_table_pool.c`;
- wcześniejszych ustaleń rozdziałów 31–33 dotyczących stosów, segmentów ELF i mapy firmware.

Nie uruchamiano testów. Wnioski opisują kod i testy obecne w gałęzi audytowej; nie stanowią potwierdzenia zachowania na uruchomionym komputerze.

### 34.2. Zasada włączania pamięci do puli

`vgk_memory_init()` rozpoczyna od wyczyszczenia stanu alokatora i odrzuca nieprawidłowy `VGK_BOOT_INFO`. Następnie:
1. oblicza liczbę wpisów mapy z rozmiaru i rozmiaru wpisu;
2. wymaga niepustej mapy i limitu `VGK_MEMORY_MAX_RANGES`;
3. sprawdza, czy cała pula tablic stron mieści się w ciągłym obszarze typu `VGK_MEMORY_BOOTLOADER`;
4. kontroluje poprawność, wyrównanie i brak nakładania wpisów mapy;
5. do listy wolnych stron dodaje wyłącznie wpisy `VGK_MEMORY_USABLE`;
6. pomija pamięć poniżej 1 MiB;
7. odejmuje od obszarów USABLE zakresy zarezerwowane przez VGK.

Normalizator UEFI mapuje Loader Code/Data i Boot Services Code/Data do `VGK_MEMORY_BOOTLOADER`, Conventional Memory do `VGK_MEMORY_USABLE`, Runtime Services do `VGK_MEMORY_FIRMWARE`, a typy nieznane i niewspierane do `VGK_MEMORY_RESERVED`. Dzięki temu nieznane typy nie trafiają do zwykłej puli alokatora.

### 34.3. Zakresy jawnie wyłączane z alokacji

Obecna tablica rezerw obejmuje:
- obszar struktury `VGK_BOOT_INFO`;
- bufor znormalizowanej mapy pamięci;
- całą pulę tablic stron, niezależnie od tego, czy została powiększona ponad początkowe 64 strony;
- każdy segment jądra ELF;
- framebuffer, jeżeli został przekazany;
- dwie strony obejmujące adres RSDP, jeżeli włączono flagę ACPI.

Zakresy są zaokrąglane do granic stron, sortowane po adresie i odejmowane od każdego obszaru USABLE. Algorytm przesuwa kursor przez kolejne rezerwy; zakresy nakładające się lub leżące poza aktualnym obszarem nie powodują ponownego dodania zajętych stron. Sąsiadujące odcinki wolnej pamięci mogą zostać scalone.

Liczba elementów tablicy rezerw jest ograniczona do `VGK_BOOT_MAX_KERNEL_SEGMENTS + 5`. Odpowiada to maksymalnie 16 segmentom oraz pięciu pozostałym kategoriom: protokół, mapa, pula, framebuffer i RSDP. Wymaga to zachowania tej relacji, jeżeli protokół otrzyma kolejne obiekty wymagające jawnej rezerwy.

### 34.4. Własność strony po przydziale i zwolnieniu

Alokator prowadzi ograniczony rejestr maksymalnie 128 aktywnych przydziałów. Przydział:
- wymaga dodatniej liczby stron i wyrównania będącego potęgą dwóch;
- wybiera zakres z listy wolnej pamięci;
- rozdziela wolny zakres na część przed przydziałem i po nim;
- zapisuje dokładną parę: adres bazowy i liczba stron;
- zmniejsza licznik wolnych stron.

Zwolnienie jest dozwolone tylko dla dokładnego adresu i rozmiaru zwróconych przez alokator. Częściowe zwolnienie, zmiana rozmiaru, podwójne zwolnienie i adres spoza rejestru aktywnych przydziałów są odrzucane. Po poprawnym zwolnieniu zakres jest wstawiany w porządku adresowym i scalany z sąsiadem po lewej, po prawej albo z oboma. Licznik wolnych stron jest aktualizowany dopiero po poprawnym przywróceniu zakresu.

Nagłówek jawnie ogranicza tę wersję do wczesnego, jednordzeniowego etapu uruchamiania. Nie jest to jeszcze alokator bezpieczny dla równoległego użycia przez wiele rdzeni ani pełny system własności stron dla procesów i sterowników.

### 34.5. Co potwierdzają istniejące testy

`tests/test_memory.c` zawiera testy:
- odrzucenia nakładającej się mapy i nieprawidłowego typu puli tablic;
- wymogu, aby cała pula mieściła się w obszarze Loader;
- pomijania pamięci poniżej 1 MiB;
- rezerwacji segmentu jądra nawet wtedy, gdy firmware oznaczyłby jego strony jako USABLE;
- wyrównania alokacji i ograniczeń liczby stron;
- rezerwacji dwóch stron wokół RSDP, gdy adres leży przy granicy strony;
- wyłączenia całej powiększonej puli 672 stron, a nie tylko początkowych 64;
- scalania zakresów przy zwalnianiu;
- limitu 128 aktywnych alokacji;
- deterministycznego testu fragmentacji, różnych wyrównań i zwalniania w zmienionej kolejności.

`tests/test_uefi_page_table_pool.c` sprawdza powiększanie puli, pełne zerowanie nowej puli, odrzucenie błędnego wyrównania, niepowodzenie alokacji i zwalniania oraz jawne zgłoszenie osieroconego przydziału. Test obejmuje również rozmiar 672 stron.

To są testy zapisane w repozytorium. W tej sesji nie zostały uruchomione i nie należy oznaczać ich jako PASS dla aktualnego SHA.

### 34.6. Granice dowodu i brakujące przypadki

1. Rezerwy alokatora są odejmowane tylko od wpisów USABLE. To chroni przed ponownym przydzieleniem wskazanych obiektów w puli, ale nie zastępuje niezależnego dowodu, że każdy taki obiekt ma prawidłowe pokrycie deskryptorami końcowej mapy firmware.
2. Obecne testy alokatora sprawdzają segment jądra, pulę i RSDP; nie stanowią pełnego testu wszystkich kombinacji rezerw struktury protokołu, mapy, framebufferu i wielu segmentów ELF.
3. Dwie strony rezerwowane wokół RSDP odpowiadają obecnej obsłudze RSDP. Nie są ogólnym mechanizmem rezerwowania wszystkich tabel ACPI. Pozostałe obszary ACPI pozostają poza zwykłą pulą, jeżeli mapa firmware zachowuje ich typ ACPI Reclaim lub ACPI NVS.
4. MMIO, Runtime Services, ACPI NVS, pamięć uszkodzona i nieznane typy są wyłączane przez klasyfikację mapy, a nie przez osobne wpisy w tablicy rezerw alokatora. Zmiana normalizatora musi zachować tę zasadę.
5. Tablica rezerw nie jest publicznym rejestrem właścicieli. Po inicjalizacji nie ma w niej widocznego dla innych modułów opisu, kto zajmuje zakres, dlaczego i do kiedy.
6. Brak synchronizacji wielordzeniowej jest jawnie ograniczeniem obecnego etapu. Nie wolno używać tej implementacji jako współbieżnego alokatora po uruchomieniu SMP bez osobnego mechanizmu blokowania lub atomowej kontroli.
7. Testy nie dowodzą, że fizyczne strony zwrócone przez alokator są dostępne pod oczekiwanym adresem wirtualnym po przyszłej zmianie CR3. Nagłówek wymaga, aby wywołujący dereferencjonował adres fizyczny tylko wtedy, gdy aktywne tablice zapewniają odpowiednie mapowanie tożsamościowe.

### 34.7. Wymagania przed rozszerzeniem alokatora

Przed dopuszczeniem alokatora do kolejnych etapów systemu należy:
- wprowadzić wspólny, niezależnie weryfikowany rejestr wszystkich zakresów fizycznych i ich właścicieli;
- potwierdzać, że każda rezerwa jest pokryta właściwym typem deskryptora i nie przecina obszaru niedozwolonego;
- rozszerzyć testy o rezerwację protokołu, mapy, framebufferu, wielu segmentów ELF, nakładania po zaokrągleniu stron i granice tablicy rezerw;
- sprawdzić, że błędna inicjalizacja pozostawia alokator w stanie niezainicjalizowanym i nie udostępnia częściowo zbudowanej listy;
- zachować dokładną kontrolę adresu i rozmiaru przy zwalnianiu oraz sprawdzić przepełnienia liczników i pojemności;
- przed SMP zaprojektować synchronizację, a przed zmianą mapowania — jawny kontrakt dostępności adresów wirtualnych;
- zachować rozdział pomiędzy stroną wolną, stroną zarezerwowaną, stroną przydzieloną i stroną aktualnie mapowaną.

### 34.8. Kontrola zgodności dokumentacyjnej

**Dokument odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md` w dokumentacyjnej gałęzi PR #103.

Rozdział opisuje stan obecny i braki dowodowe. Nie zmienia zasad nadrzędnych, nie przyznaje prawa do używania pamięci zastrzeżonej przez firmware i nie rozszerza zakresu działania alokatora.

**Punkty merytorycznie powiązane:** roboczo dotyczą bezpieczeństwa pamięci, przydziału zasobów, integralności startu, ochrony obiektów systemowych i weryfikacji przed uruchomieniem. Numery aneksu rekonstrukcyjnego 1–59 nadal wymagają potwierdzenia właściciela; nie są przedstawiane jako potwierdzone numery oryginalnych punktów.

**Punkty niezmieniane:** pozostała treść dokumentu nadrzędnego, w tym potwierdzone punkty 60, 61 i 65, nie jest zmieniana przez ten audyt. Nie stwierdza się pełnej zgodności całego VGK na podstawie tego rozdziału.

**Wynik:** brak konfliktu dokumentacyjnego wykrytego w zakresie tej zmiany. Poprawność alokatora na rzeczywistym sprzęcie oraz jego gotowość do SMP i przyszłej aktywacji CR3 pozostają niepotwierdzone.

### 34.9. Wniosek

Wczesny alokator ma konkretne zabezpieczenia: korzysta wyłącznie z obszarów USABLE, pomija niską pamięć, wyłącza znane obiekty startowe, pilnuje dokładnego zwalniania i scala sąsiednie wolne zakresy. Testy źródłowe obejmują istotne scenariusze rezerwacji puli i obsługi fragmentacji.

Nie jest to jednak jeszcze wspólny system zarządzania własnością wszystkich fizycznych zakresów. Najważniejsze dalsze zadania to niezależna kontrola kompletności rezerw, pełniejsze testy wszystkich obiektów startowych i synchronizacja przed uruchomieniem wielu rdzeni. Nie zmieniono kodu, protokołu, ABI ani testów.


## 35. ACPI — czas życia RSDP, RSDT/XSDT, tabel i pamięci ACPI Reclaim

### 35.1. Zakres kontroli

Przejrzano:
- `boot/uefi/bootx64.c` — wykrywanie RSDP, walidację, przekazanie adresu i końcową mapę UEFI;
- `boot/uefi/uefi_memory_map.c` — normalizację typów pamięci firmware;
- `include/vgk_boot_info.h` — pola protokołu startowego i flagę ACPI;
- `include/vgk_acpi.h` oraz `src/acpi.c` — walidację RSDP, wyszukiwanie RSDT/XSDT, odczyt SDT i parsowanie MADT;
- `src/memory.c` — rezerwowanie stron RSDP i zasady budowy listy wolnej pamięci;
- `tests/test_acpi.c` i `tests/test_acpi_madt.c` — zapisane scenariusze testowe.

To przegląd statyczny. Testów nie uruchamiano.

### 35.2. Jak ładowacz znajduje i przekazuje RSDP

W `boot/uefi/bootx64.c` ładowacz:
1. przegląda `EFI_CONFIGURATION_TABLE`;
2. preferuje wpis z GUID ACPI 2.0;
3. zapamiętuje pierwszy poprawny wpis ACPI 1.0 jako rezerwowy;
4. sprawdza sygnaturę `RSD PTR `, sumę kontrolną pierwszych 20 bajtów, a dla wersji 2+ długość i rozszerzoną sumę kontrolną;
5. zapisuje adres fizyczny wskazanego obiektu w `boot_info.acpi_rsdp_address` i ustawia `VGK_BOOT_FLAG_ACPI`.

Ładowacz nie kopiuje całej tabeli RSDP do własnego bufora. Przekazuje jej adres fizyczny. Weryfikacja wykonywana przy przejęciu kontroli przez jądro ponownie sprawdza RSDP względem znormalizowanej mapy i szerokości adresu fizycznego CPU.

Wniosek: adres RSDP jest elementem kontraktu przekazania, a nie wskaźnikiem do struktury UEFI, którą wolno dalej obsługiwać przez usługi firmware. Po `ExitBootServices` jądro musi korzystać z własnego mapowania i czytnika pamięci fizycznej.

### 35.3. Typy pamięci dopuszczane do odczytu ACPI

`src/acpi.c` dopuszcza do odczytu tabel ACPI zakresy typu:
- `VGK_MEMORY_ACPI_RECLAIM`;
- `VGK_MEMORY_ACPI_NVS`;
- `VGK_MEMORY_FIRMWARE`.

Odrzuca zwykłe `VGK_MEMORY_USABLE`, `VGK_MEMORY_RESERVED`, `VGK_MEMORY_MMIO`, `VGK_MEMORY_BAD` i pozostałe typy, których nie uznaje za czytelne źródło tabel ACPI.

Kontrola zakresu wymaga:
- niepustej i uporządkowanej mapy bez nakładania wpisów;
- poprawnych arytmetycznie granic wszystkich wpisów mapy;
- pełnego pokrycia żądanego przedziału, również gdy przechodzi on przez sąsiadujące deskryptory;
- braku luk i przepełnienia;
- zmieszczenia całego zakresu w fizycznej szerokości adresowej CPU.

Jest to istotna ochrona: sam poprawny adres z RSDP nie uprawnia do odczytu dowolnej pamięci fizycznej.

### 35.4. Przepływ RSDP → RSDT/XSDT → MADT

Parser:
1. sprawdza RSDP i wybiera XSDT, jeśli rozszerzony wskaźnik jest niezerowy; w przeciwnym razie używa RSDT;
2. odczytuje nagłówek tablicy głównej przez przekazany callback fizycznego odczytu;
3. kontroluje sygnaturę, długość, pełne pokrycie mapą i sumę kontrolną;
4. wymaga, aby obszar wpisów miał długość podzielną przez rozmiar adresu 4 lub 8 bajtów;
5. ogranicza liczbę wpisów katalogu do 256;
6. sprawdza każdy adres tabeli podrzędnej przed odczytem jej nagłówka;
7. wyszukuje dokładnie jedną tabelę `APIC` (MADT), sprawdza jej długość i sumę kontrolną;
8. publikuje referencję MADT dopiero po poprawnym zakończeniu wyszukiwania.

Odczyt fizyczny jest przekazywany przez `VGK_ACPI_PHYSICAL_READ`. Kontrakt wymaga, aby callback zgłosił sukces dopiero po skopiowaniu całego żądanego zakresu. Parser nie powinien rzutować dowolnego adresu fizycznego na wskaźnik C.

Parser MADT tworzy ograniczoną strukturę danych bez wskaźników firmware. Kontroluje rozmiary rekordów, limity liczby procesorów i kontrolerów, pola zarezerwowane, duplikaty oraz adresy MMIO Local APIC/IOAPIC. Dalszy plan MMIO wymaga pokrycia strony dokładnie jednym wpisem typu MMIO albo Reserved; nie akceptuje RAM ani fragmentarycznego pokrycia.

### 35.5. Co dzieje się z pamięcią ACPI Reclaim

Normalizator UEFI mapuje `EfiACPIReclaimMemory` na `VGK_MEMORY_ACPI_RECLAIM`, a `EfiACPIMemoryNVS` na `VGK_MEMORY_ACPI_NVS`.

Wczesny alokator w `src/memory.c` dodaje do listy wolnej pamięci wyłącznie zakresy `VGK_MEMORY_USABLE`. Pamięć ACPI Reclaim nie jest więc obecnie automatycznie oddawana do alokatora. Podobnie ACPI NVS pozostaje poza zwykłą pulą.

To zachowawcze zachowanie chroni tabele przed przypadkowym nadpisaniem, ale nie jest jeszcze pełną obsługą odzyskiwania pamięci ACPI Reclaim. W przejrzanym kodzie nie znaleziono procedury, która:
- ustala kompletny zbiór tabel i podtabel ACPI potrzebnych po inicjalizacji;
- kopiuje potrzebne dane do pamięci należącej do jądra;
- zapisuje trwały, zweryfikowany wynik parsowania;
- dowodzi, że żaden aktywny moduł nie zachowuje wskaźnika do starego obszaru;
- zmienia klasyfikację odpowiednich stron i przekazuje je do alokatora dopiero po spełnieniu tych warunków.

Nie wolno zatem traktować nazwy „Reclaim” jako zgody na natychmiastowe zwolnienie. To możliwość przyszłego odzyskania, a nie dowód, że dany zakres jest już niepotrzebny.

### 35.6. Rezerwa RSDP a pozostałe tabele

Podczas inicjalizacji alokatora `src/memory.c` dodaje rezerwę obejmującą dwie strony 4 KiB, począwszy od strony zawierającej `acpi_rsdp_address`, jeśli ustawiona jest flaga ACPI. Dwie strony wystarczają na maksymalną długość RSDP 4096 bajtów nawet wtedy, gdy początek obiektu nie jest wyrównany do strony.

Ta rezerwa chroni sam RSDP przed przypadkowym ponownym przydzieleniem, jeśli jego okolica zostałaby sklasyfikowana jako USABLE. Nie jest jednak rejestrem własności całego grafu ACPI: nie rezerwuje automatycznie RSDT/XSDT, MADT, FADT, DSDT, SSDT ani innych tabel wskazywanych pośrednio.

W normalnym przepływie UEFI tabele te powinny zachować klasyfikację ACPI Reclaim, ACPI NVS lub inną nieużywalną dla zwykłego alokatora kategorię. Niezależny audyt musi jednak potwierdzić ich rzeczywiste pokrycie końcową mapą, zamiast polegać wyłącznie na oczekiwanym typie firmware.

### 35.7. Pokrycie testami w repozytorium

`tests/test_acpi.c` zawiera testy RSDP:
- wersji 1 i 2+ oraz obu sum kontrolnych;
- długości minimalnej, maksymalnej i przekraczającej limit;
- zakresów ACPI Reclaim, ACPI NVS i Firmware;
- odrzucenia Reserved i luk w mapie;
- adresu zero, przepełnienia i przekroczenia fizycznej szerokości CPU;
- nieuporządkowanej i nakładającej się mapy.

`tests/test_acpi_madt.c` zawiera testy:
- RSDT i XSDT, w tym przejście awaryjne do RSDT;
- błędnych sum kontrolnych, długości, duplikatów MADT i zbyt dużego katalogu;
- błędnego adresu tabeli i niepowodzenia callbacku;
- rekordów MADT, duplikatów, błędnych pól i przekroczenia limitów;
- odrzucania adresów kontrolerów wskazujących na ACPI Reclaim zamiast MMIO;
- odrzucania luk, częściowego pokrycia i nakładających się wpisów;
- planowania mapowań MMIO UC+NX oraz konfliktu z wcześniejszym aliasem cacheable.

Są to testy zapisane w repozytorium, nie wynik wykonania w tej sesji. Nie potwierdzają one jeszcze odzyskiwania ACPI Reclaim ani poprawności cyklu życia tabel podczas rzeczywistego startu.

### 35.8. Braki dowodowe i wymagania przed odzyskiwaniem pamięci

Przed zwolnieniem choćby jednego zakresu ACPI Reclaim wymagane są:
1. **Inwentaryzacja:** lista wszystkich tabel i podtabel osiągalnych z RSDP, wraz z adresem, długością, typem pamięci, sumą kontrolną i zależnościami.
2. **Pełne pokrycie mapą:** każdy bajt tabeli musi być pokryty przez dozwolone deskryptory; nie wolno akceptować luk, nakładania ani nieznanych typów.
3. **Kopia danych:** wszystkie struktury potrzebne po odzyskaniu muszą zostać skopiowane do pamięci jądra albo przekształcone w zweryfikowane struktury bez wskaźników firmware.
4. **Brak starych referencji:** żaden sterownik, moduł, kolejka inicjalizacji ani kod diagnostyczny nie może zachować adresu do zwalnianego obszaru.
5. **Rozdzielenie NVS:** ACPI NVS nigdy nie podlega tej samej regule zwalniania co ACPI Reclaim. NVS może przechowywać stan wymagany przez firmware, w tym podczas uśpienia i wznowienia.
6. **Transakcyjność:** niekompletna kopia, błąd checksum, nieznana tabela krytyczna lub brak miejsca oznaczają brak zwolnienia całego rozpatrywanego zakresu.
7. **Dowód stronowy:** odzyskiwanie odbywa się na pełnych stronach. Strona zawierająca choć część danych nadal potrzebnych musi pozostać zajęta.
8. **Audyt mapowań:** przed ponownym użyciem strony trzeba wykazać, że nie pozostaje aktywne mapowanie, alias lub urządzenie DMA, które może odwoływać się do starych danych.
9. **Testy negatywne:** błędne długości, zagnieżdżone odwołania, cykle/duplikaty, tabele przecinające deskryptory, mieszane typy pamięci, częściowe strony, brak miejsca, błąd odczytu i próba podwójnego zwolnienia.
10. **Testy pozytywne:** kompletny graf ACPI, poprawne kopie, brak starych referencji, zwolnienie wyłącznie pełnych stron oraz kontrola, że ACPI NVS i MMIO pozostają nietknięte.

Do czasu wdrożenia i weryfikacji takiego mechanizmu właściwa polityka VGK to zachować ACPI Reclaim poza listą wolnych stron. ACPI NVS, Runtime Services, Reserved i MMIO pozostają poza zwykłym alokatorem.

### 35.9. Kontrola zgodności dokumentacyjnej

**Dokumenty odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md`.

Rozdział opisuje stan obecny i warunki przyszłego odzyskiwania pamięci. Nie zmienia protokołu `VGK_BOOT_INFO`, wersji ABI, klasyfikacji mapy ani zasad nadrzędnych.

**Punkty merytorycznie powiązane:** bezpieczny start, ochrona pamięci, kontrola zakresów fizycznych, integralność danych firmware i zarządzanie cyklem życia zasobów. Numery aneksu rekonstrukcyjnego 1–59 nie są przedstawiane jako potwierdzone numery oryginalnych punktów.

**Punkty niezmieniane:** pozostała treść dokumentu nadrzędnego, w tym potwierdzone punkty 60, 61 i 65, nie jest zmieniana przez ten audyt. Rozdział nie stanowi dowodu pełnej zgodności całego VGK.

**Wynik:** w zakresie opisanej dokumentacji nie wykryto sprzeczności z zasadą zachowawczego zarządzania pamięcią. Odzyskiwanie ACPI Reclaim pozostaje niezaimplementowane i niedopuszczone do użycia.

### 35.10. Wniosek

VGK ma podstawy do bezpiecznego odczytu ACPI: waliduje RSDP, katalog RSDT/XSDT, sumy kontrolne, zakresy fizyczne i rekordy MADT; używa callbacku odczytu zamiast bezpośredniego rzutowania dowolnych adresów fizycznych. Istnieją też testy negatywne dla wielu błędów struktury i mapy.

Obecny alokator nie odzyskuje pamięci ACPI Reclaim, co jest bezpieczniejsze niż przedwczesne zwolnienie. Brakuje jednak formalnego inwentarza całego grafu tabel, mechanizmu kopii i dowodu braku starych referencji. Nie zmieniono kodu, protokołu, ABI ani testów.


## 36. Zakres obsługi ACPI poza MADT — FADT, DSDT, SSDT i zależności tabel

### 36.1. Zakres kontroli

Ponownie przejrzano:
- `include/vgk_acpi.h`;
- `src/acpi.c`, w szczególności `vgk_acpi_find_madt`, odczyt nagłówków SDT i kontrolę sum;
- `tests/test_acpi.c`;
- `tests/test_acpi_madt.c`;
- wcześniejsze ustalenia rozdziałów 35 i 34 dotyczące czasu życia tabel oraz rezerwowania stron.

Celem jest ustalenie, czy aktualny parser ACPI rozpoznaje i waliduje tabele poza MADT. To audyt statyczny; testów nie uruchamiano.

### 36.2. Co robi obecny katalog RSDT/XSDT

Publiczny interfejs `vgk_acpi_find_madt` ma jedno zadanie: przejść od RSDP do RSDT albo XSDT i zwrócić dokładnie jedną referencję MADT.

Obecna ścieżka:
1. waliduje RSDP i jego pełny zakres;
2. wybiera XSDT, jeśli RSDP w wersji 2+ zawiera niezerowy adres XSDT; w przeciwnym razie używa RSDT;
3. sprawdza sygnaturę, długość, rozmiar wpisów, limit 256 wpisów i sumę kontrolną tabeli głównej;
4. odczytuje każdy adres podrzędnej tabeli;
5. sprawdza zakres i nagłówek każdej wskazanej tabeli;
6. dla sygnatury `APIC` dodatkowo sprawdza minimalną długość MADT i jej sumę kontrolną;
7. odrzuca więcej niż jedną tabelę MADT i publikuje referencję dopiero po zakończeniu przeglądu katalogu.

Ważne rozróżnienie: dla tabel innych niż MADT kod sprawdza nagłówek i zadeklarowaną długość oraz czy cały zakres jest czytelny według mapy. Nie oblicza jednak ich pełnej sumy kontrolnej ani nie parsuje ich zawartości. Odczyt nagłówka nie jest pełną walidacją tabeli.

### 36.3. FADT — brak osobnego kontraktu

W przejrzanym publicznym nagłówku nie ma typu danych FADT ani funkcji, która:
- wyszukuje dokładnie jedną tabelę `FACP`;
- waliduje pełną strukturę FADT odpowiednio do jej rewizji i długości;
- sprawdza sumę kontrolną całej tabeli;
- weryfikuje pola zarezerwowane i wzajemną zgodność starszych oraz rozszerzonych adresów;
- wybiera i waliduje wskaźnik do DSDT;
- opisuje, które pola FADT są faktycznie potrzebne VGK.

Obecny katalog może odczytać nagłówek wpisu FADT podczas poszukiwania MADT, ale nie publikuje zweryfikowanej referencji FADT. Nie wolno traktować tego jako obsługi FADT.

Przyszły parser musi respektować rewizję i długość tabeli: nie odczytywać pól, których nie obejmuje zadeklarowana struktura, oraz nie zakładać, że wszystkie pola obecne w nowszej wersji istnieją w starszej. Adresy fizyczne DSDT i innych obiektów muszą przejść te same kontrole zakresu, typu pamięci, szerokości fizycznej i callbacku odczytu.

### 36.4. DSDT i SSDT — brak parsowania AML

W przejrzanym kodzie nie znaleziono:
- funkcji wyszukującej i walidującej DSDT wskazaną przez FADT;
- enumeracji SSDT z katalogu RSDT/XSDT jako osobnej, zweryfikowanej kolekcji;
- parsera AML;
- kontroli limitów stosu, głębokości, liczby obiektów i rozmiaru danych AML;
- modelu rozstrzygania nazw, zakresów i nadpisań pomiędzy DSDT a SSDT;
- mechanizmu kopiowania AML do pamięci należącej do jądra.

Nie ma więc podstaw, aby twierdzić, że VGK interpretuje konfigurację platformy opisaną przez AML. Obecna obsługa MADT dostarcza ograniczone dane topologii przerwań; nie jest ogólną implementacją ACPI ani AML.

Jeżeli VGK w przyszłości będzie potrzebował danych z DSDT/SSDT, należy najpierw ustalić minimalny wymagany podzbiór AML. Pełny interpreter AML to osobny, rozbudowany komponent i nie powinien zostać przypadkowo włączony do ścieżki startowej.

### 36.5. Zasady bezpiecznego rozszerzenia katalogu

Przyszły interfejs katalogu ACPI powinien:
1. zwracać ograniczoną, wskaźnikowo niezależną listę referencji tabel, a nie surowe wskaźniki firmware;
2. zachować oryginalną sygnaturę, adres, długość, rewizję, źródło (RSDT/XSDT) i wynik walidacji;
3. sprawdzać pełne pokrycie zakresu przez dozwolone typy pamięci przed każdym odczytem;
4. odrzucać nieprawidłowe długości, przepełnienia, luki, nakładanie wpisów mapy i adresy poza fizyczną szerokością CPU;
5. ograniczać liczbę wszystkich wpisów, całkowitą liczbę bajtów i liczbę tabel każdego rodzaju;
6. wykrywać powtarzające się adresy, duplikaty sygnatur wymagających unikalności oraz cykle w zależnościach tabel;
7. sprawdzać sumę kontrolną każdej tabeli, zanim jej zawartość zostanie użyta;
8. odróżniać błąd odczytu, błąd struktury, brak wymaganej tabeli i nieobsługiwaną rewizję;
9. nie publikować częściowego wyniku po błędzie tabeli wymaganej do danego zadania;
10. nie interpretować AML w parserze nagłówków SDT ani w procedurze wczesnego startu, dopóki nie istnieje osobny, ograniczony kontrakt interpretera.

Nie wszystkie tabele muszą być wymagane do uruchomienia VGK. Wymagane są tylko te, od których zależy konkretna funkcja, którą system zamierza aktywować. Brak opcjonalnej tabeli nie powinien być mylony z poprawnością jej zawartości.

### 36.6. Czas życia danych i granica ACPI Reclaim

Walidacja FADT, DSDT lub SSDT nie daje automatycznie prawa do zwolnienia ich pamięci. Przed odzyskaniem odpowiednich stron trzeba:
- zakończyć odczyt i walidację wszystkich tabel potrzebnych do funkcji VGK;
- skopiować potrzebne pola do struktur należących do jądra;
- jeżeli potrzebne jest AML, skopiować cały zatwierdzony zakres AML albo zachować formalnie zarządzany, trwały obszar;
- usunąć wszystkie referencje do fizycznych adresów oryginalnych tabel;
- zachować ACPI NVS i inne typy pamięci nieprzeznaczone do odzyskiwania;
- zwalniać wyłącznie całe strony, których żaden inny obiekt ani tabela nie współdzieli.

Do czasu wdrożenia takiego procesu ACPI Reclaim pozostaje poza zwykłym alokatorem. Nie wolno zwalniać go na podstawie samego faktu, że parser odczytał nagłówek albo sumę kontrolną.

### 36.7. Wymagane testy

Przyszłe testy katalogu i FADT powinny obejmować:
- brak FADT, jedną FADT i duplikat FADT;
- błędną sygnaturę, długość minimalną, długość krótszą od pola używanego przez parser i długość przekraczającą limit;
- niezgodność sumy kontrolnej i błąd callbacku w środku odczytu;
- wskaźnik DSDT zerowy, niekanoniczny, poza szerokością fizyczną, wskazujący lukę albo pamięć niedozwolonego typu;
- starszą i nowszą rewizję FADT, w tym brak pól dostępnych dopiero w późniejszej rewizji;
- sprzeczne starsze i rozszerzone pola adresowe;
- wielokrotne wpisy DSDT/SSDT, powtarzające się adresy i przekroczenie limitów;
- tabelę przecinającą kilka sąsiadujących deskryptorów oraz tabelę przecinającą lukę;
- sumę kontrolną i długość każdej tabeli SSDT/DSDT;
- AML pusty, ucięty, z niepoprawną długością pakietu, nadmierną głębokością i przekroczeniem limitu zasobów;
- błąd w jednej tabeli przy sprawdzeniu, że parser nie publikuje częściowego grafu jako kompletnego;
- testy czasu życia, które wykazują brak odwołań do oryginalnych zakresów przed zwolnieniem ACPI Reclaim.

Wszystkie nowe testy muszą pozostać odróżnione od testów już obecnych. Ten rozdział nie twierdzi, że którykolwiek z wymienionych brakujących testów już istnieje.

### 36.8. Kontrola zgodności dokumentacyjnej

**Dokumenty odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md`.

Rozdział opisuje aktualny zakres parsera i wymagania przyszłego rozszerzenia. Nie zmienia protokołu startowego, ABI, mapy pamięci, polityki alokatora ani zasad nadrzędnych.

**Punkty merytorycznie powiązane:** bezpieczny odczyt danych firmware, ochrona pamięci, kontrola adresów fizycznych, integralność konfiguracji sprzętu i zarządzanie cyklem życia zasobów.

**Numery punktów:** nie przypisuje się numerów z aneksu rekonstrukcyjnego 1–59 jako potwierdzonych numerów oryginalnych. Potwierdzone punkty 60, 61 i 65 nie są zmieniane przez ten rozdział.

**Wynik:** w zakresie dokumentacyjnego opisu nie wykryto konfliktu z zasadą zachowawczego odczytu i zarządzania pamięcią. Obsługa FADT/DSDT/SSDT oraz AML pozostaje niepotwierdzona i nie jest deklarowana jako zaimplementowana.

### 36.9. Wniosek

Aktualny parser ACPI jest celowo ograniczony do wykrywania i parsowania MADT. Katalog RSDT/XSDT kontroluje nagłówki wskazanych tabel, ale poza MADT nie wykonuje pełnej walidacji ich sum kontrolnych ani nie publikuje zweryfikowanych referencji. FADT, DSDT, SSDT i AML nie mają w przejrzanym interfejsie osobnego kontraktu obsługi.

Najbezpieczniejszym kolejnym krokiem jest zaprojektowanie ograniczonego katalogu tabel i walidatora FADT, a dopiero później decyzja, czy VGK potrzebuje jakiegokolwiek podzbioru AML. Pamięć ACPI Reclaim pozostaje zarezerwowana. Nie zmieniono kodu, protokołu, ABI ani testów.


## 37. Zarządzanie zasilaniem i resetem platformy — granice ACPI, UEFI i jądra

### 37.1. Zakres kontroli

Sprawdzono aktualny stan gałęzi `docs/pci-audit-followup` w repozytorium VGK, w szczególności:
- `include/vgk_acpi.h` i `src/acpi.c`;
- `src/kernel_native.c`;
- `boot/uefi/uefi_services.h` i `boot/uefi/bootx64.c`;
- `include/vgk_boot_info.h`;
- `src/apic_mapping.c` i `include/vgk_apic_mapping.h`;
- listę plików repozytorium oraz reguły budowania w `Makefile`.

Wyszukiwanie objęło funkcje i nazwy związane z FADT/FACP, PM1, rejestrem resetu ACPI, portami I/O resetu, UEFI ResetSystem, wyłączeniem i restartem. Jest to kontrola kodu i deklaracji interfejsów, nie próba sterowania sprzętem.

### 37.2. Obecny zakres UEFI

W `boot/uefi/uefi_services.h` VGK definiuje ograniczony prefiks Boot Services, potrzebny między innymi do alokacji stron, pobierania mapy pamięci, obsługi protokołów i `ExitBootServices`.

W przejrzanej definicji nie ma interfejsu UEFI Runtime Services ani wskaźnika do funkcji `ResetSystem`. W `boot/uefi/bootx64.c` nie znaleziono wywołania tej funkcji.

Wniosek: nie ma podstaw, aby uznać, że obecny program startowy VGK udostępnia jądru lub użytkownikowi sprawdzony mechanizm restartu przez UEFI. Sam fakt, że firmware może implementować Runtime Services, nie oznacza, że VGK zachowuje ich wskaźniki i używa ich zgodnie z kontraktem po zakończeniu Boot Services.

### 37.3. Obecny zakres jądra

W `src/kernel_native.c` istnieją funkcje `outb` i `inb`, wykorzystywane przez obsługę portu szeregowego COM1. Ich istnienie nie jest ogólnym sterownikiem ACPI ani zgodą na zapis do dowolnych portów platformy.

W tym pliku obsługa ACPI służy do:
- walidacji RSDP;
- odnalezienia i parsowania MADT;
- sprawdzenia danych topologii APIC;
- przygotowania planu mapowania okien MMIO kontrolerów przerwań;
- diagnostyki adresów kontrolerów.

Nie znaleziono kodu odczytującego i walidującego FADT w celu sterowania zasilaniem, interpretującego rejestry PM1, obsługującego blok kontroli ACPI ani wykonującego reset przez rejestr wskazany przez FADT.

W repozytorium nie znaleziono osobnego modułu zarządzania energią, sterownika ACPI power management ani publicznego interfejsu poleceń wyłączania i restartu.

### 37.4. Dlaczego nie wolno utożsamiać APIC z zarządzaniem energią

MADT opisuje topologię kontrolerów przerwań i ich adresy. APIC służy do dostarczania i kierowania przerwaniami. Nie zastępuje FADT ani mechanizmów kontroli zasilania platformy.

Przygotowany plan mapowania Local APIC/IOAPIC nie daje prawa do:
- zapisu do rejestrów PM1;
- wykonania sekwencji wyłączenia zasilania;
- uruchomienia resetu platformy;
- zmiany stanów uśpienia;
- odczytu lub zapisu rejestrów, których opis i dostępność nie zostały zweryfikowane.

Nie należy również zakładać, że każda maszyna ma klasyczny zestaw rejestrów PM1. FADT może opisywać różne modele sprzętowe, w tym platformę z interfejsem Hardware Reduced ACPI. Przyszły sterownik musi rozpoznawać właściwy model zamiast wykonywać stałe operacje na uniwersalnie założonych portach.

### 37.5. Wymagania dla przyszłego walidatora FADT i sterownika

Przed pierwszym zapisem do sprzętu potrzebne będą co najmniej:
1. pełna walidacja FADT: sygnatura, długość, rewizja, checksum, zakres fizyczny, typ pamięci i kompletność odczytu;
2. bezpieczne odczytywanie tylko pól obecnych w danej rewizji;
3. jawne rozpoznanie flag Hardware Reduced ACPI i odmowa użycia klasycznych rejestrów PM1, jeśli nie mają zastosowania;
4. walidacja opisów Generic Address Structure (GAS): przestrzeń adresowa, szerokość, przesunięcie bitowe, dostępna długość i wyrównanie;
5. odróżnienie przestrzeni System I/O od System Memory oraz odrzucanie nieobsługiwanych przestrzeni;
6. sprawdzenie, czy zakres rejestru jest dozwolony przez mapę pamięci i czy mapowanie MMIO nie tworzy konfliktującego aliasu;
7. osobna walidacja pól kontroli uśpienia, bloków PM1 i rejestru resetu;
8. jawna polityka dla nieobsługiwanych, niekompletnych lub sprzecznych danych firmware — bez zapisu i bez raportowania powodzenia;
9. ograniczony interfejs sterownika, który nie pozwala zwykłemu kodowi przekazywać dowolnego portu lub adresu fizycznego do instrukcji I/O;
10. ścieżka diagnostyczna, która rozróżnia „funkcja nieobsługiwana”, „dane firmware niepoprawne”, „sprzęt nie potwierdził operacji” i „operacja zakończona”.

Nie należy implementować jednego uniwersalnego zapisu do portu PM1 ani jednej stałej wartości resetu dla wszystkich komputerów.

### 37.6. Bezpieczna kolejność przyszłego wdrożenia

Zalecana kolejność:
1. katalog i walidator FADT bez zapisu do urządzeń;
2. testy syntetycznych FADT dla różnych rewizji i modeli platform;
3. parser oraz walidator GAS;
4. osobny plan dostępu do rejestrów, bez wykonywania operacji;
5. testy mapowania i kontroli uprawnień;
6. sterownik tylko dla jawnie obsługiwanego modelu platformy;
7. oddzielne wdrożenie restartu i wyłączenia, z bezpiecznym zachowaniem przy braku wsparcia;
8. dopiero po testach emulowanych i przeglądzie — próby na fizycznym sprzęcie.

Wyłączenie i restart muszą być osobnymi operacjami. Restart nie może być traktowany jako zastępczy sposób wyłączenia, a nieudana operacja nie może być raportowana jako sukces.

### 37.7. Wymagane testy

Testy walidatora i planowania powinny obejmować:
- FADT brakujący, zduplikowany, ucięty, z błędną sygnaturą i błędną sumą;
- rewizje i długości, które nie zawierają pól rozszerzonych;
- adresy zerowe, przepełnione, poza fizyczną szerokością CPU i wskazujące niedozwolone typy pamięci;
- GAS z nieobsługiwaną przestrzenią, szerokością zero, nadmierną szerokością, niepoprawnym przesunięciem i niewłaściwym wyrównaniem;
- klasyczny model PM1 oraz Hardware Reduced ACPI;
- brak i sprzeczność pól resetu;
- zakres rejestru przecinający lukę mapy firmware;
- odmowę zapisu przy nieznanym modelu platformy;
- brak przypadkowego dostępu do portów COM1 i innych niepowiązanych urządzeń;
- symulację błędu operacji i potwierdzenia jej wyniku;
- dowód, że parser i plan nie wykonują operacji sprzętowych.

Testy muszą używać kontrolowanego środowiska lub atrap dostępu do sprzętu. Nie wolno testować wyłączania prawdziwej maszyny w zwykłym teście jednostkowym.

### 37.8. Kontrola zgodności dokumentacyjnej

**Dokumenty odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md`.

Rozdział dokumentuje stan kodu i wymagania przyszłego sterownika. Nie dodaje jeszcze obsługi zasilania, nie zmienia ABI, protokołu startowego, mapy pamięci, konfiguracji APIC ani zasad nadrzędnych.

**Punkty merytorycznie powiązane:** bezpieczny start, kontrolowany dostęp do sprzętu, integralność danych firmware, ochrona pamięci i jawna autoryzacja operacji systemowych.

**Numery punktów:** nie przypisuje się numerów z aneksu rekonstrukcyjnego 1–59 jako potwierdzonych numerów oryginalnych. Potwierdzone punkty 60, 61 i 65 nie są zmieniane.

**Wynik:** dokumentacyjny audyt nie wprowadza konfliktu z zasadą fail-closed. Sterowanie zasilaniem i resetem pozostaje funkcją niezaimplementowaną; nie deklaruje się zgodności sprzętowej ani gotowości do użycia.

### 37.9. Wniosek

Aktualny VGK potrafi przygotować i walidować wybrane mapowania APIC, ale nie ma jeszcze sprawdzonego sterownika ACPI do zarządzania zasilaniem ani jawnego interfejsu restartu i wyłączenia. Prefiks UEFI Boot Services nie obejmuje Runtime Services/ResetSystem. Porty I/O obecne w jądrze są używane do komunikacji szeregowej, a nie do zarządzania energią.

Kolejny właściwy etap to pełna walidacja FADT i plan dostępu do rejestrów bez zapisu. Dopiero po testach i zatwierdzeniu osobno można wdrażać kontrolowane operacje zasilania. Nie zmieniono kodu, protokołu, ABI ani testów.


## 38. Przygotowanie IDT, uruchamianie APIC i obsługa przerwań — granica między opisem a aktywnym mechanizmem

### 38.1. Zakres kontroli

Sprawdzono:
- `src/interrupts.c`, `include/vgk_interrupts.h`;
- `src/idtr.c`, `include/vgk_idtr.h`;
- `boot/exception_stubs.S`;
- `src/exception.c`, `include/vgk_exception.h`;
- `src/cpu_features.c`, `include/vgk_cpu_features.h`;
- `src/apic_mapping.c`, `include/vgk_apic_mapping.h`;
- `src/kernel_native.c`;
- `tests/test_interrupts.c`, `tests/test_idtr.c`, `tests/test_gdt_idt_contract.c`, `tests/test_apic_mapping.c`.

Celem było odróżnienie poprawnego przygotowania struktur danych od rzeczywistego załadowania IDT, skonfigurowania kontrolera przerwań i obsługi przerwań sprzętowych. Testów nie uruchamiano.

### 38.2. Budowanie bramek IDT

`src/interrupts.c` udostępnia:
- budowanie pojedynczej bramki;
- budowanie tabeli 32 wyjątków;
- budowanie pełnej tabeli 256 wektorów;
- warianty przypisujące IST dla #DF, NMI, #MC i #PF.

Walidacja bramki sprawdza między innymi niezerowy adres procedury, kanoniczność adresu w modelu 48-bitowym, niezerowy selektor kodu z GDT, wyrównanie/poziom selektora, zakres IST i DPL, typ bramki oraz bit obecności. Pole zarezerwowane jest zerowane.

Budowniczy pełnej tabeli najpierw sprawdza wszystkie adresy wejściowe, a dopiero później zapisuje deskryptory. Jest to korzystne zachowanie transakcyjne na poziomie walidacji danych.

Wariant z IST przypisuje:
- wektor 8 (#DF) do IST1;
- wektor 2 (NMI) do IST2;
- wektor 18 (#MC) do IST3;
- wektor 14 (#PF) do IST4.

Sam budowniczy nie sprawdza jednak, czy adresy procedur rzeczywiście wskazują wykonywalną pamięć, ani czy stosy i TSS pozostają poprawne w chwili obsługi wyjątku. Te warunki muszą zostać zagwarantowane przez etap inicjalizacji i mapowania.

### 38.3. IDTR — deskryptor przygotowany, ale bez LIDT

`src/idtr.c` tworzy dziesięciobajtowy obraz IDTR, kontrolując wskaźnik tabeli, liczbę wpisów, długość i zakres adresu.

Nagłówek `include/vgk_idtr.h` jawnie stwierdza, że funkcja przygotowuje deskryptor i nie wykonuje instrukcji `LIDT`.

W przejrzanym kodzie jądra nie znaleziono aktywacji IDT przez `LIDT`. Nie znaleziono też ścieżki, która:
1. kończy budowanie wszystkich bramek;
2. potwierdza mapowanie tabeli i wszystkich procedur;
3. potwierdza gotowość GDT/TSS i czterech stosów IST;
4. ładuje IDTR;
5. sprawdza rezultat i utrzymuje bezpieczny stan przerwań.

Wniosek: istnieją narzędzia do przygotowania IDT/IDTR, ale nie ma potwierdzonego etapu aktywacji IDT w normalnej ścieżce startowej.

### 38.4. Procedury wyjątków i wektorów sprzętowych

`boot/exception_stubs.S` definiuje procedury dla wektorów wyjątków 0–31 oraz wektorów 32–255. Komentarze w źródle określają je jako tymczasowe procedury awaryjne i wskazują, że nie są jeszcze podłączone do IDT.

Wektory 32–255 kierowane są do wspólnej ścieżki zatrzymania. Źródło jawnie opisuje je jako mechanizm fail-stop, a nie dyspozytor IRQ. Nie znaleziono kompletnego dyspozytora przerwań, rozdziału źródeł IRQ, obsługi przerwań zegara ani ścieżki EOI dla PIC/APIC.

Istnieją osobne procedury i rekordy diagnostyczne dla #PF oraz #DF. `src/exception.c` normalizuje określone ramki stosu i sprawdza wektor/kod błędu. Nie jest to jednak pełna obsługa wszystkich wyjątków, która może bezpiecznie wracać do przerwanego kodu. Obecne procedury są ścieżkami awaryjnymi, a nie gotowym podsystemem obsługi zdarzeń.

### 38.5. Odczyt stanu APIC przez CPUID i MSR

`src/cpu_features.c` odczytuje:
- wsparcie Local APIC i x2APIC z CPUID;
- rejestr IA32_APIC_BASE przez `RDMSR`;
- stan bitów globalnego włączenia Local APIC i trybu x2APIC;
- bazę fizyczną Local APIC;
- właściwości PAT potrzebne do mapowania MMIO.

Funkcja dekodująca odrzuca nieznane bity IA32_APIC_BASE, nieprawidłową szerokość adresu i niedozwoloną kombinację x2APIC. W badanym przepływie jest to odczyt i walidacja stanu, nie programowanie kontrolera.

Nie znaleziono zapisu `WRMSR` do IA32_APIC_BASE w celu włączania lub przełączania trybu APIC. Samo odczytanie, że procesor wspiera APIC, nie oznacza, że kontroler został uruchomiony i skonfigurowany przez VGK.

### 38.6. Mapowanie MMIO APIC nie jest inicjalizacją kontrolera

`src/apic_mapping.c`:
1. sprawdza cechy CPU i bazę Local APIC;
2. buduje plan zakresów na podstawie MADT;
3. sprawdza fizyczną szerokość adresu;
4. waliduje pokrycie zakresów przez mapę firmware;
5. przygotowuje mapowania tożsamościowe RW+NX+UC w nieaktywnych tablicach stron.

Nagłówek `include/vgk_apic_mapping.h` jawnie deklaruje, że funkcja nie odczytuje ani nie zapisuje MSR, nie dotyka rejestrów MMIO, nie aktywuje CR3, nie programuje APIC i nie włącza przerwań.

W `src/kernel_native.c` plan APIC jest przygotowywany i włączany do nieaktywnych tablic stron. Kod jawnie nie ładuje nowego CR3 ani nie zmienia rejestrów ochrony CPU. Nie znaleziono późniejszego etapu, który konfiguruje rejestry Local APIC lub IOAPIC.

To ważne rozróżnienie: przygotowane mapowanie urządzenia nie jest dowodem, że urządzenie zostało zainicjalizowane lub że wolno do niego wysyłać przerwania.

### 38.7. Brak kompletnego kontraktu IRQ i EOI

W przejrzanym kodzie nie znaleziono:
- inicjalizacji i maskowania wszystkich źródeł IRQ;
- kontrolowanego routingu źródeł przerwań przez IOAPIC;
- programowania LVT Local APIC;
- skonfigurowania wektora spurious i jego szczególnej obsługi;
- dyspozytora IRQ z bezpiecznym przypisaniem procedur do wektorów;
- obsługi end-of-interrupt (EOI) dla Local APIC;
- kompletnego kontraktu EOI dla starszego PIC, jeśli pozostanie obsługiwany;
- synchronizacji rejestracji i wyrejestrowania procedur IRQ;
- ochrony przed ponownym wejściem, zagnieżdżeniem i wyścigami;
- procedury awaryjnego maskowania źródła, które generuje nieobsługiwane przerwanie.

Dopóki nie istnieje pełna ścieżka obsługi, wektory sprzętowe nie mogą być traktowane jako gotowe do pracy. Szczególnie niebezpieczne byłoby włączenie przerwań globalnych `STI` przed aktywacją kompletnej IDT, prawidłowym ustawieniem kontrolera i zapewnieniem ścieżki EOI.

### 38.8. Zalecana kolejność przyszłego wdrożenia

1. Zdefiniować wersjonowany kontrakt tablicy wektorów, właścicieli IRQ i stanów inicjalizacji.
2. Zapewnić mapowanie IDT, kodu procedur, GDT, TSS i stosów IST z właściwymi prawami.
3. Dodać kontrolowaną instrukcję aktywacji IDTR i testy odczytu stanu IDTR.
4. Uruchomić najpierw ścieżki wyjątków w kontrolowanym środowisku, z wyłączonymi przerwaniami maskowalnymi.
5. Zaprojektować osobny sterownik Local APIC i IOAPIC wraz z walidacją rejestrów i polityką maskowania.
6. Zdefiniować bezpieczny routing IRQ, wektor spurious i procedurę EOI.
7. Dodać dyspozytor z ograniczonym czasem pracy procedur i regułami zagnieżdżania.
8. Wprowadzać zegar i kolejne urządzenia dopiero po przejściu testów wcześniejszych etapów.
9. Włączać globalne przerwania dopiero wtedy, gdy IDT, kontroler, routing, EOI i obsługa błędów są kompletne.
10. Rozszerzać inicjalizację na kolejne procesory dopiero po zaprojektowaniu synchronizacji SMP i lokalnego stanu APIC dla każdego CPU.

Każdy etap musi mieć jednoznaczny stan: nieprzygotowany, przygotowany, aktywny albo awaryjnie wyłączony. Nie wolno raportować „aktywnego APIC” na podstawie samego przygotowania mapowania MMIO.

### 38.9. Wymagane testy

Testy jednostkowe i integracyjne powinny obejmować:
- pełną walidację 256 bramek i wszystkich adresów procedur;
- niekanoniczne i nieprawidłowo wyrównane adresy;
- niewłaściwe selektory GDT, DPL, typ bramki i numery IST;
- zgodność IST z TSS oraz zakresami stosów;
- długość i granice IDTR, w tym odczyt rzeczywistego IDTR po kontrolowanym `LIDT`;
- brak możliwości aktywacji IDT przed gotowością GDT/TSS/IST;
- poprawną ramkę stosu dla wyjątków z kodem błędu i bez niego;
- procedury wektorów 32–255, które nie mogą udawać obsługi IRQ;
- walidację stanu IA32_APIC_BASE i zachowanie przy wyłączonym APIC;
- brak dostępu do MMIO przed pełnym zatwierdzeniem planu;
- maskowanie źródeł, routing i EOI w symulowanym kontrolerze;
- spurious IRQ, nieznany wektor, podwójne zgłoszenie, zagnieżdżenie i błąd procedury;
- dowód, że globalne przerwania nie są włączane przed spełnieniem całego kontraktu.

Obecne testy `test_interrupts.c`, `test_idtr.c`, `test_gdt_idt_contract.c` i `test_apic_mapping.c` sprawdzają budowanie struktur i planowanie. Nie dowodzą, że rzeczywisty kontroler został skonfigurowany, IDT załadowana ani IRQ obsłużone. W tej sesji testów nie uruchamiano.

### 38.10. Kontrola zgodności dokumentacyjnej

**Dokumenty odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md`.

Rozdział opisuje stan przygotowania struktur przerwań i mapowań APIC. Nie aktywuje IDT, nie zmienia rejestrów APIC, nie włącza przerwań, nie zmienia ABI ani protokołu startowego.

**Punkty merytorycznie powiązane:** bezpieczny start, obsługa wyjątków, ochrona stosów, kontrolowany dostęp do sprzętu, integralność pamięci i stabilność jądra.

**Numery punktów:** nie przypisuje się numerów z aneksu rekonstrukcyjnego 1–59 jako potwierdzonych numerów oryginalnych. Potwierdzone punkty 60, 61 i 65 nie są zmieniane.

**Wynik:** dokumentacyjny audyt nie wprowadza konfliktu z zasadą fail-closed. Aktywna obsługa przerwań sprzętowych pozostaje niezaimplementowana i nie jest deklarowana jako gotowa.

### 38.11. Wniosek

VGK ma już istotne elementy fundamentu: deskryptory IDT, przygotowanie IDTR, procedury awaryjne, GDT/TSS/IST, wykrywanie stanu APIC oraz bezpieczne planowanie mapowań MMIO. Nie ma jednak potwierdzonej aktywacji IDT, pełnej inicjalizacji Local APIC/IOAPIC, dyspozytora IRQ ani obsługi EOI.

Najbliższy etap implementacyjny powinien zacząć się od kontrolowanej aktywacji IDT i bezpiecznej obsługi wyjątków, a nie od natychmiastowego włączania wszystkich przerwań sprzętowych. Następnie należy wdrożyć APIC/IOAPIC i dopiero potem uruchamiać źródła IRQ. Nie zmieniono kodu, protokołu, ABI ani testów.


## 39. Źródła czasu, przerwania zegarowe i podstawa planisty zadań

### 39.1. Zakres kontroli

Sprawdzono aktualny spis plików repozytorium oraz:
- `include/vgk_cpu_features.h`, `src/cpu_features.c`;
- `src/kernel_native.c`;
- `src/interrupts.c`, `include/vgk_interrupts.h`;
- `src/exception.c`, `include/vgk_exception.h`;
- `src/apic_mapping.c`, `include/vgk_apic_mapping.h`;
- `boot/entry_native.S`, `boot/exception_stubs.S`;
- `Makefile`;
- istniejące testy CPU, IDT, wyjątków, APIC i mapowania pamięci.

W repozytorium nie znaleziono osobnych modułów zegara, licznika czasu, PIT, HPET, TSC ani planisty. Nie uruchamiano testów ani kompilacji.

### 39.2. Wykrywanie możliwości procesora a pomiar czasu

`VGK_CPU_FEATURES` opisuje m.in. fizyczną szerokość adresu, NX, PAT, Local APIC, x2APIC i wybrane rozszerzenia instrukcji wektorowych.

`src/cpu_features.c` wykonuje CPUID, odczytuje PAT i IA32_APIC_BASE w celu sprawdzenia właściwości pamięci oraz kontrolera APIC. Nie znaleziono odczytu TSC przez `RDTSC` lub `RDTSCP`, odczytu MSR IA32_TSC_ADJUST ani IA32_TSC_DEADLINE, ani dekodowania właściwości invariant TSC.

Nie ma więc potwierdzonego pomiaru liczby cykli, częstotliwości TSC, kalibracji ani monotonicznego zegara jądra. Informacja o rodzinie i modelu procesora jest diagnostyczna i nie może zastępować pomiaru częstotliwości konkretnego procesora.

### 39.3. Brak sterowników źródeł czasu

W spisie `src/`, `include/`, `boot/` i `tests/` nie znaleziono implementacji:
- PIT 8253/8254;
- HPET;
- zegara RTC/CMOS;
- zegara opisanego przez ACPI PM Timer;
- TSC jako źródła czasu;
- lokalnego zegara APIC;
- zegara deadline x2APIC;
- wspólnego interfejsu źródła czasu ani kalibratora.

W repozytorium istnieje parser MADT i plan mapowania zakresów APIC, lecz nie ma jeszcze sterownika programującego rejestry Local APIC/IOAPIC. Samo rozpoznanie APIC nie daje VGK działającego zegara okresowego.

Nie należy zakładać, że wszystkie komputery mają HPET, że TSC ma stałą częstotliwość lub że częstotliwość TSC jest identyczna między rdzeniami. Wybór źródła czasu musi wynikać z wykrytych właściwości i pomiarów, a nie z nazwy procesora lub stałej wpisanej w kodzie.

### 39.4. Obecny stan wykonywania jądra

`vgk_kernel_main` inicjalizuje diagnostykę, sprawdza protokół startowy, przygotowuje struktury GDT/TSS/IDT/IDTR, rozpoznaje możliwości CPU, inicjalizuje wczesny menedżer pamięci i buduje nieaktywne tablice stron.

W zwykłej ścieżce jądra tablice GDT/TSS/IDT są przygotowywane, ale instrukcje `LGDT`, `LTR` i `LIDT` nie są wykonywane. Występują w odizolowanych ścieżkach testowych QEMU #PF/#DF, gdzie są potrzebne do kontrolowanego wywołania wyjątków. To doprecyzowanie rozdziela produkcyjny przepływ diagnostyczny od specjalnych obrazów testowych.

Po zakończeniu diagnostyki zwykła ścieżka przechodzi do pętli `CLI; HLT`. Jest to zatrzymanie procesora z wyłączonymi maskowalnymi przerwaniami, a nie mechanizm oczekiwania na tyknięcie zegara ani planista. W kodzie nie znaleziono `STI` w zwykłej ścieżce uruchomienia.

### 39.5. Brak planisty i przełączania kontekstu

Nie znaleziono:
- struktury zadania/procesu z zapisanym stanem wykonania;
- kolejki zadań ani polityki wyboru następnego zadania;
- stosu jądra przypisanego do każdego zadania;
- mechanizmu tworzenia i kończenia zadań;
- zapisu i odtwarzania kontekstu rejestrów;
- przełączenia stosu i kontekstu z poziomu planisty;
- blokowania, wybudzania ani kolejek oczekujących;
- zegara systemowego i liczników kwantów czasu;
- synchronizacji planisty z obsługą przerwań;
- obsługi SMP i osobnego stanu planisty na każdym procesorze.

Nie ma zatem podstaw, aby deklarować wielozadaniowość z wywłaszczeniem. Samo istnienie stosów IST i tablicy IDT nie tworzy mechanizmu przełączania zadań.

### 39.6. Wymagany kontrakt czasu

Przyszły podsystem czasu powinien rozdzielać:
1. **Źródło czasu** — sprzętowy licznik monotoniczny, z udokumentowanym zakresem, częstotliwością, rozdzielczością i zachowaniem przy zmianie stanu energetycznego.
2. **Konwersję jednostek** — kontrolowane przeliczanie ticków na nanosekundy lub inną jednostkę wewnętrzną, bez przepełnień i utraty monotoniczności.
3. **Zegar systemowy** — wspólny, monotoniczny czas jądra, niezależny od korekt zegara ściennego.
4. **Zegar ścienny** — osobny interfejs do daty i czasu kalendarzowego, jeśli zostanie wdrożony.
5. **Źródło przerwań czasowych** — urządzenie, które może zgłaszać okresowe lub jednorazowe przerwania.
6. **Kalibrację** — pomiar częstotliwości względem wiarygodnego źródła odniesienia oraz kontrolę rozbieżności.
7. **Obsługę wielu procesorów** — jawne reguły synchronizacji liczników, migracji zadań i lokalnych timerów.

Nie wolno utożsamiać źródła czasu z generatorem przerwań. TSC może mierzyć upływ czasu bez generowania IRQ, a timer APIC może generować przerwania bez bycia jedynym źródłem czasu systemowego.

### 39.7. Wymagany kontrakt planisty

Planista powinien powstać dopiero po stabilnym kontrakcie przerwań i czasu. Minimalne elementy:
- jawna struktura zadania i stanów: gotowe, wykonywane, zablokowane, zakończone;
- oddzielny stos dla każdego kontekstu wymagającego własnego stosu;
- bezpieczny format zapisu/odtworzenia rejestrów i flag;
- kolejki gotowych i oczekujących z określonymi limitami;
- określona polityka priorytetów i kwantów;
- zasady blokowania i wybudzania;
- zakaz wykonywania złożonych operacji planisty w kontekście przerwania, jeśli nie są bezpieczne;
- rozdzielenie krótkiej górnej połowy obsługi IRQ od odroczonej pracy;
- kontrola zagnieżdżania przerwań, wyścigów i sekcji krytycznych;
- osobne wymagania dla BSP i AP, jeśli zostanie włączone SMP.

Pierwsza wersja powinna być jednoznacznie ograniczona do jednego procesora i prostego planisty kooperacyjnego lub wywłaszczającego dopiero po potwierdzeniu stabilnego źródła przerwań. Nie należy jednocześnie wprowadzać SMP, migracji zadań, wielu klas priorytetów i zaawansowanego zarządzania energią.

### 39.8. Zalecana kolejność wdrożenia

1. Ustalić kontrakt monotonicznego czasu i interfejs źródła czasu.
2. Dodać wykrywanie właściwości TSC, w tym invariant TSC, oraz bezpieczne odczyty licznika.
3. Dodać co najmniej jedno źródło kalibracji lub alternatywne źródło czasu, z walidacją jego dostępności.
4. Zmierzyć częstotliwość i stabilność licznika; nie wpisywać stałej częstotliwości procesora.
5. Dodać testowalny przelicznik ticków, obsługę przepełnień i testy monotoniczności.
6. Zaimplementować sterownik timera jako oddzielny etap, po bezpiecznej inicjalizacji IDT/APIC/EOI.
7. Najpierw testować jednorazowe i okresowe przerwania na pojedynczym BSP, przy kontrolowanym maskowaniu źródeł.
8. Zmierzyć opóźnienie, utratę tyknięć, jitter i zachowanie przy dużym obciążeniu.
9. Dopiero potem wprowadzić struktury zadań, stosy, zapis/odtworzenie kontekstu i planistę.
10. SMP i lokalne timery kolejnych CPU pozostawić na oddzielny, późniejszy etap.

### 39.9. Wymagane testy

Testy powinny obejmować:
- dekodowanie CPUID dla obecności/nieobecności invariant TSC i wymaganych rozszerzeń;
- brak wykonywania instrukcji opcjonalnych bez wcześniejszego sprawdzenia wsparcia;
- licznik czasu rosnący monotonicznie;
- przepełnienie licznika i bezpieczne odejmowanie wartości;
- konwersję ticków dla skrajnych częstotliwości i wartości;
- zmianę częstotliwości lub zatrzymanie licznika, jeśli źródło tego nie gwarantuje;
- rozbieżność liczników między rdzeniami;
- brak źródła kalibracji i wybór bezpiecznego trybu awaryjnego;
- poprawność programowania timerów i maskowania przerwań;
- spurious, zgubione, powtórzone i zagnieżdżone IRQ;
- poprawność EOI przed dopuszczeniem kolejnego przerwania;
- przełączenie kontekstu z zachowaniem rejestrów, flag i stosu;
- blokowanie i wybudzanie zadań, zakończenie zadania i wyczerpanie kolejek;
- testy wieloprocesorowe dopiero po oddzielnym wdrożeniu SMP.

Testy muszą odróżniać wynik symulowanego źródła czasu od pomiaru rzeczywistego sprzętu. Obecne testy CPU/APIC/IDT nie potwierdzają działania zegara ani planisty, ponieważ takie moduły nie istnieją.

### 39.10. Kontrola zgodności dokumentacyjnej

**Dokumenty odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md`.

Rozdział opisuje stan istniejącego kodu i wymagania przyszłego podsystemu czasu oraz planisty. Nie dodaje sterownika, nie zmienia protokołu startowego, ABI, mapowania pamięci ani zachowania procesora.

**Punkty merytorycznie powiązane:** bezpieczne uruchamianie, kontrolowane przerwania, stabilność jądra, zarządzanie pamięcią i zasobami oraz przyszła wielozadaniowość.

**Numery punktów:** nie przypisuje się numerów z aneksu rekonstrukcyjnego 1–59 jako potwierdzonych numerów oryginalnych. Potwierdzone punkty 60, 61 i 65 nie są zmieniane.

**Wynik:** opisane wymagania nie wprowadzają konfliktu z zasadą fail-closed. Zegar systemowy, przerwania czasowe i planista pozostają niezaimplementowane.

### 39.11. Wniosek

Obecny VGK nie ma jeszcze źródła czasu, zegara monotonicznego, sterownika timera ani planisty zadań. Procesor jest badany pod kątem części możliwości, ale nie są wykrywane i kalibrowane właściwości TSC. Jądro kończy zwykłą ścieżkę diagnostyczną w pętli `CLI; HLT`.

Najbezpieczniejsza droga to najpierw zakończyć kontrakt aktywacji IDT i obsługi IRQ/APIC, następnie wdrożyć źródło czasu i timer, a dopiero później planistę. Nie zmieniono kodu, protokołu, ABI ani testów.


## 40. Wejście/wyjście, magistrale i sterowniki urządzeń

### 40.1. Zakres kontroli

Sprawdzono aktualny spis plików repozytorium oraz:
- `src/pci.c`, `include/vgk_pci.h`;
- `boot/uefi/uefi_pci.c`, `boot/uefi/uefi_pci.h`;
- `boot/uefi/uefi_services.h`, `boot/uefi/uefi_graphics.h`;
- `boot/uefi/bootx64.c`;
- `include/vgk_boot_info.h`;
- `src/kernel_native.c`;
- `src/acpi.c`, `include/vgk_acpi.h`;
- `include/vgk_framebuffer.h`;
- `src/interrupts.c`, `src/apic_mapping.c`;
- `Makefile` oraz istniejące testy PCI, UEFI PCI i framebuffer.

Kontrola obejmowała również spis całych katalogów `src/`, `include/`, `boot/uefi/` i `tests/` na badanym commicie. Nie znaleziono w nich odrębnych sterowników dysków, USB, klawiatury, myszy, sieci ani audio. Nie uruchamiano kompilacji, testów, CI, QEMU ani prób na sprzęcie.

### 40.2. PCI — co rzeczywiście robi ładowacz UEFI

`boot/uefi/uefi_pci.c` korzysta z protokołu UEFI PCI I/O. Ładowacz:
1. wyszukuje uchwyty udostępniające protokół PCI I/O;
2. odczytuje 16 słów 32-bitowych przestrzeni konfiguracyjnej, czyli początkowe 64 bajty;
3. pobiera segment, magistralę, numer urządzenia i funkcji przez `GetLocation`;
4. normalizuje identyfikatory producenta i urządzenia, rewizję, klasę, podklasę, interfejs programowania i typ nagłówka;
5. odrzuca nieprawidłowe identyfikatory oraz funkcje o niedozwolonych wartościach BDF;
6. zwalnia bufor uchwytów firmware.

Enumeracja jest ograniczona do 128 wpisów. Rozróżnia pełną listę, przekroczenie pojemności, błąd usługi firmware i niekompletną enumerację. Niekompletna lista nie jest przedstawiana jako pełny spis. Testy jednostkowe obejmują m.in. dekodowanie identyfikatorów, lokalizację BDF, błędy odczytu, błędy `HandleProtocol`, przekroczenie pojemności i błąd zwalniania bufora.

Jest to **inwentaryzacja funkcji PCI**, a nie sterownik urządzeń. Klasyfikator w `src/pci.c` przypisuje urządzeniom ogólne kategorie, takie jak pamięć masowa, sieć, obraz, multimedia, most lub USB. Nie uruchamia urządzenia i nie zapewnia obsługi jego funkcji.

### 40.3. Granica między firmware a jądrem

Ładowacz wykonuje enumerację PCI, gdy usługi UEFI są jeszcze dostępne. Do `VGK_BOOT_INFO` kopiuje wyłącznie znormalizowane rekordy identyfikacyjne. Uchwyty UEFI i wskaźniki protokołów nie są przekazywane do jądra.

Po udanym `ExitBootServices` ładowacz przekazuje sterowanie do jądra. W badanym prefiksie usług nie ma kompletnego zestawu usług do dalszego korzystania z protokołów urządzeń, a w zwykłej ścieżce jądra nie znaleziono wywołań usług UEFI ani mechanizmu ponownego otwierania protokołu PCI.

Jądro odczytuje flagi i raportuje, czy otrzymało inwentarz PCI, czy był on ograniczony albo niekompletny. Nie wykonuje na tej podstawie ponownej enumeracji ani nie komunikuje się z wykrytymi urządzeniami.

Wniosek: obecny przepływ wykrywa część urządzeń przez firmware przed zakończeniem usług rozruchowych. Nie istnieje jeszcze niezależny, działający w jądrze podsystem PCI.

### 40.4. Przestrzeń konfiguracyjna, BAR i dostęp do rejestrów

W obecnym kodzie nie znaleziono implementacji jądrowego dostępu do PCI Configuration Space przez:
- mechanizm konfiguracji PCI typu 1 (porty CF8/CFC);
- PCI Express ECAM/MMCONFIG;
- bazę adresową MCFG z ACPI.

Odczyt pierwszych 64 bajtów przez UEFI PCI I/O nie jest implementacją tych mechanizmów w jądrze. Nie znaleziono także procedury sizingu BAR, przydzielania zasobów urządzeniom, walidacji i aktywowania BAR ani obsługi rozszerzonych możliwości PCI Express.

Struktura protokołu UEFI PCI I/O zachowuje pozycje metod pamięci, portów i konfiguracji, ale badana implementacja korzysta z metody odczytu konfiguracji i lokalizacji. Nie wywołuje metod dostępu do obszarów pamięciowych, portowych ani DMA. Samo zachowanie układu ABI protokołu nie oznacza obsługi tych metod.

Nie znaleziono implementacji MSI/MSI-X, routingu przerwań urządzeń PCI, włączania bus mastering ani zarządzania cyklem życia funkcji PCI.

### 40.5. Porty I/O i komunikacja szeregowa

W `src/kernel_native.c` istnieją instrukcje procesora `inb` i `outb`. W sprawdzonym kodzie są używane do inicjalizacji i obsługi portu szeregowego COM1:
- konfiguracji rejestrów UART;
- sprawdzania gotowości nadajnika;
- wysyłania znaków diagnostycznych.

Nie znaleziono ogólnego menedżera przestrzeni portów I/O, rejestru przydzielonych zakresów portów ani sterowników innych urządzeń korzystających z tych instrukcji. Obecność instrukcji wejścia/wyjścia nie oznacza, że VGK ma już obsługę klawiatury, kontrolera dysku lub innych urządzeń.

### 40.6. MMIO, APIC i DMA

Kod ACPI/MADT potrafi odczytać i zweryfikować informacje o adresach Local APIC i IOAPIC oraz przygotować plan mapowania ich stron MMIO. `src/apic_mapping.c` i ścieżka jądra przygotowują mapowania w nieaktywnych tablicach stron. Nie jest to jeszcze aktywny sterownik kontrolerów przerwań: nie znaleziono kompletnego programowania rejestrów APIC, routingu IRQ ani obsługi EOI w zwykłej ścieżce.

Nie znaleziono ogólnego interfejsu mapowania rejestrów MMIO dla sterowników urządzeń, menedżera zasobów MMIO ani mechanizmu zapewniającego wyłączność zakresów BAR. Nie znaleziono implementacji DMA, mapowania buforów DMA, ograniczeń adresowych DMA, bus mastering ani sterownika IOMMU. Nie wolno uznawać samego przygotowania mapowań APIC za ogólną obsługę MMIO.

### 40.7. Grafika i framebuffer

Ładowacz UEFI pobiera protokół Graphics Output Protocol, odczytuje bieżący tryb i przekazuje adres, rozmiar, rozdzielczość, stride oraz obsługiwany format pikseli. Obecna ścieżka akceptuje formaty RGBX8 i BGRX8. Tryby bit-mask i BLT-only są odrzucane, jeśli nie mają osobnej obsługi.

Jądro waliduje rozmiar i przygotowuje mapowanie framebufferu jako pamięci urządzenia z typem UC, jeśli właściwości PAT na to pozwalają. W razie braku wymaganej konfiguracji cache framebuffer jest pomijany.

Nie znaleziono jednak w badanym jądrze kompletnego sterownika GPU, obsługi trybów karty graficznej, akceleracji, kolejek poleceń, pamięci VRAM ani procedur rysowania pikseli i powierzchni. Przekazany i zmapowany framebuffer oznacza dostęp do liniowego bufora obrazu, nie pełną obsługę karty graficznej. Nie należy też zakładać, że po `ExitBootServices` można dalej korzystać z metod UEFI GOP.

### 40.8. Brakujące sterowniki i model urządzeń

W aktualnym spisie źródeł nie znaleziono gotowych sterowników:
- kontrolerów i urządzeń pamięci masowej (np. AHCI, NVMe);
- kontrolerów USB (xHCI/EHCI) ani stosu USB;
- klawiatury i myszy;
- kart sieciowych i stosu sieciowego;
- urządzeń audio;
- kart graficznych jako urządzeń PCI;
- kontrolerów I2C/SPI i pozostałych urządzeń peryferyjnych.

Nie znaleziono również ogólnego modelu sterownika obejmującego rejestr urządzeń, dopasowanie sterownika do identyfikatora i klasy, przydział zasobów, obsługę przerwań, kolejki operacji, zarządzanie energią, odłączanie urządzeń ani hotplug.

Nie oznacza to, że każdy z tych sterowników musi powstać jednocześnie. Każdy powinien być osobnym, ograniczonym etapem z jawnym zakresem obsługiwanych kontrolerów i wersji sprzętu.

### 40.9. Wymagany kontrakt bezpiecznego dostępu do sprzętu

Przed wdrożeniem sterowników należy ustanowić wspólne reguły:
1. **Enumeracja:** odróżnienie wykrycia funkcji od potwierdzenia, że urządzenie jest obsługiwane.
2. **Konfiguracja PCI:** jeden zweryfikowany mechanizm dostępu do konfiguracji, z kontrolą segmentu, magistrali, urządzenia, funkcji i zakresu rejestru.
3. **Zasoby:** bezpieczny odczyt i przydział BAR, oddzielne zakresy MMIO i PIO, kontrola nakładania i własności.
4. **Mapowanie:** mapowanie MMIO z właściwym typem pamięci, kontrolą szerokości adresu, wyrównania, rozmiaru i uprawnień.
5. **DMA:** jawny kontrakt buforów, ograniczeń adresowych, spójności cache, własności i czasu życia; DMA pozostaje wyłączone, dopóki nie istnieje bezpieczna ścieżka.
6. **Przerwania:** uruchamianie MSI/MSI-X lub przerwań liniowych dopiero po stabilnym IDT, kontrolerach APIC, routingu i EOI.
7. **Sterowniki:** rejestr urządzeń, identyfikacja obsługiwanych modeli, inicjalizacja z kontrolą błędów i bezpieczne wycofanie.
8. **Firmware:** żaden wskaźnik ani uchwyt usługi UEFI nie może być używany po `ExitBootServices`, chyba że osobny, jawny kontrakt dotyczy dozwolonych usług Runtime.
9. **Hotplug i energia:** obsługa odłączania, ponownego wykrywania i stanów zasilania dopiero po wprowadzeniu odpowiednich mechanizmów synchronizacji i odzyskiwania.
10. **Diagnostyka:** urządzenie nieobsługiwane, niekompletna enumeracja i błąd sterownika muszą być rozróżniane; awaria nie może być przedstawiana jako poprawna inicjalizacja.

### 40.10. Zalecana kolejność wdrożenia

1. Ustalić i przetestować jądrowy interfejs odczytu konfiguracji PCI, początkowo tylko do odczytu.
2. Dodać walidację segmentów, BDF, zakresów rejestrów i identyfikacji funkcji.
3. Opracować odczyt MCFG i ECAM albo jawnie ograniczony mechanizm zgodny z obsługiwanymi platformami; nie zakładać istnienia MCFG.
4. Dodać bezpieczne rozpoznawanie BAR bez włączania urządzeń i bez zapisywania do rejestrów konfiguracyjnych.
5. Wprowadzić rejestr zasobów MMIO/PIO i reguły mapowania.
6. Ustanowić kontrakt DMA/IOMMU przed włączeniem bus mastering.
7. Zakończyć podstawową obsługę IDT/APIC/IRQ/EOI, zanim sterowniki zaczną korzystać z przerwań.
8. Wdrożyć jeden ograniczony sterownik urządzenia jako wzorzec, wraz z testami izolacji błędów.
9. Dopiero potem rozwijać USB, pamięć masową, wejście, sieć, audio i grafikę jako oddzielne sterowniki.
10. Hotplug, zarządzanie energią i obsługę wielu kontrolerów wprowadzać w osobnych etapach.

Pierwszy etap implementacyjny powinien być ograniczony do bezpiecznego odczytu konfiguracji PCI i niezależnych testów. Nie powinien jeszcze aktywować urządzeń, zmieniać BAR, włączać bus mastering, uruchamiać DMA ani włączać przerwań.

### 40.11. Wymagane testy

Testy przyszłego podsystemu powinny obejmować:
- prawidłowe i nieprawidłowe identyfikatory PCI oraz wszystkie granice BDF;
- wiele segmentów PCI i granice zakresów magistral;
- niekompletną enumerację, duplikaty, błędy firmware i przekroczenie pojemności;
- odczyt konfiguracji bez niezamierzonych zapisów;
- nieobecne urządzenie, błędne wartości i odczyty poza dozwolonym zakresem;
- MCFG nieobecne, niepoprawne, nakładające się lub wskazujące poza mapą pamięci;
- BAR o różnych typach, szerokościach i rozmiarach, w tym przepełnienia i nakładanie zakresów;
- odmowę mapowania RAM jako MMIO i kontrolę właściwego typu cache;
- DMA z błędnymi adresami, długościami, wyrównaniem i cyklem życia bufora;
- urządzenie bez MSI/MSI-X, błędny routing IRQ, spurious i powtórzone przerwania;
- błąd inicjalizacji sterownika, brak zasobów i bezpieczne wycofanie;
- odłączenie urządzenia i hotplug, jeśli zostaną wdrożone;
- oddzielenie testów symulowanych od wyników na rzeczywistym sprzęcie.

### 40.12. Kontrola zgodności dokumentacyjnej

**Dokumenty odniesienia:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz `docs/governance/REJESTR_DOKUMENTOW_NADRZEDNYCH.md`.

Kontrola obejmuje cały dostępny dokument nadrzędny, w tym reguły nadrzędności i ochrony dokumentu, bezpieczeństwa zmian, rozdzielenia wymagań od implementacji i testów, niezależnej architektury VGK, obsługi sprzętu, inwentaryzacji urządzeń, jawnego oznaczania niekompletności, ochrony pamięci, przerwań, stabilności oraz polityki aktualizacji. Odtworzone redakcyjnie punkty 1–59 traktuje się jako materiał roboczy, nie jako potwierdzone dosłowne brzmienie oryginalnych punktów.

**Obszary merytorycznie powiązane:** niezależność własnego jądra i mechanizmu uruchamiania; bezpieczna obsługa urządzeń; inwentaryzacja sprzętu; jawne oznaczanie niekompletności; ochrona pamięci i zasobów; obsługa przerwań; stabilność oraz kontrolowane działania systemowe.

**Punkty potwierdzone:** nie zmieniono treści ani statusu punktów 60, 61 i 65. Nie przypisuje się numerów z aneksu rekonstrukcyjnego 1–59 jako potwierdzonych numerów oryginalnych. W szczególności robocze zagadnienia obsługi urządzeń i inwentaryzacji nie są przedstawiane jako literalne cytaty z pierwotnej listy.

**Punkty i zasady nietknięte:** nie zmieniono wymagań dotyczących IOS, własności i ciągłości projektu, identyfikacji wizualnej, oficjalnych wydań, aktualizacji, odzyskiwania dostępu ani procesu zatwierdzania. Nie zmieniono protokołu startowego, ABI, kodu jądra ani zachowania sprzętu.

**Wynik:** rozdział dokumentuje ograniczenia istniejącej implementacji i wymagania dla przyszłych sterowników. Nie wprowadza zależności od obcego jądra, nie osłabia ochrony pamięci ani zasad fail-closed. Nie deklaruje obsługi urządzeń, której kod nie realizuje. Zgodność opisu nie jest dowodem działania sprzętu.

### 40.13. Wniosek

VGK potrafi obecnie uzyskać od UEFI ograniczony spis funkcji PCI, sklasyfikować ich podstawowe identyfikatory, przekazać je do jądra i przygotować mapowanie framebufferu oraz wybranych zakresów APIC w nieaktywnych tablicach stron. Jądro korzysta z portów I/O w ograniczonym zakresie obsługi COM1.

Nie ma jeszcze jądrowego sterownika PCI, dostępu do PCI Configuration Space przez ECAM/mechanizm 1, obsługi BAR, DMA/IOMMU, ogólnego menedżera MMIO/PIO, modelu sterowników ani sterowników urządzeń pamięci masowej, USB, wejścia, sieci, audio i GPU. Nie ma też potwierdzonej obsługi hotplug.

Najbardziej racjonalnym następnym krokiem nie jest równoczesne tworzenie wielu sterowników. Należy najpierw zbudować mały, testowalny i tylko do odczytu fundament PCI, a potem dopiero rozszerzać go o zasoby i pojedyncze sterowniki. Rozdział 40 jest audytem dokumentacyjnym; nie zmieniono kodu, protokołu, ABI ani testów.
