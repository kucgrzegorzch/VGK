# Główne założenia systemowe VGK

**Status:** kanoniczny dokument roboczy — zebrane i uporządkowane ustalenia; część historycznej numeracji i dosłownego brzmienia pozostaje nieodzyskana.  
**Data uporządkowania:** 30 grudnia 2026 r.  
**Właściciel projektu:** Grzegorz Kuc

> Ten dokument jest stałym miejscem pracy z głównymi założeniami VGK. Zawiera ustalenia odzyskane z wcześniejszych rozmów i dokumentacji. Nie udaje dosłownej kopii pierwotnego dokumentu tam, gdzie nie zachował się jego tekst. Nie należy ponownie rozpoczynać poszukiwania od zera: dalsze ustalenia dopisujemy tutaj, z oznaczeniem źródła i statusu.

## 1. Rola i nadrzędność dokumentu

„Główne założenia systemowe VGK” są nadrzędnym punktem odniesienia dla projektowania, budowania, rozwijania, aktualizowania, testowania i wydawania VGK. Każda zmiana systemu musi być z nimi zgodna.

Dokument ma charakter chroniony i jest przeznaczony do odczytu. Aplikacje, procesy systemowe, Inteligentny Opiekun Systemu (IOS), mechanizmy aktualizacji ani narzędzia techniczne nie mogą samodzielnie zmieniać, usuwać, zastępować, przemianowywać ani obchodzić jego postanowień. Zmiana założeń wymaga wyraźnej decyzji właściciela projektu i kontrolowanej aktualizacji dokumentacji.

Przy niezgodności z założeniami zmiana nie może zostać zaakceptowana. Właściciel nie udzieli podpisu, a asystent nie powinien rekomendować wdrożenia.

## 2. Zasady pracy i bezpieczeństwa

1. Nie przyspieszać kosztem bezpieczeństwa.
2. Każda zmiana musi mieć uzasadnienie, testy i ocenę ryzyka.
3. Rozdzielać wymagania zatwierdzone, propozycje, implementację, integrację, testy i potwierdzenie działania na fizycznym sprzęcie.
4. Nie uznawać funkcji za wdrożoną tylko dlatego, że została opisana lub zatwierdzona.
5. Przed zmianą sprawdzać jej zgodność z mającymi zastosowanie założeniami nadrzędnymi.
6. Brak tekstu wymagania lub dowodu zgodności oznacza, że nie wolno deklarować pełnej zgodności.
7. Zachowywać historię decyzji i pochodzenie zapisów.
8. W repozytorium prowadzić prace na osobnych gałęziach i przez pull request. Nie scalać PR ani nie zmieniać gałęzi głównej bez wyraźnej zgody właściciela.

## 3. Podstawowa wizja i architektura VGK

Poniższe wymagania są odzyskanymi ustaleniami projektowymi z rozmów z początku listopada 2026 r. Ich przynależność do konkretnych numerów pierwotnej listy nie została potwierdzona.

- VGK ma być niezależnym systemem operacyjnym tworzonym od podstaw, z własną architekturą i własnym jądrem.
- System nie ma być oparty na Linuksie, Windowsie ani systemach Apple.
- Podstawową architekturą sprzętową jest x86-64.
- Docelowa obsługa obejmuje procesory Intel i AMD, w tym starsze generacje oraz kolejne generacje zgodne z przyjętą architekturą.
- Docelowy zakres pamięci operacyjnej to 4–8 GB.
- VGK ma uruchamiać się samodzielnie, z własnym mechanizmem uruchamiania; rozwiązanie końcowe nie ma opierać się na GRUB-ie.
- System ma umożliwiać uruchomienie i instalację z nośnika USB.
- Testowanie z USB ma być możliwe bez usuwania istniejącego Windowsa z komputera.
- Obraz systemu ma być przygotowywany w formie umożliwiającej utworzenie nośnika startowego, między innymi przy użyciu Rufusa.
- VGK nie może wymagać stałego połączenia z internetem do podstawowego działania.

## 4. IOS — Inteligentny Opiekun Systemu

IOS oznacza „Inteligentny Opiekun Systemu”. Jest integralnym elementem koncepcji VGK. Jego działanie ma wspierać ochronę, diagnostykę, nadzór i bezpieczeństwo systemu.

### Test przy pierwszym uruchomieniu

Odzyskana treść zatwierdzonego wymagania:
- przy pierwszym uruchomieniu VGK przeprowadzany jest obowiązkowy wewnętrzny test sztucznej inteligencji / IOS;
- testu nie można pominąć;
- pulpit zostaje udostępniony dopiero po pozytywnym wyniku;
- użytkownik widzi wyłącznie komunikat „Test sztucznej inteligencji”;
- treść pytań kontrolnych pozostaje ukryta dla użytkownika;
- test obejmuje dwa ustalone pytania / zadania kontrolne;
- dokładne brzmienie pytań i kryteria oceny należy pobierać z odrębnej dokumentacji testu, a nie odtwarzać z pamięci.

**Numeracja:** w zapisach rozmów test bywał oznaczany jako punkt 18, ale późniejszy przegląd wykazał, że numer mógł zostać przypisany w trakcie porządkowania. Treść wymagania jest potwierdzona; numer oryginalny wymaga ostatecznego potwierdzenia.

IOS ma pozostawać elementem ochrony systemu. Użytkownik nie może wyłączyć mechanizmów bezpieczeństwa IOS. Uzgodnione krótkie potwierdzenia obejmują „Dobrze”, „Zrozumiałem”, „Zrozumiałam”, „Przyjąłem” i „Przyjęłam”. Historia komunikatów żółtych ma być dostępna do wglądu; komunikaty czerwone mogą wymagać przerwania działania lub wyłączenia systemu.

## 5. Właścicielstwo, autorstwo i ciągłość projektu

- Właścicielem i twórcą projektu jest Grzegorz Kuc.
- Autorstwo i historia projektu mają być zachowane; przekazanie lub zmiana odpowiedzialności nie może fałszować historycznego autorstwa.
- W rozmowach z 12 listopada ustalono zasadę dotyczącą trzyletniego braku potwierdzonej aktywności: po upływie tego okresu mogą wygasnąć osobiste uprawnienia założycielskie, ale nie kod źródłowy, historia projektu ani autorstwo.
- Rozwój VGK ma być kontynuowany także w sytuacji zmiany osób odpowiedzialnych. Udział społeczności może dostarczać propozycji, ale propozycje nie stają się automatycznie zatwierdzonymi zmianami.
- Zasady sukcesji i ciągłości muszą chronić projekt przed przejęciem i samowolną zmianą jego nadrzędnych założeń.

## 6. Dostęp właściciela i odzyskiwanie

Poniższe ustalenia zostały zachowane w historii projektu jako zakres punktu 65; literalny tekst pierwotnego punktu i podpunktów wymaga jeszcze porównania z oryginalnym zapisem.

- Dokładnie dwa klucze USB właściciela: podstawowy i zapasowy; nie wymaga się kosztownych sprzętowych kluczy kryptograficznych.
- Uwierzytelnianie właściciela nie może być wymagane przed logowaniem, w trybie awaryjnym ani w wierszu poleceń.
- Przywrócenie kopii na tym samym urządzeniu nie wymaga ponownego uwierzytelnienia właściciela.
- Utrata obu kluczy uruchamia procedurę odzyskiwania z jednorazowym kodem wysłanym na główny adres e-mail, hasłem odzyskiwania i dwiema odpowiedziami.
- Zapasowy adres e-mail jest kanałem odzyskiwania, a nie dodatkowym czynnikiem uwierzytelniania.
- Okno na wprowadzenie kodu ma wynosić co najmniej 30 minut.
- Biometria i rozpoznawanie twarzy nie są wymagane.
- Tożsamość właściciela ma być zachowana po ponownej instalacji systemu.
- Nowe urządzenie wymaga sprawdzenia zaufania; sama zmiana TPM lub BIOS nie może automatycznie ustanawiać zaufania.
- Szyfrowanie danych prywatnych ma być domyślnie włączone.

## 7. Ochrona systemu, uruchamiania i wydań

### Zatwierdzone tytuły głównych punktów
- **Punkt 60:** „Ochrona przed nieautoryzowanym kopiowaniem składników systemu”.
- **Punkt 61:** „Ochrona oficjalnych wydań VGK”.

Tytuły te zostały potwierdzone w rozmowach z 25 listopada 2026 r. Pełne, dosłowne brzmienie obu punktów należy odzyskać z dokumentacji źródłowej, jeżeli będzie dostępne.

### Kolejne zagadnienia
- Punkty 62–64 wiążą się z własnym mechanizmem uruchamiania VGK, integralnością i ochroną systemu. Nie zachowały się wystarczające dane do odtworzenia dokładnych tytułów i treści każdego punktu.
- W zapisach występują również zagadnienia tożsamości wydań, języka i historii wydań oraz bezpieczeństwa aktualizacji. Nie przypisujemy im numerów bez potwierdzenia źródłowego.

## 8. Identyfikacja wizualna projektu

Pierwsza karta z logo VGK ma zawierać widoczny adres:

**kucgrzegorzch.pl.tl**

Jest to obowiązkowy element identyfikacji na pierwszej karcie z logo. Nie wolno go usuwać ani zmieniać bez wyraźnej zgody właściciela.

Tekst identyfikacyjny:

**Twórca i właściciel Grzegorz Kuc**

Wygląd i układ logo mogą być rozwijane, ale nie wolno usuwać ani zmieniać wskazanych elementów tożsamości. Wymóg dotyczący pierwszej karty nie oznacza obowiązku powielania adresu na każdej stronie dokumentacji ani w każdym pliku kodu.

## 9. Pakiety wymagań — odrębna warstwa dokumentacji

Wymagania zatwierdzane w pakietach, w tym numeracje 2.xxx i 10.xxx, są odrębną warstwą dokumentacji. Nie wolno automatycznie utożsamiać ich z numerami głównych założeń ani przenosić ich do niniejszego dokumentu bez sprawdzenia źródła, kolejności, treści i decyzji właściciela.

Uzgodniony format pakietu to 10 punktów systemowych po 20 wymagań szczegółowych, łącznie 200 wymagań, zatwierdzanych jedną decyzją. Zatwierdzenie pakietu oznacza zatwierdzenie etapu specyfikacji; nie oznacza implementacji, integracji, testów ani weryfikacji bezpieczeństwa.

## 10. Status odzyskania treści i zasady dalszego uzupełniania

Zebrane zapisy potwierdzają istnienie wcześniejszych uzgodnień punktów 1–59, ale nie zachowało się ich pełne dosłowne brzmienie ani kompletna kolejność. Tytuły punktów 60 i 61 są potwierdzone. Dla punktu 65 zachował się szczegółowy zakres. Dla punktów 62–64 oraz dalszych zagadnień zachowały się tylko częściowe informacje.

Nie należy:
- dopisywać brakujących punktów na podstawie domysłów;
- przedstawiać propozycji asystenta jako decyzji właściciela;
- przenosić numeracji pakietów do głównej listy;
- twierdzić, że wymaganie zostało wdrożone tylko dlatego, że jest zapisane;
- ponownie rozpoczynać poszukiwania całego dokumentu od zera przy każdej sesji.

Każde nowe odzyskane ustalenie należy dopisać do tego pliku z datą, źródłem, statusem (zatwierdzone / uzgodnione / propozycja / niezweryfikowane) i numerem wyłącznie wtedy, gdy numer jest potwierdzony.

**Ten plik jest stałym punktem odniesienia dla dalszej pracy.** W miejscach, w których nie ma oryginalnego tekstu, zachowuje jawne oznaczenie luki zamiast tworzyć pozorną kompletność.

## 11. Polityka nadrzędności i obowiązkowa kontrola aktualizacji

**Źródło:** PR #89, „Establish mandatory VGK foundational-assumptions update policy”, plik `docs/governance/foundational-assumptions-update-policy.md`, stan źródłowego PR: Draft, otwarty i niescalony.  
**Zakres:** wszystkie zmiany VGK, IOS, instalatora, mechanizmu uruchamiania, systemu aktualizacji, narzędzi wydawniczych i konfiguracji bezpieczeństwa.

### 11.1. Zasada nadrzędna

Główne założenia systemowe VGK są nadrzędnym i niezmiennym punktem odniesienia dla zwykłego rozwoju oraz aktualizacji systemu. Rozwój VGK odbywa się pod dyktando tych założeń. Nie wolno dostosowywać, osłabiać ani reinterpretować założeń po to, aby dopuścić aktualizację, która byłaby z nimi sprzeczna.

Każda aktualizacja musi być zgodna ze wszystkimi obowiązującymi punktami Głównych założeń systemowych VGK. Zgodność tylko z częścią punktów nie wystarcza.

### 11.2. Nienaruszalność dokumentu założeń

1. Dokument Głównych założeń systemowych VGK jest dokumentem tylko do odczytu dla VGK, IOS, narzędzi aktualizacji i zwykłych procesów rozwojowych.
2. Aktualizacja nie może zmieniać, usuwać, zastępować, przemianowywać ani obchodzić żadnego punktu dokumentu.
3. Aktualizacja nie może zmieniać ani wyłączać mechanizmu sprawdzającego zgodność aktualizacji z tym dokumentem.
4. Aktualizacja nie może podmienić zaufanej kopii dokumentu, jego oczekiwanego skrótu, klucza weryfikacyjnego ani reguł wymaganych zatwierdzeń.
5. Zmiana kodu lub konfiguracji, która pośrednio osłabia którekolwiek z powyższych zabezpieczeń, jest traktowana tak samo jak bezpośrednia zmiana dokumentu i powoduje odrzucenie aktualizacji.

### 11.3. Obowiązkowa kontrola każdej aktualizacji

Przed dopuszczeniem aktualizacji należy:

1. wskazać dokładny zakres zmian i wszystkie zmieniane składniki;
2. sprawdzić każdy punkt Głównych założeń systemowych VGK, na który zmiana może mieć wpływ;
3. udokumentować, dlaczego zmiana jest zgodna z każdym z tych punktów;
4. sprawdzić, czy aktualizacja nie zmienia dokumentu założeń ani mechanizmów jego ochrony;
5. przeanalizować kod, zależności, konfigurację, testy, wyniki CI i ryzyka regresji;
6. odrzucić aktualizację, jeśli zgodności nie można wykazać, kontrola jest niepełna albo wyniki są niejednoznaczne.

Brak dowodu zgodności nie jest zgodą. Pomyślne zakończenie testów samo w sobie nie dowodzi zgodności z założeniami.

### 11.4. Dwa niezależne zatwierdzenia

Aktualizacja może zostać dopuszczona wyłącznie po łącznym spełnieniu obu warunków:

- **Pozytywna ocena techniczna:** asystent wspierający rozwój VGK przeprowadza przegląd i wyraźnie potwierdza zgodność aktualizacji z Głównymi założeniami oraz brak wykrytych przeszkód. W razie niezgodności, istotnej wątpliwości lub niepełnej kontroli nie udziela pozytywnej rekomendacji.
- **Osobiste zatwierdzenie właściciela:** właściciel projektu VGK osobiście zatwierdza konkretną, sprawdzoną wersję aktualizacji i składa wymagany podpis.

Warunki są łączne, a nie zamienne. Ocena techniczna nie zastępuje podpisu właściciela, a podpis właściciela nie zastępuje pozytywnej kontroli technicznej.

Jeżeli któregokolwiek zatwierdzenia brakuje, zostało odrzucone albo odnosi się do innej wersji zmian, aktualizacja nie może zostać dopuszczona ani wydana.

### 11.5. Wymagania dla docelowego mechanizmu aktualizacji VGK

Docelowa implementacja musi egzekwować tę politykę, a nie tylko wyświetlać ostrzeżenie. Co najmniej musi:

- przechowywać zaufaną, tylko do odczytu kopię Głównych założeń systemowych VGK lub ich autorytatywny skrót kryptograficzny;
- weryfikować integralność dokumentu i pochodzenie zaufanych danych kontrolnych;
- wymagać kompletnego rekordu pozytywnej kontroli technicznej dla dokładnego identyfikatora i skrótu aktualizacji;
- wymagać poprawnego podpisu właściciela dla dokładnie tej samej wersji aktualizacji;
- odrzucać aktualizację przy braku, błędzie, niezgodności lub niejednoznaczności któregokolwiek sprawdzenia;
- wykonywać kontrolę w zaufanej części procesu aktualizacji, której aktualizowany pakiet nie może samodzielnie wyłączyć ani zmienić;
- chronić klucze weryfikacyjne i mechanizm zaufania przed podmianą przez zwykłą aktualizację.

Sama flaga „tylko do odczytu”, wpis w README lub test CI nie stanowią wystarczającego zabezpieczenia. Wymagana jest weryfikacja kryptograficzna i egzekwowanie reguł przez zaufany mechanizm pozostający poza kontrolą aktualizowanego pakietu.

### 11.6. Zachowanie przy odmowie

Jeżeli aktualizacja narusza choć jedno Główne założenie systemowe VGK, próbuje osłabić ochronę dokumentu, nie przechodzi kontroli lub nie ma obu wymaganych zatwierdzeń:

- nie otrzymuje pozytywnej rekomendacji technicznej;
- nie może zostać podpisana jako zatwierdzona przez właściciela;
- nie może zostać scalona do oficjalnej gałęzi ani opublikowana jako zatwierdzone wydanie;
- docelowy mechanizm aktualizacji VGK musi ją zablokować i zachować informację o przyczynie odmowy.

Nie wolno obchodzić odmowy przez podział aktualizacji na mniejsze pakiety, zmianę nazwy, zmianę kolejności instalacji ani przeniesienie modyfikacji do IOS lub innego składnika.

### 11.7. Rozdzielenie reguły projektowej od wdrożenia

Polityka jest regułą procesu przeglądu, decyzji i prac nad VGK. Jej pełne techniczne egzekwowanie w działającym systemie jest osobnym zadaniem implementacyjnym i musi zostać zweryfikowane testami bezpieczeństwa.

Do czasu wdrożenia i sprawdzenia mechanizmu blokującego nie wolno twierdzić, że VGK automatycznie uniemożliwia instalację niezgodnej aktualizacji. W tym okresie zasada jest egzekwowana w procesie pracy nad projektem: brak pozytywnej oceny technicznej lub brak podpisu właściciela oznacza brak zgody na scalenie i wydanie.

### 11.8. Kryterium dopuszczenia

**Aktualizacja VGK jest dopuszczalna wtedy i tylko wtedy, gdy wykazano jej zgodność ze wszystkimi Głównymi założeniami systemowymi VGK, kontrola techniczna zakończyła się wyraźną pozytywną rekomendacją, a właściciel projektu podpisał dokładnie tę sprawdzoną wersję. Każdy brak lub sprzeczność oznacza odmowę.**

