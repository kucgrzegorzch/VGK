# Inteligentny Opiekun Systemu (IOS) — zarządzanie i wykonywanie operacji VGK

## Status i cel

Ten dokument ustanawia wymagania architektoniczne dla funkcji rozmowy z Inteligentnym Opiekunem Systemu (IOS). IOS ma być asystentem obsługi, diagnostyki, konfiguracji i utrzymania VGK, a nie wyłącznie interfejsem informacyjnym.

Dokument jest kontraktem projektowym. Samo jego dodanie do repozytorium nie oznacza, że opisane funkcje są już zaimplementowane, aktywne lub przetestowane. Każda funkcja musi otrzymać osobny stan: zaprojektowana, zaimplementowana, sprawdzona automatycznie, sprawdzona w emulatorze i sprawdzona na sprzęcie.

## 1. Zakres rozmowy

Rozmowa z IOS służy do obsługi VGK i jego urządzeń. Obejmuje w szczególności:
- odczytywanie i objaśnianie ustawień systemowych;
- wykonywanie poleceń dotyczących konfiguracji;
- zaporę sieciową i ustawienia sieci;
- kopie zapasowe i odtwarzanie;
- aktualizacje i zarządzanie wydaniami;
- wykrywanie usterek, diagnostykę i bezpieczne naprawy;
- urządzenia, sterowniki, pamięć masową i stan sprzętu.

IOS nie jest ogólnym kanałem rozmów niezwiązanych z obsługą VGK. Nie prowadzi rozmów filozoficznych. Gdy polecenie jest niejasne, niekompletne lub może oznaczać kilka różnych działań, IOS ma zadać jednoznaczne pytanie zamiast zgadywać.

## 2. Zasada jednego źródła konfiguracji

1. Ustawienia zmieniane przez IOS i ustawienia zmieniane ręcznie przez użytkownika muszą korzystać z tego samego, autorytatywnego mechanizmu konfiguracji VGK.
2. IOS nie może utrzymywać własnej, równoległej kopii ustawień, która rozchodziłaby się ze stanem systemu.
3. Zmiana jest uznana za wykonaną dopiero po przyjęciu jej przez właściwy podsystem i odczytaniu potwierdzonego stanu.
4. Panel ustawień ma pokazywać rzeczywisty stan, źródło zmiany (użytkownik, IOS, aktualizacja lub polityka systemowa), czas oraz wynik operacji.
5. Zmiany z panelu użytkownika muszą być widoczne dla IOS po odczytaniu aktualnego stanu; zmiany IOS muszą być widoczne w panelu bez ręcznego odświeżania lub z jasno określonym odświeżeniem.
6. Przy błędzie podsystemu IOS nie może informować, że operacja zakończyła się powodzeniem.
7. Konfiguracja powinna mieć wersjonowanie lub identyfikatory transakcji, aby wykrywać konflikty równoczesnych zmian.

## 3. Architektura uprawnień i wykonania

IOS nie otrzymuje bezpośredniego, nieograniczonego dostępu do jądra ani do wszystkich ustawień. Polecenia przechodzą przez kontrolowany pośredniczący mechanizm wykonywania operacji (Broker Operacji Systemowych).

Wymagany przepływ:
1. IOS rozpoznaje zamiar użytkownika i tworzy ustrukturyzowany wniosek o operację.
2. Broker sprawdza składnię, zakres, uprawnienia, bieżący stan, politykę bezpieczeństwa i wymagane potwierdzenia.
3. Właściwy podsystem VGK wykonuje dozwoloną operację.
4. Broker odczytuje stan po wykonaniu, weryfikuje rezultat i zapisuje zdarzenie.
5. IOS przekazuje użytkownikowi wynik oparty na potwierdzeniu podsystemu.
6. Panel ustawień prezentuje ten sam stan, który zwrócił podsystem.

Warstwa językowa IOS nie może sama omijać kontroli dostępu ani wykonywać dowolnych poleceń powłoki. Nie wolno przekazywać modelowi językowemu kluczy, haseł ani nieograniczonego tokenu administratora. Uprawnienia muszą być krótkotrwałe, ograniczone do konkretnej operacji i weryfikowane po stronie VGK.

## 4. Klasy operacji i potwierdzanie

- **Odczyt i diagnostyka:** dozwolone w zakresie uprawnień użytkownika; działania wrażliwe wymagają odpowiedniej kontroli dostępu.
- **Zmiany odwracalne o niskim ryzyku:** mogą być wykonywane na wyraźne polecenie użytkownika, jeśli zakres jest jednoznaczny i polityka na to pozwala.
- **Zmiany wpływające na łączność lub dostęp:** IOS ma wyjaśnić zakres i możliwe skutki; wymagane potwierdzenie, jeśli użytkownik może utracić połączenie lub dostęp.
- **Usuwanie, nadpisywanie, formatowanie, przywracanie i inne operacje destrukcyjne:** wymagają wyraźnego potwierdzenia bezpośrednio przed wykonaniem.
- **Zmiany zabezpieczeń, kluczy zaufania, mechanizmu uruchamiania, jądra i uprawnień:** wymagają silnej autoryzacji właściciela/administratora zgodnie z polityką VGK.
- **Operacje zabronione przez politykę bezpieczeństwa:** nie mogą zostać wykonane nawet na prośbę IOS; IOS ma wyjaśnić odmowę.

Potwierdzenie musi opisywać konkretny cel, zakres i istotne skutki, a nie być ogólnym pytaniem „Czy kontynuować?”.

## 5. Przykład: blokowanie adresu IP w zaporze

Dla polecenia w rodzaju „Zablokuj adres IP 192.0.2.25” IOS ma:
1. Rozpoznać adres i sprawdzić poprawność składni IPv4 lub IPv6.
2. Ustalić zakres reguły zgodnie z możliwościami zapory (kierunek, protokół, zakres adresów i trwałość), nie dopowiadając nieokreślonych parametrów w sposób ryzykowny.
3. Sprawdzić, czy reguła już istnieje i czy nie koliduje z regułą nadrzędną.
4. Przed zmianą mogącą odciąć bieżące połączenie administracyjne ostrzec użytkownika i uzyskać potwierdzenie.
5. Zlecić zmianę podsystemowi zapory przez Broker Operacji Systemowych.
6. Odczytać regułę z zapory i potwierdzić rzeczywisty stan.
7. Zapisać zdarzenie oraz pokazać regułę w panelu „Ustawienia → Bezpieczeństwo → Zapora”.
8. Udostępnić bezpieczną możliwość usunięcia reguły lub cofnięcia zmiany, o ile nie narusza to polityki bezpieczeństwa.

Przykładowy adres dokumentacyjny nie jest adresem do blokowania w testach produkcyjnych. Testy muszą korzystać z kontrolowanego środowiska.

## 6. Przykład: kopia zapasowa na dysku zewnętrznym

Na polecenie „Wykonaj kopię zapasową” IOS może poprosić o podłączenie zewnętrznego nośnika. Po jego wykryciu ma:
1. Zidentyfikować urządzenie i przedstawić użytkownikowi jego nazwę, pojemność oraz dostępne miejsce.
2. Sprawdzić, czy nośnik jest obsługiwany, dostępny i nie wykazuje błędów, które uniemożliwiałyby bezpieczny zapis.
3. Ustalić zakres kopii (system, ustawienia, dane użytkownika lub pełny zestaw) i oszacować wymagane miejsce.
4. Nie formatować nośnika, nie usuwać plików i nie nadpisywać istniejących kopii bez osobnego, jednoznacznego potwierdzenia.
5. Chronić kopię przed nieuprawnionym dostępem; używać szyfrowania zgodnego z polityką VGK i bezpiecznie obsługiwać klucze.
6. Wykonać kopię w sposób odporny na przerwanie, zapisać manifest zawartości i wynik operacji.
7. Zweryfikować kopię przez kontrolę integralności; tam, gdzie to możliwe, przeprowadzić testowy odczyt.
8. Poinformować o wyniku, zakresie, lokalizacji, czasie, ewentualnych pominięciach i błędach.
9. Udostępnić kopię w panelu zarządzania kopiami zapasowymi i umożliwić bezpieczne odtworzenie po potwierdzeniu zakresu oraz skutków.

Samo wykrycie dysku nie jest zgodą na jego formatowanie ani nadpisanie. Jeżeli nie ma wystarczającego miejsca, IOS ma zgłosić problem i zaproponować bezpieczne rozwiązanie, a nie usuwać dane samodzielnie.

## 7. Aktywny nadzór i konserwacja

IOS jest także aktywnym opiekunem technicznym:
- automatycznie monitoruje stan systemu, podsystemów, pamięci masowej, temperatur i dostępnych wskaźników sprzętowych;
- wykrywa anomalie i tworzy raporty diagnostyczne;
- informuje o problemach oraz proponuje działania naprawcze;
- może wykonywać bezpieczne, odwracalne czynności konserwacyjne tylko w granicach jawnie zatwierdzonej polityki;
- nie usuwa dokumentów, zdjęć, danych użytkownika, plików aplikacji ani nieznanych plików w ramach ogólnego „sprzątania”;
- przed naprawą mogącą zmienić dane, przerwać pracę lub zmienić konfigurację uzyskuje wymagane potwierdzenie;
- nie wykonuje samodzielnie zmian w mechanizmach bezpieczeństwa, kluczach zaufania ani zabezpieczeniach właściciela.

Domyślnie monitoring jest nieinwazyjny i tylko do odczytu. Automatyczne działania konserwacyjne muszą mieć jawny zakres, harmonogram, warunki przerwania i dziennik.

## 8. Dziennik audytowy i możliwość cofnięcia

Każda operacja IOS oraz każda automatyczna czynność konserwacyjna otrzymuje wpis zawierający co najmniej:
- identyfikator operacji;
- czas i podsystem;
- inicjatora (użytkownik, IOS, harmonogram lub polityka);
- opis zamiaru i zatwierdzonego zakresu;
- wynik oraz potwierdzony stan po operacji;
- wymagane i uzyskane potwierdzenia;
- informację o błędach i ewentualnym cofnięciu.

Dziennik ma być chroniony przed nieuprawnioną modyfikacją, dostępny dla użytkownika i pozbawiony zbędnych treści rozmów oraz sekretów. Należy zapisywać wynik operacji, nie pełną historię rozmowy, jeśli nie jest to konieczne.

Dla zmian odwracalnych VGK powinien udostępniać procedurę cofnięcia. Cofnięcie także jest nową, rejestrowaną operacją i podlega kontroli uprawnień.

## 9. Niezawodność, przerwanie i błędy

- Operacje wieloetapowe muszą mieć jawne stany: przygotowanie, oczekiwanie na potwierdzenie, wykonywanie, weryfikacja, zakończenie lub błąd.
- Przerwanie zasilania, odłączenie nośnika lub awaria podsystemu nie mogą być przedstawiane jako sukces.
- Operacje zapisu powinny być odporne na przerwanie i umożliwiać bezpieczne wznowienie albo wycofanie.
- Po niejednoznacznym wyniku IOS ma odczytać stan podsystemu przed ponowną próbą, aby uniknąć podwójnego wykonania.
- Brak łączności z usługą językową nie może pozbawiać użytkownika dostępu do zwykłych ustawień ani lokalnych mechanizmów odzyskiwania.
- Krytyczne funkcje bezpieczeństwa, zapory, kopii i odzyskiwania muszą mieć kontrolowane interfejsy systemowe; nie mogą zależeć wyłącznie od dostępności zewnętrznego modelu.

## 10. Prywatność i granice danych

IOS ma korzystać wyłącznie z danych potrzebnych do wykonania polecenia. Dane zdrowotne, prywatne pliki, hasła, klucze, tokeny i treści osobiste nie mogą być wysyłane do usługi zewnętrznej bez odrębnej, świadomej podstawy i odpowiedniej zgody. Sekrety pozostają w chronionych magazynach VGK i nie są ujawniane warstwie językowej.

## 11. Integracja z interfejsem

Interfejs IOS zachowuje zatwierdzony wygląd i przyciski. Funkcja rozmowy ma umożliwiać:
- wydawanie poleceń językiem naturalnym;
- podgląd planowanej operacji i wymaganych potwierdzeń;
- obserwowanie postępu;
- otrzymanie wyniku potwierdzonego przez system;
- przejście do odpowiadającego panelu ustawień lub dziennika;
- sprawdzenie i cofnięcie zmian, jeśli jest to dozwolone.

Nie wolno pokazywać fikcyjnego statusu „wykonano”. Status powodzenia może pojawić się dopiero po potwierdzeniu przez podsystem.

## 12. Wymagane testy akceptacyjne

1. Zmiana ustawienia przez IOS jest widoczna w panelu ustawień i po ponownym odczycie stanu.
2. Zmiana ustawienia ręcznie przez użytkownika jest widoczna dla IOS.
3. Błąd podsystemu powoduje komunikat o niepowodzeniu, a nie o sukcesie.
4. Polecenie blokowania IP tworzy poprawną regułę, którą można odczytać z zapory i zobaczyć w panelu.
5. Próba zablokowania połączenia administracyjnego wywołuje wymagane ostrzeżenie i potwierdzenie.
6. Kopia zapasowa nie formatuje ani nie nadpisuje nośnika bez osobnego potwierdzenia.
7. Kopia jest sprawdzana pod kątem integralności, a przerwanie nie jest zgłaszane jako sukces.
8. Każda operacja jest widoczna w dzienniku i zawiera wynik potwierdzony przez podsystem.
9. Nieuprawnione polecenie jest odrzucane przez Broker niezależnie od treści wygenerowanej przez IOS.
10. Niedostępność usługi językowej nie blokuje lokalnych ustawień, zapory ani odzyskiwania.
11. Automatyczna konserwacja nie usuwa danych użytkownika i respektuje zakres zatwierdzonej polityki.
12. Próba zmiany kluczy zaufania lub zabezpieczeń bez wymaganej autoryzacji jest odrzucana.

## 13. Kolejność implementacji

1. Zdefiniować wersjonowany interfejs Brokera Operacji Systemowych i model uprawnień.
2. Zbudować wspólną usługę konfiguracji i powiadamiania o zmianach dla panelu oraz IOS.
3. Dodać dziennik audytowy i potwierdzanie wyników.
4. Zintegrować odczyt ustawień i bezpieczne, odwracalne zmiany.
5. Zintegrować zaporę z walidacją reguł i ochroną przed odcięciem dostępu.
6. Zintegrować kopie zapasowe, wykrywanie nośników, szyfrowanie i weryfikację.
7. Dodać monitoring oraz ograniczoną konserwację według polityki.
8. Dodać obsługę błędów, przerwania, wznowienia i cofania.
9. Przeprowadzić testy akceptacyjne, bezpieczeństwa i sprzętowe przed oznaczeniem funkcji jako gotowej.

## Zasada nadrzędna

**IOS może działać w imieniu użytkownika, ale nie poza kontrolą użytkownika i systemu. Każda jego czynność musi przechodzić przez autoryzowane mechanizmy VGK, pozostawiać widoczny ślad i odzwierciedlać rzeczywisty stan systemu.**
