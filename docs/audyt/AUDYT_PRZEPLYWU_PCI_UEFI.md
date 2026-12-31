# Audyt przepływu PCI w mechanizmie uruchamiania VGK

**Data opracowania:** 31 grudnia 2026 r.  
**Status:** dokumentacja audytu roboczego; bez zmian kodu i bez zatwierdzenia poprawek.  
**Zakres bazowy:** zintegrowane drzewo PR #104 + PR #105, commit kontrolny `f6c29fc6a59f2f1e60798b984906cb4b2f85e34d`.  
**Gałąź PR #106:** `docs/pci-audit-followup`; PR dokumentacyjny pozostaje Draft.

## 1. Cel i granice audytu

Audyt obejmuje odczyt konfiguracji PCI przez UEFI, enumerację uchwytów, przekazanie znormalizowanej listy w protokole startowym oraz jej walidację i wykorzystanie diagnostyczne przez jądro.

Jest to przegląd statyczny kodu i istniejących testów. Wyniki CI/QEMU opisane w historii prac nie zastępują testów na fizycznym sprzęcie. Audyt nie dowodzi, że firmware nie może podać fałszywych danych przy statusie sukcesu.

Nie wprowadzono zmian implementacyjnych. Wszystkie zalecenia poniżej wymagają osobnego zatwierdzenia i kontroli zgodności z pełnym dokumentem „Główne założenia systemowe VGK”.

## 2. Ustalenia potwierdzone w kodzie

### 2.1. Rozróżnienie stanów inwentarza

Protokół startowy rozróżnia:
- `VGK_BOOT_FLAG_PCI` — dostępna lista urządzeń;
- `VGK_BOOT_FLAG_PCI_TRUNCATED` — lista osiągnęła limit pojemności;
- `VGK_BOOT_FLAG_PCI_INCOMPLETE` — enumeracja nie zakończyła się poprawnie i lista częściowa została odrzucona.

Walidator `vgk_boot_info_is_valid()` odrzuca:
- połączenie flag `PCI` i `PCI_INCOMPLETE`;
- połączenie `PCI_TRUNCATED` i `PCI_INCOMPLETE`;
- flagę `PCI_TRUNCATED` bez `PCI`;
- licznik, rozmiar wpisu lub dane urządzeń przy stanie niekompletnej enumeracji;
- niezerowe dane w nieużywanych pozycjach tablicy;
- niepoprawne numery urządzenia/funkcji, powtórzone adresy BDF oraz identyfikator producenta `0xFFFF`.

### 2.2. Zachowanie bootloadera

W `boot/uefi/bootx64.c`:
- wynik pełny i wynik ograniczony pojemnością prowadzą do przekazania listy;
- wynik niekompletny powoduje wyzerowanie całej tablicy PCI, licznika i rozmiaru wpisu oraz ustawienie flagi `PCI_INCOMPLETE`;
- błąd inwentarza PCI nie blokuje uruchomienia jądra, ponieważ inwentarz ma charakter diagnostyczny.

### 2.3. Zachowanie jądra

W `src/kernel_native.c` jądro sprawdza flagi i emituje komunikaty diagnostyczne. W sprawdzonym miejscu nie wykorzystuje listy PCI do inicjowania ani sterowania urządzeniami. Przy fladze niekompletności informuje, że lista częściowa została odrzucona.

### 2.4. Istniejące testy protokołu startowego

`tests/test_boot_info.c` obejmuje m.in. poprawną listę PCI, stan niekompletny bez listy, sprzeczne flagi, licznik i dane przy niekompletności, błędny numer urządzenia, `0xFFFF`, nieprawidłowe oznaczenie obcięcia, dane poza licznikiem oraz powtórzony adres funkcji.

### 2.5. Enumeracja po osiągnięciu pojemności — rozstrzygnięcie wersji

W zintegrowanym drzewie kontrolnym PR #104 + PR #105, commit `f6c29fc6a59f2f1e60798b984906cb4b2f85e34d`, `boot/uefi/uefi_pci.c` nie przerywa pętli po osiągnięciu pojemności. Ustawia status `CAPACITY`, ale nadal sprawdza kolejne uchwyty. Jeżeli późniejszy uchwyt nie daje się odczytać, `INCOMPLETE` ma pierwszeństwo. Test `tests/test_uefi_pci.c` zawiera trzeci uchwyt, który jest nieczytelny po zapełnieniu jednopozycyjnego bufora, i oczekuje `INCOMPLETE`.

**Uwaga o historii gałęzi:** bezpośredni odczyt pliku `boot/uefi/uefi_pci.c` z końcowego commitu gałęzi PR #105 (`517eab2...`) pokazuje starszą wersję z `break`. Nie jest to wersja w zintegrowanym drzewie PR #104 + #105, ponieważ PR #105 jest warstwą zależną i jego wynik integracji uwzględnia zmianę z gałęzi bazowej PR #104. Weryfikując zachowanie połączonych PR-ów, należy używać drzewa integracyjnego, a nie pojedynczego pliku z samej gałęzi PR #105. Nie zgłasza się zatem błędu `break` jako wady zintegrowanego kodu.

## 3. Zidentyfikowane kwestie do dalszej weryfikacji

### 3.1. Inicjalizacja bufora odczytu konfiguracji

W `vgk_uefi_pci_read_identity()` lokalna tablica `cfg` jest przekazywana do `Pci.Read()` bez wcześniejszego zainicjalizowania. Zalecane jest jawne wyzerowanie bufora przed wywołaniem firmware, aby nie odczytywać niezainicjalizowanej pamięci w przypadku zachowania niezgodnego z kontraktem.

Samo wyzerowanie nie wykrywa każdego częściowego zapisu, jeżeli firmware nieprawidłowo zwróci sukces. Nie wolno deklarować, że sentinel lub zerowanie zapewnia pełne wykrywanie częściowych odczytów.

### 3.2. Rozróżnianie przyczyn braku listy

Przy błędzie enumeracji innym niż stan `INCOMPLETE` bootloader pozostawia flagi PCI nieustawione. Jądro przekazuje wówczas ogólną informację o braku kompletnego inwentarza. Diagnostyka nie rozróżnia wprost braku dostępnego inwentarza od błędu usługi firmware.

Można rozważyć dodatkowy status diagnostyczny, ale wymaga to oceny zgodności protokołu startowego, jego wersjonowania i obsługi BIOS.

### 3.3. Identyfikator producenta `0x0000`

Aktualna walidacja odrzuca `0xFFFF`, ale dopuszcza `0x0000`. Przed zmianą reguły należy potwierdzić ją w odpowiednim źródle PCI-SIG i ustalić, czy reguła dotyczy wszystkich historycznych kontekstów identyfikatora. Do tego czasu nie traktować odrzucania `0x0000` jako zatwierdzonego wymagania.

### 3.4. Granice zaufania firmware

Walidacja formatu i statusów wykrywa wiele błędów, lecz nie uwierzytelnia fizycznej tożsamości urządzeń. Firmware może teoretycznie zwrócić syntaktycznie poprawne, lecz fałszywe dane wraz z sukcesem. Inwentarz PCI nie może być samodzielnym dowodem zaufania do urządzenia.

### 3.5. Licznik wyjściowy przy błędnych argumentach

W `vgk_uefi_pci_enumerate()` sprawdzenie argumentów następuje przed przypisaniem `*count = 0`. Jeżeli wskaźnik `count` jest prawidłowy, ale inny argument jest błędny (np. brak wymaganej usługi albo `cap > 0` przy `out == NULL`), funkcja zwraca `FIRMWARE_ERROR`, pozostawiając poprzednią wartość licznika bez zmian.

Wywołujący musi więc ignorować `count` przy każdym wyniku błędu. Bezpieczniejszy i czytelniejszy kontrakt API powinien zerować licznik natychmiast po sprawdzeniu, że sam wskaźnik `count` nie jest pusty, a dopiero potem walidować pozostałe argumenty. Warto dodać test, który ustawia licznik na wartość niezerową i wywołuje funkcję z nieprawidłowym `bs`, brakującą usługą lub niezgodnością `cap/out`.

Jest to zalecenie do poprawy kontraktu i testów; nie zmieniono kodu.

## 4. Zalecany plan testów

| Obszar | Przypadki |
|---|---|
| Parametry odczytu | Brak protokołu, brak funkcji odczytu, błędny status UEFI |
| Lokalizacja | Błąd pobrania BDF; wartości urządzenia >31 i funkcji >7 |
| Identyfikatory | `0xFFFF`, `0x0000` (do rozstrzygnięcia), poprawny identyfikator |
| Bufor | Mock częściowego zapisu przy `EFI_SUCCESS` jako test odporności i dokumentacja ograniczeń |
| Enumeracja | Pusta lista, limit pojemności, błąd po osiągnięciu limitu, błąd zwolnienia puli |
| Argumenty enumeratora | Nieprawidłowe `bs`, brak wymaganych funkcji, `cap > 0` i `out == NULL`; licznik wejściowy niezerowy |
| Lokalizacja urządzenia | Błąd `GetLocation`, segment > 65535, magistrala > 255, urządzenie > 31, funkcja > 7 |
| Protokół startowy | Sprzeczne flagi, niezerowe dane przy `PCI_INCOMPLETE`, duplikat BDF |
| Przekazanie do jądra | Brak wykorzystania listy częściowej; poprawne komunikaty dla stanów pełnego, obciętego i niekompletnego |

Test częściowego zapisu przy `EFI_SUCCESS` powinien dokumentować zachowanie odporności, nie stanowi jednak dowodu wykrywania wszystkich naruszeń kontraktu przez firmware.

## 5. Wnioski

1. Mechanizm odrzucania częściowej listy PCI przed przekazaniem jej do jądra jest spójny z walidacją protokołu startowego.
2. Jądro traktuje inwentarz PCI diagnostycznie; błąd enumeracji nie blokuje startu.
3. W zintegrowanym drzewie PR #104 + #105 enumerator sprawdza także uchwyty występujące po osiągnięciu pojemności; nie stwierdzono tu błędu opisanego w starszej wersji gałęzi PR #105.
4. Należy zainicjalizować bufor odczytu konfiguracji i rozszerzyć testy odporności.
5. Należy rozważyć zerowanie licznika wyjściowego także przy błędnych argumentach enumeratora.
6. Status błędu firmware może wymagać dokładniejszego raportowania.
7. Reguła dla identyfikatora `0x0000` pozostaje nierozstrzygnięta.
8. Brak testu na fizycznym sprzęcie i brak niezależnego uwierzytelnienia danych firmware muszą pozostać jawnie opisanymi ograniczeniami.

## 6. Status prac i warunki dalszego działania

- **Przegląd kodu:** wykonany w zakresie opisanym powyżej.
- **Zmiany kodu:** nie wykonano.
- **Testy fizycznego sprzętu:** niepotwierdzone.
- **Poprawki:** propozycje, niezatwierdzone.
- **Scalanie:** nie wykonano.
- **Następny etap:** dalsza kontrola ścieżki błędów i testów PCI; ewentualne zmiany dopiero po odrębnej zgodzie właściciela.
- **Kontrola nadrzędna:** przed przyjęciem zmian obowiązuje pełna kontrola zgodności z dokumentem `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz odpowiednimi zasadami rejestru dokumentów nadrzędnych.

## 7. Uzupełnienie audytu — 31 grudnia 2026 r.

### 7.1. Zwolnienie bufora uchwytów

W zintegrowanym kodzie, jeśli `LocateHandleBuffer` zwróci niepusty wskaźnik bufora, enumerator wywołuje `FreePool` po zakończeniu pętli. Błąd `FreePool` zmienia wynik na `FIRMWARE_ERROR`, zeruje wszystkie zachowane rekordy i ustawia licznik na zero. Test `tests/test_uefi_pci.c` sprawdza błąd zwolnienia i potwierdza, że częściowy inwentarz nie jest wtedy zwracany.

### 7.2. Luki w obecnych testach odczytu pojedynczego urządzenia

W sprawdzonym `tests/test_uefi_pci.c` mock `GetLocation` zawsze zwraca sukces i prawidłowe wartości. Brakuje bezpośrednich przypadków błędu tej usługi oraz wartości segmentu, magistrali, urządzenia i funkcji poza dopuszczonym zakresem. Brakuje też testów, że `out` pozostaje niezmieniony po błędzie odczytu lub błędzie lokalizacji. Te przypadki należy dodać do planu testów.

### 7.3. Zakres weryfikacji

Odczytano i porównano:
- `boot/uefi/uefi_pci.c` z head PR #104;
- `boot/uefi/uefi_pci.c` z head PR #105;
- `boot/uefi/uefi_pci.c` ze zintegrowanego commitu PR #104 + #105;
- `tests/test_uefi_pci.c` ze zintegrowanego commitu;
- `boot/uefi/bootx64.c` ze zintegrowanego commitu.

Wniosek o zachowaniu po przekroczeniu pojemności opiera się na zintegrowanym commicie `f6c29fc6a59f2f1e60798b984906cb4b2f85e34d`, nie na samym head gałęzi PR #105. Nie uruchamiano w tej turze nowych testów CI ani testów na fizycznym komputerze.

## 8. Uzupełnienie audytu — testy BDF i kontrakt danych wyjściowych

### 8.1. Walidacja wartości zwracanych przez GetLocation

Kod odrzuca wartości poza zakresem: segment większy niż 16 bitów, magistrala większa niż 8 bitów, urządzenie większe niż 31 oraz funkcja większa niż 7. Wartości są sprawdzane przed rzutowaniem do węższych typów, co zapobiega cichym obcięciom wartości.

Obecny mock `GetLocation` zwraca wyłącznie poprawne dane. Nie ma testów dla statusu błędu tej funkcji ani dla każdego z czterech przekroczeń zakresu. Należy dodać osobne przypadki, aby każda granica była sprawdzona niezależnie.

### 8.2. Zachowanie struktury wyjściowej przy błędzie

`vgk_uefi_pci_read_identity()` buduje lokalną strukturę tymczasową i przypisuje ją do `*out` dopiero po pomyślnym odczycie, lokalizacji i walidacji. Z kodu wynika zatem, że błędna ścieżka nie powinna częściowo nadpisywać struktury wyjściowej. Warto potwierdzić tę właściwość testami: przed wywołaniem wypełnić `out` rozpoznawalnym wzorcem, wymusić błąd odczytu i błąd `GetLocation`, a następnie sprawdzić, czy cały obiekt pozostał niezmieniony.

### 8.3. Licznik przy błędnych argumentach enumeratora

Wcześniejsza uwaga o liczniku wyjściowym jest potwierdzona w kodzie: `if (!count || !bs || ...)` następuje przed `*count = 0`. Jeżeli `count` nie jest pusty, lecz inny argument jest nieprawidłowy, licznik zachowuje wartość wejściową. Kontrakt nagłówka opisuje zero licznika dla błędu zwalniania firmware, ale nie obiecuje wyzerowania dla wszystkich błędów argumentów. Nie jest to niezgodność z obecnym opisem API, lecz niejednoznaczność i ryzyko po stronie wywołującego. Rekomendacja: ujednolicić kontrakt tak, by po sprawdzeniu `count != NULL` licznik był zerowany przed pozostałą walidacją; dodać testy dla błędnego `bs`, brakujących funkcji usługi i `cap > 0` z `out == NULL`.

### 8.4. Zakres i ograniczenia

W tej turze ponownie odczytano zintegrowane wersje `boot/uefi/uefi_pci.c`, `boot/uefi/uefi_pci.h`, `boot/uefi/uefi_services.h` i `tests/test_uefi_pci.c`. Nie uruchamiano nowych testów. Wnioski o brakujących testach dotyczą widocznego kodu testowego; nie są twierdzeniem, że nie istnieją żadne dodatkowe testy poza sprawdzonym zakresem.


## 9. Uzupełnienie audytu — LocateHandleBuffer i brak uchwytów

### 9.1. Kontrakt UEFI dla braku dopasowań

Specyfikacja UEFI 2.10 Errata A, sekcja 7.3.15, opisuje `LocateHandleBuffer()` jako usługę zwracającą tablicę uchwytów obsługujących wskazany protokół. Gdy nie ma uchwytów spełniających kryteria, zwracany jest status `EFI_NOT_FOUND`. Przy sukcesie zwracana jest tablica oraz liczba uchwytów; bufor jest alokowany z puli i należy go zwolnić przez `FreePool()`.

Źródło: [UEFI Specification 2.10 Errata A — LocateHandleBuffer](https://uefi.org/specs/UEFI/2.10_A/07_Services_Boot_Services.html) (sekcja 7.3.15).

### 9.2. Różnica w aktualnej obsłudze VGK

W `vgk_uefi_pci_enumerate()` każdy status z ustawionym bitem błędu, w tym `EFI_NOT_FOUND`, powoduje natychmiastowy zwrot `VGK_UEFI_PCI_ENUMERATE_FIRMWARE_ERROR`.

W efekcie brak uchwytów obsługujących PCI I/O jest raportowany tak samo jak poważniejszy błąd usługi (np. brak zasobów). To zaciera diagnostyczną różnicę między brakiem udostępnionego inwentarza a awarią firmware. Sam `EFI_NOT_FOUND` nie dowodzi, że w komputerze fizycznie nie ma urządzeń PCI; oznacza jedynie, że usługa nie znalazła pasujących uchwytów.

**Zalecenie do rozważenia:** obsłużyć `EFI_NOT_FOUND` osobno jako pusty inwentarz / brak uchwytów PCI udostępnionych przez firmware, z licznikiem równym zero. Można wykorzystać osobny status diagnostyczny albo uzgodnić, że jest to poprawny pusty wynik `OK`. Wybór powinien być spójny z protokołem startowym i komunikatami jądra. Pozostałe statusy błędów nadal powinny być traktowane jako błędy firmware.

### 9.3. Rozbieżność testów z kontraktem UEFI

Mock `mock_locate()` w `tests/test_uefi_pci.c` zwraca obecnie wyłącznie sukces z tablicą dwóch lub trzech uchwytów. Nie ma przypadków:
- `EFI_NOT_FOUND` i brak przydzielonego bufora;
- `EFI_OUT_OF_RESOURCES`;
- innego statusu błędu `LocateHandleBuffer()`;
- sukcesu z zerową liczbą uchwytów;
- sukcesu z dodatnią liczbą uchwytów i pustym wskaźnikiem bufora;
- sukcesu z zerową liczbą uchwytów, ale niepustym buforem, który nadal wymaga zwolnienia.

Specyfikacja określa `EFI_SUCCESS` jako zwrot tablicy uchwytów i liczby uchwytów, a `EFI_NOT_FOUND` jako brak dopasowań. Zatem sukces z zerową liczbą uchwytów jest co najmniej przypadkiem nietypowym względem opisanego kontraktu i powinien zostać jawnie rozstrzygnięty, a nie pozostawiony bez testu.

### 9.4. Zwolnienie bufora i ścieżki błędów

W obecnym kodzie:
- po sukcesie z niepustym `handles` pętla kończy się przed pojedynczym wywołaniem `FreePool()`;
- gdy `n > 0` i `handles == NULL`, funkcja zwraca błąd bez próby zwolnienia, ponieważ nie ma wskaźnika bufora;
- po statusie błędu `LocateHandleBuffer()` funkcja zwraca od razu i nie próbuje zwalniać wskaźnika wyjściowego;
- błąd `FreePool()` jest propagowany jako `FIRMWARE_ERROR`, a zachowane rekordy są zerowane i licznik ustawiany na zero.

Ostatni przypadek jest objęty testem. Brakuje natomiast testów liczby wywołań `FreePool()` dla pustej listy i błędów `LocateHandleBuffer()`. Nie należy wywoływać `FreePool()` na wskaźniku wyjściowym po nieudanym `LocateHandleBuffer()`, chyba że specyfikacja lub wiarygodny kontrakt danej implementacji jednoznacznie gwarantuje, że zwrócony wskaźnik jest prawidłowo zaalokowany mimo błędu.

### 9.5. Zalecane testy uzupełniające

1. `EFI_NOT_FOUND`: wynik pusty o jasno zdefiniowanym statusie, licznik zero, brak wywołania `FreePool()`.
2. `EFI_OUT_OF_RESOURCES`: błąd firmware, licznik zero, brak użycia danych wyjściowych.
3. Ogólny błąd usługi: taki sam bezpieczny kontrakt jak wyżej.
4. Sukces z `n > 0` i `handles == NULL`: błąd kontraktu firmware, licznik zero.
5. Sukces z `n == 0` i `handles == NULL`: zachowanie jawnie ustalone i przetestowane.
6. Sukces z `n == 0` i `handles != NULL`: jeśli taki przypadek jest dopuszczany defensywnie, bufor musi zostać zwolniony dokładnie raz.
7. Dla każdej ścieżki sprawdzić, że `FreePool()` nie jest wywoływane więcej niż raz i że żaden częściowy inwentarz nie jest publikowany po błędzie krytycznym.

## 10. Aktualny status audytu

- Rozpoznano różnicę między `EFI_NOT_FOUND` a pozostałymi błędami `LocateHandleBuffer()`.
- Zidentyfikowano brak testów pustego wyniku i błędów tej usługi.
- Potwierdzono, że po sukcesie z niepustym buforem kod wywołuje `FreePool()` w jednym miejscu, a błąd zwolnienia unieważnia wynik.
- Nie zmieniono kodu ani testów.
- Nie uruchamiano nowego CI w tej turze.
- Zmiana klasyfikacji `EFI_NOT_FOUND` pozostaje propozycją do decyzji właściciela.


## 11. Przepływ statusu PCI z UEFI do jądra — diagnostyka pustego wyniku i błędów

### 11.1. Zachowanie bootloadera

W `boot/uefi/bootx64.c` wynik `vgk_uefi_pci_enumerate()` jest mapowany następująco:

- `OK` i `CAPACITY`: ustawiana jest flaga `VGK_BOOT_FLAG_PCI`, licznik i rozmiar wpisu; przy `CAPACITY` dodatkowo ustawiana jest flaga `VGK_BOOT_FLAG_PCI_TRUNCATED`;
- `INCOMPLETE`: tablica urządzeń jest zerowana, licznik i rozmiar wpisu są zerowane, ustawiana jest flaga `VGK_BOOT_FLAG_PCI_INCOMPLETE`;
- `FIRMWARE_ERROR` i inne nieobsłużone wyniki: nie jest ustawiana żadna z powyższych flag.

Enumeracja PCI jest opisana w kodzie jako diagnostyczna i jej niepowodzenie nie blokuje uruchomienia jądra. To właściwie oddziela diagnostykę PCI od warunku uruchomienia systemu.

### 11.2. Zachowanie walidatora protokołu startowego

`vgk_boot_info_is_valid()` dopuszcza:
- kompletną listę z flagą `PCI`, również z liczbą wpisów równą zero;
- stan `PCI_INCOMPLETE` bez flagi `PCI`, bez flagi `PCI_TRUNCATED` i bez jakichkolwiek danych częściowej listy;
- brak flag PCI przy zerowym liczniku, zerowym rozmiarze wpisu i wyzerowanej tablicy.

Walidator odrzuca połączenie `PCI` z `PCI_INCOMPLETE` oraz połączenie `PCI_INCOMPLETE` z `PCI_TRUNCATED`. Testy protokołu obejmują poprawny inwentarz, niekompletną enumerację bez listy, sprzeczne flagi i niezerowe dane przy niekompletnej enumeracji.

### 11.3. Niejednoznaczność komunikatów jądra

W `src/kernel_native.c`:
- flaga `PCI` powoduje komunikat o otrzymaniu inwentarza PCI;
- brak flagi `PCI` powoduje komunikat, że firmware nie udostępniło kompletnego inwentarza;
- flaga `PCI_INCOMPLETE` powoduje dodatkowy komunikat, że częściowa lista została odrzucona.

W konsekwencji:
1. poprawny pusty wynik oznaczony flagą `PCI` i licznikiem zero jest komunikowany tak samo jak inwentarz zawierający urządzenia;
2. `FIRMWARE_ERROR`, w tym obecnie `EFI_NOT_FOUND`, nie ma osobnego znacznika diagnostycznego i trafia do ogólnego komunikatu o braku kompletnego inwentarza;
3. brak protokołu/usługi PCI i błąd samej enumeracji również nie są odróżniane w protokole startowym;
4. jawna flaga `PCI_INCOMPLETE` jest jedynym z tych stanów, który jądro rozpoznaje osobnym komunikatem.

To jest ograniczenie diagnostyczne, nie dowód błędnego działania samego mechanizmu startu. Protokół startowy zachowuje bezpieczną zasadę: przy niekompletnej enumeracji nie publikuje częściowej listy.

### 11.4. Zalecenie projektowe

Przed zmianą kodu należy ustalić model stanów PCI w protokole startowym. Minimalnie powinien on rozróżniać:
- pełny inwentarz z co najmniej jednym urządzeniem;
- poprawny pusty wynik / brak dopasowanych uchwytów;
- inwentarz niekompletny, którego częściowe dane odrzucono;
- błąd usługi firmware uniemożliwiający uzyskanie wiarygodnego wyniku;
- ewentualnie brak dostępnej usługi/protokołu PCI.

Nie należy automatycznie utożsamiać `EFI_NOT_FOUND` z fizycznym brakiem urządzeń. Oznacza ono brak uchwytów spełniających kryteria usługi UEFI. Jeśli zostanie dodany osobny status lub flaga, trzeba zaktualizować wspólnie: definicje flag i walidator protokołu, bootloader, komunikaty jądra oraz testy protokołu i ścieżki UEFI. Należy zachować zgodność wersji i jawnie ustalić zachowanie dla firmware BIOS.

### 11.5. Zalecane testy integracyjne

1. Poprawny pusty wynik: sprawdzić licznik zero, rozmiar wpisu i komunikat jądra; komunikat nie powinien sugerować, że wykryto urządzenia.
2. `EFI_NOT_FOUND`: sprawdzić jednoznaczny status pustego wyniku albo jawnie uzgodniony status diagnostyczny.
3. Błąd usługi UEFI: potwierdzić, że system kontynuuje start, a diagnostyka odróżnia ten stan od pustego wyniku.
4. `INCOMPLETE`: potwierdzić wyzerowanie wszystkich wpisów, ustawienie wyłącznie flagi niekompletności i właściwy komunikat jądra.
5. `CAPACITY`: potwierdzić zachowanie maksymalnej liczby wpisów i flagi obcięcia.
6. Firmware BIOS: sprawdzić, czy brak inwentarza PCI ma zdefiniowaną, spójną interpretację i nie jest mylony z błędem UEFI.

### 11.6. Status weryfikacji

- Prześledzono statycznie mapowanie statusów w `bootx64.c`, walidację w `vgk_boot_info.h` i komunikaty w `kernel_native.c`.
- Potwierdzono, że walidator dopuszcza pusty inwentarz oznaczony flagą `PCI`.
- Potwierdzono, że błąd enumeracji nie blokuje startu jądra.
- Zidentyfikowano niejednoznaczność komunikatów dla pustego inwentarza i błędów firmware.
- Nie zmieniono kodu, protokołu startowego ani testów.
- Nie uruchamiano testów ani nowego CI w tej turze.
- Rozszerzenie protokołu i zmiana komunikatów pozostają propozycją do decyzji właściciela.


## 12. Wykorzystanie inwentarza PCI przez jądro i granica między wykrywaniem a sterowaniem

### 12.1. Sprawdzone miejsca użycia

W sprawdzonym drzewie repozytorium dla zintegrowanego zakresu PR #104 i #105 przejrzano:
- `src/kernel_native.c`;
- `src/pci.c` i `include/vgk_pci.h`;
- `tests/test_pci.c`;
- `docs/PLAN_WYKRYWANIA_PCI.md`;
- strukturę plików repozytorium oraz odwołania do pól i funkcji PCI w tych plikach.

W `src/kernel_native.c` pola `pci_devices` i `pci_device_count` nie są wykorzystywane do wyboru ani uruchamiania sterowników. Jądro sprawdza flagi PCI wyłącznie w celu wypisania komunikatów diagnostycznych. W tym pliku nie znaleziono odczytu BAR, mapowania MMIO, konfiguracji DMA, MSI/MSI-X ani operacji zapisu do przestrzeni konfiguracyjnej PCI.

### 12.2. Funkcje warstwy PCI

`src/pci.c` zawiera obecnie dwie funkcje czysto obliczeniowe:
- `vgk_pci_device_is_valid()` — waliduje wskaźnik rekordu, zakres numeru urządzenia i funkcji oraz odrzuca Vendor ID `0xFFFF`;
- `vgk_pci_classify()` — przypisuje kategorię na podstawie standardowych pól klasy i podklasy.

Funkcje te nie wykonują operacji wejścia/wyjścia, nie odczytują rejestrów urządzeń, nie mapują pamięci i nie uruchamiają sterowników. W badanym zakresie nie znaleziono wywołania `vgk_pci_classify()` z kodu jądra, które mogłoby na podstawie inwentarza podjąć decyzję sprzętową.

### 12.3. Znaczenie dla bezpieczeństwa

Na obecnym etapie inwentarz PCI jest informacją opisową. Nawet lista ograniczona flagą `PCI_TRUNCATED` nie powoduje w badanym kodzie pominięcia sterownika, wyboru urządzenia ani zmiany konfiguracji sprzętu. Flaga `PCI_INCOMPLETE` powoduje odrzucenie częściowej listy przez bootloader, a jądro tylko zgłasza ten stan.

To zgodne z zasadą z `docs/PLAN_WYKRYWANIA_PCI.md`: inwentaryzacja ma być oddzielona od decyzji o uruchomieniu sterownika; pierwszy etap ogranicza się do odczytu identyfikatorów i klas, bez zapisu konfiguracji, BAR, DMA i mapowania pamięci urządzeń.

### 12.4. Granice tego wniosku

Wniosek dotyczy przejrzanego drzewa i wskazanego zakresu commitów, a nie wszystkich przyszłych zmian VGK. Nie jest to dowód, że w całym repozytorium lub w innych gałęziach nie istnieje kod eksperymentalny. W szczególności późniejsze dodanie menedżera urządzeń, sterowników lub dostępu do PCI Express wymaga ponownego audytu przepływu danych i uprawnień.

Sama obecność poprawnego rekordu PCI nie może być traktowana jako uwierzytelnienie urządzenia. Dane pochodzą z firmware UEFI; klasyfikacja jest opisowa i nie stanowi podstawy zaufania ani zgody na wykonywanie kodu sterownika.

### 12.5. Zalecenia przed kolejnym etapem

1. Zachować rozdział między enumeracją a uruchamianiem sterowników.
2. Przed pierwszym użyciem inwentarza do decyzji sprzętowej opracować osobny kontrakt menedżera urządzeń i model zaufania do źródła danych.
3. Dla każdej przyszłej operacji BAR/MMIO, DMA, MSI/MSI-X i PCIe capabilities przeprowadzić osobny przegląd bezpieczeństwa i testy negatywne.
4. Nie traktować klasyfikacji PCI ani identyfikatora producenta/urządzenia jako wystarczającej podstawy do automatycznego załadowania sterownika.

### 12.6. Status weryfikacji

- W przejrzanym `kernel_native.c` znaleziono wyłącznie użycie flag PCI do komunikatów diagnostycznych.
- Funkcje `vgk_pci_device_is_valid()` i `vgk_pci_classify()` są funkcjami programowymi, bez bezpośredniego dostępu do sprzętu.
- Dokument planu PCI deklaruje separację inwentaryzacji od uruchamiania sterowników i wyłączenie BAR/MMIO/DMA na tym etapie.
- Nie znaleziono w sprawdzonym zakresie użycia inwentarza do sterowania sprzętem.
- Nie zmieniono kodu ani testów; nie uruchamiano testów ani CI w tej turze.


## 13. Gotowość architektury do przyszłych sterowników i menedżera urządzeń

### 13.1. Czy istnieje już menedżer urządzeń lub ładowanie sterowników?

W drzewie plików sprawdzonym dla commitu bazowego audytu nie znaleziono modułu o nazwie ani roli menedżera urządzeń, rejestru dopasowań sterowników, mechanizmu ładowania sterowników urządzeń ani wspólnego interfejsu sterownika PCI. Nie znaleziono również implementacji obsługi BAR urządzeń PCI, mapowania ich MMIO, ograniczania DMA przez IOMMU ani routingu przerwań urządzeń PCI.

To stwierdzenie dotyczy przejrzanego drzewa i nie wyklucza eksperymentalnych prac w innych gałęziach lub późniejszych commitach.

### 13.2. Co jest już zaprojektowane?

`docs/PLAN_GRAFIKI_I_MULTIMEDIOW.md` wyraźnie rozdziela:
- podstawowy obraz przez UEFI GOP;
- wykrywanie i raportowanie urządzeń;
- wspólny interfejs urządzenia graficznego;
- sterowniki oddzielone od aplikacji;
- kontrolowane ładowanie sterowników z weryfikacją integralności i pochodzenia.

Dokument wymaga, aby brak dedykowanego sterownika nie blokował uruchomienia systemu, a błędny sterownik umożliwiał powrót do obrazu podstawowego. Wymienia również zależności: ochronę pamięci, PCI/PCIe i mapowanie pamięci urządzeń, przerwania, timery, synchronizację, procesy i uprawnienia oraz infrastrukturę aktualizacji i wycofywania sterowników.

Plan przewiduje testy poprawnej inicjalizacji, błędnych odpowiedzi urządzenia, timeoutu, kontrolowanego powrotu, nieprawidłowego sterownika i wycofania aktualizacji. Są to wymagania projektowe, a nie potwierdzenie gotowej implementacji.

### 13.3. Istniejący wzorzec MMIO dla APIC

W repozytorium istnieje `vgk_apic_build_mmio_plan()` i `vgk_apic_prepare_mmio_mappings()`. Pierwsza funkcja sprawdza dane CPU/APIC, dane MADT, zakres fizyczny i pokrycie zakresów przez mapę pamięci firmware. Tworzy plan zakresów fizycznych bez dotykania rejestrów sprzętowych.

Druga funkcja przyjmuje nieaktywne tablice stron i przygotowuje mapowania identity RW+NX+UC. Nagłówek wyraźnie stwierdza, że funkcja nie odczytuje ani nie zapisuje MSR, nie dotyka MMIO, nie aktywuje CR3, nie programuje APIC i nie włącza przerwań. Przy błędzie mapowania po częściowym postępie należy odrzucić cały zestaw nieaktywnych tablic stron.

To dobry wzorzec rozdzielenia walidacji/planu od przygotowania mapowań. Nie jest jednak gotowym mechanizmem dla urządzeń PCI: plan APIC jest wyprowadzany z MADT i stanu CPU, a nie z BAR urządzeń PCI. Nie wolno używać go jako dowodu, że obsługa BAR, DMA lub sterowników PCI jest już zaimplementowana.

### 13.4. Minimalne warunki przed uruchomieniem pierwszego sterownika PCI

Przed dopuszczeniem sterownika urządzenia należy zaprojektować i zweryfikować co najmniej:

1. **Zaufane źródło i dopasowanie:** sterownik musi być podpisany lub w inny zatwierdzony sposób uwierzytelniony; identyfikatory PCI są danymi do dopasowania, nie dowodem zaufania.
2. **Kontrakt menedżera urządzeń:** jednoznaczne stany urządzenia, właściciel zasobów, wiązanie i odłączanie sterownika, obsługa urządzeń nieznanych i konfliktów.
3. **Zasoby PCI:** odczyt i walidacja BAR oraz innych wymaganych zasobów przed ich użyciem; bez kolizji z mapą pamięci i innymi urządzeniami.
4. **Ochrona pamięci:** mapowanie MMIO z właściwymi atrybutami pamięci i minimalnym zakresem; brak wykonywalności stron MMIO.
5. **DMA:** domyślnie brak DMA; przed jego dopuszczeniem kontrola zakresów i mapowań, a IOMMU używane, jeśli jest dostępne i obsługiwane. Brak IOMMU musi mieć jawnie zdefiniowaną bezpieczną politykę.
6. **Przerwania i synchronizacja:** walidacja sposobu obsługi przerwań, timeouty, blokady i bezpieczne zachowanie po awarii.
7. **Izolacja i uprawnienia:** sterownik nie może otrzymywać szerszych uprawnień niż konieczne; należy określić, które części działają w jądrze, a które mogą być izolowane.
8. **Awaria i wycofanie:** kontrolowana inicjalizacja, limit czasu, zatrzymanie urządzenia, odłączenie sterownika i powrót do trybu podstawowego.
9. **Testy negatywne:** błędne BAR, zakresy poza pamięcią fizyczną, konflikty zasobów, błędne odpowiedzi urządzenia, timeouty, odłączenie, błędy DMA i nieprawidłowy podpis sterownika.
10. **Aktualizacje:** wersjonowanie, weryfikacja pochodzenia i integralności oraz możliwość powrotu do poprzedniej sprawdzonej wersji.

### 13.5. Zalecana kolejność dalszych prac projektowych

Nie należy rozpoczynać od sterownika konkretnej karty. Najpierw należy określić kontrakt menedżera urządzeń oraz model zasobów i zaufania. Następnie zaprojektować oddzielny, ograniczony etap odczytu i walidacji BAR bez uruchamiania DMA i sterownika. Dopiero po przeglądzie bezpieczeństwa można przygotować minimalny sterownik próbny dla wybranego, dobrze udokumentowanego urządzenia.

Podstawowy framebuffer GOP musi pozostać niezależną ścieżką obrazu awaryjnego. Niepowodzenie sterownika GPU nie może blokować startu systemu ani pozbawiać użytkownika diagnostyki.

### 13.6. Status weryfikacji

- W przejrzanym drzewie nie znaleziono gotowego menedżera urządzeń ani mechanizmu ładowania sterowników PCI.
- Plan grafiki opisuje docelowe elementy i wymagania bezpieczeństwa, ale sam zaznacza, że jest dokumentem projektowym.
- Istnieje wzorzec planowania i przygotowania mapowań MMIO dla APIC; jego zakres nie obejmuje BAR urządzeń PCI.
- Zebrano minimalne warunki bezpieczeństwa przed uruchomieniem pierwszego sterownika.
- Nie zmieniono kodu, testów ani konfiguracji CI.
- Nie uruchamiano testów ani nowego CI w tej turze.
- Wszystkie dalsze elementy menedżera urządzeń i sterowników pozostają pracą projektową lub do wykonania.


## 14. Szczegółowa kontrola wzorca mapowania MMIO i skutków błędu

### 14.1. Co rzeczywiście robi wspólny mechanizm mapowania

W plikach `include/vgk_paging.h` i `src/paging.c` znajduje się funkcja `vgk_paging_map_mmio_uc()`. Przekazuje ona mapowanie do `vgk_paging_map_range()` z uprawnieniami zapisu oraz atrybutami PCD+PWT. Wpis liścia jest nieobecny jako wykonywalny (NX), a brak bitu użytkownika oznacza mapowanie nadzorcy. Test `tests/test_paging.c` sprawdza te właściwości oraz ponowne, identyczne mapowanie.

Mechanizm sprawdza wyrównanie i zakres adresów, kanoniczność adresu wirtualnego, maskę adresów fizycznych, niedozwolone W+X oraz zgodność aliasów tego samego fizycznego obszaru. W szczególności nie pozwala utworzyć konfliktującego aliasu o innych atrybutach pamięci ani aliasu łamiącego zasady W^X.

### 14.2. Wzorzec APIC jest ograniczony do danych ACPI/CPU

`src/apic_mapping.c` buduje listę zakresów na podstawie stanu CPU/APIC i danych MADT. Sprawdza limit adresu fizycznego oraz pokrycie każdej strony przez pojedynczy deskryptor mapy firmware typu MMIO lub RESERVED. Odrzuca zwykłą pamięć RAM, nakładające się deskryptory i próbę zastąpienia jednego pełnego deskryptora dwoma sąsiadującymi fragmentami.

Test `tests/test_apic_mapping.c` obejmuje m.in. zgodność baz LAPIC z MADT, wariant x2APIC, obsługę granicy 32-bitowego adresu fizycznego, brak wymaganej obsługi UC/NX, niezgodną metadane puli tablic stron, zakres poza limitem fizycznym, RAM zamiast MMIO/RESERVED, nakładanie i fragmentację deskryptorów oraz konflikt aliasu cacheable.

To nadal nie jest uniwersalny walidator BAR. Źródłem zakresów są struktury ACPI/CPU dotyczące APIC, a nie przestrzeń konfiguracyjna konkretnego urządzenia PCI. Nie należy przekazywać do tej funkcji arbitralnych zakresów BAR ani traktować pozytywnego wyniku jako autoryzacji sterownika.

### 14.3. Ważna właściwość: błąd może pozostawić częściowe mapowania

`vgk_paging_map_range()` mapuje strony kolejno. Jeżeli późniejsza strona zwróci błąd, wcześniejsze wpisy mogą już istnieć w nieaktywnych tablicach. Komentarze w implementacji i nagłówku jawnie wymagają wtedy odrzucenia całego zestawu tablic stron.

Test `tests/test_apic_mapping.c` sprawdza konkretny przypadek: mapowanie strony LAPIC powiedzie się, a późniejszy konflikt aliasu IOAPIC powoduje błąd. Wynikowy plan nie jest publikowany (licznik pozostaje zerowy, rekordy wyjściowe wyczyszczone), ale tablice stron zawierają już wcześniejsze mapowanie. Test potwierdza, że zestaw jest częściowo zmieniony i musi zostać odrzucony przez wywołującego.

To jawny kontrakt, a nie dowód, że tablice pozostają niezmienione po błędzie. Przyszły menedżer urządzeń musi więc albo zachować taki sam wymóg odrzucenia całej nieaktywnej przestrzeni mapowań po błędzie, albo zaprojektować transakcyjny mechanizm przygotowania i zatwierdzania mapowań. Nie wolno kontynuować pracy na częściowo zmienionych tablicach tak, jakby operacja była atomowa.

### 14.4. Granice obecnego stanu

- Mapowania APIC są przygotowywane w nieaktywnych tablicach stron; badany interfejs nie aktywuje CR3 i nie programuje rejestrów urządzeń.
- Helper MMIO ustawia atrybuty mapowania, ale nie odczytuje ani nie waliduje BAR PCI.
- Nie znaleziono w tym zakresie kontrolera DMA/IOMMU ani modelu uprawnień sterownika.
- Testy źródłowe pokazują zamierzone przypadki i kontrakty, ale w tej turze nie uruchamiano testów ani CI.

**Wniosek:** VGK ma użyteczny, defensywny fundament do przygotowania nieaktywnych mapowań MMIO oraz testy negatywne dla wzorca APIC. Nie ma jeszcze kompletnego, ogólnego i bezpiecznego mechanizmu przydzielania zasobów PCI sterownikom. Przed wykorzystaniem podobnego kodu dla BAR trzeba określić walidację BAR, konflikty z mapą pamięci, cache attributes, aliasy, atomowość/wycofanie mapowań oraz uprawnienia właściciela zasobu.


## 15. Powiązanie przyszłych sterowników z menedżerem procesów i zaporą

### 15.1. Dokumentacja projektu a stan wykonawczy

Plik `docs/PROJEKT_ZAPORY_I_MENEDZERA_PROCESOW.md` opisuje docelowe funkcje zapory i menedżera procesów oraz etapowanie ich realizacji. Sam dokument określa je jako projekt funkcjonalny do omówienia i dalszego wdrażania. Wymienia m.in. usługę zapory z ograniczonymi uprawnieniami, filtrowanie w warstwie sieciowej jądra, model reguł, widok procesów, priorytety i ochronę procesów krytycznych. Są to wymagania/projekt, a nie dowód istnienia działających usług.

Dokument `docs/TRYB_AWARYJNY.md` również wyraźnie oznacza opisane środowisko ratunkowe jako zaprojektowane, niezaimplementowane. Nie można więc obecnie opierać procedury odzyskiwania sterowników na założeniu, że gotowy tryb awaryjny już istnieje.

### 15.2. Co potwierdza badany kod jądra

W pliku `src/kernel_native.c` (SHA `13666ae7ac383c188ac7c0b8f2c3478741b941f8`) nie znaleziono symboli ani tekstowych odwołań do planisty, przełączania kontekstu, procesów/zadań, zapory, stosu sieciowego, gniazd, ładowania sterowników, trybu użytkownika/ring 3, wywołań systemowych, IOMMU ani DMA. To ograniczone ustalenie dotyczące tego konkretnego pliku i badanego drzewa/gałęzi, nie dowód, że żaden eksperymentalny kod nie istnieje w jakiejkolwiek innej gałęzi.

W sprawdzonym zakresie nie ma podstaw, aby uznać, że VGK ma już działający menedżer procesów, izolację procesów użytkownika lub zaporę sieciową, które mogłyby ograniczać sterownik PCI. Samo istnienie dokumentacji projektu nie zapewnia izolacji.

### 15.3. Znaczenie dla bezpieczeństwa sterowników PCI

Przyszły sterownik działający z pełnymi uprawnieniami jądra mógłby potencjalnie wpływać na pamięć jądra i urządzenia. Dlatego nie wolno uznać przyszłego menedżera procesów ani zapory sieciowej za wystarczającą izolację sterowników. Są to odrębne warstwy: zapora kontroluje komunikację sieciową, menedżer procesów kontroluje procesy, a sterownik jądra wymaga osobnego modelu zaufania i dostępu do zasobów sprzętowych.

Przed dopuszczeniem sterowników PCI trzeba określić co najmniej:
- czy sterownik działa w jądrze, w odrębnym procesie użytkownika, czy w ograniczonym środowisku pośrednim;
- kto może przydzielić sterownikowi zakres BAR/MMIO i jak odbiera mu się ten dostęp;
- czy DMA jest domyślnie zablokowane do czasu przydzielenia ograniczonego obszaru pamięci;
- jak IOMMU jest wykrywane i konfigurowane oraz co robi VGK, gdy sprzęt go nie udostępnia;
- jak weryfikowane są podpis, wydawca, wersja, zgodność ABI i zależności sterownika przed jego uruchomieniem;
- jak system reaguje na awarię, zawieszenie, naruszenie pamięci lub próbę dostępu poza przydzielonym zasobem;
- jak bezpiecznie wycofać sterownik i jego mapowania bez pozostawienia aktywnych DMA lub częściowo zmienionych tablic stron.

### 15.4. Znaczenie istniejącego łańcucha zaufania

`docs/BEZPIECZENSTWO.md` opisuje eksperymentalny łańcuch weryfikacji podpisanego wykazu VGKM i skrótów plików w ścieżce UEFI. Dokument wyraźnie zaznacza, że kontrola sterowników przez jądro należy do docelowego łańcucha i że nie jest to jeszcze pełna ochrona całego systemu. Weryfikacja pliku przy uruchamianiu jest potrzebnym fundamentem, ale sama nie ogranicza zachowania już uruchomionego sterownika.

### 15.5. Wniosek i zalecana kolejność

Na podstawie sprawdzonych dokumentów i pliku jądra menedżer procesów, zapora i środowisko ratunkowe pozostają projektem, a nie gotową warstwą ochronną dla sterowników. Nie należy jeszcze uruchamiać automatycznego ładowania sterowników PCI ani przyznawać im dostępu do BAR/MMIO/DMA.

Zalecana kolejność to: najpierw ustalić model uprawnień i izolacji sterowników; następnie określić bezpieczne przydzielanie MMIO i DMA/IOMMU; później zbudować kontrolowane ładowanie z weryfikacją pochodzenia i wersji; na końcu dopiero integrować automatyczne dopasowywanie sterowników do urządzeń. Każdy etap wymaga osobnych testów negatywnych i procedury awaryjnego wycofania.

**Zakres tej tury:** odczyt dokumentacji i statyczna inspekcja `src/kernel_native.c`. Nie zmieniano kodu ani testów, nie uruchamiano testów/CI i nie wykonywano prób na sprzęcie.


## 16. Łańcuch podpisu VGKM a przyszłe dopuszczanie sterowników

### 16.1. Co już istnieje w kodzie

W `boot/crypto/manifest.c` parser `vgk_manifest_open()` sprawdza podpis Ed25519 wykazu VGKM, jego format i wpisy. `vgk_manifest_verify_files()` odczytuje każdy plik wymieniony w poprawnie podpisanym wykazie i porównuje jego rozmiar oraz SHA-256 z danymi wykazu.

Adapter `boot/uefi/uefi_release_verify.c` łączy ten mechanizm z odczytem plików z woluminu UEFI. Funkcja `vgk_uefi_load_and_verify_release()` pobiera `EFI/VGK/VGKM` i `EFI/VGK/VGKM.sig`, a następnie weryfikuje pliki wskazane w wykazie. W `boot/uefi/bootx64.c` brak zaufanego klucza kończy się odmową startu; gdy klucz jest dostępny, ładowacz weryfikuje wykaz i dopiero potem odnajduje wpis `boot/kernel.elf` oraz ładuje jądro.

Ważne rozróżnienie: kod weryfikuje wszystkie pliki wpisane do wykazu, nie zaś automatycznie każdy plik znaleziony na dysku. To, które pliki są chronione, zależy od listy przekazanej narzędziu przygotowującemu wydanie.

### 16.2. Co faktycznie obejmuje obecny przebieg CI

W `.github/workflows/uefi-stage0.yml` przebieg QEMU tworzy tymczasową parę Ed25519, generuje nagłówek z tymczasowym kluczem publicznym i podpisuje wykaz, do którego jako plik wydania przekazuje `boot/kernel.elf`. Analogicznie przygotowywane są obrazy testowe dla wybranych prób jądra.

Jest to prawidłowy sposób testowania ścieżki kryptograficznej bez umieszczania klucza prywatnego w repozytorium. Nie ustanawia jednak produkcyjnej tożsamości wydawcy VGK. Dokument bezpieczeństwa potwierdza, że produkcyjny klucz publiczny nie jest jeszcze osadzony w zwykłym obrazie UEFI, a CI używa losowego klucza tymczasowego.

### 16.3. Czego ten mechanizm jeszcze nie zapewnia sterownikom

- Obecny testowy wykaz CI obejmuje jądro `boot/kernel.elf`; nie dowodzi weryfikacji kompletnego zestawu przyszłych sterowników.
- Format VGKM może wymienić dodatkowe pliki, ale samo umieszczenie sterownika we wpisie nie tworzy jeszcze mechanizmu jego ładowania, dopasowania do urządzenia ani przyznawania uprawnień.
- Nie znaleziono w badanym kodzie ścieżki, która przed każdym uruchomieniem sterownika sprawdzałaby jego wpis VGKM i wiązała wynik z konkretnym urządzeniem PCI.
- Weryfikacja integralności przy starcie nie chroni przed błędami lub nadużyciami kodu sterownika po jego uruchomieniu.
- Brakuje produkcyjnej procedury ustanowienia, rotacji i unieważnienia klucza wydawcy oraz polityki wersji bezpieczeństwa zapobiegającej nieautoryzowanemu cofnięciu do starego, poprawnie podpisanego sterownika.

### 16.4. Zalecenia przed dopuszczeniem sterowników

1. Ustalić i zatwierdzić przez właściciela sposób ustanowienia produkcyjnego klucza publicznego. Klucz prywatny musi pozostać poza repozytorium, obrazem i rozmową.
2. Zdefiniować manifest wydania obejmujący każdy składnik, który ma być chroniony, z jawnym typem/rolą pliku, wersją ABI i minimalną wersją bezpieczeństwa.
3. Zaprojektować w jądrze kontrolę, która nie pozwoli sterownikowi wejść w stan aktywny bez pozytywnego wyniku weryfikacji i zgodności z polityką systemu.
4. Powiązać tożsamość zweryfikowanego pliku z konkretnym obiektem sterownika i urządzeniem, aby wynik sprawdzenia jednego pliku nie mógł zostać użyty do autoryzacji innego.
5. Zaprojektować rotację i unieważnianie kluczy, ochronę przed downgrade oraz procedurę odzyskiwania po utracie klucza.
6. Oddzielić testy poprawnego podpisu od testów odmowy uruchomienia sterownika zmienionego, niepodpisanego, wycofanego, o niezgodnym ABI lub przypisanego do niewłaściwego urządzenia.

**Wniosek:** VGK ma działający eksperymentalny fundament podpisanego wykazu i sprawdzania integralności plików w ścieżce UEFI. Obecny przebieg CI potwierdza tę ścieżkę dla jądra testowego, a nie gotową politykę zaufania i izolacji sterowników. Przed uruchomieniem sterowników PCI trzeba zbudować osobną bramkę dopuszczania sterownika, opartą na produkcyjnym kluczu i jawnej polityce uprawnień.

**Zakres tej tury:** statyczna inspekcja `boot/crypto/manifest.c`, `boot/uefi/uefi_release_verify.c`, `boot/uefi/bootx64.c`, `boot/uefi/uefi_release_verify.h`, `include/vgk_boot_info.h`, `docs/FORMAT_WYKAZU_VGKM.md`, `docs/BEZPIECZENSTWO.md`, `tools/przygotuj_wydanie.py` i `.github/workflows/uefi-stage0.yml`. Nie zmieniano kodu ani testów, nie uruchamiano testów/CI i nie wykonywano prób na sprzęcie.


## 17. Walidacja ELF, przydział pamięci i przekazanie sterowania jądru

### 17.1. Ponowna kontrola pliku jądra

Po weryfikacji podpisanego wykazu VGKM ładowacz odnajduje wpis `boot/kernel.elf`. `start_verified_kernel()` ogranicza rozmiar pliku do 64 MiB, przydziela bufor, odczytuje plik ponownie i porównuje jego SHA-256 z wartością z podpisanego wpisu. W ten sposób ponowny odczyt nie opiera się wyłącznie na wcześniejszym sprawdzeniu plików z manifestu.

Dopiero po zgodnym odczycie skrótu wykonywana jest walidacja ELF64. Błąd odczytu, rozmiaru lub skrótu kończy ścieżkę przed załadowaniem segmentów.

### 17.2. Walidacja ELF64

`vgk_elf64_make_load_plan()` sprawdza m.in. sygnaturę i podstawowe pola ELF64, architekturę x86-64, typ wykonywalny, rozmiar i zakres tablicy nagłówków programu, liczbę segmentów, zakresy danych pliku, relację `file_size <= memory_size`, wyrównanie, dozwolone flagi, zakresy adresów oraz nakładanie segmentów i stron. Punkt wejścia musi należeć do segmentu wykonywalnego. Segmenty W+X są odrzucane, a ładowacz wymaga adresów wirtualnych równych fizycznym i zakresu ładowania od 2 MiB do poniżej 1 GiB.

`vgk_elf64_load_image()` nie ufa przekazanemu planowi: odtwarza go ponownie z bajtów ELF i porównuje wszystkie pola każdego segmentu z planem dostarczonym przez wywołującego. Przydziela dokładne zakresy, zeruje pamięć segmentu i kopiuje część plikową; przy późniejszym błędzie zwalnia wcześniejsze przydziały.

### 17.3. Przydział fizyczny i własny stos jądra

Adapter `vgk_uefi_elf_allocate()` używa UEFI `AllocatePages(AllocateAddress)`, wymaga dokładnie żądanego adresu i zwraca mapowanie tożsamościowe. W przypadku nieoczekiwanej zmiany adresu próbuje zwolnić zwrócony zakres i zgłasza błąd. Test jednostkowy sprawdza żądanie dokładnego adresu, błąd firmware i nieoczekiwaną zmianę adresu.

Kod wejściowy `boot/entry_native.S` wyłącza przerwania, czyści kierunek łańcuchowych operacji, ustawia własny stos `vgk_boot_stack_top` i dopiero wtedy wywołuje `vgk_kernel_main`. Ładowacz przekazuje wskaźnik `VGK_BOOT_INFO` w RDI przez most ABI UEFI/System V. Jądro sprawdza protokół przed dalszą inicjalizacją.

Jądro dodatkowo sprawdza, czy cały własny stos mieści się w segmencie zapisywalnym i niewykonywalnym (RW+NX). W przygotowywanych nieaktywnych tablicach stron segmenty ELF otrzymują uprawnienia wynikające z flag segmentów, a obiekty protokołu startowego i znormalizowana mapa pamięci są mapowane jako tylko do odczytu i niewykonywalne.

### 17.4. Kontrola protokołu startowego

`vgk_boot_info_is_valid()` sprawdza wersję i rozmiar struktury, znane flagi, pola zarezerwowane, zakresy i wyrównanie mapy pamięci, zakres jądra, punkt wejścia, pulę tablic stron, liczbę i flagi segmentów, brak nakładania segmentów/stron oraz zgodność punktu wejścia z segmentem wykonywalnym. Weryfikuje również spójność opcjonalnych danych framebuffer, PCI i ACPI oraz zerowanie nieużywanych wpisów.

Walidacja jest wykonywana w ładowaczu przed `ExitBootServices` i ponownie na wejściu do `vgk_kernel_main()`. Po udanym `ExitBootServices` most asemblerowy przekazuje sterowanie bez powrotu do usług firmware. Błąd `ExitBootServices` prowadzi do ograniczonej ścieżki ponawiania; po przekroczeniu limitu ładowacz zatrzymuje procesor.

### 17.5. Ograniczenia i pozostałe punkty do sprawdzenia

- Testy jednostkowe ELF obejmują błędne nagłówki, tablicę programów, segmenty, wyrównanie, zakresy, W+X, punkt wejścia, nakładanie stron, kopiowanie i zerowanie BSS oraz sprzątanie po błędzie przydziału. Nie uruchamiano ich w tej turze.
- Test integracyjny UEFI manifestu sprawdza poprawny podpis, błędny podpis, zmianę zawartości pliku oraz zatrzymanie przed otwarciem pliku jądra przy nieprawidłowym podpisie. Osobny przebieg QEMU w workflow buduje i uruchamia podpisany obraz testowy; niniejsza inspekcja nie uruchamiała ponownie CI.
- Nie jest to jeszcze niezależna weryfikacja firmware ani ochrona przed firmware, które świadomie fałszuje odpowiedzi i mapę pamięci. Podpis potwierdza pochodzenie wykazu względem zaufanego klucza; nie czyni firmware zaufanym.
- Należy w dalszym audycie sprawdzić, czy mapa pamięci firmware i zakresy przydzielonego jądra są wystarczająco powiązane: walidator protokołu sprawdza spójność arytmetyczną i relacje segmentów, natomiast osobna analiza powinna prześledzić, jak normalizacja mapy klasyfikuje wszystkie zakresy segmentów, bufora pliku, stosu i puli stron oraz czy żaden obszar nie jest przypadkowo uznany za pamięć dostępną dla alokatora jądra.
- Weryfikacja i budowanie nowych tablic stron są odrębnymi etapami. Obecnie jądro przygotowuje nieaktywne tablice; ta inspekcja nie potwierdza przełączenia CR3 ani pełnego egzekwowania nowych uprawnień w działającym systemie.

**Wniosek:** ścieżka od podpisanego wykazu do wejścia w jądro ma kilka niezależnych kontroli: podpis i skrót pliku, walidację ELF, ponowną walidację planu, dokładny przydział stron, kontrolę protokołu startowego oraz własny stos jądra. Jest to mocny fundament etapu rozruchu, ale nie zastępuje walidacji mapy pamięci, testów na sprzęcie ani późniejszego egzekwowania izolacji i uprawnień.

**Zakres tej tury:** statyczna inspekcja `boot/uefi/bootx64.c`, `boot/uefi/elf_loader.c`, `boot/uefi/elf_loader.h`, `boot/uefi/uefi_elf_allocator.c`, `boot/entry_native.S`, `boot/uefi/uefi_kernel_entry.S`, `include/vgk_boot_info.h`, `src/kernel_native.c`, `src/paging.c` oraz odpowiednich testów ELF, alokatora i integracji manifestu. Nie zmieniano kodu ani testów, nie uruchamiano testów/CI i nie wykonywano prób na sprzęcie.


## 18. Mapa pamięci UEFI i ochrona obszarów zajętych

### 18.1. Normalizacja mapy firmware

`vgk_uefi_normalize_memory_map()` kopiuje z każdego deskryptora tylko zdefiniowany prefiks, dopuszczając większy krok deskryptora na przyszłe rozszerzenia UEFI. Sprawdza wersję deskryptora, rozmiar i wyrównanie kroku, podzielność bufora, pojemność wyjściową, wyrównanie adresu fizycznego do 4 KiB, niezerową liczbę stron, przepełnienia oraz limit wynikający z szerokości adresu fizycznego CPU. Następnie sortuje wpisy i odrzuca nakładające się zakresy.

Typy UEFI są mapowane zachowawczo: ConventionalMemory staje się USABLE; Loader i BootServices — BOOTLOADER; RuntimeServices — FIRMWARE; ACPI reclaim/NVS zachowują osobne typy; MMIO pozostaje MMIO; UnusableMemory staje się BAD; typy nieznane, PersistentMemory, UnacceptedMemory i przestrzeń portów I/O pozostają RESERVED. Nieznany typ nie trafia więc do listy wolnej pamięci.

### 18.2. Ostateczna mapa i ExitBootServices

Ładowacz używa stałych buforów na surową i znormalizowaną mapę oraz na protokół startowy. Bufory te są częścią obrazu ładowacza i nie wymagają alokacji podczas pobierania końcowej mapy. Po zamknięciu woluminu, przygotowaniu segmentów jądra, framebuffer, RSDP, inwentarza PCI i puli stron pobiera mapę firmware, normalizuje ją i waliduje protokół.

Jeżeli wstępna analiza wymaga większej puli tablic stron, ładowacz powiększa pulę, a następnie pobiera mapę ponownie, ponieważ AllocatePages/FreePages zmieniają mapę firmware. Do `ExitBootServices()` przekazuje klucz z ostatniego `GetMemoryMap()`. Po nieudanym `ExitBootServices()` akceptuje wyłącznie `EFI_INVALID_PARAMETER` jako powód ponowienia; nie zwalnia już stron, nie zamyka protokołów ani nie wywołuje operacji diagnostycznych. Po sukcesie przekazuje sterowanie jądru.

### 18.3. Ochrona obszarów zajętych w alokatorze jądra

`vgk_memory_init()` sprawdza poprawność protokołu, liczbę wpisów, wyrównanie i brak nakładania wpisów mapy. Dodatkowo wymaga, aby cała pula tablic stron mieściła się w obszarze oznaczonym BOOTLOADER. Następnie buduje listę wyłączeń obejmującą strukturę `VGK_BOOT_INFO`, bufor mapy, całą pulę stron, każdy segment jądra, framebuffer i dwie strony zawierające RSDP. Zakresy są sortowane i odejmowane od obszarów USABLE; alokator nie przydziela stron z wyłączonych fragmentów nawet wtedy, gdy firmware omyłkowo oznaczył je jako USABLE.

Test `tests/test_memory.c` sprawdza m.in. pomijanie niskiej pamięci, nakładanie wpisów, nieprawidłowy typ zakresu puli, rezerwację segmentu jądra mimo oznaczenia USABLE, RSDP na granicy stron, pełną pulę stron 672 stron, odrzucenie puli wykraczającej poza deskryptor BOOTLOADER, limity 128 aktywnych alokacji, wyrównanie, fragmentację, scalanie zwolnionych zakresów i odmowę nieprawidłowego zwolnienia.

### 18.4. Ograniczenia i ryzyka pozostałe

- Alokator jest jawnie przeznaczony dla wczesnego, jednordzeniowego etapu startu. Nie ma synchronizacji dla równoległych przydziałów; nie wolno uznać go za gotowy alokator wielordzeniowy/SMP.
- Rejestr pozwala na maksymalnie 128 jednocześnie aktywnych bloków, a tablice zakresów mają stałą pojemność. Wyczerpanie limitów kończy się błędem, a nie dynamicznym powiększeniem struktur.
- ACPI reclaim oraz pamięć BootServices pozostają poza listą USABLE. To zachowawcze i bezpieczne, ale oznacza, że część pamięci może pozostać niewykorzystana; brak jeszcze ogólnej, kontrolowanej procedury odzyskiwania tych obszarów po potwierdzeniu, że nie są już potrzebne.
- Rezerwacja RSDP obejmuje dwie strony. Pozostałe tabele ACPI nie są tu ręcznie rezerwowane przez alokator, ale ich typy ACPI_RECLAIM/NVS z mapy firmware nie są traktowane jako USABLE. Nie wolno zmieniać tej klasyfikacji bez osobnego audytu czasu życia tabel.
- Normalizator odrzuca nakładanie i błędne zakresy, ale nie może niezależnie potwierdzić prawdziwości mapy dostarczonej przez firmware. Złośliwe lub wadliwe firmware może zgłosić spójny, lecz fałszywy obraz pamięci.
- Stały bufor mapy ma skończoną pojemność. Przekroczenie pojemności prowadzi do przerwania rozruchu, co jest bezpieczniejszym zachowaniem niż przyjęcie niepełnej mapy, ale może ograniczać zgodność z firmware generującym wyjątkowo dużo deskryptorów.
- Jądro inicjalizuje alokator i wykonuje próbny przydział/zwolnienie, lecz w badanym przebiegu nadal celowo nie przełącza CR3 i nie aktywuje przygotowanych nowych tablic stron. Ochrona wynikająca z nowych mapowań nie jest więc jeszcze aktywną granicą bezpieczeństwa.

**Wniosek:** wczesny alokator ma dobre zabezpieczenia przed ponownym użyciem znanych obszarów zajętych i nieznanych typów pamięci. Mapę firmware pobiera ponownie po zmianach alokacji i przekazuje do jądra po udanym ExitBootServices. Nadal jest to wczesny, jednordzeniowy alokator z ograniczonymi zasobami, bez odzyskiwania ACPI/BootServices i bez aktywowania nowych tablic stron. Nie jest gotowym, wielordzeniowym menedżerem pamięci dla pełnego systemu.

**Zakres tej tury:** statyczna inspekcja `boot/uefi/uefi_memory_map.c`, `boot/uefi/bootx64.c`, `src/memory.c`, `include/vgk_memory.h`, `include/vgk_boot_info.h`, `src/kernel_native.c`, `tests/test_uefi_memory_map.c` i `tests/test_memory.c`. Testów ani CI nie uruchamiano; nie zmieniano kodu i nie wykonywano prób na sprzęcie.
