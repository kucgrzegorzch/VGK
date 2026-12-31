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
