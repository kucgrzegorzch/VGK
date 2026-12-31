# Główne założenia systemowe VGK

**Status:** kanoniczny dokument roboczy — zebrane ustalenia oraz jawnie oznaczone odtworzenie redakcyjne punktów 1–59; treść odtworzona wymaga porównania i potwierdzenia właściciela.  
**Data aktualizacji:** 31 grudnia 2026 r.  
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



## 12. Odtworzenie robocze głównych wymagań 1–59

**Status tej części: odtworzenie redakcyjne do porównania i potwierdzenia przez właściciela.**  
Wcześniejsze rozmowy potwierdzają, że punkty 1–59 były uzgodnione, lecz nie udało się odzyskać ich pełnego, dosłownego brzmienia ani pierwotnego przyporządkowania tematów do numerów. Poniższe zapisy porządkują znane kierunki projektu w spójną listę roboczą. Nie są przedstawiane jako cytat z pierwotnego dokumentu ani jako nowe zatwierdzenie właściciela. Numery w tym aneksie są numerami porządkowymi wersji odtworzeniowej i wymagają porównania z historycznym układem.

### 12.1. Tożsamość i niezależność systemu

1. **Niezależność VGK.** VGK jest odrębnym systemem operacyjnym rozwijanym jako własny projekt, z własnymi zasadami, strukturą i cyklem wydawniczym.
2. **Własne jądro.** Podstawowe funkcje systemowe mają być realizowane przez jądro VGK, a nie przez jądro innego systemu operacyjnego.
3. **Brak zależności od Linuksa.** Docelowy system nie może być dystrybucją Linuksa ani wymagać linuksowego jądra do uruchomienia i działania.
4. **Brak zależności od Windows.** Windows nie może stanowić podstawy działania VGK ani obowiązkowego składnika jego środowiska wykonawczego.
5. **Brak zależności od systemów Apple.** VGK nie może opierać swojej podstawowej architektury na systemach Apple.
6. **Własna tożsamość produktu.** Nazewnictwo, interfejs, mechanizmy uruchamiania i dokumentacja mają zachowywać odrębną tożsamość VGK.
7. **Rozwój bez naruszania założeń.** Rozbudowa funkcji nie może zmieniać niezależnego charakteru systemu ani obchodzić dokumentu nadrzędnego.

### 12.2. Sprzęt i architektura procesora

8. **Architektura x86-64.** Główną architekturą docelową VGK jest x86-64.
9. **Obsługa procesorów Intel.** System ma obsługiwać zgodne procesory Intel w zakresie określonym przez architekturę i udokumentowane wymagania sprzętowe.
10. **Obsługa procesorów AMD.** System ma obsługiwać zgodne procesory AMD, bez uzależniania podstawowych funkcji od jednego producenta.
11. **Kompatybilność generacyjna.** Projekt ma uwzględniać starsze i przyszłe generacje procesorów, o ile spełniają jawnie określone wymagania architektury.
12. **Obsługa wielu rdzeni.** Architektura systemu ma przewidywać pracę wielordzeniową oraz kontrolowane uruchamianie i synchronizację rdzeni.
13. **Pamięć operacyjna.** Podstawowy cel sprzętowy obejmuje komputery z 4–8 GB RAM; wymagania minimalne i zalecane muszą być jawnie rozróżnione.
14. **Obsługa pamięci i mapowania.** Zarządzanie pamięcią fizyczną i wirtualną musi uwzględniać ochronę obszarów jądra, procesów i urządzeń.
15. **Obsługa przerwań.** Obsługa przerwań procesora i kontrolerów przerwań musi być zaprojektowana z uwzględnieniem bezpieczeństwa, poprawności i diagnostyki.

### 12.3. Uruchamianie, instalacja i odzyskiwanie startu

16. **Własny mechanizm uruchamiania.** VGK ma posiadać własny mechanizm uruchamiania, rozwijany i kontrolowany jako część projektu.
17. **Docelowa niezależność od GRUB.** Końcowy mechanizm uruchamiania VGK nie może wymagać GRUB-a jako obowiązkowego elementu.
18. **UEFI.** System ma obsługiwać uruchamianie na komputerach z firmware UEFI.
19. **Starszy tryb BIOS.** Projekt ma przewidywać odrębną ścieżkę uruchamiania na zgodnych komputerach ze starszym firmware BIOS.
20. **Uruchamianie z USB.** Użytkownik ma móc uruchomić VGK z przygotowanego nośnika USB.
21. **Instalacja z USB.** Nośnik USB ma umożliwiać przeprowadzenie instalacji VGK na docelowym urządzeniu.
22. **Tryb testowy bez instalacji.** O ile dany obraz wydania to przewiduje, uruchomienie testowe nie może wymagać usunięcia istniejącego systemu użytkownika.
23. **Ochrona istniejących danych.** Instalator nie może modyfikować ani formatować wskazanych nośników lub partycji bez jednoznacznego wyboru i potwierdzenia użytkownika.
24. **Kontrola poprawności startu.** Każdy etap uruchamiania ma sprawdzać wymagane dane wejściowe i bezpiecznie zatrzymywać start w razie wykrycia krytycznej niespójności.
25. **Diagnostyka uruchamiania.** Błędy startu mają być raportowane w sposób umożliwiający rozpoznanie przyczyny bez ujawniania danych chronionych.

### 12.4. Jądro, pamięć, urządzenia i stabilność

26. **Rozdzielenie trybów pracy.** Jądro ma rozdzielać kod uprzywilejowany od kodu działającego z ograniczonymi uprawnieniami.
27. **Ochrona pamięci jądra.** Obszary pamięci jądra nie mogą być dostępne do dowolnej modyfikacji przez nieuprzywilejowane składniki.
28. **Kontrola alokacji.** Alokacja i zwalnianie pamięci muszą mieć jawne reguły, kontrolę błędów i testy przypadków granicznych.
29. **Bezpieczna obsługa błędów.** Błąd krytyczny nie może prowadzić do kontynuowania pracy na podstawie niezweryfikowanych danych.
30. **Obsługa urządzeń.** Dostęp do urządzeń ma odbywać się przez kontrolowane interfejsy i walidację danych zwracanych przez firmware oraz sterowniki.
31. **Inwentaryzacja sprzętu.** System ma rozpoznawać dostępne urządzenia w sposób odporny na błędy enumeracji i niekompletne dane.
32. **Jawne oznaczanie niekompletności.** Niepełna inwentaryzacja urządzeń nie może być przedstawiana jako kompletna; dane częściowe wymagają jednoznacznego oznaczenia i bezpiecznej obsługi.
33. **Izolacja błędnych składników.** Awaria pojedynczego składnika powinna być ograniczana tak, aby nie powodowała niekontrolowanego uszkodzenia pozostałych części systemu.
34. **Stabilność pracy.** Funkcje podstawowe muszą być testowane pod kątem długotrwałej pracy, obciążenia i powtarzalności wyników.

### 12.5. Interfejs użytkownika i obsługa

35. **Własne środowisko graficzne.** VGK ma rozwijać własne środowisko graficzne, spójne z tożsamością systemu.
36. **Czytelność interfejsu.** Komunikaty i elementy interfejsu mają być zrozumiałe, jednoznaczne i dostosowane do wykonywanej czynności.
37. **Informowanie o stanie.** Użytkownik powinien otrzymywać wiarygodne informacje o stanie systemu, operacji i wykrytych problemach.
38. **Kontrolowane działania użytkownika.** Czynności mogące spowodować utratę danych, zmianę konfiguracji bezpieczeństwa lub uszkodzenie systemu wymagają odpowiedniej kontroli i potwierdzenia.
39. **Dostępność podstawowej obsługi.** Podstawowe czynności administracyjne i odzyskiwania nie mogą zależeć wyłącznie od poprawnego działania środowiska graficznego.
40. **Spójność językowa.** Nazwy i komunikaty systemowe mają być konsekwentne; preferowane jest polskie nazewnictwo tam, gdzie nie utrudnia ono precyzji technicznej.

### 12.6. IOS, bezpieczeństwo i prywatność

41. **IOS jako integralny opiekun systemu.** Inteligentny Opiekun Systemu jest częścią koncepcji VGK i wspiera nadzór, diagnostykę oraz ochronę.
42. **Ograniczone uprawnienia IOS.** IOS nie może otrzymać nieograniczonej możliwości samodzielnego zmieniania nadrzędnych założeń, wyłączania zabezpieczeń ani obchodzenia kontroli właściciela.
43. **Nadzór nad zdarzeniami.** IOS ma analizować istotne zdarzenia systemowe w granicach jawnie określonych uprawnień i zasad prywatności.
44. **Rozróżnianie poziomów komunikatów.** Komunikaty informacyjne, ostrzegawcze i krytyczne muszą być odróżnialne, a ich skutki dla działania systemu opisane.
45. **Ochrona danych prywatnych.** Dane prywatne mają być chronione przed nieuprawnionym dostępem; szyfrowanie danych prywatnych ma być domyślnie włączone zgodnie z zachowanym ustaleniem dotyczącym punktu 65.
46. **Odmowa niedozwolonych działań.** Próba naruszenia chronionych plików lub wykonania zabronionej czynności ma kończyć się odmową, a nie cichym pominięciem kontroli.
47. **Bezpieczny tryb awaryjny.** Tryb awaryjny ma zapewniać ograniczone narzędzia diagnostyczne i odzyskiwania, bez osłabiania zasad ochrony.
48. **Rejestrowanie istotnych zdarzeń.** Zdarzenia dotyczące bezpieczeństwa i integralności mają być rejestrowane w sposób umożliwiający późniejszą analizę i kontrolę.

### 12.7. Wydania, aktualizacje i odpowiedzialność

49. **Rozpoznawalność oficjalnych wydań.** Oficjalne wydania VGK muszą mieć jednoznaczną identyfikację i historię pochodzenia.
50. **Integralność składników.** System i jego wydania mają umożliwiać kontrolę integralności istotnych składników przed ich użyciem.
51. **Kontrolowany proces aktualizacji.** Aktualizacje muszą być sprawdzane przed dopuszczeniem, a brak dowodu zgodności oznacza brak zgody.
52. **Ochrona przed nieautoryzowanym kopiowaniem.** Ochrona składników systemu przed nieautoryzowanym kopiowaniem pozostaje odrębnym wymaganiem, którego tytuł potwierdzono jako punkt 60.
53. **Ochrona oficjalnych wydań.** Ochrona oficjalnych wydań VGK pozostaje odrębnym wymaganiem, którego tytuł potwierdzono jako punkt 61.
54. **Zachowanie historii zmian.** Zmiany, decyzje, wyniki testów i ograniczenia wydań mają być dokumentowane.
55. **Rozdzielenie odpowiedzialności.** Propozycja społeczności, ocena techniczna i decyzja właściciela są odrębnymi etapami; żaden z nich nie zastępuje pozostałych.
56. **Ciągłość autorstwa.** Historia autorstwa i wkładu w projekt musi pozostać prawdziwa i możliwa do prześledzenia.
57. **Ciągłość projektu.** Projekt powinien zachować możliwość dalszego rozwoju bez fałszowania autorstwa i bez nieuprawnionego przejęcia nadrzędnych decyzji.
58. **Weryfikacja przed wydaniem.** Wydanie wymaga odpowiednich testów, przeglądu bezpieczeństwa, udokumentowania ograniczeń i potwierdzenia zgodności.
59. **Brak automatycznej zgody.** Opisanie wymagania, pozytywny wynik pojedynczego testu lub przygotowanie kodu nie oznacza samo przez się zatwierdzenia, wdrożenia ani zgody na wydanie.

### 12.8. Zasady dalszego porównania i zatwierdzenia

1. Właściciel może wskazać punkty, których treść lub numeracja różni się od wcześniejszego dokumentu; korekty należy nanosić z zachowaniem historii.
2. Po odzyskaniu oryginalnego tekstu ma on pierwszeństwo przed redakcyjnym odtworzeniem.
3. Do czasu potwierdzenia aneks 12 pozostaje materiałem rekonstrukcyjnym, a nie dowodem, że wszystkie 59 zapisów ma dokładnie takie brzmienie i kolejność jak pierwotna lista.
4. Punkty 60, 61 i zakres punktu 65 zachowują status potwierdzonych ustaleń opisanych w rozdziałach 6–7; aneks nie zmienia ich numeracji ani statusu.
5. Rozdział 11 określa obowiązkową kontrolę zmian i aktualizacji. Samo dodanie tego aneksu nie oznacza wdrożenia automatycznego mechanizmu egzekwowania polityki.
