# Rejestr dokumentów nadrzędnych i zasad pracy VGK

**Cel:** jedno stałe miejsce wskazujące dokumenty rządzące projektem VGK. Przed każdą pracą techniczną należy zacząć od tego rejestru, a następnie odczytać dokument głównych założeń wskazany poniżej.

## 1. Dokument główny — kanoniczne miejsce

**Tytuł:** „Główne założenia systemowe VGK”  
**Kanoniczna ścieżka:** `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md`  
**Branch zawierający aktualną wersję:** `docs/governance-document-registry`  
**Pull request:** #103 — Draft, otwarty, niescalony.

Plik pod kanoniczną ścieżką został uporządkowany na podstawie dostępnych zapisów wcześniejszych rozmów i dokumentacji. Jest stałym punktem odniesienia do dalszej pracy. Zawiera odzyskane ustalenia, rozdziela treści potwierdzone od niepewnej numeracji i jawnie oznacza braki w oryginalnym brzmieniu.

Nie należy przy każdej sesji ponownie rozpoczynać poszukiwania dokumentu od zera. Nowe informacje dopisujemy do tego jednego pliku, podając źródło, datę, status i numer tylko wtedy, gdy jest potwierdzony.

Dokument nie udaje dosłownej kopii pierwotnego wykazu tam, gdzie jego tekst nie zachował się. Nie wolno dopowiadać brakujących punktów ani uznawać propozycji asystenta za decyzje właściciela.

## 2. Zasady nadrzędności

- „Główne założenia systemowe VGK” są nadrzędne wobec dokumentacji technicznej, implementacji, aktualizacji i wydań.
- Zwykłe procesy, aplikacje, IOS ani mechanizmy aktualizacji nie mogą samodzielnie zmieniać, usuwać ani obchodzić założeń.
- Każda zmiana systemu wymaga kontroli zgodności z dokumentem.
- Brak tekstu wymagania lub dowodu zgodności oznacza, że nie wolno deklarować pełnej zgodności.
- Właściciel projektu zatwierdza zmiany dokumentu i decyzje dotyczące projektu.
- Prace w repozytorium prowadzić przez branch i pull request. Nie scalać PR ani nie zmieniać `main` bez wyraźnej zgody właściciela.

## 3. Dokumenty powiązane — nie są zamiennikami dokumentu głównego

| Dokument | Lokalizacja / stan | Rola |
|---|---|---|
| Główne założenia systemowe VGK | `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md`, branch `docs/governance-document-registry`, PR #103 | Kanoniczny punkt odniesienia i miejsce dalszego uzupełniania. |
| Wstępny szkic 10 zasad | wcześniejsza wersja w PR #80, branch `design/main-system-principles` | Historyczny szkic; nie zastępuje uporządkowanego dokumentu głównego. |
| Wymagania użytkowe VGK | `docs/WYMAGANIA_UZYTKOWE_VGK.md`, branch `feature/vgk-product-foundation` | Wymagania funkcjonalne i użytkowe; nie jest dokumentem nadrzędnym. |
| Polityka nadrzędności | Jej pełne wytyczne zostały włączone do rozdziału 11 pliku `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` na branchu `docs/governance-document-registry`. Źródłowy PR #89 (branch `governance/foundational-assumptions-update-policy`) pozostaje Draft, otwarty i niescalony. | Procedura kontroli zmian; rozdział 11 dokumentu głównego jest bieżącym miejscem odczytu wytycznych w tej gałęzi. Włączenie treści nie oznacza wdrożenia automatycznych zabezpieczeń. |
| Test IOS | `docs/INTELIGENTNY_OPIEKUN_TEST_DWÓCH_PYTAŃ.md`, branch `docs/intelligent-guardian-two-question-test` | Szczegółowa dokumentacja testu pierwszego uruchomienia. |

## 4. Procedura przed pracą nad VGK

1. Odczytać ten rejestr.
2. Odczytać `docs/GLÓWNE_ZAŁOŻENIA_SYSTEMOWE.md` z aktualnej gałęzi roboczej.
3. Odczytać rozdział 11 dokumentu głównego, zawierający politykę nadrzędności, jeśli zakres zmiany jej dotyczy.
4. W opisie PR wskazać wersję dokumentu i konkretne założenia, które sprawdzono.
5. Jeżeli treść odpowiedniego założenia jest niepełna lub niepewna, jawnie to odnotować i nie deklarować pełnej zgodności.
6. Rozdzielać zatwierdzenie wymagania od jego implementacji, integracji, testów i potwierdzenia na sprzęcie.
7. Nie scalać PR bez wyraźnej zgody właściciela.

## 5. Odrębny strumień pakietów wymagań

Pakiety wymagań systemowych, w tym numeracje 2.xxx i 10.xxx, są odrębną warstwą dokumentacji. Uzgodniony format pakietu to 10 punktów systemowych po 20 wymagań szczegółowych, łącznie 200 wymagań, zatwierdzanych jedną decyzją.

Zatwierdzenie pakietu oznacza zamknięcie etapu specyfikacji. Nie oznacza automatycznie implementacji, integracji, testów ani weryfikacji bezpieczeństwa. Numeracji pakietów nie wolno przenosić do głównego dokumentu założeń bez potwierdzenia źródła i decyzji właściciela.

## 6. Zasada utrzymania jednego źródła

Nie tworzyć kolejnych niezależnych kopii dokumentu głównego. Wszelkie nowe odzyskane ustalenia dopisywać do kanonicznego pliku wskazanego w sekcji 1, zachowując pochodzenie i status informacji. Pozostałe dokumenty i README mają odsyłać do tej lokalizacji.

**Stan:** uporządkowany dokument główny znajduje się w PR #103 na branchu `docs/governance-document-registry`. PR pozostaje Draft i niescalony; gałąź `main` nie została zmieniona.
