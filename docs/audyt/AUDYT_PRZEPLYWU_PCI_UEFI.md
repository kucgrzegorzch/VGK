# Audyt przepływu PCI w mechanizmie uruchamiania VGK

**Data opracowania:** 31 grudnia 2026 r.  
**Status:** dokumentacja audytu roboczego; bez zmian kodu i bez zatwierdzenia poprawek.  
**Zakres bazowy:** połączony zakres PR #104 i PR #105.  
**Gałąź bazowa:** `fix/pci-incomplete-boot-protocol`, commit `517eab2aec384b83d90ed018bb214b59f1491c48`.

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

## 4. Zalecany plan testów

| Obszar | Przypadki |
|---|---|
| Parametry odczytu | Brak protokołu, brak funkcji odczytu, błędny status UEFI |
| Lokalizacja | Błąd pobrania BDF; wartości urządzenia >31 i funkcji >7 |
| Identyfikatory | `0xFFFF`, `0x0000` (do rozstrzygnięcia), poprawny identyfikator |
| Bufor | Mock częściowego zapisu przy `EFI_SUCCESS` jako test odporności i dokumentacja ograniczeń |
| Enumeracja | Pusta lista, limit pojemności, błąd po osiągnięciu limitu, błąd zwolnienia puli |
| Protokół startowy | Sprzeczne flagi, niezerowe dane przy `PCI_INCOMPLETE`, duplikat BDF |
| Przekazanie do jądra | Brak wykorzystania listy częściowej; poprawne komunikaty dla stanów pełnego, obciętego i niekompletnego |

Test częściowego zapisu przy `EFI_SUCCESS` powinien dokumentować zachowanie odporności, nie stanowi jednak dowodu wykrywania wszystkich naruszeń kontraktu przez firmware.

## 5. Wnioski

1. Mechanizm odrzucania częściowej listy PCI przed przekazaniem jej do jądra jest spójny z walidacją protokołu startowego.
2. Jądro traktuje inwentarz PCI diagnostycznie; błąd enumeracji nie blokuje startu.
3. Należy zainicjalizować bufor odczytu konfiguracji i rozszerzyć testy odporności.
4. Status błędu firmware może wymagać dokładniejszego raportowania.
5. Reguła dla identyfikatora `0x0000` pozostaje nierozstrzygnięta.
6. Brak testu na fizycznym sprzęcie i brak niezależnego uwierzytelnienia danych firmware muszą pozostać jawnie opisanymi ograniczeniami.

## 6. Status prac i warunki dalszego działania

- **Przegląd kodu:** wykonany w zakresie opisanym powyżej.
- **Zmiany kodu:** nie wykonano.
- **Testy fizycznego sprzętu:** niepotwierdzone.
- **Poprawki:** propozycje, niezatwierdzone.
- **Scalanie:** nie wykonano.
- **Następny etap:** dalsza kontrola ścieżki błędów i testów PCI; ewentualne zmiany dopiero po odrębnej zgodzie właściciela.
- **Kontrola nadrzędna:** przed przyjęciem zmian obowiązuje pełna kontrola zgodności z dokumentem `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` oraz odpowiednimi zasadami rejestru dokumentów nadrzędnych.
