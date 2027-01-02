# Kontrakt bezpiecznego, tylko-odczytowego przechodzenia przez mostki PCI

**Status:** projekt kontraktu; bez implementacji i bez aktywowania urządzeń.  
**Branch:** `design/pci-bridge-readonly-traversal`.  
**Baza:** końcowy commit PR #108 (`74079e7ea4d5cb6805977d37b710f4c87b752a6d`).  
**Zależność:** PR #108, który sam jest oparty na PR #107.  
**Cel:** określić ograniczony algorytm wykrywania magistral dostępnych za mostkami PCI-PCI, zanim zostanie dodany kod.

## 1. Stan wyjściowy

Obecny skaner `vgk_pci_scan_bus_mech1` bada jedną wskazaną magistralę. Funkcje 1–7 urządzenia sprawdza tylko wtedy, gdy funkcja 0 ma ustawiony bit wielofunkcyjności. Mostki są zapisywane jako wykryte funkcje, ale nie są przechodzone. Odczyt Mechanism 1 obsługuje segment 0 i standardową przestrzeń konfiguracyjną do 256 bajtów.

Nie wolno traktować dotychczasowego sukcesu QEMU jako dowodu działania na fizycznych chipsetach ani jako zgody na rozszerzenie skanowania w zwykłej ścieżce startowej.

## 2. Zakres przyszłej implementacji

- Wyłącznie odczyt konfiguracji PCI; bez zapisu do żadnego rejestru.
- Wyłącznie segment 0 i backend Mechanism 1, dopóki osobny kontrakt nie wprowadzi PCIe ECAM.
- Rozpoczęcie od magistrali głównej przekazanej jawnie przez wywołującego.
- Rozpoznawanie wyłącznie mostka PCI-PCI typu 1 (class 0x06, subclass 0x04).
- Odczyt rejestru numerów magistral mostka pod offsetem 0x18 (dword): primary, secondary i subordinate.
- Skanowanie magistrali secondary dopiero po walidacji wszystkich trzech numerów i zakresu mostka.
- Bez skanowania nieprzypisanych magistral, bez automatycznego przydzielania numerów magistral i bez zmiany konfiguracji mostków.

## 3. Walidacja mostka

Dla mostka znalezionego na magistrali P odczytane numery muszą spełniać:

1. primary == P;
2. secondary != 0;
3. secondary > primary;
4. subordinate >= secondary;
5. wszystkie numery mieszczą się w zakresie 0..255;
6. secondary nie może być już odwiedzoną magistralą ani tworzyć cyklu;
7. zakres [secondary, subordinate] nie może pozostawać w sprzeczności z zakresem nadrzędnego mostka ani z innym mostkiem na tym samym poziomie.

Niespełnienie warunku oznacza odnotowanie błędnej konfiguracji i oznaczenie wyniku całego przebiegu jako INCOMPLETE. Nie wolno próbować „naprawiać” konfiguracji przez zapis.

**Uwaga projektowa:** reguły relacji zakresów i nakładania zakresów wymagają testów na topologiach zagnieżdżonych oraz na błędnych konfiguracjach. Nie należy implementować ich jako nieudokumentowanych założeń.

## 4. Ograniczenia i zakończenie

- Tablica odwiedzonych magistral ma dokładnie 256 pozycji, indeksowanych numerem magistrali.
- Każda magistrala może zostać zeskanowana najwyżej raz.
- Kolejka zadań ma jawny limit 256 wpisów; przekroczenie limitu kończy przebieg jako CAPACITY/INCOMPLETE, nigdy nie może prowadzić do zapętlenia.
- Głębokość zagnieżdżenia jest ograniczona do maksymalnie 255 przejść; przekroczenie kończy przebieg jako INCOMPLETE.
- Błąd odczytu dowolnego rejestru potrzebnego do identyfikacji mostka lub jego numerów magistral oznacza INCOMPLETE.
- Wynik częściowy może zachować wcześniej znalezione urządzenia, ale nie może być przedstawiany jako kompletny.
- Nie wykonuje się skanowania poza zadeklarowanym zakresem subordinate mostka nadrzędnego.
- Skaner nie wykonuje hot-plug rescan, nie czeka na urządzenia i nie uruchamia sterowników.

## 5. BSP, przerwania i współbieżność

Obecne ograniczenia transportu pozostają bez zmian: wywołanie tylko na BSP, przy spełnionym warunku IF=0 i z wymaganym callbackiem serializacji transakcji. Ten kontrakt nie ustanawia synchronizacji SMP ani współbieżnego dostępu do mechanizmu CF8/CFC. Nie wolno rozszerzać wywołań na AP.

## 6. Wymagane testy przed implementacją uznaną za gotową

Testy hostowe z fałszywym transportem muszą pokryć co najmniej:

- mostek poprawny i pojedynczy;
- dwa poziomy mostków;
- wiele mostków rodzeństwa z rozłącznymi zakresami;
- primary niezgodny z magistralą, na której znaleziono mostek;
- secondary równe zero lub primary;
- subordinate mniejsze niż secondary;
- zakres wykraczający poza zakres mostka nadrzędnego;
- cykl / ponowne odwiedzenie magistrali;
- nakładające się zakresy rodzeństwa;
- błąd odczytu rejestru 0x18;
- urządzenie klasy bridge, które nie jest mostkiem PCI-PCI;
- przepełnienie wyników i kolejki;
- brak mostka i brak dalszych magistral.

Test QEMU powinien użyć jawnie zdefiniowanej topologii z co najmniej jednym mostkiem, a CI ma sprawdzić dokładne urządzenia i magistrale oczekiwane w tej topologii. Samo wykrycie dowolnej liczby urządzeń nie wystarczy.

## 7. Kontrola zgodności z wymaganiami nadrzędnymi

| Obszar | Ocena |
|---|---|
| Punkty 1–59 | Powiązane technicznie są architektura własnego jądra x86-64, kontrolowany dostęp do urządzeń, ograniczenia zasobów, obsługa błędów i testowalność. Dokument nie zmienia treści ani statusu żadnego punktu. |
| Punkty 60–61 | Nie wprowadza kopiowania komponentów ani zmiany zasad oficjalnych wydań. |
| Punkty 62–64 | Nie zmienia rozruchu, integralności ani mechanizmów startowych. |
| Punkt 65 | Nie zmienia autoryzacji właściciela, odzyskiwania ani uprawnień. |
| Punkty 69–71 | Nie zmienia tożsamości, języka ani historii wydań. |
| Punkt 73 | Nie zmienia zasad aktualizacji ani cyklu wydawniczego. |
| Punkt 2.61 | Niniejszy dokument zapisuje kontrolę zgodności dla proponowanego kontraktu; implementacja będzie wymagała osobnej kontroli i testów. |

**Obszar dotknięty:** przyszły, tylko-odczytowy enumerator PCI i jego testy.  
**Obszary nietknięte:** zwykła ścieżka startowa, firmware UEFI, protokół startowy i ABI, pamięć i stronicowanie, APIC, DMA, sterowniki, IOS, UI, tożsamość projektu, własność i wydawanie systemu.

## 8. Kryterium gotowości

Ten dokument jest wyłącznie kontraktem projektowym. Nie oznacza, że przechodzenie przez mostki zostało zaimplementowane, przetestowane ani zatwierdzone. Kod może powstać dopiero po sprawdzeniu spójności zasad walidacji i przygotowaniu testów negatywnych. Każda implementacja musi pozostać w osobnym PR Draft, opartym na aktualnym łańcuchu PR #107 → #108, bez zmian w `main` i bez scalania bez zgody właściciela.
