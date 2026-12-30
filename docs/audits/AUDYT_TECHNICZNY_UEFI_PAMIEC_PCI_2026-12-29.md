
### 9.17. Zachowanie pola Header Type i kompletność inwentarza PCI

#### 9.17.1. Źródło i format pola

W standardowej przestrzeni konfiguracji PCI rejestr DWORD pod offsetem 0x0C zawiera:
- bajt 0x0C — Cache Line Size;
- bajt 0x0D — Latency Timer;
- bajt 0x0E — Header Type;
- bajt 0x0F — BIST.

Wartość Header Type jest podzielona na:
- bity 6:0 — kod układu nagłówka;
- bit 7 — znacznik wielofunkcyjności (Multifunction).

Kod układu wynosi 0 dla standardowego nagłówka urządzenia, 1 dla mostka PCI–PCI i 2 dla mostka CardBus. Pozostałe wartości kodu układu są zarezerwowane w klasycznym formacie PCI. Bit 7 nie jest częścią kodu typu nagłówka i musi być rozpatrywany oddzielnie.

W praktyce bezpieczna normalizacja kodu typu to maskowanie bitu 7: `header_type & 0x7F`. Oryginalny bajt można zachować dla diagnostyki, ale nie wolno porównywać całej wartości z 0, 1 lub 2, jeśli bit wielofunkcyjności może być ustawiony.

#### 9.17.2. Zachowanie aktualnego kodu VGK

W `boot/uefi/uefi_pci.c` funkcja `vgk_uefi_pci_read_identity()` odczytuje 16 DWORD-ów konfiguracji PCI. Wartość pola Header Type pobiera z `cfg[3] >> 16` i zapisuje bezpośrednio do `VGK_PCI_DEVICE.header_type`. Oznacza to, że zachowuje cały surowy bajt, łącznie z bitem 7.

Test `tests/test_uefi_pci.c` celowo ustawia bajt na 0x81 i sprawdza, że wynikowy rekord zawiera 0x81. Nie jest to samo w sobie błąd: zachowanie surowej wartości jest przydatne i zgodne z intencją testu. Błędem przyszłej logiki byłoby potraktowanie 0x81 jako nieznanego kodu nagłówka zamiast rozpoznania kodu 1 oraz osobnego znacznika wielofunkcyjności.

W aktualnym kodzie nie znaleziono użycia pola `header_type` do wyboru układu rejestrów ani do odczytu BAR. Nie ma więc obecnie potwierdzonego błędu dostępu do nieprawidłowego slotu BAR z powodu tego pola. Ryzyko dotyczy przyszłej implementacji parsera i diagnostyki.

#### 9.17.3. Walidacja i reprezentacja

`vgk_pci_device_is_valid()` sprawdza rekord nie-NULL, zakres numeru urządzenia i funkcji oraz identyfikator Vendor ID różny od 0xFFFF. Nie sprawdza kodu Header Type ani nie rozdziela bitu wielofunkcyjności. Testy `tests/test_pci.c` nie obejmują wartości Header Type.

Dla przyszłej warstwy PCI należy rozdzielić trzy pojęcia:
1. surowy bajt Header Type — zachowany bez utraty bitów;
2. znormalizowany kod układu — `raw & 0x7F`;
3. flaga wielofunkcyjności — `(raw & 0x80) != 0`.

Nieznany lub zarezerwowany kod układu nie może być automatycznie interpretowany jako typ 0. Należy oznaczyć układ jako nieobsługiwany i nie wykonywać zależnych od typu odczytów BAR. Zachowanie surowego pola w rekordzie nie wymaga zmiany ABI, jeśli normalizacja będzie wykonywana lokalnie przez przyszły kod.

#### 9.17.4. Kompletność enumeracji i ciche pominięcia

Aktualny `vgk_uefi_pci_enumerate()` otrzymuje listę uchwytów PCI I/O przez `LocateHandleBuffer()`, a następnie dla każdego uchwytu:
- wywołuje `HandleProtocol()`;
- odczytuje identyfikację i lokalizację;
- w przypadku błędu `HandleProtocol`, pustego wskaźnika protokołu albo błędu `vgk_uefi_pci_read_identity()` wykonuje `continue`.

Takie pominięcie nie zwiększa licznika błędów i nie zmienia wyniku końcowego. Jeżeli co najmniej jeden uchwyt zostanie pominięty, a pozostałe zostaną poprawnie odczytane, funkcja może zwrócić sukces i niepełny inwentarz bez jawnego oznaczenia niekompletności.

Przekroczenie pojemności wyjściowej zachowuje się inaczej: funkcja ustawia wynik -2, zwalnia bufor uchwytów i zwraca liczbę rekordów już zapisanych. Jest to częściowy inwentarz, ale interfejs nie dostarcza osobnego pola `truncated` ani licznika pominiętych funkcji. Błąd FreePool powoduje wyzerowanie rekordów i count=0 — ten przypadek jest fail-closed, ale nie rozwiązuje problemu cichych pominięć.

Ponieważ źródłem listy są uchwyty protokołu UEFI, a nie własny skaner magistrali VGK, brak uchwytu w zwróconej liście nie dowodzi sam w sobie braku fizycznej funkcji PCI. Raport nie może przedstawiać tej listy jako dowodu kompletnego wykrycia całej topologii PCI.

#### 9.17.5. Wymagania dla przyszłej implementacji

Przed użyciem Header Type do wyboru rejestrów i BAR należy:
- zachować surowy bajt, ale porównywać znormalizowany kod `raw & 0x7F`;
- osobno udostępnić znacznik wielofunkcyjności bitu 7;
- jawnie obsłużyć typy 0, 1 i 2 zgodnie z sekcją 9.16;
- odrzucać nieznane/zarezerwowane typy bez odczytów specyficznych dla typu;
- nie zakładać, że bit wielofunkcyjności oznacza, iż wszystkie funkcje 0..7 istnieją;
- odróżniać błąd odczytu pojedynczego uchwytu od braku urządzenia;
- raportować liczbę uchwytów wejściowych, liczbę rekordów poprawnych, liczbę pominiętych z powodu błędu oraz stan obcięcia listy;
- nie publikować wyniku jako kompletnego, jeżeli wystąpiło pominięcie albo obcięcie;
- zachować obecne zachowanie fail-closed dla błędu zwalniania bufora firmware.

Nie przesądza się teraz, czy kompletność ma być dodana jako nowe pola ABI, osobny status inwentarza czy oddzielny raport diagnostyczny. To wymaga osobnego projektu zgodnego z dokumentem nadrzędnym i kontraktem wersjonowanego protokołu startowego.

#### 9.17.6. Wymagania testowe

Przyszłe testy powinny obejmować:
- surowe Header Type 0x00, 0x01 i 0x02;
- wartości 0x80, 0x81 i 0x82, gdzie bit 7 jest ustawiony, a kod układu pozostaje odpowiednio 0, 1 i 2;
- zarezerwowane kody układu, np. 0x03 i 0x7F, zarówno z bitem 7 wyzerowanym, jak i ustawionym;
- potwierdzenie, że surowa wartość pozostaje zachowana;
- potwierdzenie, że normalizacja usuwa wyłącznie bit 7;
- potwierdzenie, że nieznany typ nie uruchamia odczytów BAR;
- błąd HandleProtocol dla jednego z kilku uchwytów;
- nieprawidłowy wskaźnik protokołu dla pojedynczego uchwytu;
- błąd odczytu konfiguracji i błąd GetLocation dla pojedynczego uchwytu;
- poprawny odczyt pozostałych uchwytów przy jednoczesnym oznaczeniu inwentarza jako niekompletnego;
- przekroczenie pojemności i jednoznaczne oznaczenie wyniku jako obciętego;
- błąd FreePool, który nadal zeruje rekordy i count.

Testy muszą sprawdzać zarówno zawartość rekordów, jak i metadane kompletności. Sama asercja `count > 0` nie może być traktowana jako dowód kompletnego inwentarza.

#### 9.17.7. Status i decyzja

- Potwierdzono, że aktualny kod zapisuje surowy bajt Header Type, w tym bit 7.
- Potwierdzono, że test UEFI PCI wymaga zachowania wartości 0x81.
- Potwierdzono, że aktualny walidator rekordu nie sprawdza kodu Header Type.
- Nie znaleziono obecnie użycia Header Type do odczytu BAR ani wyboru układu nagłówka.
- Potwierdzono, że błędy HandleProtocol i odczytu pojedynczej funkcji są cicho pomijane, bez licznika i bez flagi niekompletności.
- Potwierdzono, że przekroczenie pojemności zwraca częściowy wynik z kodem -2, ale nie ma osobnego pola stanu obcięcia.
- Potwierdzono, że błąd FreePool zeruje częściowy inwentarz i count.
- Nie zmieniono kodu, ABI, testów, wersji protokołu startowego ani zachowania uruchamiania.

**Decyzja audytowa:** surowy bajt Header Type należy zachować, a przyszła logika musi osobno maskować kod układu i bit wielofunkcyjności. Nieznane typy pozostają nieobsługiwane. Inwentarz PCI nie może być przedstawiany jako kompletny, jeśli część uchwytów pominięto lub wynik został obcięty. Aktualny kod ma lukę raportowania kompletności, ale ta sekcja jej nie naprawia.

**Źródła wykorzystane w sekcji 9.17:**
- UEFI Specification 2.10, rozdział 14 — interfejs PCI I/O i `GetBarAttributes()`: https://uefi.org/specs/UEFI/2.10/14_Protocols_PCI_Bus_Support.html
- OSDev Wiki, PCI — wspólne pola nagłówka, podział Header Type na kod układu i bit wielofunkcyjności oraz layouty typów 0/1/2: https://wiki.osdev.org/PCI
- PCI Base Specification 2.3 — opis Header Type: bity 6:0 określają układ, bit 7 oznacza wielofunkcyjność: https://www.scribd.com/document/1098467261/PCI-Base-Specification-Revision2-3-pdf


### 9.18. Funkcje wielofunkcyjne, mostki i granice kompletności topologii PCI

#### 9.18.1. Reguła funkcji 0 i funkcji 1–7

PCI definiuje numer urządzenia i numer funkcji jako odrębne części adresu BDF. Funkcja 0 jest wymagana dla istniejącego urządzenia. Bit 7 pola Header Type funkcji 0 wskazuje, czy urządzenie jest wielofunkcyjne. Jeśli bit jest wyzerowany, standardowa enumeracja nie musi sprawdzać funkcji 1–7. Jeśli bit jest ustawiony, należy sprawdzić wszystkie numery funkcji 1–7.

Nie wolno kończyć sprawdzania po pierwszej nieobecnej funkcji. Specyfikacja dopuszcza dowolne numery zaimplementowanych funkcji; przykładowo mogą istnieć funkcje 0, 1 i 7, podczas gdy funkcje 2–6 nie istnieją. Nie wolno więc stosować założenia, że funkcje muszą tworzyć ciąg bez luk.

Nie należy też utożsamiać bitu wielofunkcyjności z gwarancją, że wszystkie osiem funkcji istnieje. Jest to informacja o charakterze urządzenia, a nie licznik funkcji.

#### 9.18.2. Co robi aktualny enumerator VGK

Aktualny kod `boot/uefi/uefi_pci.c` nie implementuje algorytmu skanowania BDF:
- nie rozpoczyna od funkcji 0 każdego numeru urządzenia;
- nie odczytuje funkcji 1–7 na podstawie bitu wielofunkcyjności;
- nie wykonuje własnych cykli konfiguracji PCI dla brakujących uchwytów;
- pobiera listę uchwytów protokołu PCI I/O przez `LocateHandleBuffer()`;
- dla każdego otrzymanego uchwytu wywołuje `HandleProtocol()`, odczytuje 16 DWORD-ów konfiguracji i pobiera BDF przez `GetLocation()`;
- zapisuje każdy poprawny rekord niezależnie od numeru funkcji, ale nie porównuje funkcji 0 z funkcjami 1–7 ani nie raportuje luk.

Wynik jest zatem inwentarzem funkcji udostępnionych przez firmware jako uchwyty PCI I/O, a nie wynikiem niezależnego, kontrolowanego przez VGK skanowania wszystkich możliwych adresów BDF. Jeśli firmware nie udostępni uchwytu dla funkcji, aktualny kod nie wykryje jej samodzielnie.

#### 9.18.3. Mostki PCI–PCI i magistrale wtórne

W nagłówku typu 1 rejestr DWORD pod offsetem konfiguracji `0x18` zawiera Primary Bus Number, Secondary Bus Number i Subordinate Bus Number. Pola te opisują magistralę nadrzędną, bezpośrednio podłączoną magistralę wtórną oraz najwyższy numer magistrali znajdującej się za mostkiem.

Pełny enumerator magistrali musi kontrolować relacje tych numerów, unikać cykli i powtórnego skanowania oraz rozpoznawać granice hierarchii. Konfiguracja numerów magistral mostka może wymagać zapisu do przestrzeni konfiguracji i musi być traktowana jako osobna, jawnie zaprojektowana operacja systemowa — nie jako część obecnego etapu read-only.

Aktualny VGK odczytuje 16 DWORD-ów konfiguracji (zakres 0x00–0x3F), więc pobiera również DWORD pod offsetem 0x18. Nie interpretuje jednak jego zawartości i nie zapisuje numerów magistral do rekordu. Nie prowadzi własnego przejścia przez mostki ani rekurencyjnego skanowania magistral wtórnych.

W konsekwencji obecny kod polega na tym, że firmware i jego sterownik magistrali PCI przygotowały dostępne uchwyty. Nie jest to dowód, że VGK samodzielnie zweryfikował topologię za mostkami.

#### 9.18.4. Granice wnioskowania o kompletności

Należy rozdzielić następujące stany:
1. funkcja została zwrócona jako uchwyt PCI I/O i poprawnie odczytana;
2. uchwyt został zwrócony, ale odczyt lub HandleProtocol zakończył się błędem;
3. funkcja nie ma uchwytu w zwróconym zestawie;
4. enumeracja zakończyła się z powodu limitu pojemności;
5. firmware nie udostępnił lub nie zainicjalizował dalszej części topologii.

Obecna funkcja enumerująca rozróżnia błąd sprzątania oraz przekroczenie pojemności, ale cicho pomija błędy pojedynczych uchwytów i nie dostarcza metadanych kompletności. Brak uchwytu nie pozwala ustalić, czy funkcja fizycznie nie istnieje, czy nie została udostępniona przez firmware.

W aktualnym zakresie nie można zatem deklarować, że inwentarz jest pełnym wykryciem wszystkich funkcji i magistral PCI/PCIe. Można stwierdzić wyłącznie, że jest to lista poprawnie odczytanych uchwytów PCI I/O, które firmware zwróciło w danym przebiegu, z zastrzeżeniem cichych pominięć i limitu pojemności.

#### 9.18.5. Wymagania dla przyszłego kierunku

Przed deklarowaniem pełnej enumeracji topologii należy wybrać i opisać jeden z dwóch modeli:
- **Model oparty na firmware:** traktować uchwyty UEFI PCI I/O jako źródło inwentarza, ale dodać jawny status kompletności, liczniki błędów i ograniczenia wynikające z firmware. Nie twierdzić, że VGK samodzielnie przeskanował magistrale.
- **Model własnego skanera VGK:** zaprojektować własny, kontrolowany interfejs odczytu konfiguracji PCI, algorytm BDF, obsługę funkcji wielofunkcyjnych oraz bezpieczne przejście przez mostki. Konieczne będzie również określenie, kto i kiedy przydziela numery magistral wtórnych. Nie wolno wykonywać zapisów konfiguracyjnych bez odrębnej akceptacji i projektu.

Niezależnie od modelu wymagane są:
- funkcja 0 jako punkt rozpoznania urządzenia;
- sprawdzanie funkcji 1–7 tylko wtedy, gdy bit 7 Header Type funkcji 0 jest ustawiony;
- sprawdzanie wszystkich numerów 1–7 bez przerywania po pierwszej luce;
- walidacja BDF i wykrywanie duplikatów;
- jawne rozróżnienie nieobecnej funkcji, błędu odczytu i braku uchwytu;
- jawne oznaczenie wyniku obciętego i niekompletnego;
- kontrola zakresu i spójności Primary/Secondary/Subordinate Bus Number dla mostków;
- ochrona przed cyklami, ponownym odwiedzaniem magistral i niespójną hierarchią;
- testy funkcji 0 + 1 + 7, funkcji 0 + 4, urządzenia jednofunkcyjnego oraz funkcji nieobecnych;
- testy mostków z poprawnymi i niepoprawnymi numerami magistral, zagnieżdżonych mostków i powtórzonych zakresów;
- brak zapisu do konfiguracji i brak skanowania poza uchwytami firmware w aktualnym etapie.

#### 9.18.6. Status i decyzja

- Potwierdzono, że standard PCI wymaga funkcji 0 i dopuszcza dowolne numery pozostałych funkcji 1–7.
- Potwierdzono, że bit wielofunkcyjności funkcji 0 jest sygnałem do sprawdzania funkcji 1–7, a nie licznikiem istniejących funkcji.
- Potwierdzono, że aktualny VGK nie skanuje BDF samodzielnie i nie stosuje algorytmu funkcji 0 → 1–7.
- Potwierdzono, że aktualny VGK pobiera uchwyty PCI I/O zwrócone przez firmware i odczytuje rekordy dla uchwytów, które przejdą walidację.
- Potwierdzono, że aktualny kod pobiera DWORD pod offsetem 0x18, lecz nie interpretuje numerów magistral mostka i nie prowadzi własnego skanowania magistral wtórnych.
- Potwierdzono, że brak uchwytu nie jest równoznaczny z dowodem nieistnienia funkcji.
- Nie zmieniono kodu, ABI, testów, wersji protokołu startowego ani zachowania uruchamiania.

**Decyzja audytowa:** aktualną enumerację należy opisywać jako inwentarz uchwytów PCI I/O udostępnionych przez firmware, a nie jako niezależne, kompletne skanowanie topologii PCI. Pełny skaner BDF i przechodzenie przez mostki pozostają osobnym, przyszłym projektem. Do czasu jego zatwierdzenia nie wolno deklarować kompletnego wykrycia funkcji i magistral.

**Źródła wykorzystane w sekcji 9.18:**
- PCI Local Bus Specification 2.1, opis funkcji wielofunkcyjnych i obowiązkowej funkcji 0: https://www.bitsavers.org/pdf/pciSIG/PCI_Local_Bus_Specification_2.1_199506.pdf
- PCI Local Bus Specification 2.3, opis pola Header Type i reguł funkcji wielofunkcyjnych: https://fricas.org/~p-wyk4/so/pci23.pdf
- OSDev Wiki, PCI — opis funkcji wielofunkcyjnych, typów nagłówków i pól mostka: https://wiki.osdev.org/Pci
- PCI Base Specification 2.3 — opis numerów magistral za mostkiem i semantyki Primary/Secondary/Subordinate: https://www.scribd.com/document/1098467261/PCI-Base-Specification-Revision2-3-pdf



### 9.19. Rola sterownika magistrali UEFI w tworzeniu uchwytów PCI i granice gwarancji

#### 9.19.1. Co gwarantuje LocateHandleBuffer

`LocateHandleBuffer(ByProtocol, gEfiPciIoProtocolGuid, ...)` zwraca uchwyty znajdujące się w bazie uchwytów UEFI, które w chwili wywołania obsługują wskazany protokół. Funkcja nie wykonuje cykli konfiguracji PCI, nie odczytuje samodzielnie BDF i nie skanuje magistral ani mostków. Jest to wyszukanie istniejących uchwytów, a nie mechanizm enumeracji sprzętu.

Dla aktualnego `vgk_uefi_pci_enumerate()` oznacza to, że jego wejściowy zbiór jest migawką uchwytów PCI I/O widocznych w bazie UEFI w chwili wywołania. VGK nie może na podstawie samego sukcesu tej funkcji wnioskować, że wszystkie fizyczne funkcje PCI zostały wykryte. Jeżeli uchwyt nie istnieje, `LocateHandleBuffer` go nie zwróci; jeżeli protokół nie został jeszcze zainstalowany lub urządzenie nie zostało uruchomione przez sterownik magistrali, uchwytu również może nie być.

Jeżeli żaden uchwyt nie pasuje, UEFI zwraca `EFI_NOT_FOUND`. Bufor zwrócony przez usługę należy zwolnić przez `FreePool`. W aktualnym kodzie obsługa statusu wywołania LocateHandleBuffer kończy się błędem dla statusu EFI_ERROR; nie jest to interpretowane jako potwierdzenie braku sprzętu, tylko jako brak dostępnego inwentarza w tym przebiegu.

#### 9.19.2. Obowiązki sterownika magistrali PCI według UEFI

UEFI Specification 2.10, rozdział 14.3, opisuje model, w którym sterownik magistrali PCI zarządza kontrolerem hosta i mostkami głównymi. Ma odkryć kontrolery PCI na magistralach głównych, a następnie utworzyć uchwyt urządzenia dla każdego znalezionego kontrolera i zainstalować na nim Device Path Protocol oraz PCI I/O Protocol. Obejmuje to również kontrolery będące mostkami PCI–PCI.

Specyfikacja wyjaśnia, że logiczna hierarchia uchwytów jest spłaszczana: urządzenia położone fizycznie za mostkami są reprezentowane jako uchwyty PCI I/O w bazie UEFI, a mostki również otrzymują własne uchwyty. Zatem poprawnie uruchomiony sterownik magistrali PCI może udostępnić VGK uchwyty urządzeń znajdujących się na magistralach wtórnych bez konieczności wykonywania przez lądownik VGK własnego rekurencyjnego skanowania magistral.

Istotne ograniczenie specyfikacji: sam proces enumeracji PCI jest zależny od platformy i chipsetu. UEFI wymaga, aby enumeracja została wykonana przed uruchomieniem sterownika magistrali PCI albo jako część jego implementacji, ale nie definiuje jednego, uniwersalnego algorytmu skanowania dla wszystkich platform. Z tego powodu nie wolno przenosić zachowania konkretnej implementacji EDK II na wszystkie firmware UEFI.

#### 9.19.3. Potwierdzenie w implementacji EDK II

Przejrzany kod EDK II `MdeModulePkg/Bus/Pci/PciBusDxe/PciEnumeratorSupport.c` potwierdza typowy model enumeracji:
- `PciPciDeviceInfoCollector()` przechodzi po numerach urządzeń 0–31 na wskazanej magistrali;
- sprawdza funkcje 0–7, używając odczytu obecności urządzenia;
- po odczytaniu funkcji 0 bez ustawionego bitu wielofunkcyjności pomija dalsze funkcje tego urządzenia;
- gdy funkcja 0 wskazuje urządzenie wielofunkcyjne, przechodzi po pozostałych numerach funkcji, nie kończąc na pierwszej nieobecnej funkcji;
- po wykryciu mostka PCI–PCI lub CardBus odczytuje numer magistrali wtórnej i rekurencyjnie uruchamia zbieranie informacji dla magistrali za mostkiem;
- kontroluje podstawowe warunki numeracji magistrali, w tym to, by numer magistrali wtórnej nie powodował cofnięcia do już skanowanej magistrali w tej ścieżce.

W kodzie EDK II istnieje także opcjonalna polityka `PcdPciScanFuncIfFunc0Absent` dla wybranych topologii wirtualnych, w których hiperwizor może udostępnić funkcję niezerową bez funkcji 0. Domyślna ścieżka dla fizycznych platform przechodzi do następnego urządzenia, gdy funkcja 0 nie istnieje. To dodatkowo pokazuje, że szczegóły enumeracji mogą zależeć od konfiguracji platformy.

To potwierdzenie dotyczy konkretnej implementacji EDK II i nie stanowi dowodu, że firmware danego komputera VGK używa EDK II, ma identyczną konfigurację ani że enumeracja zakończyła się bez błędów.

#### 9.19.4. Znaczenie dla obecnego VGK

Aktualny VGK pobiera listę uchwytów PCI I/O i odczytuje każdy rekord, który przejdzie `HandleProtocol()`, odczyt konfiguracji i `GetLocation()`. Nie wywołuje w tej ścieżce własnego skanera BDF ani rekurencyjnego przejścia przez mostki. Nie weryfikuje też niezależnie, czy sterownik magistrali PCI UEFI został połączony z każdym kontrolerem hosta i czy zakończył enumerację.

W konsekwencji:
- jeśli firmware wcześniej poprawnie uruchomiło sterownik PCI i utworzyło uchwyty wszystkich wykrytych kontrolerów, lista VGK może obejmować również urządzenia za mostkami;
- jeśli enumeracja firmware jest niepełna, nie została jeszcze uruchomiona, została ograniczona przez platformę albo nie utworzyła uchwytu dla danego urządzenia, aktualny VGK nie uzupełni braków samodzielnie;
- `LocateHandleBuffer()` nie jest dowodem pełnej topologii ani dowodem, że wszystkie mostki i magistrale wtórne zostały odwiedzone;
- brak uchwytu pozostaje stanem niejednoznacznym: nie oznacza automatycznie braku fizycznej funkcji PCI.

Nie stwierdzono w tej analizie, że aktualny VGK musi już implementować własny skaner magistral. Obecny etap może pozostać inwentaryzacją tylko do odczytu opartą na uchwytach UEFI, pod warunkiem jawnego ograniczenia deklaracji kompletności i raportowania błędów pominiętych uchwytów opisanych w sekcjach 9.17–9.18.

#### 9.19.5. Wymagania i testy przed deklaracją kompletności

Przed uznaniem inwentarza za kompletny należy określić, czy VGK:
1. polega na enumeracji wykonanej przez firmware, czy wymaga jawnego uruchomienia/połączenia sterownika magistrali PCI;
2. sprawdza, czy enumeracja magistrali PCI została zakończona przed pobraniem listy uchwytów;
3. odróżnia `EFI_NOT_FOUND` od błędów usług firmware i od poprawnego, lecz pustego wyniku;
4. wykrywa zmianę bazy uchwytów lub hot-plug, jeśli inwentarz ma być aktualny po pierwszej migawce;
5. raportuje liczbę uchwytów zwróconych przez firmware, poprawnie odczytanych, pominiętych z błędem i obciętych przez limit;
6. testuje topologię z urządzeniem za jednym mostkiem oraz zagnieżdżonymi mostkami;
7. testuje urządzenie wielofunkcyjne z lukami w numerach funkcji, np. 0, 1 i 7;
8. testuje sytuację, w której sterownik magistrali nie udostępnia jeszcze uchwytów albo enumeracja zwraca błąd.

Testy QEMU/OVMF powinny potwierdzać zachowanie konkretnego obrazu firmware używanego w CI. Nie zastępują testów na różnych fizycznych platformach i firmware. Nie wolno na tej podstawie deklarować uniwersalnej kompletności na wszystkich komputerach.

#### 9.19.6. Status i decyzja

- Potwierdzono w UEFI 2.10, że `LocateHandleBuffer(ByProtocol)` zwraca uchwyty, które już obsługują dany protokół; nie wykonuje samodzielnej enumeracji PCI.
- Potwierdzono, że model sterownika magistrali PCI UEFI przewiduje uchwyt i PCI I/O Protocol dla każdego kontrolera znalezionego przez sterownik, także mostków.
- Potwierdzono, że UEFI pozostawia szczegóły enumeracji PCI zależne od platformy; nie gwarantuje identycznego algorytmu na każdym firmware.
- Potwierdzono w EDK II rekurencyjne skanowanie magistral za mostkami oraz sprawdzanie funkcji 1–7 zależnie od bitu wielofunkcyjności funkcji 0.
- Potwierdzono, że aktualny VGK konsumuje uchwyty UEFI i nie weryfikuje niezależnie kompletności wcześniejszej enumeracji firmware.
- Nie zmieniono kodu, ABI, testów, wersji protokołu startowego ani zachowania uruchamiania.

**Decyzja audytowa:** aktualny model VGK może wykorzystywać uchwyty PCI I/O utworzone przez sterownik magistrali UEFI, także dla urządzeń za mostkami, ale nie może utożsamiać listy uchwytów z gwarancją pełnej enumeracji całej topologii. Do czasu wdrożenia jawnej kontroli kompletności i określenia polityki uruchamiania sterownika magistrali wynik należy opisywać jako migawkę urządzeń udostępnionych przez firmware.

**Źródła wykorzystane w sekcji 9.19:**
- UEFI Specification 2.10, rozdział 14.3.5–14.3.7 — model sterownika magistrali PCI, tworzenie uchwytów i platformowo zależna enumeracja: https://uefi.org/specs/UEFI/2.10/14_Protocols_PCI_Bus_Support.html
- UEFI Specification 2.10, rozdział 7.3.15 — semantyka `LocateHandleBuffer()` i wyszukiwania ByProtocol: https://uefi.org/specs/UEFI/2.10/07_Services_Boot_Services.html
- EDK II, `MdeModulePkg/Bus/Pci/PciBusDxe/PciEnumeratorSupport.c` — `PciPciDeviceInfoCollector()`, skanowanie funkcji i rekurencyjne przejście przez mostki: https://github.com/tianocore/edk2/blob/master/MdeModulePkg/Bus/Pci/PciBusDxe/PciEnumeratorSupport.c
- EDK II UEFI Driver Writer's Guide, 3.15.2 — łączenie sterownika magistrali PCI i tworzenie uchwytów potomnych: https://tianocore-docs.github.io/edk2-UefiDriverWritersGuide/draft/3_foundation/315_platform_initialization/3152_connecting_the_pci_bus.html

### 9.20. Wiarygodność stanu sterownika magistrali UEFI PCI i kolejność enumeracji

#### 9.20.1. Pytanie audytowe

Celem jest ustalenie, czy VGK może wykazać, że sterownik magistrali PCI UEFI został uruchomiony i zakończył enumerację przed pobraniem uchwytów EFI_PCI_IO_PROTOCOL. Sam fakt, że LocateHandleBuffer(ByProtocol, gEfiPciIoProtocolGuid, ...) zwrócił uchwyty, nie odpowiada na pytanie o kompletność całej magistrali ani o stan wszystkich kontrolerów hosta.

#### 9.20.2. Co potwierdza model sterownika UEFI

UEFI Driver Model rozdziela:
- instalację protokołu EFI_DRIVER_BINDING_PROTOCOL przez obraz sterownika;
- sprawdzenie obsługi kontrolera przez Supported();
- rzeczywiste rozpoczęcie zarządzania kontrolerem przez Start();
- wywołanie tych usług przez EFI_BOOT_SERVICES.ConnectController().

Dla sterownika magistrali Start() może odkrywać i enumerować urządzenia potomne oraz tworzyć ich uchwyty. UEFI wskazuje, że wymagane PCI Enumeration musi zostać wykonane przed uruchomieniem sterownika magistrali PCI albo jako część jego implementacji. Szczegóły enumeracji pozostają zależne od platformy.

Wniosek: protokół Driver Binding zainstalowany na uchwycie obrazu sterownika nie dowodzi, że sterownik został połączony z konkretnym kontrolerem hosta. Z kolei uchwyt z protokołem PCI I/O jest dowodem, że dany interfejs został zainstalowany na tym uchwycie, ale nie jest dowodem, że wszystkie kontrolery hosta zostały obsłużone i cała topologia została wyliczona.

#### 9.20.3. Co robi aktualny VGK

W aktualnym boot/uefi/uefi_pci.c:
- vgk_uefi_pci_enumerate() wywołuje LocateHandleBuffer(ByProtocol, gEfiPciIoProtocolGuid, ...);
- dla zwróconych uchwytów pobiera interfejs przez HandleProtocol();
- odczytuje identyfikację przez Pci.Read i lokalizację przez GetLocation();
- nie wywołuje w tej funkcji ConnectController(), nie pobiera protokołu Driver Binding i nie sprawdza wyniku Start() sterownika magistrali.

W boot/uefi/uefi_services.h prefiks Boot Services zawiera typowane wskaźniki m.in. dla HandleProtocol, ExitBootServices i LocateHandleBuffer. Dziewięć pozycji pomiędzy ExitBootServices a LocateHandleBuffer jest zachowanych jako nieprzezroczysta tablica wskaźników; nie ma w niej zadeklarowanego, typowanego pola ConnectController. W rezultacie obecny interfejs VGK nie daje tej ścieżce jawnej możliwości wywołania tej usługi w sposób kontrolowany i sprawdzony typami.

Nie stwierdzono w analizowanym module PCI mechanizmu, który potwierdzałby, że firmware połączyło sterownik magistrali ze wszystkimi kontrolerami PCI przed pobraniem uchwytów. Nie jest to dowód, że firmware tego nie zrobiło — jest to brak dowodu i brak jawnej kontroli po stronie VGK.

#### 9.20.4. Znaczenie kolejności i statusów

LocateHandleBuffer(ByProtocol) wyszukuje uchwyty już obecne w bazie UEFI i obsługujące wskazany protokół. Nie uruchamia sterownika magistrali, nie wywołuje Supported() ani Start() i nie wymusza zakończenia enumeracji.

Z tego wynikają następujące rozróżnienia:
1. **Uchwyt zwrócony i poprawnie odczytany** — istnieje uchwyt widoczny w migawce bazy UEFI, na którym można uzyskać PCI I/O i odczytać dane.
2. **Uchwyt zwrócony, ale błędny odczyt** — firmware udostępniło uchwyt, lecz VGK nie potrafi poprawnie pobrać interfejsu, konfiguracji lub lokalizacji.
3. **Brak uchwytu** — nie pozwala rozstrzygnąć, czy funkcja fizycznie nie istnieje, czy nie została jeszcze wyliczona, nie została udostępniona albo sterownik nie został uruchomiony dla odpowiedniego kontrolera.
4. **EFI_NOT_FOUND** — oznacza, że w chwili wyszukiwania nie znaleziono uchwytu z tym protokołem; nie jest potwierdzeniem braku urządzeń fizycznych.
5. **Inny błąd usługi** — oznacza nieudane pobranie inwentarza i nie może być zamieniany na pustą, poprawną listę.
6. **Zmiana bazy uchwytów po pobraniu listy** — późniejsze połączenie sterownika, hot-plug lub inna zmiana może sprawić, że wcześniej pobrana lista nie jest już aktualna. Obecny kod nie prowadzi ponownego uzgadniania migawki.

W aktualnym kodzie każdy status błędu LocateHandleBuffer kończy się wynikiem -1, a więc także EFI_NOT_FOUND nie jest publikowany jako poprawny pusty inwentarz. Jest to bezpieczniejsze niż uznanie braku uchwytów za dowód braku sprzętu, ale interfejs wyniku nie rozróżnia przyczyny niedostępności.

#### 9.20.5. Czy VGK powinien sam uruchamiać ConnectController

Nie należy automatycznie dodawać bezwarunkowego połączenia wszystkich kontrolerów PCI bez osobnego projektu. ConnectController() uruchamia mechanizm UEFI Driver Model i może spowodować rozpoczęcie pracy nie tylko sterownika magistrali, lecz także sterowników urządzeń. Może to prowadzić do alokacji zasobów, instalacji kolejnych protokołów, uruchomienia sterowników pochodzących z firmware lub Option ROM oraz innych skutków ubocznych w środowisku przedstartowym.

Przed podjęciem decyzji trzeba wybrać i udokumentować jeden z modeli:

- **Model zależny od firmware:** VGK nie łączy sterowników samodzielnie. Inwentarz jest migawką uchwytów PCI I/O już udostępnionych przez firmware. Raportuje się ograniczenia i nie deklaruje pełnej enumeracji.
- **Model jawnego połączenia:** VGK identyfikuje właściwe uchwyty kontrolerów głównych PCI Root Bridge I/O, stosuje zatwierdzoną politykę ConnectController(), kontroluje statusy połączenia, a dopiero potem pobiera uchwyty PCI I/O. Trzeba określić zakres rekurencji i ograniczyć niepożądane uruchamianie sterowników urządzeń.
- **Model weryfikacji bez uruchamiania:** VGK zbiera dostępne informacje diagnostyczne o uchwytach i sterownikach, ale nie próbuje naprawiać ani zmieniać stanu firmware. Taki model może wykryć część braków, lecz nie dowiedzie kompletności topologii bez niezależnego źródła enumeracji.

Na obecnym etapie nie wybiera się jeszcze modelu jawnego łączenia. Nie dodaje się wywołania ConnectController(), nie zmienia się tabeli usług UEFI i nie wykonuje zapisów do konfiguracji PCI.

#### 9.20.6. Wymagania testowe

Przed uznaniem kolejności za wiarygodną wymagane są testy z atrapami usług UEFI obejmujące:
- LocateHandleBuffer wywołane dopiero po zakończeniu zatwierdzonego etapu połączenia sterownika — w modelu jawnym;
- brak wywołania ConnectController w modelu zależnym od firmware i jawne oznaczenie wyniku jako migawki firmware;
- ConnectController zwracające sukces, błąd urządzenia, brak zasobów i inne statusy błędów;
- brak uchwytów PCI I/O przed połączeniem oraz pojawienie się uchwytów po poprawnym Start();
- częściowe powodzenie: część kontrolerów hosta uruchomiona, część zakończona błędem;
- sterownik magistrali, który nie tworzy wszystkich uchwytów w jednym wywołaniu Start();
- urządzenia za jednym mostkiem i za zagnieżdżonymi mostkami;
- ponowne pobranie migawki po połączeniu oraz porównanie liczby i BDF uchwytów;
- EFI_NOT_FOUND odróżnione od błędu usługi i od niekompletnego wyniku;
- brak duplikatów BDF oraz deterministyczne raportowanie pominiętych uchwytów;
- kontrolę, że testy nie wykonują zapisów do przestrzeni konfiguracji PCI i nie aktywują BAR/MMIO.

Testy QEMU/OVMF potwierdzą wyłącznie zachowanie konkretnego obrazu firmware. Potrzebne będą również testy na fizycznych platformach z różnymi implementacjami UEFI, w tym z różnymi kontrolerami hosta i topologiami mostków.

#### 9.20.7. Status i decyzja

- Potwierdzono, że UEFI Driver Model używa ConnectController() do wywołania usług Supported() i Start() sterowników.
- Potwierdzono, że Start() sterownika magistrali może tworzyć uchwyty potomnych urządzeń, a enumeracja PCI musi być wykonana przed uruchomieniem sterownika lub w jego implementacji.
- Potwierdzono, że aktualny enumerator VGK wyszukuje istniejące uchwyty PCI I/O i nie uruchamia samodzielnie mechanizmu ConnectController().
- Potwierdzono, że aktualny prefiks usług VGK nie udostępnia typowanego wskaźnika ConnectController; odpowiedni slot tabeli pozostaje częścią nieprzezroczystego obszaru zachowującego układ ABI.
- Nie potwierdzono, czy firmware komputera docelowego VGK połączyło sterownik magistrali PCI ze wszystkimi kontrolerami hosta przed pobraniem uchwytów.
- Nie potwierdzono kompletności enumeracji na fizycznym sprzęcie.
- Nie zmieniono kodu, ABI, testów, wersji protokołu startowego ani zachowania uruchamiania.

**Decyzja audytowa:** sukces LocateHandleBuffer(ByProtocol) potwierdza wyłącznie istnienie uchwytów PCI I/O widocznych w danej chwili. Nie dowodzi, że sterownik magistrali PCI został uruchomiony dla wszystkich kontrolerów ani że enumeracja całej topologii została zakończona. Do czasu zatwierdzenia osobnej polityki łączenia sterowników VGK musi traktować wynik jako migawkę firmware, a brak uchwytów jako stan nierozstrzygający. Nie wolno deklarować kompletności inwentarza na podstawie samego sukcesu wyszukiwania.

**Źródła wykorzystane w sekcji 9.20:**
- UEFI Specification 2.10, rozdział 11 — UEFI Driver Model, rola ConnectController() i wywołanie Supported()/Start(): https://uefi.org/specs/UEFI/2.10/11_Protocols_UEFI_Driver_Model.html
- UEFI Specification 2.10, rozdział 14.3.5–14.3.7 — model sterownika magistrali PCI i warunek wykonania enumeracji: https://uefi.org/specs/UEFI/2.10/14_Protocols_PCI_Bus_Support.html
- UEFI Specification 2.10, rozdział 7.3 — usługi Boot Services, w tym ConnectController() i LocateHandleBuffer(): https://uefi.org/specs/UEFI/2.10/07_Services_Boot_Services.html

### 9.21. Rzeczywista kolejność uruchamiania UEFI w VGK

#### 9.21.1. Zakres i metoda

Przeanalizowano rzeczywisty punkt wejścia lądownika UEFI oraz ścieżkę wywołań w gałęzi audytu:
- `boot/uefi/bootx64.c` — `efi_main()` i `start_verified_kernel()`;
- `boot/uefi/uefi_pci.c` — `vgk_uefi_pci_enumerate()`;
- `boot/uefi/uefi_services.h` — deklaracja prefiksu Boot Services;
- `boot/uefi/uefi_kernel_entry.S` — końcowe przekazanie sterowania do jądra;
- `src/kernel_native.c` — wejście i diagnostyka jądra po przekazaniu sterowania.

Analiza dotyczy kodu lądownika UEFI w audytowanej gałęzi, a nie zachowania nieznanego firmware ani wszystkich możliwych konfiguracji kompilacji.

#### 9.21.2. Potwierdzony przebieg od wejścia UEFI

Rzeczywista ścieżka startowa w `boot/uefi/bootx64.c` jest następująca:

1. Firmware wywołuje `efi_main(image_handle, system_table)`.
2. `efi_main()` sprawdza podstawowe wskaźniki System Table i konsoli, wypisuje komunikat startowy oraz otwiera wolumin rozruchowy przez `open_boot_volume()`.
3. Przy kompilacji z zaufanym kluczem publicznym lądownik ładuje i weryfikuje manifest wydania przez `vgk_uefi_load_and_verify_release()`.
4. Po poprawnej weryfikacji `efi_main()` wywołuje `start_verified_kernel()`. Gdy zaufany klucz nie jest dostępny w kompilacji, ścieżka kończy się odmową startu; jądro nie jest uruchamiane.
5. `start_verified_kernel()` odnajduje wpis jądra w manifeście, alokuje bufor, odczytuje plik, sprawdza SHA-256, przygotowuje plan ELF i ładuje segmenty jądra.
6. Lądownik rezerwuje i zeruje pulę tablic stron. Następnie zamyka katalog główny woluminu, zanim rozpocznie końcowe przygotowanie danych startowych i pobieranie mapy pamięci.
7. Ustawia `VGK_BOOT_INFO`, kopiuje informacje o segmentach jądra, przechwytuje obsługiwany framebuffer GOP i adres RSDP ACPI.
8. Wywołuje `vgk_uefi_pci_enumerate()`, przekazując prefiks Boot Services, bufor rekordów PCI i limit pojemności.
9. Dopiero po zakończeniu próby inwentaryzacji PCI rozpoczyna pętlę pobierania mapy pamięci przez `GetMemoryMap()`, normalizacji mapy, walidacji `VGK_BOOT_INFO` i obliczania wymaganej pojemności puli tablic stron.
10. Po uzyskaniu spójnego stanu wywołuje `ExitBootServices(image_handle, map_key)`.
11. Po sukcesie `ExitBootServices()` natychmiast wywołuje `vgk_uefi_enter_kernel()`. Kod asemblerowy wyłącza przerwania, czyści kierunek łańcuchowy, przekazuje wskaźnik `VGK_BOOT_INFO` w rejestrze RDI i wykonuje skok do wejścia jądra. Kontrakt jawnie zabrania korzystania z usług UEFI po tym przekazaniu.

Wynika z tego, że w aktualnym kodzie inwentaryzacja PCI jest wykonywana przed pierwszym pobraniem końcowej mapy pamięci i przed pierwszą próbą `ExitBootServices()`. Nie jest wykonywana po zakończeniu usług rozruchowych.

#### 9.21.3. Zachowanie po nieudanym ExitBootServices

Kod rozpoznaje `EFI_INVALID_PARAMETER` jako możliwość nieaktualnego klucza mapy pamięci. W takim przypadku oznacza, że rozpoczęto już próbę wyjścia z Boot Services, zwiększa licznik prób i wraca do początku pętli, aby ponownie wywołać `GetMemoryMap()`.

Po pierwszej próbie `ExitBootServices()`:
- kod nie uruchamia ponownie enumeratora PCI;
- nie wykonuje ponownego `LocateHandleBuffer()` ani `HandleProtocol()`;
- nie alokuje ani nie zwalnia puli stron w celu powiększenia jej; jeśli preflight wymagałby powiększenia po rozpoczęciu wyjścia, ścieżka zatrzymuje system;
- nie zamyka ponownie protokołów, nie wypisuje komunikatów przez firmware i nie wraca do zwykłej obsługi błędów;
- ponawia pobranie mapy pamięci i próbę `ExitBootServices()`, z ograniczeniem liczby prób;
- przy innym statusie błędu albo wyczerpaniu limitu zatrzymuje procesor w pętli `cli; hlt`.

To zachowanie odpowiada istotnemu ograniczeniu UEFI: po pierwszej nieudanej próbie firmware może być częściowo wyłączone, dlatego lądownik powinien ograniczyć dalsze użycie Boot Services do ponownego pobrania mapy pamięci i ponowienia wyjścia. Specyfikacja wskazuje także, że klucz mapy musi odpowiadać aktualnej mapie, a `GetMemoryMap()` powinno następować bezpośrednio przed `ExitBootServices()`.

#### 9.21.4. Czy istnieje druga ścieżka uruchomienia sterownika PCI

W analizowanym kodzie UEFI:
- `efi_main()` jest punktem wejścia lądownika;
- `start_verified_kernel()` jest ścieżką przygotowania i uruchomienia jądra;
- jedynym wywołaniem enumeratora jest wywołanie w `start_verified_kernel()` opisane powyżej;
- `uefi_pci.c` pobiera istniejące uchwyty PCI I/O i nie uruchamia sterowników;
- `uefi_services.h` nie udostępnia typowanego pola `ConnectController`; odpowiadający mu obszar tabeli zachowuje pozycje ABI jako nieprzezroczyste wskaźniki;
- nie znaleziono w analizowanej ścieżce lądownika wywołania `ConnectController()`, `DisconnectController()`, instalacji Driver Binding ani jawnego łączenia sterownika magistrali PCI.

Zakres tego stwierdzenia jest celowo ograniczony do sprawdzonego kodu lądownika UEFI w gałęzi audytu. Nie oznacza ono, że firmware nie uruchomiło wcześniej własnego sterownika PCI ani że nie istnieją inne sterowniki w samym firmware. VGK nie ma obecnie mechanizmu, który potwierdzałby ich pełne uruchomienie dla wszystkich kontrolerów hosta.

#### 9.21.5. Znaczenie wyniku enumeracji PCI dla startu

Wynik `vgk_uefi_pci_enumerate()` ma charakter diagnostyczny:
- status sukcesu lub częściowego wyniku z limitem pojemności zapisuje liczbę rekordów i rozmiar wpisu do `VGK_BOOT_INFO`;
- częściowy wynik z powodu limitu ustawia flagę `VGK_BOOT_FLAG_PCI_TRUNCATED`;
- błąd enumeracji nie blokuje uruchomienia jądra;
- komentarz w kodzie wprost określa inwentarz PCI jako diagnostyczny;
- po przekazaniu sterowania jądro jedynie raportuje, czy otrzymało inwentarz i czy był on ograniczony. W sprawdzonym `src/kernel_native.c` nie uruchamia to sterowników PCI ani nie aktywuje dostępu do BAR/MMIO.

Ważne rozróżnienie: kolejność wywołań w VGK jest potwierdzona kodem, ale kompletność wejściowej migawki uchwytów nadal zależy od stanu bazy uchwytów UEFI w chwili wywołania. Sam fakt, że enumerator działa przed `ExitBootServices()`, nie dowodzi, że firmware wcześniej połączyło sterownik magistrali ze wszystkimi kontrolerami. Wniosek z sekcji 9.20 pozostaje aktualny.

#### 9.21.6. Pokrycie testami i ograniczenia dowodowe

W drzewie testów istnieje `tests/test_uefi_pci.c`, który sprawdza logikę enumeratora PCI i atrapę usług. Nie znaleziono odrębnego testu integracyjnego, który uruchamiałby rzeczywisty `efi_main()` i dowodził całej kolejności: weryfikacja wydania → załadowanie ELF → inwentaryzacja PCI → `GetMemoryMap()` → `ExitBootServices()` → skok do jądra.

Wyniki analizy statycznej potwierdzają kolejność w kodzie, lecz nie potwierdzają:
- rzeczywistego zachowania firmware konkretnego komputera;
- kompletności enumeracji PCI w firmware;
- poprawnego przejścia `ExitBootServices()` na fizycznym sprzęcie;
- poprawności całego startu na fizycznej platformie.

Przyszłe testy powinny obejmować atrapę usług Boot Services rejestrującą kolejność wywołań, sukces i `EFI_INVALID_PARAMETER` z ponownym pobraniem mapy, inne statusy błędów, potwierdzenie braku wywołań PCI po pierwszej próbie wyjścia oraz potwierdzenie, że po sukcesie `ExitBootServices()` nie jest wywoływana żadna usługa UEFI. Testy QEMU/OVMF będą dowodem wyłącznie dla konkretnej wersji firmware testowego.

#### 9.21.7. Status i decyzja

- Potwierdzono, że `efi_main()` prowadzi do `start_verified_kernel()` po poprawnej weryfikacji wydania.
- Potwierdzono, że `vgk_uefi_pci_enumerate()` jest wywoływany po przygotowaniu danych startowych i przed pierwszym `GetMemoryMap()` oraz przed pierwszą próbą `ExitBootServices()`.
- Potwierdzono, że inwentaryzacja PCI jest diagnostyczna i jej błąd nie blokuje startu jądra.
- Potwierdzono, że po `EFI_INVALID_PARAMETER` z `ExitBootServices()` lądownik ponownie pobiera mapę pamięci, nie powtarzając enumeracji PCI ani zwykłych operacji firmware.
- Potwierdzono, że po sukcesie `ExitBootServices()` następuje bezpośrednie przekazanie sterowania do kodu wejścia jądra; kontrakt wejścia zabrania używania usług UEFI po tym punkcie.
- Nie znaleziono w analizowanej ścieżce lądownika jawnego wywołania `ConnectController()` ani alternatywnej ścieżki uruchamiania sterownika magistrali PCI.
- Nie znaleziono testu integracyjnego potwierdzającego całą kolejność startową; istnieją testy jednostkowe enumeratora PCI.
- Nie potwierdzono kompletności enumeracji firmware ani startu na fizycznym sprzęcie.
- Nie zmieniono kodu, ABI, testów, wersji protokołu startowego ani zachowania uruchamiania.

**Decyzja audytowa:** kolejność w kodzie VGK jest jednoznaczna: migawka uchwytów PCI jest pobierana przed końcową mapą pamięci i przed `ExitBootServices()`, a po sukcesie usług rozruchowych sterowanie jest przekazywane bezpośrednio do jądra. Nie istnieje w sprawdzonej ścieżce lądownika jawne uruchamianie sterownika magistrali PCI. Wynik PCI pozostaje diagnostyczną migawką firmware, nie dowodem kompletnej topologii. Nie zmienia się tego zachowania bez osobnego projektu i zatwierdzenia.

**Źródła wykorzystane w sekcji 9.21:**
- Kod VGK: `boot/uefi/bootx64.c`, `boot/uefi/uefi_pci.c`, `boot/uefi/uefi_services.h`, `boot/uefi/uefi_kernel_entry.S`, `src/kernel_native.c` (gałąź audytu).
- UEFI Specification 2.10, rozdział 7.4.6 — `GetMemoryMap()` i `ExitBootServices()`, wymóg aktualnego MapKey, ponowienie po `EFI_INVALID_PARAMETER` i ograniczenie użycia usług po pierwszej próbie: https://uefi.org/specs/UEFI/2.10/07_Services_Boot_Services.html

### 9.22. Pokrycie testami enumeracji PCI i przejścia UEFI

#### 9.22.1. Zakres kontroli

Sprawdzono rzeczywiste pliki testowe, reguły Makefile, konfigurację GitHub Actions oraz aktualne wykonanie workflow dla commitu audytowego. Rozdzielono:
- testy jednostkowe logiki PCI;
- testy układu ABI usług UEFI;
- testy normalizacji mapy pamięci;
- budowanie i uruchomienie obrazu UEFI w QEMU/OVMF;
- testy całej kolejności startu oraz przejścia ExitBootServices.

Samo istnienie pliku testowego lub wpisu w workflow nie jest traktowane jako dowód, że dany przypadek jest pokryty. Oceniono sprawdzane warunki i rzeczywiste kroki CI.

#### 9.22.2. Test jednostkowy enumeratora PCI

Plik `tests/test_uefi_pci.c` tworzy atrapy dwóch urządzeń i usług UEFI. Testuje:
- odczyt identyfikacji PCI i dekodowanie BDF;
- zachowanie pełnej wartości Header Type, w tym bitu wielofunkcyjności;
- dekodowanie klasy urządzenia;
- poprawną enumerację dwóch uchwytów PCI I/O;
- zachowanie identyfikatorów i lokalizacji urządzeń;
- zwolnienie bufora uchwytów przez FreePool;
- zbyt małą pojemność bufora wynikowego i częściowy licznik;
- zerową pojemność;
- błąd FreePool oraz odrzucenie częściowego inwentarza.

Test jest uruchamiany przez cel Makefile `uefi-pci-test`, a workflow `VGK Native UEFI Stage 0` wykonuje ten cel jako krok „Test UEFI PCI configuration access”.

Granice tego testu:
- atrapa LocateHandleBuffer zawsze zwraca dwa uchwyty i nie symuluje EFI_NOT_FOUND ani innych statusów błędu;
- HandleProtocol w teście nie ma ścieżki błędu dla uchwytów zwróconych przez atrapę;
- Pci.Read i GetLocation nie są testowane z błędami ani z częściowo uszkodzonymi danymi;
- nie ma testu duplikatów BDF;
- nie ma testu zmiany bazy uchwytów między migawkami;
- nie ma testu mostków, rekurencji topologii ani pojawienia się urządzeń po Start() sterownika magistrali;
- nie ma testu ConnectController, ponieważ aktualna ścieżka go nie wywołuje;
- nie ma testu równoległych lub etapowych zmian enumeracji.

Wniosek: istniejący test potwierdza podstawową ścieżkę odczytu dwóch już udostępnionych uchwytów i wybrane przypadki pojemności/sprzątania. Nie dowodzi kompletności enumeracji ani odporności na wszystkie statusy i anomalie firmware.

#### 9.22.3. Test układu tabeli Boot Services

Plik `tests/test_uefi_services_abi.c` sprawdza konkretne przesunięcia pól w strukturze prefiksu Boot Services, między innymi:
- AllocatePages;
- GetMemoryMap;
- FreePool;
- HandleProtocol;
- ExitBootServices;
- LocateHandleBuffer.

Sprawdza także rozmiary wybranych struktur UEFI. Workflow uruchamia ten test przez `uefi-services-abi-test`.

Test potwierdza zachowanie wymaganych przesunięć ABI w kompilacji testowej. Nie potwierdza poprawności działania usług firmware, nie testuje ich statusów i nie wykonuje połączenia sterowników. Nie jest testem kolejności startu. Nie dodaje też typowanego pola ConnectController do prefiksu VGK.

#### 9.22.4. Testy mapy pamięci i obrazu UEFI

`tests/test_uefi_memory_map.c`, uruchamiany przez `uefi-memory-map-test`, testuje normalizację i walidację danych deskryptorów mapy pamięci na kontrolowanych buforach. Obejmuje między innymi nieprawidłowe rozmiary/stride, ograniczenia pojemności, zakresy i nieprawidłowe dane wejściowe.

Ten test nie wywołuje rzeczywistego `GetMemoryMap()` ani `ExitBootServices()`. Nie symuluje zmiany MapKey, EFI_INVALID_PARAMETER przy wyjściu, częściowego wyłączenia Boot Services ani ponawiania wyjścia.

`tests/check_uefi_image.py` sprawdza strukturalne właściwości gotowego obrazu PE32+ EFI, w tym architekturę i podsystem aplikacji. Nie jest testem wykonania programu.

#### 9.22.5. Integracyjny test QEMU/OVMF

Workflow `.github/workflows/uefi-stage0.yml` jest uruchamiany przy push na gałęzie i dla pull requestów. Buduje natywną aplikację UEFI, ścieżkę z kluczem testowym, niezależne jądro, testowe warianty #PF/#DF i migawki stanu stronicowania. Następnie:
- generuje tymczasowy klucz Ed25519 wyłącznie na potrzeby CI;
- przygotowuje podpisane testowe wydanie i obraz USB FAT;
- uruchamia VGK w QEMU z OVMF, maszyną q35, emulowanym kontrolerem xHCI i pamięcią 1 GiB;
- sprawdza komunikaty szeregowe potwierdzające uruchomienie jądra, protokół startowy, otrzymanie inwentarza PCI i wybrane stany jądra;
- uruchamia odrębne testy QEMU dla odczytu stanu stronicowania, kontrolowanego #PF i #DF;
- sprawdza odmowę uruchomienia po zmodyfikowaniu pliku jądra.

W aktualnym przebiegu dla audytowanego commitu `477d3b080860a1d6c9b88ddb67d817a45fac2865` workflow `VGK Native UEFI Stage 0` uruchomił się zarówno dla zdarzenia push, jak i pull_request. W chwili kontroli:
- kompilacja aplikacji UEFI i ścieżki z kluczem testowym zakończyła się sukcesem;
- budowanie jądra i testowych wariantów zakończyło się sukcesem;
- testy jednostkowe PCI i test protokołu startowego zakończyły się sukcesem;
- uruchomienie VGK w QEMU/OVMF zakończyło się sukcesem, a wymagane komunikaty kontrolne zostały osiągnięte;
- test odczytu stanu stronicowania zakończył się sukcesem;
- kontrolowany test #PF był jeszcze wykonywany;
- pozostałe kroki workflow pozostawały oczekujące.

Status należy interpretować jako migawkę w chwili kontroli, a nie końcowy wynik całego przebiegu. Ostateczny status musi być sprawdzony po zakończeniu workflow.

QEMU/OVMF potwierdza zachowanie konkretnego zestawu emulowanego sprzętu i konkretnego obrazu firmware. Nie potwierdza obsługi fizycznych płyt głównych, wszystkich kontrolerów PCI, rzeczywistych mostków, urządzeń hot-plug ani firmware producentów komputerów.

#### 9.22.6. Zakres uruchamiania workflow

W repozytorium znajdują się trzy workflow:
- `.github/workflows/uefi-stage0.yml` — główna walidacja natywnego startu UEFI; reaguje na push na gałęzie i pull requesty;
- `.github/workflows/apic-mapping.yml` — testy integracji APIC/MMIO uruchamiane dla wskazanych ścieżek i plików; zmiana wyłącznie raportu audytowego nie uruchamia jego testów zakresowych;
- `.github/workflows/build.yml` — starszy przepływ budowania ISO VGK 0.1, uruchamiany przy push do main lub ręcznie. Nie jest to walidacja PR #99 i nie stanowi dowodu dla natywnej ścieżki UEFI.

W konsekwencji dla zmian dokumentacyjnych w PR #99 właściwym bieżącym sygnałem CI jest workflow UEFI Stage 0. Zielony wynik tego workflow dowodzi, że skonfigurowane kroki zakończyły się powodzeniem na runnerze, ale nie jest zatwierdzeniem treści audytu ani dowodem sprzętowym.

#### 9.22.7. Brakujący test kolejności usług

Nie znaleziono testu integracyjnego, który uruchamiałby rzeczywistą funkcję startową z atrapami Boot Services i rejestrował pełną sekwencję:
1. pobranie i zweryfikowanie wydania;
2. przygotowanie jądra i danych startowych;
3. wykonanie dokładnie jednej migawki PCI przed końcowym pobraniem mapy;
4. wywołanie GetMemoryMap bezpośrednio przed ExitBootServices;
5. obsługę EFI_INVALID_PARAMETER i ponowne pobranie mapy;
6. zakaz ponownego użycia usług PCI po pierwszej próbie ExitBootServices;
7. brak jakichkolwiek usług UEFI po udanym ExitBootServices;
8. bezpośrednie przekazanie sterowania do jądra.

Istniejące testy jednostkowe i QEMU dają częściowe, niezależne dowody. Nie należy łączyć ich w twierdzenie, że pełna kolejność usług została automatycznie zweryfikowana testem integracyjnym.

#### 9.22.8. Zalecane uzupełnienia testowe

Przed zmianą kodu należy zaprojektować osobny zestaw testów, bez uruchamiania sterowników i bez zapisywania do konfiguracji PCI:
- rozszerzyć atrapy PCI o EFI_NOT_FOUND, błędy LocateHandleBuffer, HandleProtocol, Pci.Read, GetLocation i FreePool;
- dodać testy pustego wyniku, nieprawidłowego wskaźnika, zbyt dużej liczby uchwytów, duplikatów BDF i błędów pojedynczej funkcji;
- dodać licznik i ślad wywołań usług, aby udowodnić, że PCI jest wyliczane przed pobraniem końcowej mapy;
- dodać atrapy GetMemoryMap/ExitBootServices dla sukcesu, EFI_INVALID_PARAMETER, innych błędów, zmiany MapKey i wyczerpania limitu prób;
- sprawdzić, że po pierwszej próbie ExitBootServices nie są wywoływane LocateHandleBuffer, HandleProtocol ani inne niedozwolone usługi;
- sprawdzić, że po sukcesie ExitBootServices nie jest wywoływana żadna usługa Boot Services;
- utrzymać osobne testy QEMU/OVMF i późniejsze testy na fizycznym sprzęcie.

Testy powinny być deterministyczne, z kontrolowaną kolejnością wywołań i bez zależności od konkretnego firmware. Dodanie ich wymaga osobnego zakresu implementacyjnego; niniejszy audyt nie wprowadza tych zmian.

#### 9.22.9. Status i decyzja

- Potwierdzono istnienie testu jednostkowego UEFI PCI i jego rzeczywisty zakres: dwa uchwyty, dekodowanie identyfikacji/BDF, limit pojemności i FreePool.
- Potwierdzono, że test PCI nie obejmuje pełnej listy błędów usług ani topologii mostków.
- Potwierdzono, że test ABI sprawdza przesunięcia pól Boot Services, ale nie zachowanie usług.
- Potwierdzono, że test mapy pamięci sprawdza normalizację bufora, a nie rzeczywiste GetMemoryMap/ExitBootServices.
- Potwierdzono, że workflow UEFI Stage 0 buduje aplikację i uruchamia ją w QEMU/OVMF, a także wykonuje kontrolowane testy jądra.
- Dla commitu audytowego `477d3b080860a1d6c9b88ddb67d817a45fac2865` workflow push i pull_request były uruchomione; w chwili kontroli QEMU start oraz wcześniejsze testy zakończyły się sukcesem, ale cały przebieg pozostawał w toku.
- Nie znaleziono testu integracyjnego kontrolującego pełną kolejność usług UEFI i wszystkie ścieżki ponawiania ExitBootServices.
- Nie potwierdzono uruchomienia na fizycznym sprzęcie ani kompletności inwentarza PCI.
- Nie zmieniono kodu, testów, ABI, wersji protokołu ani zachowania startowego.

**Decyzja audytowa:** istniejące testy dają użyteczne pokrycie jednostkowe i emulacyjne, lecz nie dowodzą kompletności enumeracji PCI ani pełnej poprawności sekwencji usług UEFI. Należy zachować rozdział między testem normalizacji danych, testem ABI, testem jednostkowym enumeratora i testem uruchomienia QEMU. Przed deklaracją pełnego pokrycia startu wymagany jest osobny test integracyjny z atrapami Boot Services. Nie zmieniać kodu startowego ani nie uruchamiać ConnectController w ramach tego uzupełnienia dokumentacyjnego.

**Źródła i dowody wykorzystane w sekcji 9.22:**
- Kod VGK: `tests/test_uefi_pci.c`, `tests/test_uefi_services_abi.c`, `tests/test_uefi_memory_map.c`, `tests/check_uefi_image.py`, `Makefile`.
- Konfiguracja CI: `.github/workflows/uefi-stage0.yml`, `.github/workflows/apic-mapping.yml`, `.github/workflows/build.yml`.
- GitHub Actions, przebiegi dla commitu `477d3b080860a1d6c9b88ddb67d817a45fac2865`: run push 52767084707 i run pull_request 52767092809. Wyniki sprawdzono w czasie trwania workflow; status końcowy wymaga ponownego odczytu.
- GitHub Actions — opis workflow, zadań, kroków i raportowania wyników: https://docs.github.com/en/actions/get-started/understand-github-actions oraz https://docs.github.com/en/actions/how-tos/monitor-workflows/use-workflow-run-logs.

### 9.23. Analiza błędów i odporności enumeratora PCI

#### 9.23.1. Zakres i źródła

Przeanalizowano rzeczywisty kod:
- `boot/uefi/uefi_pci.c` — `vgk_uefi_pci_read_identity()` i `vgk_uefi_pci_enumerate()`;
- `boot/uefi/uefi_pci.h` — deklaracje interfejsu i prefiks ABI PCI I/O;
- `boot/uefi/uefi_services.h` — typowane wskaźniki usług Boot Services;
- `include/vgk_pci.h` — rekord urządzenia i deklaracja walidatora;
- `tests/test_uefi_pci.c` — atrapy usług i aktualne przypadki testowe;
- `boot/uefi/bootx64.c` — miejsce wywołania enumeratora i przekazania danych startowych.

Analiza dotyczy kodu obecnego w gałęzi audytowej. Nie wprowadza zmian implementacyjnych.

#### 9.23.2. Walidacja argumentów i odczyt tożsamości

`vgk_uefi_pci_read_identity()` odrzuca:
- pusty wskaźnik protokołu lub rekordu wyjściowego;
- brak wskaźnika metody `Pci.Read` albo `GetLocation`;
- status błędu zwrócony przez `Pci.Read`;
- status błędu zwrócony przez `GetLocation`;
- segment większy niż 16 bitów, magistralę większą niż 8 bitów, urządzenie poza zakresem 0–31 lub funkcję poza zakresem 0–7;
- rekord odrzucony przez `vgk_pci_device_is_valid()`.

Rekord lokalny jest zerowany i kopiowany do `out` dopiero po przejściu walidacji. Błąd odczytu pojedynczej tożsamości nie publikuje więc częściowo wypełnionego rekordu przez tę funkcję.

Odczyt konfiguracji pobiera 16 DWORD-ów od offsetu 0, czyli pierwsze 64 bajty przestrzeni konfiguracji. W analizowanej ścieżce nie wykonuje zapisów do konfiguracji PCI ani odczytów BAR. Kod rozpoznaje status błędu przez bit EFI_ERROR w statusie UEFI; nie rozróżnia przyczyn błędu na poziomie wyniku funkcji.

Walidator rekordu jest wywoływany, lecz jego implementacja nie została w tej sekcji ponownie przypisana do niezweryfikowanego pliku źródłowego. Zgodnie z deklaracją nagłówka ma odrzucać niemożliwe wartości BDF i identyfikator nieobecnej funkcji PCI (Vendor ID 0xFFFF). Nie należy z samej deklaracji wywodzić dodatkowych kontroli Device ID, klasy ani Header Type.

#### 9.23.3. Błędy LocateHandleBuffer i spójność wyniku

Enumerator przed wywołaniem sprawdza:
- niepusty wskaźnik `count`;
- niepusty wskaźnik tabeli usług oraz wymagane metody `LocateHandleBuffer`, `HandleProtocol` i `FreePool`;
- obecność `out`, jeżeli pojemność `cap` jest większa od zera.

Następnie zeruje `*count` i wywołuje `LocateHandleBuffer(ByProtocol, PCI I/O)`.

Potwierdzone zachowanie:
- status EFI_ERROR powoduje natychmiastowy zwrot -1;
- sukces z liczbą uchwytów większą od zera i pustym wskaźnikiem tablicy powoduje zwrot -1;
- sukces z liczbą uchwytów równą zero i pustym wskaźnikiem tablicy jest traktowany jako pusty wynik;
- niepusta tablica uchwytów jest zwalniana przez `FreePool` po zakończeniu pętli.

Luka: przy błędnym statusie `LocateHandleBuffer` funkcja wraca bez sprawdzenia, czy firmware pozostawiło niepusty wskaźnik wyjściowy. Nie można automatycznie uznać takiego wskaźnika za prawidłowo przydzielony bufor ani zwalniać go na ślepo — własność i ważność wyniku po błędzie wymagają kontraktu usługi. Należy jednak odnotować ten przypadek jako niejednoznaczny stan wyjściowy firmware, a nie jako potwierdzony brak uchwytów.

Kod nie sprawdza osobno przypadku sukcesu z zerową liczbą uchwytów i nie-NULL tablicą; jeśli wskaźnik jest nie-NULL, zostanie przekazany do `FreePool`. Nie sprawdza również, czy same uchwyty w tablicy są nie-NULL przed przekazaniem ich do `HandleProtocol`.

#### 9.23.4. Błędy pojedynczych uchwytów i ciche pominięcia

W pętli enumeracji:
1. `HandleProtocol` jest wywoływane dla każdego uchwytu;
2. status EFI_ERROR, pusty wskaźnik protokołu albo błąd `vgk_uefi_pci_read_identity()` powodują `continue`;
3. poprawna tożsamość jest dopisywana do tablicy wynikowej.

Oznacza to, że błędy `HandleProtocol`, `Pci.Read`, `GetLocation`, zakresów BDF i walidacji rekordu są traktowane jednakowo: uchwyt zostaje pominięty. Nie zwiększa się licznik błędów, nie zachowuje przyczyny i nie ustawia flagi niekompletności.

Jeśli jeden uchwyt jest wadliwy, a następny poprawny, enumerator może zakończyć się kodem 0 i zwrócić tylko poprawny rekord. Zwrócony sukces oznacza zatem obecnie „zebrano rekordy, które udało się odczytać”, a nie „każdy uchwyt został poprawnie zbadany”. To najważniejsza potwierdzona luka wiarygodności wyniku.

Brak uchwytu lub pominięcie uchwytu nie dowodzi braku fizycznej funkcji PCI. Lista pochodzi z protokołów udostępnionych przez firmware, a nie z niezależnego skanowania wszystkich możliwych adresów magistrali.

#### 9.23.5. Pojemność tablicy i wyniki częściowe

Przed zapisaniem kolejnego poprawnego rekordu kod sprawdza `found == cap`. Jeśli tablica jest pełna:
- ustawia wynik -2;
- przerywa pętlę;
- zwalnia tablicę uchwytów;
- zwraca liczbę rekordów już zapisanych.

Przy `cap == 0` i co najmniej jednym poprawnym uchwycie wynik wynosi -2, a licznik pozostaje zerowy. Przy tablicy o zbyt małej pojemności wynik -2 zawiera częściową liczbę rekordów. To zachowanie jest odróżnialne od błędu usługi, ale deklaracja w nagłówku nie dokumentuje symbolicznych kodów ani semantyki częściowego wyniku.

Nie jest to bezwarunkowo dowód, że dalsze uchwyty reprezentują kolejne poprawne urządzenia — pętla kończy się po znalezieniu pierwszego poprawnego rekordu, którego nie można już zapisać. W raporcie i przyszłym interfejsie stan ten powinien być nazywany obcięciem wyniku, a nie pełnym inwentarzem.

#### 9.23.6. FreePool i sprzątanie zasobów

Po przejściu pętli, jeśli `handles` jest nie-NULL, wykonywane jest `FreePool(handles)`. Błąd FreePool nadpisuje wynik kodem -1. Następnie kod zeruje wszystkie zebrane rekordy i ustawia licznik na zero. Jest to zachowanie fail-closed: nie publikuje inwentarza po błędzie sprzątania.

Nie oznacza to, że bufor został zwolniony. Błąd FreePool pozostaje nierozwiązanym błędem usługi firmware. Kod nie ponawia zwolnienia, co zapobiega nieuzasadnionemu podwójnemu zwalnianiu.

Gdy jednocześnie wystąpiło przekroczenie pojemności (-2), a następnie FreePool zwróci błąd, końcowy wynik staje się -1 i rekordy są zerowane. Błąd sprzątania ma więc pierwszeństwo przed informacją o obcięciu.

#### 9.23.7. Pokrycie aktualnymi testami

`tests/test_uefi_pci.c` sprawdza:
- poprawny odczyt tożsamości i BDF;
- dekodowanie Vendor ID, Device ID, klasy i rewizji;
- zachowanie surowego Header Type 0x81;
- poprawną enumerację dwóch uchwytów;
- zwolnienie tablicy uchwytów po sukcesie;
- przekroczenie pojemności i częściowy licznik;
- pojemność zerową;
- błąd FreePool, wyzerowanie rekordu i licznika.

Atrapy nie mają obecnie przełączników do symulowania błędów `LocateHandleBuffer`, `HandleProtocol`, `Pci.Read` ani `GetLocation`. Nie sprawdzają też:
- sukcesu LocateHandleBuffer z niespójną parą licznik/wskaźnik;
- NULL uchwytu w tablicy;
- NULL interfejsu przy statusie sukcesu (poza samą gałęzią kodu, bez testu);
- błędu pojedynczego uchwytu, po którym następny uchwyt jest poprawny;
- niepoprawnego Vendor ID i pozostałych odrzuceń walidatora w ścieżce enumeracji;
- duplikatów BDF;
- priorytetu błędu FreePool nad wcześniejszym obcięciem;
- zawartości całej tablicy po błędach innych niż FreePool.

Obecne testy potwierdzają zatem podstawowy przebieg, ograniczenie pojemności i fail-closed dla FreePool, ale nie dowodzą odporności na błędy pojedynczych uchwytów ani kompletności inwentarza.

#### 9.23.8. Zalecenia dla osobnej zmiany implementacyjnej

Przed wdrożeniem enumeratora jako źródła wiarygodnego inwentarza należy zaprojektować:
1. jawny status kompletności: COMPLETE, PARTIAL, TRUNCATED, SERVICE_FAILURE lub równoważny model;
2. licznik uchwytów wejściowych, poprawnych rekordów i pominięć z rozróżnieniem przyczyn;
3. regułę, czy błąd pojedynczego uchwytu przerywa enumerację, czy pozwala kontynuować, ale obowiązkowo oznacza wynik PARTIAL;
4. spójne udokumentowanie kodów zwracanych przez funkcje i zasad używania częściowych rekordów;
5. zachowanie fail-closed dla błędu FreePool oraz diagnostykę nierozstrzygniętego błędu firmware;
6. sprawdzenie NULL uchwytów i jawne rozstrzygnięcie niespójnych par licznik/wskaźnik;
7. testy atrap dla każdego statusu usług, błędów odczytu, błędnych danych, mieszanego zestawu poprawnych i wadliwych uchwytów, duplikatów oraz błędów sprzątania;
8. sprawdzenie integracji z protokołem startowym, aby żaden częściowy inwentarz nie był prezentowany jako kompletny.

Nie przesądza się, czy metadane kompletności powinny trafić do `VGK_BOOT_INFO`, osobnego rekordu diagnostycznego czy nowej wersji kontraktu. Decyzja wymaga odrębnego projektu i kontroli zgodności z dokumentem nadrzędnym.

#### 9.23.9. Status i decyzja audytowa

- Potwierdzono poprawne sprawdzanie podstawowych argumentów wejściowych.
- Potwierdzono, że odczyt tożsamości publikuje rekord dopiero po poprawnym odczycie i walidacji.
- Potwierdzono, że błędy pojedynczych uchwytów są cicho pomijane, bez licznika i oznaczenia niekompletności.
- Potwierdzono, że przekroczenie pojemności zwraca częściowy wynik z kodem -2.
- Potwierdzono, że błąd FreePool zeruje rekordy i licznik oraz zwraca -1.
- Nie potwierdzono odporności na błędy LocateHandleBuffer, HandleProtocol, Pci.Read i GetLocation w testach jednostkowych.
- Nie potwierdzono kompletności listy uchwytów względem fizycznej topologii PCI.

**Decyzja audytowa:** obecny wynik enumeracji nie może być bez dodatkowych metadanych traktowany jako dowód kompletnego wykrycia urządzeń PCI. Ciche pominięcia muszą zostać usunięte lub jawnie oznaczone w osobnej, zatwierdzonej zmianie implementacyjnej. W ramach niniejszego audytu nie zmieniono kodu, ABI, testów ani zachowania startowego.

### 9.24. Kontrola przekazywania inwentarza PCI do jądra VGK

#### 9.24.1. Zakres

Sprawdzono kontrakt `VGK_BOOT_INFO` w `include/vgk_boot_info.h`, wywołanie enumeratora w `boot/uefi/bootx64.c`, walidację protokołu startowego oraz odbiór danych w `src/kernel_native.c`. Celem było ustalenie, czy niepełny wynik enumeracji może zostać przedstawiony jądru jako kompletny.

#### 9.24.2. Mapowanie statusu enumeratora na flagi protokołu

Lądownik wywołuje `vgk_uefi_pci_enumerate()` z pojemnością `VGK_BOOT_MAX_PCI_DEVICES` (128). Następnie:
- dla statusu 0 ustawia `pci_device_count`, rozmiar wpisu i `VGK_BOOT_FLAG_PCI`;
- dla statusu -2 ustawia te same pola oraz `VGK_BOOT_FLAG_PCI_TRUNCATED`;
- dla statusu -1 nie ustawia flagi PCI i nie publikuje licznika.

Błąd enumeracji PCI nie blokuje uruchomienia jądra — inwentarz ma charakter diagnostyczny. Jest to jawna decyzja kodu lądownika.

#### 9.24.3. Nierozpoznany wynik częściowy

Enumerator pomija wadliwe uchwyty i kontynuuje pętlę. Jeżeli przynajmniej jeden uchwyt zostanie odczytany poprawnie, a inne zostaną pominięte, funkcja nadal zwraca status 0, ponieważ wynik -2 dotyczy wyłącznie braku miejsca w tablicy, a -1 błędu usługi lub argumentów.

Lądownik nie ma zatem informacji o liczbie uchwytów pominiętych przez enumerator. Ustawia zwykłą flagę `VGK_BOOT_FLAG_PCI`, bez flagi obcięcia. To samo może się zdarzyć, gdy wszystkie uchwyty zostaną pominięte z powodu błędów odczytu: status enumeratora pozostaje 0, licznik wynosi zero, a flaga PCI zostaje ustawiona. Protokół nie odróżnia wtedy „firmware udostępniło zero funkcji” od „wszystkie udostępnione uchwyty nie przeszły odczytu”.

To potwierdza, że niekompletność wykryta w sekcji 9.23 nie jest tylko brakiem diagnostyki wewnętrznej enumeratora — przenosi się do kontraktu startowego i może być niewidoczna dla jądra.

#### 9.24.4. Walidacja pól PCI w VGK_BOOT_INFO

`vgk_boot_info_is_valid()` sprawdza:
- zgodność rozmiaru wpisu z `sizeof(VGK_PCI_DEVICE)`;
- licznik nie większy niż 128;
- dla flagi `PCI_TRUNCATED` wymaga licznika równego maksymalnej pojemności;
- zakres numeru urządzenia i funkcji;
- Vendor ID różny od 0xFFFF;
- brak powtórzonych adresów segment/bus/device/function;
- wyzerowanie niewykorzystanych wpisów;
- gdy flaga PCI nie jest ustawiona, wymaga zerowego licznika, rozmiaru wpisu i całej tablicy.

Walidator nie sprawdza jednak kompletności względem liczby uchwytów UEFI ani nie ma pola na liczbę błędnych/pominiętych uchwytów. Zbiór poprawnych rekordów może więc przejść walidację jako poprawny inwentarz mimo niepełnego źródła.

Walidator sprawdza podstawowe pola BDF i Vendor ID, ale nie może na podstawie samego rekordu potwierdzić, że firmware udostępniło wszystkie funkcje urządzeń lub wszystkie kontrolery magistrali.

#### 9.24.5. Odbiór po stronie jądra

`vgk_kernel_main()` najpierw sprawdza cały `VGK_BOOT_INFO` przez `vgk_boot_info_is_valid()`. Następnie:
- przy `VGK_BOOT_FLAG_PCI` informuje o otrzymaniu inwentarza;
- przy `VGK_BOOT_FLAG_PCI_TRUNCATED` dodatkowo informuje, że lista została ograniczona do maksymalnej liczby wpisów;
- bez flagi PCI informuje, że firmware nie udostępniło inwentarza.

Jądro nie otrzymuje żadnej informacji o pominiętych uchwytach, błędach odczytu tożsamości ani niepewności kompletności. Komunikat o otrzymaniu inwentarza może więc dotyczyć zarówno kompletnej listy, jak i nieoznaczonego wyniku częściowego.

Na obecnym etapie jądro traktuje inwentarz jako dane diagnostyczne; nie stwierdzono, aby w analizowanej ścieżce był używany do uruchamiania sterowników urządzeń.

#### 9.24.6. Własność i czas życia danych

Do `VGK_BOOT_INFO` kopiowane są znormalizowane rekordy `VGK_PCI_DEVICE`. Nie są przekazywane uchwyty UEFI ani wskaźniki protokołów PCI I/O. Tablica jest częścią struktury startowej, więc jej zawartość nie zależy od dalszego istnienia uchwytów firmware po `ExitBootServices()`.

To poprawnie oddziela kontrakt VGK od ABI firmware, lecz nie rozwiązuje problemu semantyki kompletności. Trwałość i poprawny układ danych nie są dowodem kompletności ich źródła.

#### 9.24.7. Wymagania dla przyszłej zmiany

Przed użyciem inwentarza jako podstawy decyzji sprzętowych należy:
1. rozszerzyć wynik enumeratora o liczbę uchwytów wejściowych, poprawnych, pominiętych i przyczyny pominięć;
2. wprowadzić jawny stan COMPLETE/PARTIAL/TRUNCATED/UNAVAILABLE albo równoważny kontrakt;
3. przekazać stan niekompletności w wersjonowanym protokole startowym, bez reinterpretowania istniejących flag;
4. rozszerzyć walidator tak, aby sprawdzał spójność nowych pól i zerowanie pól niewykorzystanych;
5. rozszerzyć testy walidatora oraz testy integracyjne lądownika/jądra o kompletne, puste, częściowe, obcięte i niedostępne inwentarze;
6. zapewnić, że jądro nigdy nie interpretuje PARTIAL jako COMPLETE;
7. zachować zgodność przyszłego lądownika BIOS z tym samym kontraktem lub jasno oznaczyć brak obsługi inwentarza PCI.

Nie należy automatycznie zwiększać wersji protokołu ani zmieniać ABI w ramach samego audytu. Projekt zmiany wymaga osobnego PR i sprawdzenia zgodności z dokumentem nadrzędnym VGK.

#### 9.24.8. Status audytowy

- Potwierdzono, że dane PCI są kopiowane do struktury startowej jako rekordy znormalizowane, bez wskaźników firmware.
- Potwierdzono, że błąd enumeratora -1 nie blokuje startu jądra.
- Potwierdzono, że status -2 jest przekazywany jako flaga obcięcia.
- Potwierdzono, że pominięcia błędnych uchwytów nie zmieniają statusu enumeratora i nie są sygnalizowane w protokole.
- Potwierdzono, że walidator sprawdza spójność wpisów, duplikaty BDF, limit liczby i wyzerowanie niewykorzystanych rekordów, ale nie kompletność źródła.
- Potwierdzono, że jądro rozpoznaje wyłącznie obecność, brak i obcięcie inwentarza.
- Nie potwierdzono, by inwentarz PCI był obecnie podstawą uruchamiania sterowników.

**Decyzja audytowa:** kontrakt startowy zachowuje poprawność strukturalną danych PCI, ale nie przenosi informacji o częściowych błędach enumeracji. Dopóki status kompletności nie zostanie jawnie dodany i przetestowany, inwentarz PCI należy traktować jako obserwację diagnostyczną, nie jako autorytatywny wykaz sprzętu. W tej sekcji nie zmieniono kodu, ABI ani testów.

### 9.25. Kontrola zgodności i bezpieczeństwa danych PCI w protokole startowym

#### 9.25.1. Zakres kontroli i źródła

Sprawdzono aktualne wersje:
- `include/vgk_boot_info.h` — wersjonowana struktura startowa i `vgk_boot_info_is_valid()`;
- `include/vgk_pci.h` — układ znormalizowanego rekordu PCI;
- `boot/uefi/bootx64.c` — producent danych PCI i walidacja przed zakończeniem usług UEFI;
- `src/kernel_native.c` — odbiór protokołu przez jądro;
- `tests/test_boot_info.c` — testy poprawnych i błędnych struktur;
- `tests/test_uefi_pci.c` — testy źródłowego enumeratora PCI.

Ta sekcja ocenia kontrakt oraz walidację danych. Nie zmienia kodu, ABI, wersji protokołu ani testów.

#### 9.25.2. Wersja, rozmiar i układ struktury

Aktualny protokół używa znacznika `VGK_BOOT_INFO_MAGIC`, wersji 5 i pola `structure_size`. Walidator wymaga dokładnie rozpoznanej wersji, ale akceptuje `structure_size >= sizeof(VGK_BOOT_INFO)`. Oznacza to:
- nieznana wersja jest odrzucana;
- struktura krótsza od bieżącego układu jest odrzucana;
- większa struktura tej samej wersji jest akceptowana, a jądro odczytuje znany prefiks;
- nie ma obecnie osobnego testu dla rozmiaru mniejszego, równego i większego od bieżącego.

Akceptowanie większego rozmiaru może umożliwiać rozszerzenie z zachowaniem znanego prefiksu, ale nie jest samo w sobie mechanizmem negocjacji wersji. Przyszłe rozszerzenia muszą zachować jednoznaczne reguły wersjonowania i nie mogą zakładać, że nieznany ogon został zweryfikowany przez bieżące jądro.

Nagłówek zawiera asercje rozmiaru podstawowych struktur, w tym `VGK_PCI_DEVICE == 14` oraz całkowitego rozmiaru `VGK_BOOT_INFO`. Pola zarezerwowane protokołu (`reserved0`, `reserved1`, `reserved2`, tablica `reserved` i zarezerwowane pola segmentów) są sprawdzane pod kątem wartości zerowej. Rekord PCI nie zawiera osobnego pola zarezerwowanego ani niewykorzystanego dopełnienia w swoim 14-bajtowym układzie.

#### 9.25.3. Spójność flag PCI, licznika i rozmiaru wpisu

Walidator sprawdza znane bity flag i odrzuca nieznane bity. Odrzuca również `PCI_TRUNCATED` bez `PCI`. Gdy flaga `PCI` jest ustawiona, wymaga:
- `pci_device_entry_size == sizeof(VGK_PCI_DEVICE)`;
- `pci_device_count <= VGK_BOOT_MAX_PCI_DEVICES`;
- przy `PCI_TRUNCATED` — licznika równego maksymalnej pojemności.

Gdy flaga `PCI` nie jest ustawiona, wymagane są zerowe licznik, rozmiar wpisu i wszystkie rekordy tablicy. To dobrze zabezpiecza przed niespójnym pozostawieniem danych w nieaktywnym polu.

Dozwolony jest jednak stan `PCI` z licznikiem równym zero. Jest to strukturalnie spójne i może oznaczać pusty wynik, lecz sam protokół nie rozróżnia w ten sposób: rzeczywiście pustej listy, braku dostępnych uchwytów ani sytuacji, w której wszystkie uchwyty zostały pominięte po błędach. W świetle ustaleń sekcji 9.23 i 9.24 nie wolno interpretować takiego stanu jako dowodu, że magistrala nie zawiera urządzeń.

#### 9.25.4. Walidacja rekordów PCI i adresów BDF

Rekord `VGK_PCI_DEVICE` przechowuje magistralę, urządzenie, funkcję, rewizję, identyfikatory producenta i urządzenia, klasę, podklasę, interfejs programowania, surowy Header Type oraz segment PCI.

Walidator protokołu sprawdza:
- `device <= 31`;
- `function <= 7`;
- `vendor_id != 0xFFFF`;
- brak powtórzonych adresów BDF, porównując segment, magistralę, urządzenie i funkcję.

Segment i magistrala są przechowywane w typach o pełnym zakresie swoich pól; walidator nie ogranicza ich dodatkowo. Nie ma potrzeby odrzucania ich wartości wyłącznie dlatego, że są różne od zera. Identyfikator urządzenia, rewizja, pola klasy, interfejs programowania i surowy Header Type nie są w tym miejscu ograniczane do wybranych wartości. Jest to zgodne z rolą rekordu inwentaryzacyjnego: nieznana klasa lub typ nagłówka nie powinny same w sobie unieważniać tożsamości funkcji PCI.

Walidator nie wywołuje bezpośrednio `vgk_pci_device_is_valid()`, lecz wykonuje część kontroli BDF i Vendor ID lokalnie. Warto utrzymywać te reguły w zgodności, aby walidator rekordu i walidator całego protokołu nie rozeszły się w przyszłości.

Duplikat jest rozpoznawany w obrębie tego samego segmentu i BDF. Ten sam BDF w innym segmencie nie jest błędnie traktowany jako duplikat. Tablica jest sprawdzana pod kątem wyzerowania wszystkich bajtów poza zakresem aktywnego licznika, również gdy flaga PCI nie jest ustawiona.

#### 9.25.5. Granice walidacji semantycznej

Obecny walidator kontroluje strukturę, podstawowe zakresy BDF, identyfikator nieobecnej funkcji, unikalność adresów i spójność flag. Nie potwierdza natomiast:
- że rekordy odpowiadają wszystkim urządzeniom fizycznie obecnym na magistralach;
- że firmware zwróciło uchwyty dla całej topologii;
- że klasa, podklasa i Header Type są zgodne z dodatkowymi zależnościami specyfikacji PCI;
- że urządzenie o danej tożsamości jest gotowe do uruchomienia sterownika;
- że zasoby BAR zostały wykryte lub zweryfikowane.

Nie należy rozszerzać walidatora protokołu startowego o niepotwierdzone założenie, że każdy możliwy rekord musi mieć jeden z kilku znanych typów nagłówka lub klas. Walidacja strukturalna i decyzja o obsłudze danego urządzenia są odrębnymi etapami.

#### 9.25.6. Bezpieczeństwo wskaźnika i kolejność odbioru w jądrze

Punkt wejścia jądra otrzymuje adres `VGK_BOOT_INFO` jako argument. W `vgk_kernel_main()` po inicjalizacji portu szeregowego wykonywane jest `vgk_boot_info_is_valid(boot_info)`; dopiero po pozytywnej walidacji jądro przechodzi do dalszego użycia pól protokołu. Sama funkcja walidująca odrzuca wskaźnik NULL.

Nie jest to jednak walidacja bezpieczeństwa samego adresu pamięci. Odczyt `info->magic` i kolejnych pól wymaga, aby przekazany adres był dostępny do odczytu w aktualnym środowisku wykonania. C nie zapewnia bezpiecznego sprawdzenia, czy dowolny niezerowy wskaźnik wskazuje na istniejącą, mapowaną i czytelną pamięć. Nie znaleziono tu mechanizmu bezpiecznego kopiowania struktury z wcześniej zweryfikowanego zakresu ani obsługi błędu strony podczas pierwszego odczytu.

W obecnym modelu zaufania adres i dostępność struktury są częścią kontraktu między zaufanym lądownikiem a jądrem. Walidator weryfikuje zawartość po uzyskaniu dostępu, a nie autentyczność ani mapowalność samego wskaźnika. To ograniczenie powinno być jawne w dokumentacji kontraktu i uwzględnione przy projektowaniu przyszłego lądownika BIOS.

#### 9.25.7. Pokrycie testami

`tests/test_boot_info.c` zawiera test poprawnej struktury oraz przypadki błędne obejmujące między innymi:
- nieprawidłowy znacznik i nieznaną wersję;
- nieprawidłowe rozmiary i zakresy mapy pamięci, jądra oraz puli tablic stron;
- niepoprawne segmenty jądra, flagi uprawnień, nakładanie stron i niezerowe nieużywane sloty;
- poprawny rekord PCI;
- numer urządzenia poza zakresem;
- Vendor ID równy `0xFFFF`;
- nieprawidłowy znacznik obcięcia przy liczniku mniejszym od maksimum;
- dane w nieużywanym slocie tablicy PCI;
- powtórzony adres funkcji PCI;
- niezerowe pole zarezerwowane.

W aktualnym teście nie znaleziono osobnych przypadków dla:
- nieznanych bitów `flags`;
- `PCI_TRUNCATED` bez `PCI`;
- licznika PCI większego od maksimum;
- błędnego `pci_device_entry_size`;
- flagi PCI z licznikiem zero;
- braku flagi PCI przy niezerowym liczniku lub rozmiarze wpisu;
- duplikatu BDF z rozróżnieniem segmentów;
- niezerowych bajtów różnych pól ogona tablicy;
- rozmiaru struktury mniejszego, równego i większego od bieżącego układu;
- niezerowych pól zarezerwowanych poza sprawdzonym przykładem;
- niezerowego wskaźnika protokołu startowego, który jest nieczytelny lub nieprawidłowo wyrównany.

Testy enumeratora PCI w `tests/test_uefi_pci.c` sprawdzają wytwarzanie rekordów i wybrane przypadki błędne, ale nie zastępują testów walidatora całego `VGK_BOOT_INFO`. Nie znaleziono testu, który symulowałby nieprawidłowy adres argumentu jądra; taki test wymagałby kontrolowanego środowiska wyjątków lub osobnego kontraktu wejścia.

#### 9.25.8. Zalecenia dla osobnej zmiany implementacyjnej

Przed uznaniem walidacji za kompletną należy:
1. Dodać testy wszystkich kombinacji flag PCI, licznika i rozmiaru wpisu, w tym stanów nieaktywnych i licznika zero.
2. Dodać testy nieznanych bitów flag, przekroczenia licznika, duplikatów z różnymi segmentami i niezerowych bajtów ogona.
3. Dodać testy granic `structure_size` oraz udokumentować, czy większy rozmiar tej samej wersji jest celowo akceptowany.
4. Utrzymać wspólną semantykę walidacji BDF pomiędzy `vgk_pci_device_is_valid()` a `vgk_boot_info_is_valid()`.
5. Utrzymać rozdział walidacji strukturalnej od obsługi klas i typów nagłówka PCI.
6. W przyszłym kontrakcie kompletności inwentarza przekazywać jawny stan błędów/pominięć enumeracji; nie wywodzić kompletności z samego `PCI` ani licznika.
7. Dla punktu wejścia jądra opisać wymaganie, że adres struktury musi być dostępny przed pierwszym odczytem; ewentualne silniejsze zabezpieczenie wymaga osobnego, niskopoziomowego mechanizmu.

Nie zaleca się wprowadzania zmian ABI ani automatycznego odrzucania nieznanych klas/typów PCI w ramach samego audytu.

#### 9.25.9. Status i decyzja audytowa

- Potwierdzono kontrolę znanych flag i odrzucanie nieznanych bitów.
- Potwierdzono spójność flagi obcięcia z flagą PCI i maksymalnym licznikiem.
- Potwierdzono kontrolę rozmiaru wpisu, licznika, BDF, Vendor ID, duplikatów BDF w obrębie segmentu oraz zerowania nieużywanej części tablicy.
- Potwierdzono sprawdzanie pól zarezerwowanych struktury i segmentów jądra.
- Potwierdzono, że większy `structure_size` tej samej wersji jest akceptowany, a krótszy odrzucany.
- Potwierdzono, że stan PCI z licznikiem zero jest dozwolony i nie dowodzi braku urządzeń.
- Potwierdzono, że walidator nie może samodzielnie dowieść kompletności inwentarza ani gotowości urządzeń do obsługi.
- Potwierdzono, że jądro sprawdza NULL i zawartość protokołu przed dalszym użyciem, ale nie może bezpiecznie zweryfikować czytelności dowolnego niezerowego wskaźnika zwykłym sprawdzeniem w C.
- Nie znaleziono testów wszystkich kombinacji flag, rozmiaru struktury, granicznych liczników i błędnych adresów wejściowych.
- Nie zmieniono kodu, ABI, testów, wersji protokołu ani zachowania startowego.

**Decyzja audytowa:** bieżący walidator zapewnia istotną kontrolę strukturalną i spójności danych PCI, ale nie stanowi dowodu kompletności inwentarza ani bezpieczeństwa dowolnego adresu przekazanego do jądra. Stan PCI z licznikiem zero pozostaje niejednoznaczny. Przed wykorzystaniem inwentarza do decyzji o uruchamianiu sterowników wymagane są jawne metadane kompletności, rozszerzone testy negatywne oraz osobny przegląd kontraktu zaufania dla adresu struktury startowej.

### 9.26. Kontrola bezpieczeństwa zakresów pamięci przekazywanych przez lądownik UEFI

#### 9.26.1. Zakres kontroli i źródła

Sprawdzono aktualne pliki gałęzi audytowej:
- `include/vgk_boot_info.h` — kontrakt startowy i kontrola zakresów w `vgk_boot_info_is_valid()`;
- `boot/uefi/uefi_memory_map.c` oraz `boot/uefi/uefi_memory_map.h` — normalizacja mapy firmware;
- `boot/uefi/bootx64.c` — tworzenie protokołu, pobieranie końcowej mapy i przekazanie sterowania;
- `src/memory.c` oraz `include/vgk_memory.h` — wczesny alokator stron fizycznych;
- `src/kernel_native.c` — kolejność walidacji i inicjalizacji pamięci;
- `tests/test_uefi_memory_map.c`, `tests/test_memory.c`, `tests/test_boot_info.c` oraz `tests/test_elf_loader.c` — pokrycie testowe.

To jest audyt dokumentacyjny. Nie zmieniono kodu, kontraktu startowego, ABI ani testów.

#### 9.26.2. Normalizacja mapy pamięci UEFI

`vgk_uefi_normalize_memory_map()` sprawdza między innymi:
- niepuste wskaźniki i bufor wejściowy/wyjściowy;
- wersję deskryptora równą 1, minimalny rozmiar i wyrównanie kroku deskryptora;
- zgodność rozmiaru bufora z krokiem deskryptora;
- szerokość adresu fizycznego w zakresie 32–52 bitów;
- wyrównanie początku deskryptora do strony 4 KiB, niezerową liczbę stron i brak przepełnienia mnożenia/dodawania;
- położenie całego zakresu poniżej limitu adresowania CPU;
- brak nakładania zakresów po sortowaniu według adresu.

Kopiuje tylko zdefiniowany prefiks deskryptora, więc rozszerzony krok deskryptora firmware nie powoduje odczytu pól spoza znanego prefiksu. Nieznane typy pamięci są normalizowane jako RESERVED, a nie jako pamięć wolna. Tylko typ UEFI Conventional Memory staje się VGK_MEMORY_USABLE.

Po sortowaniu sąsiednie zakresy mogą stykać się granicami, ale nie mogą na siebie nachodzić. Normalizator nie scala ich; zachowuje osobne wpisy.

#### 9.26.3. Walidacja mapy w protokole startowym

`vgk_boot_info_is_valid()` sprawdza, czy adres mapy i rozmiar są niezerowe, rozmiar jest wielokrotnością rozmiaru wpisu, adres jest wyrównany do 8 bajtów, a dodanie rozmiaru nie przepełnia 64-bitowego zakresu. Wymaga też co najmniej jednego wpisu.

Ta kontrola dotyczy arytmetyki i kształtu bufora. Nie odczytuje wszystkich wpisów mapy i nie potwierdza ich fizycznej dostępności. Nie sprawdza też w samym protokole, czy cały zakres mapy mieści się poniżej szerokości adresu fizycznego CPU; tę kontrolę wykonuje normalizator UEFI po stronie producenta.

Walidator protokołu nie sprawdza ogólnego nakładania się mapy pamięci z zakresem jądra, strukturą startową ani framebufferem. Część tych zakresów jest później wyłączana z alokatora stron, ale nie jest to równoznaczne z dowodem, że wszystkie bufory są poprawnie umieszczone i mapowane przed pierwszym odczytem.

#### 9.26.4. Ochrona zakresów w alokatorze jądra

`vgk_memory_init()` ponownie wywołuje walidator protokołu, oblicza liczbę wpisów mapy i odrzuca mapę pustą lub większą niż `VGK_MEMORY_MAX_RANGES`. Następnie odczytuje wpisy mapy i sprawdza:
- niezerową długość;
- brak przepełnienia końca zakresu;
- wyrównanie początku i długości do strony 4 KiB;
- uporządkowanie rosnące i brak nakładania się kolejnych wpisów.

Do listy zakresów zarezerwowanych dodaje strukturę startową, mapę pamięci, pulę tablic stron, każdy segment jądra, framebuffer (jeśli występuje) i obszar dwóch stron wokół RSDP ACPI (jeśli występuje). Zakresy zarezerwowane są sortowane, a przy budowaniu listy wolnych stron odejmowane od wpisów oznaczonych jako USABLE. Alokator nie udostępnia więc ponownie tych obszarów, nawet jeśli firmware oznaczył je jako pamięć użyteczną.

Dodatkowo cała pula tablic stron musi mieścić się w ciągłym obszarze wpisów typu VGK_MEMORY_BOOTLOADER. Kontrola potrafi przejść przez kilka kolejnych wpisów tego typu; luka lub inny typ w środku puli powoduje odrzucenie mapy.

#### 9.26.5. Granice ochrony przed nakładaniem i błędnymi adresami

Ochrona alokatora jest istotna, ale nie rozwiązuje wszystkich problemów kontraktu:
- walidator protokołu sprawdza nakładanie puli tablic stron z jądrem, mapą i strukturą startową, lecz nie sprawdza analogicznych przecięć wszystkich pozostałych par zakresów;
- alokator wyłącza poszczególne zakresy z pamięci wolnej, ale samo wyłączenie nie dowodzi, że mapa pamięci, struktura startowa lub framebuffer są dostępne do odczytu/zapisu pod przekazanymi adresami;
- normalizator ogranicza zakresy deskryptorów do fizycznej szerokości adresowania CPU, lecz sam adres bufora mapy i adres struktury startowej wymagają poprawnego mapowania w środowisku wykonania;
- `vgk_memory_init()` dereferencjonuje adres mapy po sprawdzeniu pól struktury. Nie ma w nim mechanizmu bezpiecznego odczytu z dowolnego nieznanego adresu ani przechwytywania błędu strony podczas tego odczytu;
- RSDP i framebuffer są kontrolowane odrębnymi ścieżkami. Rezerwacja zakresu w alokatorze zapobiega przydzieleniu tych stron jako RAM, ale nie zastępuje walidacji ich zawartości ani dostępności.

Zaufanie do adresów mapy i struktury startowej pozostaje zatem częścią kontraktu między lądownikiem a jądrem. Przyjęty model zakłada, że lądownik przekazuje prawidłowe, dostępne obszary pamięci. Silniejsza ochrona wymagałaby osobnego mechanizmu mapowania i kontrolowanego odczytu.

#### 9.26.6. Pokrycie testami

`tests/test_uefi_memory_map.c` sprawdza normalizację i odrzucanie między innymi: nieznanej wersji deskryptora, zbyt małego kroku, zbyt małego bufora wynikowego, nakładających się zakresów, przepełnienia adresu, zerowej liczby stron, niewyrównanego początku oraz zakresu poza limitem fizycznym i przekraczającego ten limit. Sprawdza też poprawną obsługę rozszerzonego kroku deskryptora i nieznanych typów jako RESERVED.

`tests/test_memory.c` sprawdza wczesny alokator: błędne i nachodzące zakresy mapy, nieprawidłowe wyrównanie, rezerwację pamięci jądra, struktury startowej, mapy, puli tablic stron, framebufferu i obszaru ACPI, ciągłość puli w pamięci lądownika, alokację i zwalnianie stron oraz ochronę przed podwójnym zwolnieniem. Testuje też dynamicznie powiększoną pulę tablic stron oraz przypadek, w którym pula wykracza o stronę poza obszar oznaczony jako pamięć lądownika.

`tests/test_boot_info.c` obejmuje wybrane przepełnienia zakresów mapy, jądra i puli oraz przecięcia puli z jądrem, mapą, strukturą startową i framebufferem. Nie jest to pełna macierz przecięć wszystkich zakresów protokołu.

`tests/test_elf_loader.c` sprawdza ograniczenia tabeli nagłówków programu ELF, rozmiary segmentów, przepełnienia, wyrównanie, flagi, nakładanie stron segmentów oraz zwalnianie wcześniejszych alokacji po błędzie.

Testy są testami jednostkowymi z kontrolowanymi buforami i atrapami. Nie dowodzą, że dowolny adres fizyczny przekazany przez firmware będzie dostępny na rzeczywistym sprzęcie, ani nie zastępują testów integracyjnych całego przejścia UEFI do jądra.

#### 9.26.7. Zalecenia dla osobnej zmiany implementacyjnej

1. Utrzymać kontrolę limitu fizycznego w normalizatorze UEFI i dodać testy graniczne dla każdej obsługiwanej szerokości adresowania, jeśli zmieni się zakres wspieranych CPU.
2. Jawnie opisać w kontrakcie, które adresy są fizyczne, które są bezpośrednio dereferencjonowane po przejściu do jądra i jakie mapowanie musi być wtedy aktywne.
3. Rozważyć wspólną walidację przecięć wszystkich istotnych zakresów: struktury startowej, mapy, segmentów jądra, puli tablic stron i framebufferu. Zależności ACPI należy oceniać oddzielnie, z uwzględnieniem rzeczywistej długości RSDP.
4. Dodać testy negatywne dla nakładania mapy z jądrem i strukturą startową oraz dla granic mapy względem limitu fizycznego w samym kontrakcie, jeśli takie reguły zostaną przyjęte.
5. Utrzymać rezerwowanie wszystkich obszarów krytycznych w alokatorze, nawet jeśli wpis firmware oznacza je jako USABLE.
6. Rozważyć kontrolowany test integracyjny, który sprawdza, że bufor mapy, struktura startowa i pula pozostają dostępne po ExitBootServices oraz że jądro nie dereferencjonuje niezweryfikowanych zakresów przed zakończeniem walidacji.

Nie zaleca się zmiany kontraktu ani dodawania ograniczeń bez sprawdzenia ich zgodności z dokumentem nadrzędnym VGK i z przyszłą ścieżką startową BIOS.

#### 9.26.8. Status i decyzja audytowa

- Potwierdzono kontrolę rozmiaru, wyrównania, przepełnień i fizycznego limitu adresowania w normalizatorze UEFI.
- Potwierdzono sortowanie mapy oraz odrzucanie nakładających się deskryptorów.
- Potwierdzono, że nieznane typy pamięci są traktowane jako RESERVED, a nie jako wolne.
- Potwierdzono, że alokator ponownie sprawdza strukturę protokołu i waliduje wpisy mapy przed udostępnieniem stron.
- Potwierdzono wyłączanie z alokacji struktury startowej, mapy, puli tablic stron, segmentów jądra, framebufferu i obszaru ACPI.
- Potwierdzono wymóg, by pula tablic stron w całości należała do pamięci oznaczonej jako pamięć lądownika.
- Stwierdzono, że kontrola przecięć zakresów w protokole nie obejmuje wszystkich możliwych par obszarów.
- Stwierdzono, że poprawność arytmetyczna adresu nie jest równoznaczna z potwierdzeniem jego mapowalności i dostępności.
- Testy obejmują ważne przypadki negatywne, lecz nie sprawdzają wszystkich przecięć i rzeczywistego zachowania na fizycznym firmware.
- Nie zmieniono kodu, ABI, testów ani zachowania startowego.

**Decyzja audytowa:** normalizacja UEFI i wczesny alokator mają kilka warstw ochrony przed błędnymi zakresami, przepełnieniami, nakładaniem się deskryptorów i ponownym przydzieleniem obszarów krytycznych. Nadal obowiązuje zaufanie do dostępności adresów przekazanych przez lądownik. Walidator protokołu nie sprawdza wszystkich przecięć zakresów, a testy jednostkowe nie dowodzą poprawności mapowania na rzeczywistym sprzęcie. Przed rozszerzeniem wykorzystania pamięci wymagane są jawne reguły własności i dostępności zakresów oraz test integracyjny przejścia lądownik–jądro.

## 9.27 Kontrola zgodności mapowania pamięci z rzeczywistym stanem procesora i aktywnymi tablicami stron

**Zakres i podstawa kontroli:** przegląd kodu na branchu `docs/audit-uefi-memory-pci-2026-12-29`, w tym `boot/uefi/bootx64.c`, `boot/uefi/uefi_kernel_entry.S`, `boot/entry_native.S`, `src/kernel_native.c`, `src/paging.c`, `src/paging_state.c`, `include/vgk_paging_state.h`, `include/vgk_boot_info.h`, testów stronicowania oraz workflow `.github/workflows/uefi-stage0.yml`. Nie zmieniano kodu, ABI, testów ani ustawień rejestrów procesora.

### 1. Stan odziedziczony i przejście z lądownika do jądra

- Lądownik kończy pracę usług UEFI przez `ExitBootServices()`, a po sukcesie wywołuje `vgk_uefi_enter_kernel()`.
- Mostek `uefi_kernel_entry.S` wykonuje `cli`, `cld`, przekazuje wskaźnik `VGK_BOOT_INFO` w RDI, zeruje RBP i skacze do punktu wejścia ELF. Nie zapisuje CR0, CR3, CR4 ani EFER i nie przełącza korzenia tablic stron.
- Właściwe wejście natywne w `entry_native.S` przygotowuje stos jądra przed wywołaniem C. Oznacza to, że kod wejściowy i wczesne funkcje C działają na mapowaniu odziedziczonym z firmware.
- Po sukcesie `ExitBootServices()` lądownik nie korzysta już z usług UEFI. Samo zakończenie usług nie oznacza jednak przełączenia na tablice VGK.

### 2. Odczyt i walidacja stanu CPU

- `vgk_paging_state_capture()` odczytuje CR0, CR3 i CR4 instrukcjami MOV-from-CR, EFER przez RDMSR oraz możliwości procesora przez CPUID. Funkcja jest tylko do odczytu; nie zapisuje rejestrów i nie wykonuje unieważniania TLB.
- Dekoder wymaga aktywnego trybu chronionego i stronicowania (CR0.PE/PG), CR4.PAE oraz EFER.LME/LMA. Sprawdza zgodność szerokości adresu fizycznego, adresu korzenia CR3, obsługę aktywnych funkcji NX, PCID, LA57, SMEP i SMAP.
- Stan jest raportowany diagnostycznie. Budowniczy czteropoziomowy jest dopuszczany wyłącznie przy aktywnym stronicowaniu, wyłączonym LA57 oraz obsłudze i aktywnym EFER.NXE.
- LA57 (stronicowanie pięciopoziomowe) jest rozpoznawane, ale jeśli jest aktywne, budowanie własnych tablic zostaje zablokowane. Budowniczy `src/paging.c` jest czteropoziomowy i sprawdza kanoniczność adresów według 48-bitowego układu czteropoziomowego.
- PCID i PGE są odczytywane/raportowane; kod rozpoznaje aktywne PCID i waliduje bity CR3 stosownie do jego stanu. Nie znaleziono przełączenia na nowy CR3 ani procedury zarządzania TLB dla takiego przełączenia.
- CR0.WP jest odczytywany i raportowany, lecz nie stanowi warunku dopuszczenia budowniczego. Zatem kod nie wymaga obecnie jawnie aktywnej ochrony zapisu do stron tylko do odczytu przez nadzorcę przed przyszłym użyciem mapowań.
- SMEP/SMAP są rozpoznawane i ich aktywne bity muszą odpowiadać możliwościom CPUID. Nie są jednak włączane przez VGK w tym etapie. Nie stwierdzono aktywacji ani konfiguracji dodatkowych funkcji ochronnych CR4 przez kod budowniczego.

### 3. Zakresy przygotowywane w nieaktywnych tablicach

Budowniczy `build_inactive_page_tables()` przygotowuje mapowania tożsamościowe (adres wirtualny równy fizycznemu) dla:
- segmentów ELF jądra, z prawami wynikającymi z flag segmentu; segmenty zapisywalne i niewykonywalne obejmują stos jądra, którego położenie jest sprawdzane;
- struktury `VGK_BOOT_INFO` i znormalizowanej mapy pamięci — tylko odczyt, NX;
- obszaru RSDP ACPI — tylko odczyt, NX, po walidacji jego zawartości;
- puli tablic stron — odczyt/zapis, NX, aby budowniczy mógł korzystać z własnej puli;
- framebufferu GOP — odczyt/zapis, NX i PCD+PWT wyłącznie po sprawdzeniu, że efektywny typ PAT entry 3 jest UC (w przeciwnym razie mapowanie framebufferu jest pomijane);
- zweryfikowanych okien MMIO APIC — mapowanie UC, RW, NX przez odrębny mechanizm APIC.

Wpisy pośrednie tablic są tworzone jako present+writable, bez ustawienia U/S, a wpisy liści są nadzorcy (supervisor). Kod odrzuca strony RW+X, niezgodne aliasy praw zapisu/wykonania i niektóre konflikty typów pamięci. Duże strony są odrzucane przez ten budowniczy.

To są jednak wyłącznie tablice przygotowane w pamięci. Kod jawnie stwierdza, że nie ładuje ich do CR3 i nie zmienia rejestrów ochronnych. Nie wolno więc opisywać tych zakresów jako już działających mapowań VGK. W czasie budowania i po nim aktywne pozostaje mapowanie odziedziczone z firmware.

### 4. Zakresy i zależności nieobjęte pełnym dowodem

- Nie wykazano, że wszystkie adresy używane przed ewentualnym przyszłym przełączeniem CR3 będą obecne w przyszłym zestawie mapowań: dotyczy to m.in. kodu wykonującego przełączenie, stosu bieżącego, struktur i tablic wymaganych bezpośrednio po zmianie.
- RSDP jest mapowany w nieaktywnych tablicach, ale nie oznacza to automatycznego mapowania wszystkich tabel ACPI. Odczyt/parsowanie ACPI i przygotowanie planu APIC odbywa się wcześniej, przy mapowaniu odziedziczonym.
- Brak odrębnego testu integracyjnego, który uruchamia VGK na własnym CR3 i sprawdza dostępność wszystkich krytycznych obiektów po przełączeniu. Brak testu sprzętowego na rzeczywistych platformach UEFI.
- W kodzie mapującym nie ma pełnego audytu kolizji każdego mapowanego zakresu z każdym innym obszarem protokołu i firmware; część walidacji pochodzi z preflightu, walidatorów pamięci, framebufferu i APIC. Nie jest to dowód poprawności każdego możliwego aliasu/kolizji na sprzęcie.
- Ponieważ nowe tablice nie są aktywowane, nie przeprowadzono w tym etapie dowodu poprawnego zachowania TLB, PCID, globalnych wpisów ani atomowego przejścia z mapowania firmware na mapowanie VGK.

### 5. Pokrycie testami i CI

- `tests/test_paging.c` sprawdza budowanie czteropoziomowych tablic, kanoniczne granice adresów, limity adresów fizycznych, NX, W^X, aliasy fizyczne, flagi cache, mapowania MMIO, błędne wpisy pośrednie i wyczerpanie puli. Test nie aktywuje tablic przez CR3.
- `tests/test_paging_state.c` sprawdza dekoder migawki CR0/CR3/CR4/EFER i CPUID, w tym niespójny stan CPU, NXE, LA57, PCID, SMEP/SMAP i szerokość adresu fizycznego. Jest to test czystego dekodera z wartościami syntetycznymi; nie wykonuje uprzywilejowanych odczytów rejestrów.
- Testy preflightu, zakresów i wymagań tablic sprawdzają kalkulację i walidację mapowań oraz pojemności, ale nie wykonują przełączenia CR3.
- Nie istnieje `tests/test_uefi_paging.c`. Workflow `uefi-stage0.yml` uruchamia testy budowniczego i dekodera stanu oraz QEMU/OVMF z osobnym obrazem sprawdzającym odczyt stanu stronicowania i jego stabilność. Ten test potwierdza odczyt bez zmiany rejestrów; nie jest testem przejścia na tablice VGK.
- QEMU/OVMF używa określonej konfiguracji emulowanej (m.in. q35, 1 GiB RAM, `qemu64`, xHCI). Wynik CI nie dowodzi działania na fizycznych procesorach Intel/AMD ani na wszystkich implementacjach firmware.

### 6. Wnioski audytowe

1. Obecny start VGK zależy od odziedziczonego mapowania firmware; mostek wejściowy nie zmienia CR3 ani trybu stronicowania.
2. VGK potrafi odczytać i walidować wybrane elementy stanu procesora oraz bezpiecznie odrzuca aktywne LA57 i brak NXE przed budowaniem czteropoziomowych tablic.
3. Własne tablice obejmują istotne obiekty startowe, segmenty jądra, stos, pulę, RSDP, GOP i zweryfikowane okna APIC, lecz pozostają nieaktywne.
4. CR0.WP jest raportowane, ale nie jest wymagane przez warunek dopuszczenia budowniczego; należy rozstrzygnąć jego wymagany stan przed aktywacją ochronnych mapowań.
5. Najważniejszym brakującym dowodem jest kontrolowany test integracyjny przyszłego przełączenia CR3, obejmujący ciągłość wykonywania, stos, mapę, boot info, tablice, framebuffer/ACPI/APIC, prawa stron i zachowanie TLB.
6. Nie wykazano błędu wykonania ani exploita; opisane punkty są ograniczeniami obecnego zakresu i brakami dowodowymi, a nie stwierdzeniem, że system już przełącza tablice niepoprawnie.

**Decyzja audytowa:** własny budowniczy czteropoziomowych tablic stron i diagnostyczny odczyt stanu CPU istnieją, ale VGK nie aktywuje tych tablic. Nie należy przechodzić do użycia własnego CR3, dopóki nie zostanie ustalony pełny kontrakt mapowania na granicy przejścia, rozstrzygnięty wymagany stan CR0.WP oraz przygotowany test integracyjny przełączenia i działania po nim. Nie zmieniono kodu, ABI, testów ani zachowania startowego.

## 9.28 Kontrola typów pamięci, atrybutów cache i zgodności aliasów fizycznych

**Zakres kontroli:** `src/paging.c`, `src/paging_ranges.c`, `src/paging_requirements.c`, `src/paging_preflight.c`, `src/cpu_features.c`, `src/apic_mapping.c`, `src/kernel_native.c`, `include/vgk_boot_info.h`, `tests/test_paging.c`, `tests/test_paging_ranges.c`, `tests/test_paging_preflight.c` oraz odpowiednie testy funkcji CPU i APIC. Kontrola dotyczy przygotowywanych, nieaktywnych tablic stron. Nie zmieniono kodu, ABI ani testów.

### 1. Kodowanie atrybutów stron

- Budowniczy czteropoziomowy koduje w liściu PTE bity P, RW, NX, PCD i PWT. Nie ustawia bitu PAT dla stron 4 KiB, nie tworzy dużych stron i odrzuca napotkane wpisy pośrednie z bitem PS.
- Wpisy pośrednie są tworzone jako Present+Writable, bez U/S, a więc w trybie supervisor. Liście nie ustawiają U/S ani globalnego G. W tym zakresie nie ma mapowań użytkownika ani globalnych wpisów TLB.
- Zestaw uprawnień jest ograniczony do WRITE, EXEC, CACHE_DISABLE i WRITE_THROUGH. Próba jednoczesnego WRITE+EXEC jest odrzucana.
- Funkcja `physical_alias_permissions_compatible()` przegląda istniejące drzewo i odrzuca ponowne mapowanie tej samej strony fizycznej z różnymi bitami WRITE, NX, PCD lub PWT. Kontrola obejmuje różne gałęzie PML4. Chroni to m.in. przed aliasem tej samej strony urządzenia z innym kodowaniem cache oraz przed aliasami o sprzecznych prawach zapisu/wykonania.
- W przypadku konfliktu funkcja odrzuca nowe mapowanie przed alokacją kolejnych tablic i nie tworzy nowego liścia. Jeśli błąd pojawi się później podczas mapowania zakresu, wcześniejsze strony mogą pozostać wpisane; komentarz API wymaga wtedy odrzucenia całego zestawu nieaktywnych tablic, a nie jego ponownego użycia.

### 2. PAT i mapowanie UC

- `vgk_cpu_decode_pat_features()` rozpoznaje CPUID.PAT i odczytuje IA32_PAT tylko wtedy, gdy procesor zgłasza obsługę PAT.
- Dla procesora bez PAT kodowanie PCD=1/PWT=1 jest traktowane jako legacy UC. Dla procesora z PAT kodowanie to wybiera wpis PAT nr 3; VGK uznaje je za UC wyłącznie wtedy, gdy bajt tego wpisu ma typ pamięci 0 (UC).
- VGK nie zapisuje IA32_PAT i nie zmienia konfiguracji PAT. Jest to odczyt bieżącej konfiguracji firmware/procesora, nie ustanawianie własnej polityki PAT.
- Framebuffer GOP otrzymuje mapowanie RW+NX+PCD+PWT tylko po potwierdzeniu, że wybrane kodowanie ma efektywny typ UC. Gdy nie można tego potwierdzić, framebuffer jest pomijany w nieaktywnych tablicach zamiast otrzymać niezweryfikowane atrybuty cache.
- Okna APIC są planowane jako MMIO i mapowane przez `vgk_paging_map_mmio_uc()`, które również ustawia RW, NX, PCD i PWT. Ścieżka APIC wymaga potwierdzonego kodowania UC.
- Nie znaleziono osobnego ustawiania MTRR ani PAT przez VGK. Rzeczywisty efektywny typ pamięci na sprzęcie zależy również od interakcji mechanizmów typowania pamięci procesora i chipsetu; sam zapis bitów PTE nie jest dowodem pomiarowym zachowania konkretnej platformy.

### 3. Zgodność zakresów i typów pamięci

- Wspólny builder zakresów przygotowuje mapowania tożsamościowe dla segmentów jądra, `VGK_BOOT_INFO`, mapy pamięci, puli tablic stron, RSDP ACPI oraz — jeśli potwierdzono UC — framebufferu.
- Okna APIC są dodawane osobno po walidacji planu MADT, granic fizycznych CPU i mapy pamięci. Walidator APIC wymaga, aby wskazane okna znajdowały się w obszarze oznaczonym w znormalizowanej mapie jako MMIO lub RESERVED.
- Znormalizowany wpis mapy pamięci VGK ma pole `attributes`, lecz aktualny builder stron nie używa go do wyznaczania PCD/PWT dla zwykłych zakresów. Typy i atrybuty pamięci UEFI nie są więc w tym etapie pełną, automatyczną polityką cache dla wszystkich mapowanych obiektów.
- Framebuffer GOP jest traktowany jako pamięć urządzenia i dostaje UC po kontroli PAT, ale w sprawdzanej ścieżce przygotowania mapowania nie znaleziono analogicznego do APIC sprawdzenia, czy cały zakres framebufferu pokrywa się z odpowiednimi typami wpisów znormalizowanej mapy pamięci. Źródłem adresu jest GOP, a rozmiar jest sprawdzany względem wymiarów, stride i rozmiaru przekazanego w protokole; nie jest to niezależny dowód klasyfikacji całego zakresu przez mapę pamięci.
- Zakresy obiektów są zaokrąglane do stron 4 KiB. Dwa obiekty leżące w tej samej stronie mogą zatem współdzielić liść PTE. Jeżeli ich wymagane prawa lub typ cache są różne, kontrola aliasów/istniejącego wpisu może odrzucić budowanie. To bezpieczne zachowanie, ale nie jest równoważne pełnej analizie semantycznych granic obiektów i ich właścicieli.
- Kalkulator wymagań liczy wspólne prefiksy tablic stron i pojemność puli, ale sam nie zatwierdza semantycznej zgodności typów pamięci ani wszystkich nakładających się zakresów. Ostateczny builder jest dodatkową linią kontroli.

### 4. Pokrycie testami

- `tests/test_paging.c` sprawdza NX, W^X, atrybuty PCD/PWT, mapowanie UC dla MMIO, odrzucanie aliasu WB strony UC, konflikt praw aliasu w różnych gałęziach PML4, błędne wpisy pośrednie, zakresy kanoniczne i wyczerpanie puli.
- `tests/test_paging_ranges.c` sprawdza budowę listy zakresów, zaokrąglenia do stron, uwzględnianie framebufferu tylko przy potwierdzonym UC, granice rozmiaru i pojemność. Nie dowodzi zgodności każdego zakresu z rzeczywistymi typami pamięci firmware.
- `tests/test_paging_preflight.c` sprawdza kalkulację pojemności, w tym dodatkowe okna APIC i odrzucanie błędnych zakresów. Nie wykonuje mapowania sprzętowego.
- Testy dekodera PAT/CPU sprawdzają syntetyczne konfiguracje PAT, w tym brak PAT i PAT z wpisem UC/non-UC. Nie potwierdzają zachowania MTRR/PAT na fizycznych platformach.
- Nie znaleziono testu integracyjnego, który na rzeczywistym sprzęcie porównuje znormalizowaną mapę UEFI, PAT/MTRR i faktyczne zachowanie dostępu do RAM, framebufferu i MMIO.

### 5. Wnioski i zalecenia

1. Budowniczy ma istotne zabezpieczenia: W^X, NX, supervisor-only, kontrolę aliasów fizycznych i jawne kodowanie UC dla MMIO.
2. Dla PAT VGK odczytuje istniejącą konfigurację i nie modyfikuje jej. Framebuffer oraz APIC są pomijane, gdy kodowanie UC nie jest potwierdzone.
3. Kontrola aliasów obejmuje różnice WRITE/NX/PCD/PWT, ale nie stanowi kompletnego modelu wszystkich atrybutów pamięci architektury x86 (w tym interakcji MTRR/PAT i typów firmware).
4. Wartość `VGK_MEMORY_MAP_ENTRY.attributes` nie jest obecnie podstawą ogólnej polityki cache dla wszystkich mapowań. Przed aktywacją tablic trzeba określić, które typy/atrybuty firmware są wiążące i jak są mapowane na typy pamięci CPU.
5. Należy dodać walidację, że cały zakres framebufferu GOP mieści się w akceptowanym zakresie pamięci urządzenia/firmware, analogicznie do kontroli okien APIC, albo jawnie udokumentować i przetestować inny zatwierdzony kontrakt.
6. Należy przygotować testy konfliktów na wspólnej stronie 4 KiB, kolizji zakresów obiektów, zmiennych wpisów PAT, oraz test integracyjny przyszłej aktywacji tablic na kontrolowanym środowisku.
7. Brak opisanych testów sprzętowych nie oznacza wykazanego błędu działania. Oznacza, że zgodność cache i zakresów nie została potwierdzona na wszystkich docelowych platformach.

**Decyzja audytowa:** aktualne kontrole PTE i aliasów są użyteczne i konserwatywne, lecz nie zapewniają kompletnej polityki typów pamięci dla wszystkich obiektów. Przed aktywacją własnych tablic VGK powinien powiązać zakresy z mapą firmware i zatwierdzoną polityką PAT/MTRR, szczególnie dla framebufferu oraz MMIO. Nie zmieniono kodu, ABI, testów ani zachowania startowego.

## 9.29 Kontrola spójności mapy firmware, rezerwacji i zakresów używanych przez jądro

**Zakres kontroli:** `boot/uefi/uefi_memory_map.c`, `boot/uefi/bootx64.c`, `include/vgk_boot_info.h`, `src/memory.c`, `src/kernel_native.c`, `src/paging_ranges.c`, `src/paging_requirements.c`, `src/paging_preflight.c`, `tests/test_memory.c`, `tests/test_boot_info.c`, `tests/test_paging_ranges.c` i `tests/test_paging_preflight.c`. Kontrola statyczna kodu i testów istniejących w branchu audytowym. Nie zmieniono kodu, ABI, testów ani zachowania startowego.

### 1. Normalizacja i wiarygodność mapy firmware

- Normalizator UEFI kopiuje znany prefiks każdego deskryptora, akceptuje większy krok deskryptora, sprawdza wersję, wyrównanie, liczbę stron, przepełnienia i limit fizycznego adresowania CPU.
- Wpisy sortuje według adresu fizycznego i odrzuca nakładające się deskryptory. Nie scala wpisów o sąsiednich granicach.
- EfiConventionalMemory staje się VGK_MEMORY_USABLE; obszary loadera/Boot Services stają się VGK_MEMORY_BOOTLOADER; runtime firmware, ACPI, MMIO, unusable i nieznane typy nie są traktowane jako zwykły RAM. Nieznane typy są konserwatywnie normalizowane jako RESERVED.
- Oryginalne atrybuty UEFI są kopiowane do pola `attributes`, ale późniejszy alokator RAM korzysta przede wszystkim z `type`, a nie z pełnej semantyki atrybutów.
- Normalizator nie dowodzi, że każdy zakres wskazany osobno przez protokół startowy (jądro, framebuffer, boot info, RSDP) jest poprawnie pokryty przez deskryptory o oczekiwanym typie. To wymaga dalszej kontroli zakresów.

### 2. Rezerwacje w alokatorze pamięci jądra

`vgk_memory_init()`:
- ponownie waliduje strukturę startową, liczbę i układ wpisów mapy, wyrównanie, długości, przepełnienia, kolejność i brak nakładania wpisów;
- wymaga, aby cała pula tablic stron mieściła się w jednym lub kilku ciągłych deskryptorach oznaczonych VGK_MEMORY_BOOTLOADER; przejście przez sąsiadujące deskryptory loadera jest dopuszczane, ale luka albo inny typ odrzuca pulę;
- buduje listę wyłączeń z zakresów: struktury VGK_BOOT_INFO, mapy pamięci, puli tablic stron, wszystkich segmentów jądra, framebufferu (jeśli obecny) i dwóch stron obejmujących RSDP ACPI (jeśli obecny);
- zaokrągla wyłączenia do granic stron, sortuje je i odejmuje od wpisów USABLE; tylko pozostałe fragmenty RAM stają się zarządzane i dostępne dla alokatora;
- ignoruje obszary poniżej minimalnego adresu alokowalnego.

To jest istotna ochrona przed ponownym przydzieleniem kluczowych zakresów jako RAM. Nie jest jednak pełnym dowodem, że każdy z tych obiektów leży w deskryptorze firmware o właściwym typie. W szczególności nie wykazano tutaj osobnego wymogu, by każdy segment jądra lub obszar VGK_BOOT_INFO/mapy znajdował się w deskryptorze loadera, ani by cały framebuffer pokrywał deskryptor MMIO lub inny jawnie zatwierdzony typ urządzenia.

### 3. Kontrola przecięć i spójności obiektów

- Walidator `vgk_boot_info_is_valid()` sprawdza przepełnienia podstawowych zakresów, zakres puli oraz jej przecięcia z obszarem jądra, mapą pamięci i strukturą boot info.
- Segmenty ELF muszą mieścić się w obwiedni jądra, nie mogą nachodzić na siebie po zaokrągleniu do stron, a punkt wejścia musi leżeć w segmencie wykonywalnym. Kombinacja WRITE+EXEC jest odrzucana.
- Walidator sprawdza przecięcie puli z framebufferem, ale nie realizuje pełnej macierzy przecięć wszystkich par: framebuffer–kernel, framebuffer–mapa, framebuffer–boot info, ACPI–inne obiekty i wszystkie kombinacje segmentów z pozostałymi obiektami.
- Alokator RAM tworzy wyłączenia i odejmuje je od USABLE, ale samo wyłączenie nie jest walidacją kolizji między obiektami. Dwa zarezerwowane obiekty mogą nadal współdzielić stronę lub zakres, jeśli nie odrzuci ich wcześniejszy walidator lub późniejszy builder mapowań.
- Builder zakresów tablic stron zaokrągla obiekty do stron 4 KiB i przekazuje je do kalkulatora pojemności. Kalkulator weryfikuje niepuste zakresy, przepełnienia, kanoniczność i oblicza sumę prefiksów tablic. Nie jest walidatorem własności ani typu pamięci zakresów i nie odrzuca samodzielnie wszystkich nakładających się zakresów obiektów.
- Builder PTE ma dodatkowe kontrole konfliktów wpisów i aliasów fizycznych. Jest to późniejsza linia ochrony, ale nie zastępuje walidacji kontraktu boot info i mapy firmware.

### 4. Szczególne przypadki

- **Pula tablic stron:** ma najmocniejszy kontrakt własności — musi być w całości pokryta pamięcią loadera, być wyrównana i mieć dozwolony rozmiar. Kernel sprawdza również, że jej zawartość jest wyzerowana. Test pamięci obejmuje pulę 672 stron oraz przypadek wyjścia o jedną stronę poza deskryptor loadera.
- **Segmenty jądra:** są rezerwowane w alokatorze i sprawdzane pod kątem granic/kolizji między segmentami. Brakuje analogicznego do puli testu, który wiązałby każdy segment z oczekiwanym typem deskryptora firmware.
- **Framebuffer:** jest wyłączany z alokatora RAM i walidowany pod kątem wymiarów, stride, formatu, rozmiaru oraz przepełnień. W sprawdzonym kontrakcie nie ma pełnego dowodu pokrycia całego zakresu framebufferu przez deskryptory MMIO lub zatwierdzony zakres GOP.
- **ACPI/RSDP:** dwie strony wokół RSDP są wyłączane z alokatora. Parser ACPI dodatkowo sprawdza fizyczne zakresy tabel względem mapy i waliduje ich zawartość. Nie oznacza to, że każda tabela ACPI jest mapowana jako obiekt w nieaktywnych tablicach; szczegół ten opisano w sekcji 9.27.
- **Mapa pamięci i VGK_BOOT_INFO:** ich zakresy są wyłączane z alokatora, lecz ich poprawność adresowa nie stanowi dowodu, że firmware przydzieliło je w oczekiwanym typie. Kod zakłada możliwość odczytu przekazanych adresów w aktywnym mapowaniu firmware.

### 5. Pokrycie testami

- `tests/test_memory.c` sprawdza mapę posortowaną i nakładającą się, rezerwacje jądra, boot info, mapy, puli, framebufferu i RSDP, alokacje, zwalnianie oraz przypadek dynamicznej puli 672 stron. Sprawdza również odrzucenie puli wykraczającej o stronę poza obszar loader memory.
- `tests/test_boot_info.c` sprawdza m.in. kolizje puli z wybranymi obiektami, zakresy segmentów ELF, W^X, pola zarezerwowane i wybrane przypadki overflow. Nie obejmuje pełnej macierzy wszystkich przecięć obiektów.
- `tests/test_paging_ranges.c` i `tests/test_paging_preflight.c` sprawdzają zakresy mapowań, zaokrąglenia, limity, kanoniczność i wymagania puli. Nie weryfikują semantycznego pokrycia tych zakresów przez deskryptory UEFI.
- Testy normalizatora mapy sprawdzają deskryptory, typy, nakładanie, overflow, wyrównanie i limit fizyczny. Nie są testem pełnej zgodności każdego obiektu boot info z mapą firmware.
- Nie znaleziono jednego testu integracyjnego, który tworzy kompletną mapę firmware z celowo błędnie sklasyfikowanymi/kolizyjnymi zakresami wszystkich obiektów, a następnie dowodzi, że lądownik i jądro odrzucają każdy niedozwolony przypadek.

### 6. Wnioski audytowe

1. Normalizacja mapy jest konserwatywna: nieznane typy nie trafiają do RAM, a nakładające się deskryptory są odrzucane.
2. Alokator poprawnie wyłącza kluczowe zakresy z pamięci dostępnej dla alokacji; kontrakt puli tablic stron jest szczególnie mocny.
3. Nie ma jeszcze pełnego dowodu zgodności wszystkich obiektów startowych z typami i granicami deskryptorów firmware.
4. Walidator boot info nie sprawdza wszystkich możliwych przecięć między obiektami. Należy zdefiniować, które przecięcia są bezwzględnie niedozwolone, które mogą współdzielić stronę, a które wymagają identycznych praw i typu cache.
5. Należy rozważyć wspólny walidator zakresów fizycznych oparty na znormalizowanej mapie, który dla każdego obiektu określi dozwolony typ/atrybut deskryptora i sprawdzi pokrycie całego zakresu bez luk.
6. Zalecane testy: segment jądra poza mapą loadera, framebuffer poza dozwolonym zakresem urządzenia, boot info/mapa w obszarze nieoczekiwanym, każda para zakresów obiektów, granice stron, sąsiadujące deskryptory o różnych typach oraz zakres obejmujący lukę.
7. Brak takiego pełnego testu nie dowodzi błędu działania. Oznacza, że kontrakt zakresów i typów pamięci nie został jeszcze udowodniony dla wszystkich kombinacji i platform.

**Decyzja audytowa:** rezerwacje alokatora chronią przed ponownym użyciem kluczowych obszarów jako RAM, a pula tablic stron ma dodatkową kontrolę pokrycia pamięcią loadera. Nie istnieje jednak pełna walidacja pokrycia i typu wszystkich obiektów startowych ani pełna macierz ich przecięć. Przed aktywacją własnych tablic stron należy uzupełnić wspólny kontrakt zakresów fizycznych i testy negatywne obejmujące całą listę obiektów. Nie zmieniono kodu, ABI, testów ani zachowania startowego.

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


### 9.7 Kontrakt UEFI 2.10: GetBarAttributes

Sprawdzono oficjalną specyfikację UEFI 2.10, rozdział 14.4.18, oraz układ `EFI_PCI_IO_PROTOCOL` z rozdziału 14.4.1.

Sygnatura metody:
```c
EFI_STATUS (EFIAPI *EFI_PCI_IO_PROTOCOL_GET_BAR_ATTRIBUTES)(
    EFI_PCI_IO_PROTOCOL *This,
    UINT8 BarIndex,
    UINT64 *Supports OPTIONAL,
    VOID **Resources OPTIONAL
);
```

Ustalenia normatywne:
- `BarIndex` jest logicznym indeksem BAR 0..5, a nie offsetem bajtowym w przestrzeni konfiguracji. Indeks logiczny ma znaczenie przy BAR 64-bit, który zajmuje dwa sąsiednie sloty.
- `Supports` jest opcjonalną maską atrybutów obsługiwanych przez `SetBarAttributes`; nie jest opisem bieżących zasobów i nie należy jej mylić z flagami deskryptora.
- `Resources` jest opcjonalnym wskaźnikiem do listy deskryptorów bieżącej konfiguracji BAR. Firmware przydziela ten bufor przez Boot Services `AllocatePool`; wywołujący musi zwolnić go przez Boot Services `FreePool` po zakończeniu odczytu.
- Obie wartości wyjściowe mogą być NULL, ale nie jednocześnie. Dla VGK należy przekazywać `Supports` i `Resources` jako nie-NULL, aby uzyskać oba wyniki.
- Lista składa się wyłącznie z deskryptorów ACPI QWORD Address Space oraz końcowego End Tag. QWORD ma typ 0x8A i długość payload 0x2B; End Tag ma typ 0x79 i bajt sumy kontrolnej. Deskryptor QWORD niesie Resource Type (Memory=0, I/O=1, Bus Number=2), General Flags, Type Specific Flags, granularity 32/64, minimum, maksimum, translation offset i długość.
- Statusy obejmują EFI_SUCCESS, EFI_UNSUPPORTED dla niedozwolonego indeksu, EFI_OUT_OF_RESOURCES oraz EFI_INVALID_PARAMETER przy obu wyjściach NULL.
- `SetBarAttributes` jest odrębną operacją zmieniającą atrybuty/konfigurację zasobu. Nie wolno jej wywoływać w tym etapie.

Źródła normatywne: UEFI Specification 2.10, sekcje 14.4.1 i 14.4.18, oficjalny rozdział PCI Bus Support: https://uefi.org/specs/UEFI/2.10/14_Protocols_PCI_Bus_Support.html. Kontrakt zwalniania pamięci potwierdza rozdział Boot Services: https://github.com/UEFI/UEFI-Specification-Release/blob/main/source/07_Services_Boot_Services.rst.

### 9.8 Wpływ na ABI lądownika i projekt danych VGK

W aktualnym `boot/uefi/uefi_pci.h` protokół zachowuje sześć wskaźnikowych slotów od offsetu 48 do 95, a `GetLocation` ma offset 96. Zgodnie z pełnym układem UEFI 2.10 następne pola to:
- `Attributes` — offset 104;
- `GetBarAttributes` — offset 112;
- `SetBarAttributes` — offset 120.

To pozwala dodać deklarację wyłącznie odczytowej metody `GetBarAttributes` bez zmiany offsetów istniejących pól i bez deklarowania/wywoływania `SetBarAttributes`. Należy dodać asercje statyczne offsetów 104 i 112 oraz zachować dotychczasowe asercje `Pci`=32 i `GetLocation`=96. ABI należy potwierdzić testem kompilacyjnym na docelowym ABI x86-64; nie wolno zakładać, że dowolny typ wskaźnikowy lub konwencja wywołania jest zgodna bez asercji.

Obecny `VGK_PCI_DEVICE` ma 14 bajtów i przechowuje wyłącznie tożsamość funkcji. `VGK_BOOT_INFO` ma wersję 5, stałą tablicę 128 rekordów PCI i nie ma jeszcze zasobów BAR. Nie należy dodawać do rekordu PCI surowego wskaźnika `Resources`, uchwytu UEFI ani wskaźnika protokołu. Dane przekazywane do jądra muszą być samodzielnymi, stałymi strukturami o jawnych rozmiarach i wersji.

Proponowany kontrakt kolejnego, osobnego zadania:
- oddzielna tablica rekordów zasobów BAR, powiązana z funkcją przez segment/BDF oraz logiczny indeks BAR;
- pola minimalne: typ zasobu (I/O, MMIO, bus-range lub unknown), baza host/CPU, długość, granularity 32/64, translation offset, surowe General Flags i Type Specific Flags, status walidacji;
- jawne limity liczby rekordów na funkcję i łącznie, rozmiar elementu, licznik i flagę obcięcia/niekompletności;
- nieznany, nieobsługiwany, pusty lub niejednoznaczny deskryptor oznacza BAR jako unknown/unusable — nigdy nie wolno go mapować na podstawie zgadywania;
- walidator startowy musi sprawdzać BDF, indeks, typ nagłówka, unikalność, długość niezerową, zakresy, przepełnienia, limit fizycznego adresowania CPU i wyzerowanie niewykorzystanych rekordów;
- przed dopuszczeniem mapowania sprawdzić kolizje z RAM, mapą UEFI, firmware, framebufferem, APIC, ACPI, pulą stron i segmentami jądra. Sama obecność deskryptora nie jest zgodą na mapowanie.

Ważne ograniczenie specyfikacji: sygnatura `GetBarAttributes` nie zwraca długości bufora ani liczby deskryptorów. Implementacja nie może bez ograniczeń skanować pamięci w poszukiwaniu End Tag. Parser powinien akceptować wyłącznie znane typy i oczekiwane długości deskryptorów, mieć twardy limit liczby deskryptorów, odrzucać nieznane typy/długości/brak End Tag i zawsze zwalniać nie-NULL bufor przez `FreePool`. Ponieważ firmware nie przekazuje rozmiaru alokacji, parser nie może matematycznie dowieść granicy bufora wyłącznie na podstawie wskaźnika; dlatego musi traktować bufor jako dane zaufanego interfejsu firmware, ograniczyć maksymalny odczyt i odrzucić każdą niezgodność. Nie wolno dereferencjonować bufora po `FreePool` ani po `ExitBootServices`.

### 9.9 Interpretacja BAR i warunki bezpiecznego wykorzystania

- BAR 32-bit/64-bit należy rozpoznawać zgodnie z typem nagłówka i regułami PCI; 64-bit BAR zajmuje dwa kolejne logiczne sloty, więc drugi slot nie jest niezależnym BAR.
- QWORD `Resource Type` rozróżnia Memory od I/O. Granularity wskazuje 32 lub 64 bity żądania adresowego; nie zastępuje walidacji rzeczywistej bazy i długości.
- Zachować surowe flagi General/Type Specific. Atrybut prefetchable należy wyprowadzać wyłącznie z właściwych, normatywnych flag deskryptora pamięci, a nie z maski `Supports`. Nieznane kombinacje flag mają skutkować statusem unknown.
- Dla zakresu o długości L i bazie B wymagać L>0, braku przepełnienia B+L, zgodności zakresu z limitem fizycznym CPU oraz zgodności granic z polityką mapowania. Weryfikować również minimum, maksimum i translation offset; nie zakładać, że adres PCI urządzenia zawsze jest równy adresowi host/CPU.
- Zasób I/O nie jest mapowaniem pamięci MMIO i nie może trafić do page-table buildera jako RAM/MMIO.
- Zasób Memory nie może zostać zmapowany, dopóki nie przejdzie kontroli typu pamięci, kolizji, atrybutów cache i polityki uprawnień. Sam deskryptor BAR nie potwierdza, że ustawienia PAT/MTRR są bezpieczne.
- Nie wykonywać pomiaru rozmiaru BAR przez zapis all-ones, nie używać `Pci.Write`, `SetBarAttributes`, `Mem.Write`, `Io.Write`, DMA ani aktywacji bus mastering w tym etapie.

### 9.10 Testy wymagane przed implementacją i akceptacją

Testy jednostkowe parsera deskryptorów powinny objąć: QWORD Memory 32-bit i 64-bit, I/O, Bus Number (z odrzuceniem jako BAR MMIO), End Tag, wiele dozwolonych deskryptorów, nieznany typ, błędną długość, brak End Tag, niepoprawne flagi, zerową długość, minimum większe od maksimum, niespójność długości z zakresem, overflow, translation offset, granicę fizycznego adresowania, nieprawidłowy indeks BAR, BAR 64-bit i pominięcie drugiego slotu, nagłówki type 0/type 1 oraz błędy `GetBarAttributes` i `FreePool`.

Testy integracyjne muszą potwierdzić, że:
- żaden wskaźnik firmware nie trafia do `VGK_BOOT_INFO`;
- wszystkie bufory `Resources` są zwalniane na ścieżkach sukcesu i błędu;
- błąd pobrania zasobów nie jest raportowany jako pełny, poprawny inwentarz;
- rekord unknown nie może zostać przekazany jako mapowalny;
- kolizje z innymi obiektami startowymi blokują dopuszczenie zakresu;
- nie występuje żaden zapis do konfiguracji PCI ani do BAR.

**Status:** to jest wynik analizy kontraktu i projekt danych, nie implementacja. W aktualnym kodzie nie dodano metody `GetBarAttributes`, nie odczytano żadnego BAR przez tę metodę, nie zmieniono ABI `VGK_BOOT_INFO`, nie zbudowano ani nie uruchomiono nowych testów.


### 9.11 Rzeczywisty punkt integracji w lądowniku i cykl życia buforów

Dodatkowo sprawdzono `boot/uefi/bootx64.c`, `boot/uefi/uefi_services.h` i testy budowania na audytowanym SHA.

- `VGK_EFI_BOOT_SERVICES_PREFIX` już udostępnia prawidłowy slot `FreePool` (offset 72) oraz `HandleProtocol` i `LocateHandleBuffer`. Nie trzeba dodawać nowego slotu Boot Services dla zwalniania listy zasobów.
- `GetBarAttributes` sam przydziela bufor `Resources` przez firmware; lądownik nie musi wywoływać `AllocatePool` dla tego bufora. Musi natomiast wywołać istniejące `services->free_pool(resources)` dokładnie raz dla każdego nie-NULL wyniku, także po błędzie parsowania.
- Integracja powinna znaleźć się w obecnym bloku enumeracji PCI w `start_verified_kernel()`, który działa przed pobraniem końcowej mapy pamięci i przed `ExitBootServices`. W tym miejscu dostępne są jeszcze usługi firmware, a `boot_info.pci_devices` jest stałym magazynem globalnej struktury startowej.
- Po zakończeniu pobierania i parsowania zasobów wszystkie tymczasowe bufory firmware muszą być zwolnione przed następnym `GetMemoryMap`, ponieważ alokacje i zwolnienia zmieniają mapę pamięci i jej klucz. Nie przechowywać wskaźnika `Resources` w strukturze startowej.
- Obecna enumeracja PCI jest diagnostyczna: błąd PCI nie blokuje startu. Nowy etap powinien zachować tę zasadę, ale rozróżniać: brak wsparcia/zasobu dla konkretnego BAR, błąd odczytu BAR, błąd zwolnienia bufora i niekompletność inwentarza. Żadnego z tych stanów nie wolno po cichu przedstawiać jako kompletnego, zweryfikowanego zestawu BAR.
- `VGK_BOOT_INFO` jest stałym obiektem, a jego walidacja sprawdza wersję i `structure_size`. Dodanie tablicy BAR wymaga jawnego zwiększenia wersji protokołu, nowych limitów, walidacji całej tablicy oraz aktualizacji testów ABI/boot info i wszystkich konsumentów. Nie wolno zmieniać układu protokołu niejawnie.
- W aktualnym `bootx64.c` po enumeracji PCI następuje pobranie mapy UEFI, normalizacja i walidacja `VGK_BOOT_INFO`, a następnie preflight tablic stron. Nowe rekordy BAR muszą zostać wypełnione przed walidacją startową i muszą być uwzględnione w walidatorze kolizji/preflight, zanim jakikolwiek kod rozważy mapowanie.

**Wniosek integracyjny:** dostępne są już potrzebne punkty zaczepienia UEFI i magazyn stały. Nie ma potrzeby przekazywania firmware-owych buforów dalej. Implementacja BAR wymaga jednak osobnej zmiany wersjonowanego protokołu startowego oraz testów parsera i walidatora; nie jest bezpieczną, lokalną zmianą samego skanera.


### 9.12 Projekt rekordu zasobu BAR i tablicy w protokole startowym

Przedstawiony niżej projekt jest propozycją do dalszego przeglądu, nie zatwierdzonym ABI ani implementacją. Sprawdzono go względem pełnej treści dokumentu nadrzędnego `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` z gałęzi `design/main-system-principles` (blob SHA `a7d3d048c31e2e524bba92504261bf2e8e9466f9`). Dokument nadrzędny pozostał nietknięty.

Zasady nadrzędne mają bezpośrednie zastosowanie:
- bezpieczeństwo i kontrola uprawnień: rekord BAR nie przyznaje sterownikowi prawa dostępu ani mapowania;
- integralność jądra: tylko znormalizowane wartości, żadnych wskaźników firmware;
- kompatybilność bez osłabiania ochrony: nieznany zasób pozostaje niedostępny, zamiast wymuszać niebezpieczny fallback;
- testowalność: każda klasa/status i granica musi mieć test pozytywny i negatywny;
- kontrolowana zmiana: zmiana wersji `VGK_BOOT_INFO` wymaga osobnego PR, uzasadnienia, kontroli bezpieczeństwa i zatwierdzenia właściciela. Nie zmieniać dokumentu nadrzędnego w ramach implementacji BAR.

#### 9.12.1 Zasada reprezentacji

Rekomendowany model to jeden stały rekord na każdy logiczny slot BAR każdego wykrytego urządzenia, maksymalnie 6 rekordów na funkcję PCI. Przy obecnym limicie 128 funkcji daje to maksymalnie 768 rekordów. Slot zajęty przez górną połowę BAR 64-bit otrzymuje jawny status `CONTINUATION`; nie jest interpretowany jako niezależny BAR.

Nie należy zakładać, że dowolny zwrócony przez firmware deskryptor da się bezstratnie sprowadzić do pojedynczej bazy. Parser powinien najpierw policzyć i sklasyfikować deskryptory. Jeśli dla logicznego BAR pojawi się liczba lub kombinacja deskryptorów, której projekt nie obsługuje, rekord ma status `UNKNOWN/AMBIGUOUS`, bez wyliczonego adresu do mapowania. W kolejnej wersji można dodać tablicę deskryptorów wieloelementowych, jeśli rzeczywiste urządzenia i specyfikacja będą tego wymagać; nie wolno po cichu zgubić części zakresów.

#### 9.12.2 Proponowany układ rekordu

Docelowy rekord powinien mieć jawny rozmiar 64 bajtów, bez wskaźników i bez zależności od rozmiaru wskaźnika kompilatora:

| Pole | Typ | Znaczenie |
|---|---|---|
| `segment` | `uint16_t` | segment PCI |
| `bus`, `device`, `function`, `bar_index` | po `uint8_t` | dokładna funkcja i logiczny indeks BAR |
| `resource_type` | `uint8_t` | unknown / memory / I/O / bus-range |
| `address_width` | `uint8_t` | unknown / 32 / 64 |
| `general_flags` | `uint8_t` | surowe flagi deskryptora |
| `type_flags` | `uint8_t` | surowe flagi specyficzne dla typu |
| `reserved0` | `uint16_t` | zawsze zero |
| `status` | `uint32_t` | enum statusu walidacji/odczytu |
| `minimum` | `uint64_t` | surowe minimum z deskryptora |
| `maximum` | `uint64_t` | surowe maksimum z deskryptora |
| `translation_offset` | `uint64_t` | surowy offset translacji |
| `length` | `uint64_t` | surowa długość z deskryptora |
| `host_base` | `uint64_t` | baza CPU/host wyliczona wyłącznie po poprawnej walidacji; w przeciwnym razie zero |
| `descriptor_count` | `uint32_t` | liczba deskryptorów odczytanych dla BAR |
| `reserved1` | `uint32_t` | zawsze zero |

Wymagane asercje ABI: `sizeof(VGK_PCI_BAR_RESOURCE) == 64` oraz `offsetof` dla pól adresowych i `host_base`. Nie używać `packed`; naturalne wyrównanie 64-bitowych pól daje opisany układ na docelowym ABI x86-64, a asercje mają wykryć każdą niezgodność. Wszystkie rekordy niewykorzystane muszą być wyzerowane bajt po bajcie.

#### 9.12.3 Statusy i semantyka

Minimalny zestaw statusów do rozważenia:
- `UNAVAILABLE` — nie uzyskano danych; nie mapować;
- `NO_RESOURCE` — poprawny brak zasobu dla tego slotu;
- `VALID_IO` — poprawny zakres I/O; nie jest mapowaniem stron;
- `VALID_MEMORY` — poprawny opis zasobu pamięci, ale nadal nie oznacza zgody na mapowanie;
- `CONTINUATION` — slot jest drugą połową poprzedniego BAR 64-bit;
- `UNSUPPORTED` — firmware nie udostępnia wymaganej metody lub deskryptora;
- `READ_ERROR` — niepowodzenie `GetBarAttributes`;
- `PARSE_ERROR` — niepoprawna lista deskryptorów;
- `AMBIGUOUS` — kilka deskryptorów lub niejednoznaczna semantyka poza obsługiwanym kontraktem;
- `OUT_OF_RANGE` — przepełnienie, wyjście poza fizyczny limit lub nieprawidłowy zakres;
- `CONFLICT` — kolizja z innym obiektem lub typem pamięci;
- `INCOMPLETE_SCAN` — inwentarz urządzeń/zasobów nie jest kompletny.

Statusy muszą mieć jednoznaczną tabelę dozwolonych pól. Dla statusów innych niż `VALID_IO`/ `VALID_MEMORY` wszystkie pola pochodne, zwłaszcza `host_base`, muszą być zerowe. Nawet status `VALID_MEMORY` jest wyłącznie wynikiem walidacji opisu zasobu, a nie pozwoleniem na mapowanie. Zgoda na mapowanie wymaga osobnego, późniejszego mechanizmu polityki i kontroli kolizji.

#### 9.12.4 Rozbudowa VGK_BOOT_INFO

Proponowana rozbudowa:
- dodać `VGK_BOOT_FLAG_PCI_BAR` i osobną flagę niekompletności BAR; nie przeciążać semantyki `PCI_TRUNCATED`, która dotyczy obecnie listy funkcji;
- dodać `pci_bar_resource_count`, `pci_bar_resource_entry_size` oraz stałą tablicę `pci_bar_resources[VGK_BOOT_MAX_PCI_DEVICES * 6]`;
- zwiększyć `VGK_BOOT_INFO_VERSION` z 5 na 6 dopiero w odrębnym PR, po aktualizacji wszystkich producentów i konsumentów (UEFI i przyszły BIOS), testów ABI oraz dokumentacji;
- w razie braku flagi `PCI_BAR` wymagać zerowego licznika, rozmiaru i całej tablicy. Gdy flaga jest ustawiona, wymagać rozmiaru dokładnie równego 64, licznika nie większego niż 768, unikalności klucza (segment/BDF/BAR index), poprawnych statusów i zerowych pól zarezerwowanych;
- wymagać, aby każdy rekord wskazywał istniejący rekord urządzenia w `pci_devices`. Rekordy `CONTINUATION` muszą mieć poprzedzający BAR 64-bit tego samego urządzenia. Nie akceptować indeksów poza 0..5 ani duplikatów;
- jeśli skan urządzeń jest obcięty lub niekompletny, cały zestaw BAR musi być oznaczony jako niekompletny. Brak danych nie może być utożsamiany z brakiem urządzenia/BAR;
- przy wersji 6 odrzucać wersję 5, dopóki jawnie nie zostanie zaprojektowana i przetestowana ścieżka zgodności wstecznej. Nie interpretować starej struktury jako nowej.

Ważna uwaga projektowa: dodanie tablicy 768 × 64 B zwiększy strukturę startową o 49 152 bajty. Należy sprawdzić, czy globalny obiekt `boot_info`, mapa pamięci i jego zakres rezerwacji są nadal poprawne; ponownie przeliczyć wpływ rozmiaru struktury na mapowanie, walidację i limit pamięci. Nie wystarczy zmienić samą definicję nagłówka.

#### 9.12.5 Warunki walidacji przed uznaniem rekordu za poprawny

1. Zweryfikować zgodność segmentu/BDF z dokładnie jednym rekordem urządzenia i prawidłowy logiczny indeks BAR.
2. Zweryfikować typ nagłówka i reguły BAR 32-/64-bit, w tym parzystość/ciągłość slotu 64-bit i oznaczenie drugiego slotu jako continuation.
3. Dla listy firmware sprawdzić dozwolone typy i długości deskryptorów, końcowy End Tag, twardy limit odczytu, brak nieznanych pól krytycznych oraz zwolnienie bufora na każdej ścieżce.
4. Zachować surowe minimum, maksimum, translation offset i length. Wyliczać `host_base` wyłącznie według normatywnej semantyki deskryptora i tylko wtedy, gdy zakres jest jednoznaczny. Nie zakładać, że `minimum` zawsze jest gotową bazą host bez uwzględnienia translacji.
5. Wymagać długości niezerowej, braku overflow dla wszystkich obliczeń, zgodności zakresu z fizyczną szerokością adresowania CPU i braku nieobsługiwanej translacji.
6. Sprawdzić zgodność z mapą UEFI: zakres BAR nie może pokrywać się z RAM używalnym, jądrem, mapą, boot info, pulą stron, framebufferem, ACPI, APIC ani innym zastrzeżonym obiektem. Nie zakładać, że samo oznaczenie BAR przez firmware uprawnia do nadpisania istniejącego typu pamięci.
7. Zachować typ I/O odrębnie od MMIO. Nie przekazywać I/O do page-table buildera.
8. Wymagać jednoznacznych atrybutów cache i zgodności z PAT/MTRR przed przyszłym mapowaniem MMIO. W obecnym etapie nie mapować żadnego BAR.

#### 9.12.6 Ograniczenia i decyzje pozostawione do osobnego przeglądu

- Maksimum 768 rekordów zakłada obecny limit 128 funkcji i sześć logicznych slotów na funkcję. Zmiana limitu urządzeń wymaga przeliczenia tablicy i rozmiaru struktury.
- Pojedynczy rekord na slot celowo nie reprezentuje wielu zakresów dla jednego BAR. W takim przypadku rekord jest `AMBIGUOUS`; nie wolno redukować danych do pierwszego deskryptora.
- Semantyka `host_base` musi zostać sprawdzona z dokładnym tekstem specyfikacji UEFI/ACPI przed kodowaniem. Jeżeli nie da się jednoznacznie wyznaczyć bazy CPU, pozostawić zero i status `AMBIGUOUS`.
- Flagi, które dotyczą właściwości pamięci (np. prefetchable), muszą być przechowywane surowo i interpretowane tylko dla właściwego typu zasobu. Nie wolno używać maski `Supports` jako atrybutów przydzielonego zakresu.
- Przed implementacją trzeba sprawdzić kontrakt BIOS: wspólny protokół startowy ma być niezależny od UEFI. Jeśli BIOS nie może pozyskać równoważnych danych, powinien jawnie raportować brak wsparcia/nieznane, nie tworzyć fikcyjnych rekordów.

**Status sekcji 9.12:** projekt do przeglądu; nie zmienia kodu, wersji protokołu, testów ani zachowania startowego. Wymaga jeszcze niezależnej kontroli semantyki adresów i atrybutów oraz sprawdzenia rozmiaru obiektu startowego. Zgodność z nadrzędnymi zasadami oceniono na poziomie projektu; nie jest to zatwierdzenie zmiany ani zgoda na merge.


### 9.13 Weryfikacja semantyki Minimum / Maximum / Translation Offset / Length — korekta projektu

Zweryfikowano bezpośrednio tabelę 14.10 i opis funkcji 14.4.18 w oficjalnej UEFI Specification 2.10. Kluczowy zapis mówi:
- Address Range Minimum: „Starting address of BAR”;
- Address Range Maximum: „Ending address of BAR”;
- Address Translation Offset: przesunięcie stosowane do adresu początkowego BAR w celu przeliczenia go na adres PCI; wartość zero, chyba że HostAddress i DeviceAddress dla BAR są różne;
- Address Length: długość zasobu.

UEFI wyraźnie zaznacza, że ACPI nie definiuje użycia Translation Offset dla urządzeń niebędących mostkami; rozszerzenie tej semantyki dla BAR wprowadza właśnie UEFI. Źródło: UEFI 2.10, sekcja 14.4.18, tabela 14.10: https://uefi.org/specs/UEFI/2.10/14_Protocols_PCI_Bus_Support.html (w szczególności linie tabeli 2433–2448 i opis 2431).

**Wniosek i korekta wcześniejszego projektu:**
1. `minimum` jest adresem początkowym BAR w przestrzeni HostAddress, a więc kandydatem na bazę adresową widzianą przez CPU. Nie należy dodawać do niego Translation Offset przy tworzeniu mapowania CPU.
2. `translation_offset` należy zachować bez zmian jako informację o konwersji adresu hostowego na adres PCI/DeviceAddress. Nie używać go do przesuwania CPU `host_base`.
3. Dla zakresu o dodatniej długości sprawdzić `minimum <= maximum`, brak przepełnienia obliczeń oraz zgodność długości z zakresem końcowym. Przy interpretacji Maximum jako adresu końcowego włącznie, warunek kontrolny to `length == maximum - minimum + 1`, przy czym obliczenie musi być wykonane bez overflow. Jeżeli deskryptor nie spełnia tej zależności, rekord nie może otrzymać statusu VALID.
4. Adres Device/PCI można wyliczać pomocniczo jako `minimum + translation_offset` wyłącznie po zdefiniowaniu i przetestowaniu arytmetyki offsetu oraz kontroli overflow; nie jest to baza do mapowania pamięci CPU. Ponieważ pole offsetu jest QWORD, a specyfikacja nie rozwija w tym miejscu reguł reprezentacji ujemnego przesunięcia, implementacja nie może zgadywać interpretacji wartości z najwyższym bitem. Do czasu potwierdzenia reguły z normatywnym tekstem UEFI/PCI należy zachować surowy offset i nie wyliczać DeviceAddress dla przypadków niejednoznacznych.
5. `host_base` w proponowanym rekordzie może być równe `minimum` wyłącznie po poprawnej walidacji zakresu i potwierdzeniu, że deskryptor opisuje pojedynczy, jednoznaczny zakres BAR. W przeciwnym razie pozostaje zero, a status nie może być VALID.
6. Limit fizycznego adresowania CPU stosuje się do zakresu HostAddress `[minimum, maximum]`, nie do wartości DeviceAddress uzyskanej po translacji. Oddzielnie należy sprawdzić, czy zakres hostowy jest prawidłowy dla bieżącej mapy UEFI i nie koliduje z RAM ani innymi obiektami.
7. Dla I/O zachować odrębną semantykę przestrzeni portów. Nie interpretować adresu I/O jako fizycznego adresu CPU i nie sprawdzać go względem fizycznego limitu adresowania RAM.

Ta sekcja **koryguje** wcześniejsze, ostrożnościowe sformułowanie w punkcie 9.12.5.4 i 9.12.6, jakoby `minimum` nie mogło być traktowane jako baza host bez dodatkowej translacji. Specyfikacja określa Translation Offset jako konwersję adresu początkowego BAR na adres PCI; offset nie jest składnikiem CPU-owej bazy hostowej. W punkcie 9.12.6 pozostaje jednak wymóg zachowania surowych danych i nieobliczania DeviceAddress przy niejednoznacznej arytmetyce.

#### 9.13.1 Dodatkowe przypadki testowe

- `minimum == maximum` i `length == 1` — poprawny zakres jednoadresowy, jeśli pozostałe reguły deskryptora są spełnione;
- `maximum < minimum` — odrzucić;
- `maximum - minimum + 1` z przepełnieniem — odrzucić;
- długość zero — odrzucić jako zasób nieużywalny;
- długość różna od `maximum - minimum + 1` — nie przyznawać statusu VALID;
- niezerowy Translation Offset przy prawidłowym zakresie hostowym — zachować offset, ale nie przesuwać `host_base`;
- `minimum` lub `maximum` poza fizycznym limitem CPU — odrzucić zasób MMIO jako OUT_OF_RANGE;
- offset powodujący overflow przy próbie obliczenia adresu PCI — zachować surowy rekord jako niekompletny/nieużywalny; nie wpływa to na samą walidację hostowego zakresu, jeśli translacja nie jest potrzebna do żadnej operacji VGK;
- ten sam liczbowy zakres w przestrzeni I/O i Memory — traktować jako różne przestrzenie zasobów, nie jako kolizję fizycznych adresów;
- deskryptory wielu zakresów dla jednego BAR — nie scalać ich bez jawnej reguły; oznaczyć AMBIGUOUS do czasu obsługi listy zakresów.

**Status:** semantyka hostowej bazy została doprecyzowana na podstawie UEFI 2.10. Projekt pozostaje niezaimplementowany. Nadal wymaga rozstrzygnięcia bezpiecznego ograniczenia parsera bufora firmware, testów na rzeczywistych firmware oraz sprawdzenia semantyki offsetu dla wartości reprezentujących przesunięcie ujemne.


### 9.14 Granice parsera listy Resources z GetBarAttributes — ograniczenie bezpieczeństwa

Kontynuowano analizę na podstawie oficjalnej UEFI Specification 2.10, sekcji 14.4.18 i tabel deskryptorów zasobów, oraz ACPI Specification 6.5, sekcji 6.4.3.5.1 i 6.4.2.9.

Źródła normatywne:
- UEFI 2.10, 14.4.18: https://uefi.org/specs/UEFI/2.10/14_Protocols_PCI_Bus_Support.html
- ACPI 6.5, 6.4.3.5.1 i 6.4.2.9: https://uefi.org/specs/ACPI/6.5/06_Device_Configuration.html

#### 9.14.1 Co można bezpiecznie ustalić z formatu

UEFI ogranicza listę zasobów BAR do dwóch rodzajów deskryptorów:
- QWORD Address Space Descriptor (0x8A);
- End Tag (0x79).

Lista ma zawierać jeden lub więcej deskryptorów QWORD, po których następuje End Tag. Deskryptor QWORD ma dwubajtowe pole długości. W formacie ACPI bajt 0 jest nagłówkiem dużego elementu, bajty 1–2 określają długość danych po trzybajtowym nagłówku, a QWORD Address Space Descriptor ma minimalną długość danych 0x2B. Dla standardowego układu QWORD opisanego przez UEFI 2.10 należy oczekiwać długości danych 0x2B i łącznej długości deskryptora 46 bajtów.

End Tag ma dwa bajty: 0x79 oraz bajt sumy kontrolnej. Wartość sumy równa zero oznacza, że kontrola sumy jest uznawana za poprawną bez dalszego sprawdzania. Dla wartości niezerowej trzeba zweryfikować sumę zgodnie z regułami listy deskryptorów ACPI; nie wolno traktować dowolnej wartości niezerowej jako poprawnej.

Parser może zatem kontrolować:
- dokładny typ deskryptora;
- dostępność nagłówka przed odczytem jego pól;
- długość QWORD przed odczytem całej struktury;
- dozwolone wartości Resource Type: Memory, I/O i Bus Number;
- zarezerwowane bity i flagi właściwe dla danego typu;
- obecność dokładnie jednego końcowego End Tag;
- brak dodatkowych danych po End Tag, jeśli długość całej listy jest znana;
- poprawność sumy kontrolnej, gdy bajt checksum jest niezerowy;
- maksymalną liczbę deskryptorów i maksymalną liczbę bajtów przetwarzanych przez politykę VGK.

#### 9.14.2 Krytyczny brak długości bufora

Sygnatura GetBarAttributes() zwraca Resources jako VOID **. Specyfikacja mówi, że firmware przydziela bufor przez AllocatePool, a wywołujący ma go zwolnić przez FreePool. Nie zwraca jednak obok wskaźnika:
- długości przydzielonego bufora;
- liczby deskryptorów;
- maksymalnej liczby bajtów listy;
- osobnego wskaźnika końca bufora.

Pole długości wewnątrz QWORD opisuje wyłącznie rozmiar pojedynczego deskryptora, a nie rozmiar całej alokacji. End Tag wskazuje koniec logicznej listy, lecz samo jego wystąpienie nie dowodzi, że odczyt do jego pozycji mieścił się w przydzielonym obszarze.

FreePool() przyjmuje wyłącznie wskaźnik i zwraca status. W sprawdzonym prefiksie Boot Services VGK nie ma standardowej metody zwracającej rozmiar konkretnej alokacji puli. Deskryptory mapy pamięci UEFI opisują obszary pamięci, ale nie ujawniają dokładnej granicy pojedynczej alokacji AllocatePool wewnątrz puli.

#### 9.14.3 Dlaczego sam limit parsera nie wystarcza

Limit, na przykład maksymalnie 16 deskryptorów albo maksymalnie 1024 bajty, jest potrzebny do ograniczenia czasu i ilości pracy. Nie rozwiązuje jednak problemu granic pamięci.

Jeżeli firmware zwróci bufor krótszy niż przyjęty limit, parser nie może bez dowodu odczytać kolejnych bajtów tylko dlatego, że nie osiągnął jeszcze własnego limitu. Skanowanie do znalezienia 0x79 bez znanej granicy może wyjść poza przydzielony obszar. Wstępny odczyt nagłówka i pola długości również wymaga uprzedniego dowodu, że odpowiednie bajty należą do bufora.

Wniosek: twardy limit jest ograniczeniem zasobów parsera, ale nie jest dowodem bezpieczeństwa pamięciowego. Nie wolno opisywać parsera jako bezpiecznego wyłącznie dlatego, że odrzuca listy bez End Tag przed osiągnięciem limitu.

#### 9.14.4 Konsekwencja dla projektu VGK

Na podstawie samego standardowego interfejsu GetBarAttributes() nie można wykazać pełnej kontroli granic odczytu w zwykłym kodzie C, ponieważ interfejs nie udostępnia długości alokacji. Nie należy:
- zgadywać rozmiaru bufora;
- zakładać, że bufor ma jeden deskryptor;
- zakładać, że End Tag znajduje się w pierwszych N bajtach;
- odczytywać nagłówków deskryptorów bez uprzednio znanej granicy;
- polegać na nieudokumentowanym układzie nagłówków wewnętrznych alokatora firmware;
- skanować pamięci poza potwierdzonym zakresem w poszukiwaniu End Tag.

Przed implementacją należy wskazać i udokumentować dodatkową podstawę gwarantującą granice pamięci. Może nią być wyłącznie jawny, wiarygodny kontrakt konkretnego środowiska firmware lub inny mechanizm, który rzeczywiście dostarcza rozmiar/koniec bufora. Nie wolno przedstawiać założenia o poprawnym zachowaniu firmware jako gwarancji wynikającej ze specyfikacji UEFI.

Jeśli nie da się uzyskać takiej gwarancji, bezpieczna decyzja dla VGK to nie parsować Resources w obecnym modelu interfejsu. Zachować status BAR jako UNAVAILABLE/UNSUPPORTED i nie mapować zasobu. Nie jest to powód do odczytu ani modyfikowania rejestrów BAR metodą zapisu wzorca.

#### 9.14.5 Wymagania testowe, gdy granica bufora zostanie wiarygodnie określona

Po rozwiązaniu problemu długości bufora testy parsera powinny obejmować co najmniej:
- bufor krótszy niż nagłówek elementu;
- bufor krótszy niż pełny nagłówek QWORD;
- długość QWORD mniejszą niż 0x2B, równą 0x2B i większą niż obsługiwany format;
- długość deskryptora przekraczającą pozostałą część bufora;
- poprawny QWORD i poprawny End Tag dokładnie na końcu bufora;
- brak End Tag w całym zadeklarowanym buforze;
- End Tag ucięty do jednego bajtu;
- niezerową, poprawną i niepoprawną sumę kontrolną;
- nieznany typ elementu, niedozwolony Resource Type i zarezerwowane bity;
- wiele QWORD oraz przekroczenie limitu deskryptorów;
- dane po End Tag;
- pustą listę, pusty wskaźnik i każdy status błędu GetBarAttributes;
- zwolnienie każdego nie-NULL bufora dokładnie raz, również po błędzie parsowania;
- błąd FreePool i jednoznaczne oznaczenie niekompletnego wyniku;
- ochronę przed przepełnieniem przy obliczaniu końca deskryptora i przesuwaniu wskaźnika.

Testy muszą używać jawnie zadeklarowanych rozmiarów buforów testowych i sprawdzać, że parser nigdy nie odczytuje poza ich końcem. Testy z atrapą firmware nie dowodzą, że rzeczywiste firmware spełnia dodatkowy kontrakt długości.

#### 9.14.6 Status i decyzja

- Potwierdzono format deskryptorów oraz obecność End Tag w kontrakcie UEFI.
- Potwierdzono, że standardowa sygnatura GetBarAttributes() nie zwraca długości bufora Resources.
- Nie znaleziono w używanym przez VGK prefiksie Boot Services metody odczytu rozmiaru konkretnej alokacji puli.
- Sam limit bajtów lub liczby deskryptorów nie rozwiązuje braku granicy pamięci.
- Parser Resources nie jest obecnie gotowy do bezpiecznej implementacji na podstawie samego standardowego interfejsu.
- Nie zmieniono kodu, ABI VGK_BOOT_INFO, wersji protokołu, testów ani zachowania startowego.
- Nie wywołano GetBarAttributes, Pci.Write, SetBarAttributes ani żadnej metody dostępu do BAR.

**Decyzja audytowa:** wstrzymać implementację dekodowania BAR do czasu wykazania wiarygodnego kontraktu granic bufora. W przypadku braku takiego kontraktu zachować BAR jako niedostępny/nierozpoznany i nie mapować. To ograniczenie interfejsu firmware, a nie potwierdzony błąd aktualnego skanera PCI.



### 9.15 Kontrakt błędów GetBarAttributes i FreePool

Analizę przeprowadzono na podstawie UEFI Specification 2.10, sekcji 14.4.18, oraz sekcji 7.2.4–7.2.5 dotyczących AllocatePool i FreePool. Dodatkowo porównano aktualny kod VGK w boot/uefi/uefi_pci.c i deklaracje w boot/uefi/uefi_pci.h.

Źródła:
- UEFI 2.10, EFI_PCI_IO_PROTOCOL.GetBarAttributes: https://uefi.org/specs/UEFI/2.10/14_Protocols_PCI_Bus_Support.html
- UEFI 2.10, AllocatePool i FreePool: https://uefi.org/specs/UEFI/2.10/07_Services_Boot_Services.html

#### 9.15.1 Parametry wywołania i statusy GetBarAttributes

Sygnatura zawiera cztery parametry: This, BarIndex, Supports i Resources. Supports i Resources są opcjonalne, ale nie mogą być jednocześnie NULL. Dla przyszłego odczytu BAR w VGK właściwym wariantem jest Supports=NULL oraz adres zmiennej Resources przekazany jako nie-NULL.

BarIndex ma zakres 0..5. Specyfikacja wymienia następujące statusy:
- EFI_SUCCESS — zwracane są żądane dane; gdy Resources jest nie-NULL, lista deskryptorów jest zwracana w Resources;
- EFI_OUT_OF_RESOURCES — brak zasobów do przydzielenia bufora Resources;
- EFI_UNSUPPORTED — BarIndex nie jest prawidłowy dla danego kontrolera PCI;
- EFI_INVALID_PARAMETER — oba wyjściowe parametry są NULL.

W tekście UEFI 2.10 opis EFI_INVALID_PARAMETER zawiera sformułowanie „Supports and Attributes are NULL”, mimo że parametr Attributes nie występuje w sygnaturze tej funkcji. Jest to niespójność redakcyjna tekstu specyfikacji. W implementacji należy kierować się rzeczywistą sygnaturą i warunkiem opisowym, że Supports oraz Resources nie mogą być jednocześnie NULL; nie tworzyć fikcyjnego parametru Attributes.

#### 9.15.2 Inicjalizacja i interpretacja wskaźnika Resources

Przed wywołaniem VGK powinien ustawić lokalny wskaźnik Resources na NULL i przekazać adres tej zmiennej. Zapobiega to pomyleniu nieustawionej wartości lokalnej z wynikiem firmware.

Po wywołaniu:
- EFI_SUCCESS i Resources != NULL — istnieje bufor przekazany przez firmware; nie wolno go dereferencjonować bez rozwiązania problemu granicy długości z sekcji 9.14; należy zachować obowiązek zwolnienia;
- EFI_SUCCESS i Resources == NULL, mimo że przekazano nie-NULL adres Resources — wynik jest niespójny z kontraktem zwracania listy; nie traktować go jako pustej, poprawnej listy;
- status błędu i Resources == NULL — brak bufora do zwolnienia;
- status błędu i Resources != NULL — specyfikacja GetBarAttributes nie określa jednoznacznie własności ani ważności nie-NULL wartości wyjściowej przy błędzie. Nie wolno jej dereferencjonować. Nie wolno też automatycznie przekazać jej do FreePool, ponieważ FreePool wymaga wskaźnika rzeczywiście przydzielonego przez AllocatePool, a specyfikacja nie potwierdza, że taki przydział nastąpił w tej ścieżce błędu.

Ostatni przypadek należy raportować jako anomalię firmware/niejednoznaczny wynik usługi. Bez dodatkowego, udokumentowanego kontraktu producenta nie można bezpiecznie rozstrzygnąć, czy istnieje alokacja wymagająca zwolnienia. Nie wolno maskować tej niejednoznaczności przez zgadywanie.

#### 9.15.3 Własność bufora i FreePool

UEFI określa, że Resources jest buforem przydzielonym dla wywołującego przez Boot Service AllocatePool. Wywołujący ma zwolnić go przez FreePool, gdy zakończy korzystanie z danych.

AllocatePool:
- przyjmuje PoolType, Size oraz wskaźnik Buffer;
- po EFI_SUCCESS zwraca przydzielony bufor;
- przy EFI_OUT_OF_RESOURCES nie przydziela żądanej pamięci;
- specyfikacja opisuje Buffer jako niezdefiniowany w przypadku niepowodzenia AllocatePool.

FreePool:
- przyjmuje tylko wskaźnik Buffer;
- zwalnia pamięć, która została przydzielona przez AllocatePool;
- zwraca EFI_SUCCESS po zwolnieniu;
- zwraca EFI_INVALID_PARAMETER, jeśli wskaźnik jest nieprawidłowy.

Z tego wynika:
- FreePool wolno wywołać tylko dla bufora, którego pochodzenie i własność są potwierdzone kontraktem usługi;
- po EFI_SUCCESS z GetBarAttributes należy zaplanować dokładnie jedną próbę zwolnienia otrzymanego bufora po zakończeniu użycia;
- po EFI_SUCCESS z FreePool nie wolno ponownie używać ani zwalniać wskaźnika;
- po błędzie FreePool nie wolno raportować pamięci jako zwolnionej;
- nie wolno bezwarunkowo ponawiać FreePool, ponieważ pierwszy status błędu nie rozstrzyga, czy firmware nie zwolniło pamięci, czy wystąpił inny problem z parametrem;
- błąd FreePool powinien unieważnić wynik skanowania BAR dla danego przebiegu i zostać odnotowany jako błąd sprzątania zasobów firmware.

#### 9.15.4 Porównanie z aktualnym kodem VGK

W aktualnym boot/uefi/uefi_pci.c enumerator:
- inicjalizuje handles na NULL;
- po LocateHandleBuffer sprawdza status oraz spójność n i handles;
- zwalnia nie-NULL handles przez FreePool;
- sprawdza status FreePool;
- po błędzie FreePool ustawia wynik błędu, zeruje wcześniej zebrane rekordy i zwraca count=0.

Jest to właściwy kierunek fail-closed dla inwentarza PCI: nie publikuje częściowego wyniku po błędzie sprzątania. Nie oznacza jednak, że pamięć została zwolniona — niepowodzenie FreePool pozostaje nierozwiązanym błędem usługi firmware. Nie ma podstaw, aby ponawiać zwolnienie automatycznie.

W nagłówku uefi_pci.h istnieje jedynie ABI-prefiks PCI I/O obejmujący Pci.Read, Pci.Write i GetLocation. Nie ma jeszcze pola GetBarAttributes ani integracji BAR. Aktualna ścieżka nie wywołuje GetBarAttributes i nie zwalnia buforów Resources. Niniejsza sekcja nie opisuje więc istniejącej usterki parsera BAR; określa wymagania dla ewentualnej przyszłej implementacji.

#### 9.15.5 Wymagany model obsługi wyniku w przyszłej implementacji

Przed implementacją należy przyjąć jawny model stanów:
1. NOT_REQUESTED — dla BAR nie rozpoczęto odczytu;
2. REQUEST_FAILED — GetBarAttributes zwróciło błąd, a Resources pozostało NULL;
3. FIRMWARE_OUTPUT_INCONSISTENT — status i wskaźnik Resources są niespójne lub niejednoznaczne;
4. RESOURCE_BUFFER_RECEIVED — GetBarAttributes zwróciło EFI_SUCCESS i nie-NULL Resources;
5. PARSE_BLOCKED — bufor istnieje, lecz nie ma udowodnionej długości i parser nie może bezpiecznie odczytywać danych;
6. PARSE_COMPLETE — parser zakończył się poprawnie po uzyskaniu wiarygodnych granic;
7. FREE_FAILED — FreePool zwróciło błąd; pamięci nie wolno oznaczyć jako zwolnionej;
8. COMPLETE — dane przetworzono, a FreePool zwróciło EFI_SUCCESS.

Wszystkie stany muszą być reprezentowane bez mylenia statusu BAR, statusu parsowania i statusu zwalniania pamięci. Nie wolno sprowadzać ich do jednego pola „valid”.

#### 9.15.6 Wymagania testowe kontraktu błędów

Po zaprojektowaniu i zatwierdzeniu osobnej implementacji testy powinny obejmować:
- Supports=NULL, Resources!=NULL;
- Supports!=NULL, Resources=NULL;
- oba parametry NULL — oczekiwany EFI_INVALID_PARAMETER;
- BarIndex poza zakresem oraz BAR niedostępny dla danego typu nagłówka;
- EFI_OUT_OF_RESOURCES;
- EFI_UNSUPPORTED;
- EFI_INVALID_PARAMETER;
- EFI_SUCCESS z Resources=NULL;
- EFI_SUCCESS z Resources!=NULL;
- status błędu z Resources=NULL;
- status błędu z Resources!=NULL jako niejednoznaczna anomalia, bez dereferencji i bez nieuzasadnionego FreePool;
- dokładnie jedno FreePool dla potwierdzonego bufora po sukcesie;
- FreePool zwraca EFI_SUCCESS;
- FreePool zwraca EFI_INVALID_PARAMETER lub inny błąd;
- brak podwójnego zwalniania i brak użycia wskaźnika po udanym FreePool;
- propagację błędu sprzątania do statusu całego inwentarza BAR;
- brak publikacji częściowego/niepewnego rekordu jako VALID_MEMORY lub VALID_IO.

Testy muszą osobno weryfikować status wywołania, wartość wskaźnika, liczbę wywołań FreePool, status FreePool oraz stan końcowy rekordu. Testy z atrapą firmware potwierdzą logikę VGK, ale nie dowiodą zachowania wszystkich rzeczywistych implementacji firmware.

#### 9.15.7 Status i decyzja

- Potwierdzono statusy GetBarAttributes w UEFI 2.10.
- Potwierdzono, że GetBarAttributes przydziela Resources przez AllocatePool i że wywołujący ma zwolnić bufor przez FreePool.
- Potwierdzono, że FreePool może zwrócić EFI_INVALID_PARAMETER, a samo wywołanie nie dowodzi zwolnienia.
- Zidentyfikowano niespójność redakcyjną w opisie EFI_INVALID_PARAMETER GetBarAttributes: „Attributes” nie jest parametrem tej funkcji.
- Zidentyfikowano niejednoznaczność nie-NULL Resources przy statusie błędu; bez dodatkowego kontraktu nie dereferencjonować i nie zwalniać na ślepo.
- Aktualny enumerator PCI VGK sprawdza status FreePool i odrzuca częściowy inwentarz po błędzie sprzątania.
- Aktualny kod nie implementuje GetBarAttributes i nie zmienia BAR.
- Nie zmieniono kodu, ABI VGK_BOOT_INFO, wersji protokołu, testów ani zachowania startowego.

**Decyzja audytowa:** przyszła obsługa BAR musi oddzielać status GetBarAttributes, stan wskaźnika Resources, status parsera oraz wynik FreePool. Wskaźnik nie może być dereferencjonowany ani zwalniany, jeśli jego własność nie jest potwierdzona. Błąd FreePool musi być widoczny jako błąd sprzątania, a nie sukces. Implementacja pozostaje wstrzymana do czasu rozwiązania granicy bufora z sekcji 9.14 i uzyskania pełnego kontraktu wyniku błędu.


### 9.16. Indeksy BAR a typ nagłówka PCI i kontynuacja BAR 64-bit

#### 9.16.1. Cel i zakres

Ta sekcja ustala granice bezpiecznego rozpoznawania BAR przed ewentualnym użyciem UEFI `GetBarAttributes()`. Obejmuje standardowy nagłówek typu 0, nagłówek mostka PCI typu 1, nagłówek CardBus typu 2 oraz BAR pamięciowy 64-bitowy zajmujący dwa sąsiednie sloty.

Analiza jest dokumentacyjna. Nie dodaje obsługi BAR do lądownika, nie odczytuje nowych rejestrów, nie zmienia ABI ani nie aktywuje dostępu do MMIO.

#### 9.16.2. Typ 0 — urządzenie standardowe

Dla nagłówka typu 0 standardowe rejestry BAR zajmują sześć kolejnych DWORD-ów:
- BAR0 — offset konfiguracji `0x10`;
- BAR1 — `0x14`;
- BAR2 — `0x18`;
- BAR3 — `0x1C`;
- BAR4 — `0x20`;
- BAR5 — `0x24`.

Są to maksymalnie sześć slotów, a nie gwarancja sześciu niezależnych zasobów. Część slotów może nie być zaimplementowana, a BAR pamięciowy 64-bitowy zajmuje dwa kolejne sloty. Rejestry po obszarze BAR mają inne znaczenie i nie mogą być traktowane jako dalsze BAR-y.

#### 9.16.3. Typ 1 — mostek PCI–PCI

Dla nagłówka typu 1 standardowe BAR-y mostka znajdują się tylko w dwóch pierwszych slotach:
- BAR0 — offset `0x10`;
- BAR1 — offset `0x14`.

Od offsetu `0x18` zaczynają się rejestry numerów magistral oraz okien I/O i pamięci mostka. Rejestry okien mostka (Memory Base/Limit, Prefetchable Memory Base/Limit i ich górne części) nie są BAR2–BAR5 i nie mogą być przekazywane do parsera BAR jako kolejne sloty.

W konsekwencji dla typu 1 indeksy 2–5 nie są standardowymi BAR-ami. Nie wolno ich odpytywać ani interpretować jako zasobów BAR. Szczególna sytuacja: jeśli BAR0 jest 64-bitowy, jego drugi DWORD zajmuje slot BAR1; mostek nie ma wtedy drugiego niezależnego BAR-u.

#### 9.16.4. Typ 2 — mostek CardBus

Nagłówek typu 2 nie ma standardowej tablicy sześciu BAR-ów typu 0. Pole pod offsetem `0x10`, które w typie 0/1 jest położeniem BAR0, jest w typie 2 rejestrem **CardBus Socket/ExCA Base Address**. Dalsze pola nagłówka zawierają między innymi pary Memory Base/Limit i I/O Base/Limit dla okien CardBus, a nie zwykłe BAR-y funkcji PCI.

Nie wolno więc:
- interpretować rejestru CardBus Socket/ExCA jako zwykłego BAR0 bez odrębnego kontraktu;
- skanować kolejnych pól nagłówka typu 2 jako BAR1–BAR5;
- traktować okien Base/Limit jako BAR-y ani łączyć ich z logiką BAR 64-bit;
- zakładać, że legalny ogólny zakres argumentu `BarIndex` w UEFI (0..5) oznacza, że każdy z tych indeksów istnieje dla nagłówka typu 2.

UEFI opisuje `BarIndex` jako logiczny indeks BAR nagłówka standardowego i dopuszcza zakres argumentu 0..5, ale sama ta reguła nie definiuje konwersji specjalnego rejestru CardBus Socket/ExCA ani okien CardBus na zwykły BAR. Bez potwierdzonego, jednoznacznego kontraktu firmware należy dla typu 2 uznać zwykłą obsługę BAR VGK za nieobsługiwaną i nie wywoływać parsera zasobów BAR. Ewentualna obsługa CardBus wymagałaby osobnego projektu zasobów CardBus, niezależnego od tej ścieżki.

#### 9.16.5. BAR pamięciowy 64-bitowy i slot kontynuacji

Typ BAR pamięciowego określają bity typu pola Memory BAR. Wartość wskazująca adresowanie 64-bitowe oznacza, że BAR składa się z dwóch kolejnych DWORD-ów:
- pierwszy slot zawiera dolne 32 bity adresu oraz bity atrybutów;
- następny slot zawiera górne 32 bity adresu;
- drugi slot jest kontynuacją tego samego BAR-u, a nie odrębnym zasobem.

Wynikają z tego następujące wymagania:
1. Odczyt i klasyfikacja slotów muszą odbywać się kolejno, z uwzględnieniem typu nagłówka i liczby slotów dostępnych w tym typie.
2. Po rozpoznaniu 64-bitowego BAR-u parser oznacza następny slot jako `CONTINUATION` i pomija go przy enumeracji niezależnych BAR-ów.
3. Nie wolno wywoływać `GetBarAttributes()` dla slotu kontynuacji jako dla niezależnego BAR-u.
4. Przed zaakceptowaniem 64-bitowego BAR-u trzeba potwierdzić, że następny slot istnieje w obszarze BAR danego typu nagłówka. Jeśli go brakuje, wpis jest nieprawidłowy lub nierozstrzygalny i musi pozostać niedostępny.
5. Typ 0 może mieć BAR4 64-bitowy, który zajmie BAR5. Typ 1 może mieć BAR0 64-bitowy, który zajmie BAR1. Po takim zajęciu nie pozostaje kolejny niezależny BAR w tym nagłówku.
6. Reguła dwóch slotów dotyczy BAR pamięciowego 64-bitowego. Nie wolno stosować jej do BAR I/O ani do rejestrów okien mostka.
7. Nie wolno wyznaczać rozmiaru przez zapis all-ones do rejestru. W VGK pozostaje zakaz modyfikowania konfiguracji urządzenia na etapie read-only.

#### 9.16.6. Znaczenie BarIndex w UEFI

UEFI 2.10 określa, że `BarIndex` jest logicznym numerem BAR w standardowym nagłówku PCI, zaczynającym się od pierwszego BAR-u. Nie jest to przesunięcie bajtowe w przestrzeni konfiguracji, ponieważ położenie rejestrów zależy od układu i kombinacji BAR 32-/64-bitowych. Parametr ma ogólny zakres 0..5, ale `GetBarAttributes()` może zwrócić `EFI_UNSUPPORTED`, gdy indeks nie jest prawidłowy dla danego kontrolera.

Dla przyszłej implementacji VGK należy zatem przekazywać wyłącznie indeks początku rozpoznanego, niezależnego BAR-u. Indeks kontynuacji, indeks poza liczbą BAR-ów danego typu nagłówka oraz indeksy zwykłych BAR-ów dla typu 2 nie mogą być traktowane jako prawidłowe zasoby. Sam zakres 0..5 w deklaracji UEFI nie zastępuje walidacji typu nagłówka.

#### 9.16.7. Wymagania dla przyszłych testów

Testy jednostkowe i testy z atrapą firmware powinny obejmować co najmniej:
- typ 0 z sześcioma niezależnymi slotami 32-bitowymi;
- typ 0 z BAR 64-bitowym na BAR0, BAR2 i BAR4;
- typ 0 z BAR4 64-bitowym i prawidłową kontynuacją BAR5;
- typ 0 z błędną deklaracją 64-bitowego BAR5 bez dostępnego slotu kontynuacji;
- typ 1 z dwoma BAR-ami 32-bitowymi;
- typ 1 z BAR0 64-bitowym, gdzie BAR1 jest wyłącznie kontynuacją;
- typ 1 z próbą użycia indeksów 2–5 — odrzucenie bez wywołania usługi;
- typ 2 z rejestrem CardBus Socket/ExCA pod offsetem 0x10 — brak klasyfikacji jako zwykły BAR;
- typ 2 z oknami Base/Limit — brak klasyfikacji jako BAR;
- nieznany typ nagłówka — bezpieczne pominięcie zasobów BAR;
- poprawne przekazanie do `GetBarAttributes()` indeksu bazowego BAR 64-bitowego;
- brak wywołania `GetBarAttributes()` dla slotu kontynuacji;
- `EFI_UNSUPPORTED` dla indeksu nieobsługiwanego przez firmware;
- brak odczytów poza właściwym zakresem nagłówka i brak zapisów do konfiguracji PCI.

Testy atrap potwierdzą reguły parsera i selekcji indeksów, ale nie dowiodą zachowania wszystkich firmware. Weryfikacja rzeczywistych mostków i urządzeń pozostaje osobnym zadaniem sprzętowym.

#### 9.16.8. Status i decyzja

- Potwierdzono sześć slotów BAR dla typu 0 oraz dwa sloty BAR dla typu 1.
- Potwierdzono, że pola od offsetu 0x18 w typie 1 są rejestrami mostka i okien zasobów, a nie BAR2–BAR5.
- Potwierdzono, że nagłówek typu 2 używa offsetu 0x10 jako CardBus Socket/ExCA Base Address i ma własne pola okien CardBus.
- Potwierdzono, że BAR pamięciowy 64-bitowy zajmuje dwa sąsiednie sloty, a drugi slot jest kontynuacją.
- Potwierdzono, że UEFI `BarIndex` jest indeksem logicznym, a nie offsetem konfiguracji, i że zakres 0..5 nie gwarantuje istnienia wszystkich indeksów dla danego urządzenia.
- Nie rozstrzygnięto przez standardowy opis UEFI, czy i w jaki sposób implementacje firmware mapują specjalny rejestr typu 2 do `GetBarAttributes()`. VGK nie będzie tego zakładać.
- Aktualny kod VGK nie implementuje odczytu BAR; w tej sekcji nie zmieniono kodu, ABI, testów ani zachowania startowego.

**Decyzja audytowa:** przyszły enumerator BAR musi najpierw sklasyfikować typ nagłówka, następnie iterować wyłącznie po slotach BAR właściwych dla tego typu i jawnie pomijać sloty kontynuacji BAR 64-bit. Typ 2 pozostaje poza zwykłą ścieżką BAR do czasu osobnego, jednoznacznego kontraktu CardBus. Żaden niepewny wpis nie może zostać opublikowany jako zasób gotowy do mapowania.

**Źródła wykorzystane w sekcji 9.16:**
- UEFI Specification 2.10, rozdział 14 — definicja logicznego `BarIndex` i `GetBarAttributes()`: https://uefi.org/specs/UEFI/2.10/14_Protocols_PCI_Bus_Support.html
- Linux `pci_regs.h` — definicje typów nagłówków, liczby i ograniczeń slotów BAR oraz pól nagłówka CardBus: https://github.com/torvalds/linux/blob/master/include/uapi/linux/pci_regs.h
- OSDev PCI — układy nagłówków typów 0, 1 i 2 oraz reguła BAR 64-bit zajmującego dwa sloty: https://wiki.osdev.org/PCI
- Texas Instruments PCI1520-EP, opis rejestru CardBus Socket/ExCA Base-Address pod offsetem 0x10: https://www.ti.com/lit/ds/symlink/pci1520-ep.pdf