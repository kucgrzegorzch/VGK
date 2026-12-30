# Rejestr dokumentów nadrzędnych i zasad pracy VGK

**Cel:** jedno stałe miejsce wskazujące dokumenty rządzące projektem VGK. Przed każdą pracą techniczną należy zacząć od tego rejestru, zamiast ponownie szukać dokumentów po repozytorium i historii rozmów.

## 1. Dokument nadrzędny — stan odzyskiwania pełnej treści

**Tytuł:** „Główne założenia systemowe VGK”  
**Docelowa ścieżka kanoniczna:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md`

Ważne: plik pod powyższą ścieżką, obecnie znajdujący się na branchu `design/main-system-principles` w PR #80, **nie jest pełną, rozbudowaną wersją dokumentu**. Jest to wstępna propozycja z 22 listopada 2026 r., obejmująca 5 sekcji i 10 ogólnych zasad (49 linii; blob SHA `a7d3d048c31e2e524bba92504261bf2e8e9466f9`). Nie wolno przedstawiać jej jako kompletnego wykazu zatwierdzonych wymagań.

### Wynik pełnego przeglądu repozytorium — 30 grudnia 2026 r.

Przejrzano drzewa plików wszystkich 100 gałęzi repozytorium VGK oraz wykaz 100 pull requestów. Przeszukano również indeks kodu i zgłoszenia repozytorium pod kątem nazwy dokumentu, wariantów tytułu, identyfikatora `VGK-CHARTER.md`, charakterystycznych zapisów i adresu strony. Nie odnaleziono pełnego oryginału ani alternatywnej kompletnej kopii. Plik `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` występuje jako 10-punktowy szkic wyłącznie w gałęzi PR #80.

Wobec braku oryginału przygotowano na gałęzi `docs/governance-document-registry` roboczy plik `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md`. Jest to **wersja odtworzona i niekompletna**, zawierająca wyłącznie potwierdzone informacje oraz jawny wykaz luk. Nie jest oryginałem, nie zamyka odzyskiwania i nie może być uznana za kompletny dokument nadrzędny. Zapisano ją w PR #103; PR pozostaje Draft i niescalony.

### Potwierdzone decyzje dotyczące pierwotnych punktów

- 23 listopada 2026 r. użytkownik ustanowił dokument jako **tylko do odczytu**: aktualizacja nie może zmieniać żadnego punktu; wszystkie aktualizacje systemu muszą być podporządkowane tym założeniom. Bez zgodności użytkownik nie podpisze zmiany, a asystent nie powinien jej rekomendować.
- Punkt 18: obowiązkowy wewnętrzny test IOS przy pierwszym uruchomieniu VGK; VGK wymusza odpowiedzi AI na dwa pytania, których treść pozostaje ukryta; użytkownik widzi wyłącznie komunikat „Test sztucznej inteligencji”; pulpit jest udostępniany dopiero po pozytywnym wyniku, a testu nie można pominąć.
- 25 listopada 2026 r. użytkownik potwierdził, że punkty 1–59 były wcześniej uzgodnione. Nie odzyskano jednak ich pełnego literalnego brzmienia ani kolejności.
- Punkt 60 — **„Ochrona przed nieautoryzowanym kopiowaniem składników systemu”** — zatwierdzony przez użytkownika 25 listopada 2026 r.
- Punkt 61 — **„Ochrona oficjalnych wydań VGK”** — zatwierdzony przez użytkownika 25 listopada 2026 r.
- Po zatwierdzeniu punktu 61 rozpoczęto opracowywanie punktu 62. Numery punktów dokumentu nie są numerami PR GitHub.
- Potwierdzona ogólna reguła bezpieczeństwa: „Nie przyspieszamy kosztem bezpieczeństwa. Każda zmiana musi mieć uzasadnienie, testy i ocenę ryzyka.”

### Granice odzyskanej treści

Historia wcześniejszych rozmów zawiera zapisy, w których punkty 1–59 określano jako wcześniej uzgodnione, punkt 60 i 61 jako zatwierdzone, a kolejne wymagania rozwijano i zatwierdzano w rozmowach, w tym w numeracji `2.xxx` i pakietach.

Jednocześnie istnieje wcześniejsze zastrzeżenie, że jedna kompletna wersja dokumentu mogła nigdy nie zostać w całości uzgodniona ani złożona w jeden plik. Dlatego sam zapis zakresów i statusów nie dowodzi, że mamy kompletny i wierny tekst wszystkich punktów.

Nie udało się odzyskać dokładnego tekstu punktów 1–17 ani 19–59 ani potwierdzić ich kolejności i statusu poza powyższymi zapisami. Nie odzyskano również kompletnej treści późniejszych wymagań `2.xxx`. Ta luka musi pozostać jawna; nie wolno jej wypełniać domysłami ani tworzyć pozornie zatwierdzonych punktów.

**Pełny, wierny tekst rozbudowanej listy nie został dotąd odnaleziony w repozytorium.** Nie wolno odtwarzać go z samych skrótów pamięci, dopowiadać brakujących punktów ani zastępować go dokumentem wymagań użytkowych. Do czasu odzyskania pełnej treści dokument nadrzędny ma status: *wymaga odtworzenia i weryfikacji przed uznaniem pliku kanonicznego za kompletny*.

Po odzyskaniu pełnego tekstu należy umieścić go pod docelową ścieżką kanoniczną, zachowując historię i sprawdzając zgodność z dotychczasową propozycją. Wszelkie kopie lub skróty muszą wskazywać tę samą wersję i nie mogą być niezależnymi, rozbieżnymi źródłami prawdy.

## 2. Dokumenty powiązane — nie są zamiennikami dokumentu nadrzędnego

| Dokument | Lokalizacja / stan | Rola |
|---|---|---|
| Wstępna propozycja 10 zasad | `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md`, branch `design/main-system-principles`, PR #80 (Draft, niescalony) | Wstępny szkic; nie zawiera pełnej listy punktów i późniejszych wymagań. |
| Wymagania użytkowe VGK | `docs/WYMAGANIA_UZYTKOWE_VGK.md`, branch `feature/vgk-product-foundation` | Wymagania funkcjonalne i użytkowe systemu; nie jest dokumentem nadrzędnym. |
| Polityka nadrzędności | `docs/governance/foundational-assumptions-update-policy.md`, branch `governance/foundational-assumptions-update-policy`, PR #89 (Draft, niescalony) | Określa obowiązkową kontrolę zgodności, dwa zatwierdzenia i zasady odmowy; nie zawiera pełnego wykazu założeń. |

## 3. Obowiązkowa procedura przed pracą nad VGK

1. Odczytać ten rejestr.
2. Odczytać pełny dokument „Główne założenia systemowe VGK” z docelowej ścieżki kanonicznej i sprawdzić, czy jest to zweryfikowana, kompletna wersja, a nie wstępny szkic.
3. Odczytać politykę nadrzędności i zastosować ją do zakresu zmiany.
4. Sprawdzić zmianę względem wszystkich mających zastosowanie punktów pełnego dokumentu; odnotować numery punktów i uzasadnienie zgodności.
5. Jeżeli pełna treść dokumentu nie jest dostępna albo jej kompletność jest niepewna, **nie deklarować pełnej zgodności**. Wstrzymać decyzję wymagającą takiej deklaracji i najpierw odzyskać/zweryfikować treść.
6. Prowadzić prace na osobnym branchu i w PR. Nie scalać PR ani nie zmieniać `main` bez wyraźnej zgody właściciela projektu.
7. W opisie PR wskazywać użyte wersje dokumentów i numery sprawdzonych punktów.

## 4. Reguła utrzymania rejestru

Każde dodanie, przeniesienie lub zastąpienie dokumentu nadrzędnego wymaga aktualizacji tego rejestru i odnośnika w głównym `README.md`. Nie tworzyć kolejnych kopii pełnego dokumentu w różnych katalogach. Jedna wersja kanoniczna, a pozostałe miejsca mają zawierać wyłącznie odnośniki do niej.

**Stan na 30 grudnia 2026 r.:** pełny oryginał nie został odzyskany mimo przeglądu 100 gałęzi repozytorium. W PR #103 znajduje się robocza, niekompletna wersja odtworzona; nie jest ona uznana za pełny dokument.

## 5. Odrębny rejestr pakietów wymagań VGK — nie utożsamiać z założeniami nadrzędnymi

W projekcie występuje także osobny strumień zatwierdzania wymagań systemowych w pakietach. Obowiązujący format pracy, potwierdzony przez użytkownika, to 10 punktów systemowych po 20 wymagań szczegółowych (łącznie 200 wymagań) i jedna decyzja zatwierdzająca pakiet. Zatwierdzenie systemowe oznacza zamknięcie etapu specyfikacji pakietu; **nie oznacza implementacji, integracji, testów ani weryfikacji bezpieczeństwa**.

Tych pakietów — w tym numeracji `2.xxx` i późniejszych serii — **nie wolno automatycznie utożsamiać z pierwotnymi punktami 1–61 dokumentu „Główne założenia systemowe VGK”** ani dopisywać do niego bez sprawdzenia źródła, kolejności, treści i decyzji użytkownika. Są to powiązane, ale odrębne warstwy dokumentacji.

Wcześniejsza historia rozmów zawiera wiele zakresów pakietów zatwierdzonych systemowo, ale nie udało się potwierdzić jednego kompletnego, kanonicznego pliku katalogującego wszystkie pakiety. Nie tworzyć fikcyjnego katalogu z lukami uzupełnionymi domysłami. Do odzyskania katalogu należy wykorzystywać zapisane rozmowy i zachować rozdział: *zatwierdzone systemowo* kontra *wdrożone i przetestowane*.

**Priorytet projektu z 28 grudnia 2026 r.:** przerwać powtarzanie kolejnych dziedzin i pakietów. Skupić pracę na ukończeniu, zbudowaniu, przetestowaniu i udostępnieniu pobieralnego systemu VGK; brakujące dziedziny i wymagania uzupełniać późniejszymi aktualizacjami. Nie rozpoczynać kolejnych pakietów dziedzin bez wyraźnej zmiany decyzji użytkownika.
