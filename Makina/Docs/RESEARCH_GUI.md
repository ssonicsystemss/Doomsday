# DOOMSDAY / Mákina • decyzja o ekranie głównym

## 01 / Jedna strona dla producenta

**Proponuję C — NEO MÁKINA jako bazę do dalszych prób.** Zostawiłbym w niej duży filtr dokładnie nad listą połączeń. Gdy pitos jest zbyt ostry, w jednym miejscu zobaczysz, ile góry daje sam filtr, a ile dodaje obwiednia. Z A wziąłbym mocniejszy napis produktu, z B możliwość rozpoczęcia przypisania od celu. Wybór należy do właściciela.

**Do otwarcia** — pobierz [TRACCIO.html](../Design/TRACCIO.html) i otwórz lokalnie w Edge lub Chrome. W GitHubie zobaczysz kod. Na górze wybierasz wygląd. Przycisk A ⇄ B wewnątrz instrumentu przełącza dwie pamięci ustawień. Wybierz Pitos, skopiuj A do B, przejdź do B i zmniejsz głębokość ENV przy Cutoff. Przełącz widok na A, B i C bez utraty ustawień. Sprawdź, gdzie najłatwiej rozpoznajesz przyczynę zmiany.

**PEWNE • zakres prototypu.** Jeden plik offline, trzy układy, wspólne dane, Init i cztery przykłady, edycja wartości, przypisania, historia, lokalny zapis. Brak audio, MIDI, połączenia z hostem i pomiarów sygnału. Każda nazwa parametru, skala, kształt, liczba kontrolek i połączenie to przykład. Trzy kreski lub pięć kresek na rysunku nie określają liczby głosów. Claude prowadzi listę DSP. Kick oraz rozbudowany sekwencer poza tym studium.

**PRAWDOPODOBNE.** A najbardziej pomaga w szybkim ustawieniu ataku i odcięcia, B w kształtowaniu ruchu wysokości, C w korekcie wielu połączeń. To prognoza do testu z producentami. Wszystkie pozwalają wykonać podstawowe zadania bez zmiany strony. Brak podstaw, by ogłosić zwycięzcę czasowego.

**Największe ryzyko.** Po otrzymaniu listy DSP ekran może przestać mieścić istotne cele. Przed rozbudową proszę o cztery rzeczywiste ścieżki pracy i mapę parametrów. Przyjmujemy ekran dopiero, gdy użytkownik po wczytaniu cudzego presetu potrafi znaleźć i wyłączyć przyczynę ruchu bez zmiany wartości bazowej.

**Następna decyzja.** Wybrać organizację panelu, ustalić pierwszeństwo edycji od zera lub pracy na presetach i potwierdzić typowe skalowanie Windows. Dopiero potem projekt pozostałych ekranów i kod JUCE.

---

## 02 / Metoda i granice dowodów

PEWNE = bezpośrednio widoczne w opisanym źródle, pliku lub wykonanej próbie. W przypadku forum pewne jest istnienie zgłoszenia. PRAWDOPODOBNE = interpretacja lub przewidywany skutek. NIEPOTWIERDZONE = brak danych pozwalających przesądzić. Wszystkie zalecenia, nazwy, progi i scenariusze są propozycjami. Numery S odsyłają do odnośników na końcu. R oznacza plik w audytowanej rewizji.

Analiza materiałów zastanych obejmuje instrukcje i ich dostępne fragmenty, strony producentów, ilustracje, recenzje oraz wątki pomocy. Wideo S28, S29, S73 i S74 identyfikuje tematy praktyki na podstawie opisów i tytułów. Nie transkrybowano filmów ani nie odtwarzano z nich nastaw. Brak sesji porównawczej na zainstalowanych konkurencyjnych VST. Recenzje S39 i S40 dotyczą wcześniejszych wydań. Nie przenoszę usterek między wersjami. Brak danych o funkcji nie oznacza jej braku.

## 03 / Porównanie konkurencji

Pierwsza kolumna opisowa = PEWNE w granicach wersji i ilustracji. Kolejne kolumny = PRAWDOPODOBNE i projekt.

|Instrument i dowód|Mocna strona|Tarcie w trakcie produkcji|Co przenieść i ulepszyć|Błąd do uniknięcia|
|---|---|---|---|---|
|Serum 2 • S0,5,83,84|Z głównego panelu można przeciągnąć źródło, a w macierzy dopracować trasę. Modele źródeł zmieniają zawartość edytora.|Przy wielu ruchach trzeba kojarzyć kontrolkę z wierszem na osobnej stronie.|Po wybraniu celu pokaż lokalnie jego trasy. Kliknięcie wiersza podświetla cel w obie strony.|Ukrycie rozróżnienia zamiany, kopii i kopii z modulacją wyłącznie w modyfikatorach klawiatury.|
|Vital • S1,6,85|Podgląd modulacji przed zatwierdzeniem. W widoku syntezy przebiegi obok parametrów, po prawej edytory ruchu.|Wiele jednoczesnych ruchów może utrudnić odpowiedź na pytanie, ile wynosi baza.|Podgląd z linią przerywaną, dopiero upuszczenie zapisuje. Wyświetl stabilną liczbę i osobny znacznik bieżący.|Zmiana brzmienia po przypadkowym opuszczeniu celu albo odświeżanie całej powierzchni.|
|Pigments • S7,61,69,86|Kod barwny rozdziela funkcje. Pas źródeł między obszarami wiąże edycję i modulację.|Przy przełączeniu szczegółów można stracić orientację, który silnik kontrolujemy.|Nazwij kontekst nad panelem i powtórz symbol źródła w celu. Wybór presetu zostawia dostęp do makr.|Utożsamianie koloru z jedyną informacją o połączeniu. Osobny produkt Pigments Play z S2 ma inny zakres.|
|Spire • S3,8,39,77|Detune i Density pozwalają rozróżnić rozstrojenie i układ głosów. Macierz udostępnia sloty, makra skracają ruchy.|Ctrl A/B zależą od trybu. Po przerwie trudno przypomnieć sobie ich znaczenie, a widoczny wycinek macierzy nie pokazuje całości.|Zamiast abstrakcyjnych liter użyć nazwy funkcji danego modelu. Po zmianie rozkładu zostawić skalę rysunku.|Nie sugerować, że większa szerokość stereo zawsze oznacza większe rozstrojenie.|
|Sylenth1 • S4,9,40|Powtarzalna organizacja części i bliskość kontroli głosu. Źródła obwiedni i LFO mają przypisywane cele.|Podobne części zwiększają ryzyko edycji niewłaściwego źródła. Ruch różnych celów trzeba odtworzyć z przypisań.|Zachować stałą kolejność, pełny adres celu w podpowiedzi i wskaźnik aktywności poza otwartym kontekstem.|Nazwy A/B jednocześnie dla warstw i porównania presetów.|

### Jak te różnice wpływają na pracę

**Serum 2.** Przy zmianie barwy bez zmiany rytmu zachowanie przypisań jest ważniejsze niż samo kopiowanie oscylatora. Instrukcja S0 opisuje różne skutki przeciągania nagłówka. Nasze menu powinno przed operacją pokazać liczbę przenoszonych tras i pozwolić cofnąć całość raz. Nie przyjmować zgodności parametrów między modelami na podstawie podobnej etykiety.

**Vital.** Rozdzielić trzy momenty. Najpierw użytkownik sprawdza, czy cel jest dostępny. Potem ocenia planowany zakres. Na końcu słyszy wynik po zatwierdzeniu. W prototypie działa oznaczenie celów i zapis. Odsłuch próbny wymaga jawnego kontraktu z DSP. Nie wysyłać hostowi automatyzacji podczas samego najechania.

**Pigments.** Najcenniejsza jest stała lokalizacja wyboru źródła mimo zmiany szczegółowej zawartości. Przy kontroli barwy w trakcie gry potrzebny jest odczyt, jakie parametry ruszy makro. Proponuję pokazywać nazwy i kierunki po najechaniu, bez otwierania macierzy. Gdy ruch jest wyłączony, źródło nadal ma podpis i zakres.

**Spire.** Dla leada porównaj dwa przypadki przy takim samym centrum wysokości. Raz rozsuwasz skrajne głosy, drugi raz zagęszczasz środek. Jeśli silnik rzeczywiście obsługuje drugi wymiar, pokaż zmianę odstępów na stałej osi centów. W przeciwnym razie pomiń tę oś. W prototypie nachylenie kresek to wyłącznie umowna szerokość.

**Sylenth1.** Dla basu szczególnie kosztowna jest pomyłka między obwiednią amplitudy a modulującą. Etykieta docelowa powinna mówić np. „Filtr / Cutoff”, a nazwę źródła dostarcza rejestr. Klik na źródle ujawnia także cele spoza bieżącego panelu. Porównanie stanu całego instrumentu ma pozostać niezależne od wyboru warstwy.

### Pozostałe punkty odniesienia

|Źródło|PEWNE • mechanizm lub kontekst|Propozycja dla Mákina|
|---|---|---|
|Phase Plant S10|Grupy wyznaczają granice automatycznego przepływu.|Wyraźnie zaznaczyć przerwanie ścieżki. Nie wprowadzać edytora kabli dla stałego toru.|
|Hive 2 S11|Wymienne silniki i elastyczne prowadzenie sygnału.|Stałe adresy podstawowych kontrolek, wymienny szczegół źródła.|
|Diva S12|Modele filtrów mają wspólne cutoff i rezonans oraz własne cechy.|Zachować wspólne pozycje, zależne funkcje podpisać od nowa.|
|DUNE 3 S13|Filtry obejmują połączenia szeregowe i równoległe oraz Balance.|Pokazać topologię przed regulacją balansu, o ile silnik ją udostępni.|
|Current S14|Play View łączy XY i makra.|Zanim powstanie XY, sprawdzić, czy dwóch zmian naraz użytkownicy naprawdę potrzebują.|
|Massive X S15|Performer rozróżnia prostą i szczegółową edycję.|Jeden model danych dla punktów i liczb. Rozbudowane sekwencje poza v1.|
|Avenger 2 S16|Rozbudowana biblioteka i widoki generatorów, producent podkreśla przypisania modulacji.|Porządkować bank według funkcji w aranżacji. Pokazywać aktywne trasy przy makrach.|
|ANA 2 S17|Przypisywane makra sterują zestawami parametrów.|Nazwy opisujące skutek, np. „Ostrość”, z listą celów.|
|FabFilter S47,76|Bezpośrednie wpisanie dokładnej wartości z klawiatury.|Oddzielić pole tekstu od gestu resetu na pokrętle.|
|JP-8000 S19,70|Tabela SUPER SAW rozróżnia Detune i Mix.|Podpis i bliskość dwóch funkcji ważniejsze niż realistyczne pokrętło.|
|Virus TI S20|Producent osobno omawia kompatybilność Virus Control i połączenie MIDI.|Rozdzielić stan instrumentu i dostępność funkcji hosta. Zgodność bieżącego Virus Control z FL NIEPOTWIERDZONA.|
|Push S51|Warianty pracy sprzętu z komputerem i samodzielnie.|Wzorować się na konsekwentnym rozdzieleniu miejsca gestu i odczytu. Nie rysować atrap złączy.|

### Macierz 20 zagadnień

|Obszar|Podstawa|Decyzja projektowa i próba odbiorowa|
|---|---|---|
|01 Hierarchia|S7,84–86|Preset, barwa, ruch, szczegół. Po wczytaniu rozpoznać źródło ruchu bez otwierania FX.|
|02 Moduły|S10,12|Stała kolejność źródła i filtra. Powrót z FX przywraca wybrany kontekst.|
|03 Gęstość|S3,4|Stabilne etykiety, jednostki i cyfry o równej szerokości. Próba z najdłuższą nazwą.|
|04 Przeciąganie|S1,6,83,35|Najazd, cel dozwolony, podgląd, zapis lub Esc. Równoważna ścieżka kliknięciami.|
|05 Bieżąca modulacja|S6,83|Baza jako liczba, zakres jako drugi łuk, aktualna wartość jako punkt. Brak telemetrii ukrywa punkt.|
|06 Oscylatory|S5,8|Zmiana modelu bez przesunięcia pitch. Niezgodne trasy wymienić przed zmianą.|
|07 ENV i LFO|S4,15,85|Węzeł i pole liczbowe edytują ten sam parametr. Skala czasu podpisana w ms lub podziałach.|
|08 FX|S10,13,16|Kolejność, bypass, miks i aktywne trasy widoczne razem. Zmiana kolejności tylko przy wsparciu silnika.|
|09 Presety|S14,17,40|Filtr rodziny, wyszukiwarka, ulubione, lokalne kopie. Esc odtwarza stan sprzed podglądu.|
|10 Unison|S70,77|Rozstaw, rozkład i panorama opisane oddzielnie. Test przy zerowej szerokości.|
|11 Filtr|S12,13|Krzywa z jednostkami i nazwą modelu. Bez danych tylko oznaczony schemat.|
|12 HiDPI|S33,52,75|Przenieść okno między monitorami w trakcie gestu. Sprawdzić ostrość i trafienie w uchwyt.|
|13 FL Studio|S33|Spacja i klawiatura nutowa po zamknięciu pola wracają do hosta. Test z obiema opcjami fokusu.|
|14 Automatyzacja|S32,34|Jeden gest od początku do końca. Last tweaked wskazuje bazę, ruch LFO jej nie nadpisuje.|
|15 Mysz i klawisze|S33,76|Pion, Shift, strzałki, Esc. Nie przechwytywać globalnie Ctrl+Z hosta.|
|16 Liczby|S47,76|Klik w wartość, przecinek albo kropka, Enter zatwierdza, Esc przywraca. Jednostki zależą od parametru.|
|17 Historia i A/B|S0 jako przykład operacji złożonej|Oddzielić przełączanie odsłuchu od nadpisania pamięci. Cofnięcie odtwarza również połączenia.|
|18 Renderowanie|S36,53,55|Zmierz otwarte, zasłonięte i zamknięte okno. Ogranicz odrysowania do zmienionych regionów.|
|19 Dostępność|S35,49,67|Tekst zwykły co najmniej 4,5:1 jako cel. Fokus, znak głębokości i nazwa niezależne od koloru.|
|20 Zgłoszenia|S36,52,53 i R4|Zbudować regresje dla obciążenia, DPI i cyklu życia okna przeglądarki.|

**Problemy użytkowników.** PEWNE — wątki Vital dotyczą obciążenia po otwarciu okna, Xfer opóźnień GUI Serum, Image-Line skalowania w Windows. Wątek Xfer nie dowodzi usterki Serum 2. NIEPOTWIERDZONE — częstość, wspólna przyczyna, ranking produktów, aktualność zgłoszeń i porównywalne wyniki CPU. Nie ma reprezentatywnej próby do określenia „najczęstszych” problemów ani pełnej weryfikacji Undo, czytników ekranu i skrótów dla każdej wersji. Priorytet regresji wynika z kosztu przerwania pracy.

## 04 / Kultura wizualna i nazwa

**PEWNE • kontekst.** Hiszpańskojęzyczne opracowanie S21 opisuje przenoszenie aktywności z Barcelony na tereny przemysłowe i wymienia Scorpię w Òdenie. Katalońskie 3Cat i Enderrock S42–43 opisują kulturę uczestników oraz późniejszą pamięć o scenie. W relacji 3Cat z początku nowego tysiąclecia wyróżniają się Xquè i Pont Aeri. Materiał S65 dokumentuje związek Chasis z Mataró i zapowiedź lokalu w Argentonie. Nie sprowadzałbym tej historii do jednej miejskiej dyskoteki ani jednego roku. Katalog IVAM S23 dotyczy Walencji. To porównanie hiszpańskiej grafiki klubowej, nie dowód pochodzenia katalońskiego druku.

|Materiał oglądany w reprodukcji|PEWNE • co widać|PRAWDOPODOBNE • użyteczne przełożenie|
|---|---|---|
|Pont Aeri, druk opisany jako 1997 [fotografia](https://www.ebay.com/itm/203908562544)|Szeroki biały nagłówek, ciemny błękit, czerwony komunikat, mniejsze znaki u dołu.|Jedna nazwa presetu i wyraźnie inna waga polecenia. Odrzucić skrzydła i logotyp.|
|Scorpia, zestaw opisany jako 1998 [fotografia](https://www.ebay.es/itm/334275235125)|Portret, jasne ciasne litery na czerni, pionowe pola, wysoki kontrast.|W A czarne pasy nawigacyjne. Unikać skondensowanego kroju w liczbach.|
|Xque? Vol. 6 [reprodukcja](https://temazosremember.com/cancion.php?id=xque-vol-6), także S26|Niebieski otok, metaliczny środek, znak na osi, numer tomu.|Jeden punkt ciężkości i numeracja sekcji. Srebro jako kolor płaszczyzny bez imitacji śrub.|
|Chasis 19 Aniversario [okładka](https://soundcloud.com/chasis-discoteca/chasis-19-aniversario-live-1)|Czerwony koncentryczny znak na jasnej powierzchni. Ukośny akcent w opisie wydania.|Koncentryczny odczyt bazy i głębokości. Czerwień tylko w roli funkcjonalnej.|
|Zestaw różnych formatów [zdjęcie](https://es.wallapop.com/item/flyers-musica-makina-731285862) i relacja S22|Obok prostokątów występują wycięcia i koło. Autor wspomina obieg papierowych ulotek w miejscach spotkań.|Widok powinien być rozpoznawalny w małej reprodukcji. Próba z zakrytym logo i w skali szarości.|

Datowanie ofert jest opisem sprzedających. Autentyczność, dokładne barwy druku, autorzy i krój pisma NIEPOTWIERDZONE. Nie ma podstaw do uznania czerwieni i srebra za uniwersalną paletę gatunku. Divucsa S80 opisuje znaczenie kompilacji i swojej marki Bit Music. Własny system banków może rozróżniać serię, rodzinę i tytuł przez konsekwentną typografię. Nie przypisuję wymienionych okładek tej wytwórni bez katalogu wydania.

**Sprzęt.** S19,70 dają punkt odniesienia dla bezpośredniej kontroli supersaw. Virus TI S20 reprezentuje późniejszą integrację sprzętu i komputera. Dzisiejszy Push S51 podpowiada, że gest ma mieć przewidywalne miejsce niezależnie od trybu pracy. NIEPOTWIERDZONE — wyposażenie konkretnych studiów i użycie tych urządzeń w poszczególnych nagraniach. Wniosek projektowy: zachować krótki napis, stałe osie i grupowanie, usunąć odbicia oraz tekstury.

|Nazwa robocza|Sens i możliwa wada|
|---|---|
|**TRACCIÓ**|Katalońskie skojarzenie z napędem. Mocne zakończenie Ó daje znak rozpoznawczy w nagłówku. W wyszukiwarce także TRACCIO.|
|CONTRAPOLS|Zbitka kojarząca się z kontrą i pulsem. Dobra dla basu, mniej czytelna dla odbiorcy spoza sceny.|
|VOLTATGE|Napięcie i sprzęt studyjny. Pasuje do B, słabiej wskazuje gatunek.|
|TALL 98|Krótki rytmiczny napis i skojarzenie z cięciem filtra. Data niepotrzebnie ogranicza późniejsze banki.|

Wszystkie są propozycjami. Dostępność znaków, domen, nazw VST, naturalność neologizmów i odbiór przez katalońskich producentów NIEPOTWIERDZONE. Nazwa pliku nie ustala identyfikatora produktu.

## 05 / Audyt DOOMSDAY

PEWNE • przegląd statyczny wskazanych dokumentów i wybranych fragmentów kodu, bez kompilacji. R0–R15 i przedmiotowe pliki R16–R20 podlinkowane na końcu. Wnioski dla nowego edytora są propozycjami.

|Pliki|Co już istnieje|Decyzja|
|---|---|---|
|R0–2 AGENTS, CLAUDE, Shared README|Konwencje współpracy, podział projektu, współdzielone źródła i testy.|Trzymać GUI lokalnie w Makina. Bez zmiany wspólnego wyglądu innych instrumentów.|
|R3 DESIGN|Minimal / flat, Inter, cienki łuk 270°, drugi łuk modulacji, ciepły i chłodny akcent, nagłówek 56 px.|Zachować rozpoznawalną geometrię. Przetestować większe podpisy i jasną wersję tokenów C. Nagłówek 64 w studium to świadome odstępstwo.|
|R4 LESSONS, R7 UI.cpp|Opisano dawny crash po podłączeniu modelu listy przed ustawieniem właściciela. W obecnym fragmencie catModel.owner jest wcześniej niż setModel.|Utrzymać kolejność, odłączyć model przed destrukcją. Testować szybkie otwieranie, filtr pusty, zamknięcie w trakcie odczytu.|
|R5 RESEARCH|Istnieją notatki m.in. o Vital, Spire i FabFilter.|Zachować jako kontekst projektu. Aktualne decyzje oprzeć też na źródłach producentów.|
|R6–7 UI.h/.cpp|StageLookAndFeel, Knob, Switch, Choice, Meter i kod przeglądarki. Nagłówek zależy od DoomsdayDSP.h.|Ponownie użyć wzorów zachowania i zarządzania listą. Nie wciągać zależności DSP do warstwy rysowania.|
|R8–9 Flat.h/.cpp|Tokens, FlatLookAndFeel, Knob, Toggle, Segmented, TabStrip. Slider ma edytowalne pole pod osią i czułość zależną od rozmiaru.|Pierwszy kandydat do adaptacji. Lokalny adapter dla dwóch łuków, klawiatury, większego trafienia i trybu jasnego. Sprawdzić, które kolory są stałe.|
|R10 Brand|drawBadge i proporcjonalny znak do buforowanego tła.|W docelowym nagłówku zastosować oryginalny badge, w HTML jest tekst zastępczy.|
|R11 ParamMenu|Menu hosta, touchForHost, freeze i animowany RandomMover z zegarem 60 Hz.|Wykorzystać ścieżkę menu po próbie w FL. Nie uruchamiać losowania ani sztucznych gestów do rysowania modulacji.|
|R12 GUI_V2|Kierunek Clean Console i jawna preferencja czytelności.|Przejąć hierarchię i oszczędność. Unikać kopiowania organizacji kicka.|
|R13, R16–20 FourGE1|Ekran 1456 × 942, wybór lane, LaneDock i wykresy obwiedni, panele boczne, zegar 30 Hz.|Zachować edycję wybranego obiektu w miejscu. Nie zmniejszać całej dużej planszy, gdy kończy się wysokość.|
|R14 FourTune|TuneCanvas integruje syntezę, modulację, FX i presety. Odświeżanie 20 Hz.|Wykorzystać podział odpowiedzialności. Podstawowe ruchy pozostawić widoczne na głównej stronie.|
|R15 ScreamAlpha|AlphaScope, ModGraph, transformacja punktów toScreen, zegar 30 Hz.|Przenieść zasadę wspólnej transformacji dla rysowania i trafień. Pomiar kosztu oddzielnie od założeń o częstotliwości.|

**Od podstaw** — opis możliwości dostarczany przez silnik, indeks tras w obie strony, rozdzielenie podglądu i zapisu, semantyka A/B, dostępne uchwyty, czytelna lista wyjątków przy zmianie modelu. Żaden z zegarów istniejących edytorów nie jest dowodem wydajności nowego.

## 06 / Od brzmienia do interfejsu

PEWNE — tematy rayadas/pitos, leadów oraz bajo/contra występują w hiszpańskich poradnikach S28,29,73,74. S72 pokazuje metodę hoovera z obwiednią wysokości. S70 i S77 opisują różne narzędzia poszerzania. Dalej PRAWDOPODOBNE • hipotezy do odsłuchu, nie recepty na jedyny historycznie poprawny dźwięk. Wszystkie kontrolki zastępcze.

|Rodzina|Eksperyment od Init|Co ma być pod ręką i jak rozpoznać pomyłkę|
|---|---|---|
|Pitos|Wysoki rejestr, spróbuj impulsu, skróć artykulację, porównaj ruch kształtu z ruchem odcięcia. Wyciszaj po jednym przypisaniu.|Pitch, Shape, czas, Cutoff i znak obwiedni. Jeśli całe brzmienie tylko się ścisza, sprawdź, czy edytujesz właściwą obwiednię.|
|Lead|Zacznij od czytelnego centrum piły, zwiększaj rozstrojenie i osobno szerokość. Sprawdź krótkie nuty bez przestrzeni.|Rozkład i Width razem. Odsłuch mono po stronie DAW, aby nie oceniać stroju wyłącznie po szerokości.|
|Hoover|Najpierw ruch wysokości przy oszczędnym rozstrojeniu, następnie ruch barwy i szerszy zespół. Porównaj kierunki obwiedni.|ENV → Pitch z widocznym znakiem i czasem powrotu. LFO → Shape, jeżeli model pozwala. Oddzielić jednorazowy ruch od cyklu.|
|Offbeat Bass|W Piano Roll umieść nuty pomiędzy uderzeniami. Porównaj długość nuty, wygasanie amplitudy i zamknięcie filtra. Sprawdź mono.|Krótki Release i Decay, baza filtra i głębokość osobno. Pozycja rytmiczna wynika z MIDI. Nazwy bajo i contra wymagają doprecyzowania z producentem.|

Rave Stab i Pluck wykorzystają skróconą ścieżkę artykulacji. Bouncy Bass wymaga sprawdzenia powrotu między nutami, Supersaw rozkładu, Acid zachowania filtra i przejść nutowych, FX dłuższych krzywych. To kryteria rozmowy z Claude. Brak decyzji o dodatkowych generatorach.

### Hierarchia przyszłego instrumentu

1. **Stały pasek** — marka, nazwa i oznaczenie zmian, poprzedni/następny, zapis kopii, historia, bieżąca pamięć i kopiowanie, ustawienia. W przeglądarce przywróć poprzedni stan po Esc. Przy zmianie brzmienia zachowaj rozmiar i ustawienia dostępności.
2. **Ekran podstawowy** — aktywne źródło z nazwą modelu, wybór kolejnego tylko jeśli występuje, strój, charakter i unison. Nazwa kontekstu to część nagłówka. Przełączenie źródła nie przestawia filtra. Nie pokazuj fikcyjnych oscylatorów w nieaktywnych slotach.
3. **Filtr i głosy** — model, charakterystyka, odcięcie, rezonans, przyczyna ruchu. Mono, legato, polifonia i glide tylko według możliwości. Wyszarzenie ma wskazywać powód, np. funkcja niedostępna w trybie. Wykres ma odróżniać charakterystykę od analizatora wyjścia.
4. **Ruch** — przycisk źródła, podgląd o jednoznacznej osi czasu, bezpośrednie liczby, powiększenie w miejscu. Wybrany punkt dostępny strzałkami. LFO pokazuje podział, fazę, sposób startu i synchronizację, o ile istnieją. Przejście ms ↔ tempo nie może zmieniać czasu bez ustalonej reguły.
5. **Trasy** — widok wszystkich lub tylko dla wyboru. Wiersz: źródło, pełny cel, znak, wartość, pominięcie i usuń. Powtórzenie istniejącego przypisania wybiera wiersz. Niedozwolony cel wyjaśnia przyczynę. Przepełnienie ma licznik i przewijanie, bez zwężania etykiet.
6. **Makra i FX** — w głównym widoku skrót z nazwą efektu, stanem i najistotniejszym regulatorem. Szczegóły w osobnym panelu z powrotem do ostatniego wyboru. Bypass zachowuje wartości. Makro ujawnia cele i zakresy. Zmiana kolejności nie zmienia tożsamości parametrów.
7. **Bank** — filtrowanie rodzina → charakter → własne/ulubione. Strzałki wybierają, Enter zatwierdza, Esc anuluje. Brak domyślnego odtwarzania nut. Zapis kopii z nową nazwą, oddzielna operacja nadpisania. Puste wyniki proponują wyczyszczenie filtrów. Błędny plik pozostawia poprzedni stan.
8. **Globalne i pomoc** — skala, kontrast, ilość ruchu, język podpowiedzi i diagnostyka wersji. Pasek dolny wprost opisuje skutek, jednostkę, zakres i gest. Narzędzia hosta zależne od dostępności. Podpowiedź nie zasłania edytowanego uchwytu.

Punkty powyżej określają zachowanie przyszłych ekranów. W HTML istnieją wyłącznie skróty ekranu głównego. Nie ma edytora punktów, pełnego banku, odsłuchu, działającego powiązania makr z celami ani opcji globalnych.

## 07 / Trzy projekty tego samego ekranu

[Interaktywny ekran](../Design/TRACCIO.html) • lokalne fragmenty adresu #A, #B, #C. Pasek porównania 56 px jest poza instrumentem. Wspólna plansza 1200 × 726 px, góra 64, trzy pasy 244 / 244 / 130 rozdzielone linią 1 px, dół 42. Margines wewnętrzny 16 × 12. Projekt bazowy dla myszy. W HTML Segoe UI, cyfry Consolas. Docelowo Inter z cyframi tabelarycznymi po sprawdzeniu metryk. Dane wszystkich wariantów identyczne.

|Cecha|A • IBERIA 98|B • CATALUNYA|C • NEO MÁKINA|
|---|---|---|---|
|Układ|Równe trzecie. OSC, filtr i ENV w górze. Trasy pośrodku.|372 / 432 / 394. Źródła ruchu po lewej, pion OSC i filtr w środku.|360 / 356 / 482. Górą przebieg toru, prawa kolumna to filtr i jego połączenia.|
|Paleta tło / pole / tekst|#D4D7DA / #EFF1F2 / #131417|#191C20 / #24282E / #F3F5F7|#F4F4EF / #FFFFFF / #17202A|
|Wartość / modulacja / linia|#A21022 / #144BA0 / #989FA6|#FFC15C / #83D6EA / #555D65|#174FC1 / #A13417 / #ADB3B8|
|Typografia|32 ciężka kursywa, 14 pochyłe nagłówki z numerem.|23 monospace z odstępem 2, nagłówki 14, liczby 15 na czerni.|26 ciężki zwarty znak, pionowy znacznik, proste podpisy 14, liczby 15.|
|Pokrętła|60 px, Cutoff 76, szeroki łuk 8 jednostek SVG.|65 px z ciemnym środkiem i bocznym polem wartości, ENV w pionie.|62 px, filtr 78 × 73, otwarta oś 270°, nacisk na liczby i połączenia.|
|Przyciski i przełączniki|Prostokątne, mocne odwrócenie czerwieni. Mono/Poly jako para.|Płaskie klawisze, aktywny bursztyn i ciemny napis. Delay ON/Bypass.|Cienki obrys, wypełnienie kobaltem tylko dla wyboru. Pole liczbowe bez ramki w spoczynku.|
|Wykresy|Czerwona linia, wspólne linie pionowe. Filtr na osi środka.|Bursztyn na #101215, wysokie okno 94 px poza ENV.|Błękit na bieli. Dłuższy wykres filtra i suwaki głębokości.|
|Mod / przeciąganie|Niebieski drugi łuk i przerywany cel. Chwyć ENV i upuść na Cutoff.|Błękitny łuk. Prawy klik na Pitch zaznacza cel, następnie ENV.|Ceglasty łuk i znak w wierszu. Klik LFO, klik Shape, dostrój głębokość.|
|Koszt|Ciemne pasy rywalizują z wykresami, długa droga LFO do OSC.|Obrót uwagi ze środka na lewo. Prawy klik konkuruje z menu FL.|Więcej światła przy pracy nocnej, ruch ENV do filtra przez prawie całe okno.|

**Stany wspólne.** Stan niewybrany pozostaje obrysowany, niedostępne Cofnij/Ponów są przygaszone. Wybrany stan ma wypełnienie. Na celu przeciągania zmienia się tło. Esc anuluje wybór. W produkcji dodać symbol zaznaczenia także do Mono/Poly i komunikat dla czytnika. B w JUCE powinien udostępnić „Przypisz źródło” jako pozycję wspólnego menu. Wszystkie gesty są dostępne w każdym układzie, różni się wyróżniona droga i rozmieszczenie.

**Obsługa HTML.** Przeciągnij pokrętło w pionie, z Shift wolniej. Kliknij liczbę, wpisz wartość 0–100 i Enter. Dwuklik w sam łuk lub Home przywraca Init. Strzałki zmieniają wartość. Kliknij ENV albo LFO i cel lub przeciągnij źródło. Głębokość jest w Routes, × usuwa. Zapisz tworzy kopię pod nową nazwą w pamięci lokalnej przeglądarki, jeśli jest dostępna. Zmiana przeglądarki lub ścieżki może odłączyć bank. Brak plików presetów VST. Makra zapisują własną pozycję. Wykresy przeliczają geometrę przykładu, nie są pomiarem dźwięku. Wartości są zaokrąglane do liczb całkowitych.

## 08 / Próba ergonomii

PRAWDOPODOBNE • analiza drogi od Init, bez czasu odsłuchu. Jedna zmiana kontrolki = jeden gest, przesunięcie źródła na cel = jeden, wskazanie dwóch obiektów = dwa. Wybór z listy liczę jako jedną decyzję, bez kliknięcia otwierającego. To rachunek scenariusza, nie pomiar pracy. A wykorzystuje przeciąganie, B cel → źródło, C źródło → cel.

|Zadanie i wspólny punkt końcowy|A|B|C|Zmiany zakładki|
|---|---|---|---|---|
|Pitos • Pulse, Pitch, Shape, Decay, Cutoff, ENV → Cutoff, głębokość|7, najważniejsze w jednym pasie|8, powrót do lewego ENV|8, głębokość pod filtrem|0|
|Hoover • Pulse, Detune, Width, Decay, ENV → Pitch, LFO → Shape, obie głębokości|8, daleki LFO|10, cele obok źródeł|10, powrót do Routes|0|
|ENV → Cutoff i ustawienie głębokości|2|3|3|0|
|Unison • Detune i Width|2, lewy dół syntezy|2, prawa góra|2, górny środek|0|
|LFO → Shape bez korekty|1|2|2|0|
|Offbeat • Mono, Decay, Release, Cutoff, ENV → Cutoff, głębokość|6|7|7|0 + nuty w DAW|
|Zapis kopii|Okno, nazwa, zapis|Tak samo|Tak samo|0, jeden dialog|
|Porównanie|Kopiuj, przełącz, edytuj, przełącz|Tak samo|Tak samo|0|
|Widoczność podstaw i praca bez instrukcji|Filtr wyróżniony, chwyt wymaga odkrycia|Wyraźne wartości, PPM mniej oczywisty|Pełna ścieżka w tekście, szerokie Routes|Bez zmiany strony|

Wspólny najkrótszy wariant przeciągania daje te same liczby we wszystkich trzech. Nie należy z tej tabeli wyciągać wniosku, że A jest szybsze. W A/B wybór aktywnej pamięci jest po lewej stronie symbolu ⇄. Rozważyć dwa odrębne przyciski z kontrolką stanu. W 1080p przy skali 100% jest geometryczny zapas. Czytelność przy 125–150%, zmęczenie oraz obsługa bez instrukcji są NIEPOTWIERDZONE.

**PEWNE • test wykonany na lokalnym HTML.** Edge w trybie bezokienkowym, okno 1920 × 1080. Kopia testowa kolejno wybrała A/B/C, Init, dodała ENV → Cutoff i LFO → Shape przez funkcje modelu, sprawdziła liczbę tras, wpisała Pitch 74 przez procedurę pola, sprawdziła cofnięcie do 50 i powrót do 74, klik programowy kopiowania i zmiany pamięci, wywołała procedurę zapisu i sprawdziła nazwę. W końcowym stanie porównano scrollWidth/Height z clientWidth/Height sekcji, nagłówka, stopki i pól pokręteł z tolerancją 1 px. Po poprawkach brak wykrytych przepełnień tych kontenerów. Wykonano też zrzuty widoków przy 1210 × 820. Test nie symulował fizycznego chwytu myszy, odtworzenia banku po restarcie, hiDPI, czytnika, audio, kosztu klatki ani pracy w FL. Nie dowodzi braku wszystkich kolizji.

**Test do przeprowadzenia z ludźmi.** Rozdzielić kolejność ABC, BCA, CAB. Najpierw bez podpowiedzi ustnej, potem z krótką demonstracją. Ten sam preset i MIDI, osobno praca z Init. Rejestrować czas do pierwszego poprawnego przypisania, liczbę pomyłek celu, powroty, prośby o pomoc i rozpoznanie aktywnej pamięci. Przy prototypie audio dodatkowo wyrównać głośność porównania. C utrzyma pierwszeństwo, jeżeli usuwanie i korekta tras okażą się łatwiejsze bez pogorszenia drogi do pierwszego pitosa. Jeżeli dominują gesty obwiedni wysokości, powtórzyć test B.

## 09 / Plan JUCE 8 • specyfikacja do uzgodnienia

Podstawa API S31–32,55,66–67,75,82. Dokumentacja master jest ruchoma. Zweryfikować sygnatury z wersją przypiętą do budowy. Poniżej propozycja, bez implementacji.

|Warstwa|Odpowiedzialność|Granica|
|---|---|---|
|Editor → Shell → Header, Main, Inspector, Status|Układ, pamięć wyboru, kolejność fokusu, komunikaty, nakładki.|Zamknięcie okna nie usuwa stanu instrumentu.|
|Theme, Metrics, LookAndFeel|Tokeny semantyczne tła, tekstu, bazy, zakresu i ostrzeżenia. Inter osadzony po sprawdzeniu licencji, pomiar najdłuższej liczby.|Zmiana motywu unieważnia cache, nie dotyka parametrów.|
|SourcePanel, UnisonView, FilterView, VoicePanel|Widoki kontekstu budowane z deskryptorów.|Brak parametru usuwa zależną kontrolkę. Nie zgadywać identyfikatora.|
|CurveEditor, ModSource, RouteList, ParamControl|Transformacja jednostki ↔ ekran, wskazanie źródła i celu, edycja liczb.|Jedna wspólna ścieżka gestu dla myszy, tekstu i dostępności.|
|FxOverview, MacroStrip, Browser, Compare|Widoki zapisanych stanów i polecenia edycji.|Bank i historia żyją poza paint. Odczyt plików poza audio i obsługą gestów.|
|ParamRegistry, Binding, RouteIndex, VisualSnapshot|Mapowanie ID, możliwości, źródła aktualizacji i dane do rysowania.|Procesor posiada parametry. GUI nie przechowuje referencji do żywego głosu.|

### Zdarzenia, zapis i automatyzacja

- Przy istniejącym APVTS zastosować SliderAttachment dla standardowych suwaków S31. Przy własnych gestach ParameterAttachment S32. Najpierw utworzyć kontrolkę, później attachment, niszczyć odwrotnie. Nie powielać powiadomień przez jednoczesny drugi listener. Pobranie wartości początkowej po zbudowaniu widoku.
- Przeciąganie rozpoczyna beginGesture, potem setValueAsPartOfGesture w jednostkach oczekiwanych przez attachment, na końcu endGesture również po utracie chwytu. Wpis i reset jako setValueAsCompleteGesture. Normalizację, kroki, tekst i jednostki pobierać z właściwego parametru. Żadnego zapisu bazowego z timera.
- Zmiana z hosta odświeża widok bez echa do hosta. Podczas edycji tekstu nie niszczyć wpisu. Przy konflikcie wskazać zmianę zewnętrzną i umożliwić anulowanie. Oddzielić historię działań lokalnych od odtwarzania automatyzacji. Nie obiecywać wspólnej historii FL i VST.
- Stabilne ID niezależne od pozycji w panelu. Jeśli głębokości są automatyzowane, trasa wymaga trwałej tożsamości albo stabilnych slotów uzgodnionych z Claude. Wyjaśnić los obwiedni hosta po usunięciu trasy. Menu hosta przez istniejący mechanizm, o ile działa. Ścieżka zapasowa w FL to poruszenie bazą i Last tweaked S34.
- A/B przechowuje dwie wersjonowane migawki stanu brzmienia, bez rozmiaru okna i ustawień globalnych. Kopiowanie jest jawne. Przed zastosowaniem sprawdzić zgodność modeli i tras. Procesor odpowiada za bezpieczne przełączenie i priorytet automatyzacji. Zapis presetu do pliku tymczasowego, walidacja, zastąpienie po sukcesie. Nie zapisywać cudzej biblioteki ani ścieżek prywatnych w repo.

### Wątek audio i rysowanie

1. DSP wystawia tylko gotowe do prezentacji, ograniczone dane. Dla niezależnych liczb uzgodnione atomiki, dla spójnej ramki jednokierunkowa kolejka SPSC z pamięcią zaalokowaną wcześniej, np. AbstractFifo S66 i własny bufor. Producent nie czeka. Pełna kolejka oznacza pominięcie nowej ramki. Konsument czyta dostępne i rysuje ostatnią. Jeden konsument na kolejkę. Przy wielu edytorach osobna dystrybucja poza audio.
2. Bez GUI w processBlock, bez blokad, alokacji, logowania, operacji plikowych, wywołań repaint ani kopiowania drzewa stanu w audio. GUI nie liczy filtrów, oscylatorów ani FFT. Krzywe odpowiedzi i dane sygnału dostarcza warstwa pomiarowa uzgodniona z Claude. GUI przelicza współrzędne, etykiety i ścieżki.
3. Dla wielu głosów ustalić definicję znacznika, np. ostatni aktywny głos albo zakres min–max. Opisać odczyt. Po zaniku danych usunąć znacznik. Stała baza i granice pozostają. Brak danych nie oznacza zera.
4. Jeden zegar na wątku wiadomości, początkowo 30 Hz dla aktywnego wykresu i 10–15 Hz dla mniej ważnych wskazań. Reakcja na gest natychmiast. Zatrzymać aktualizację niewidocznych paneli. repaint tylko brudnego regionu. S55 opisuje asynchroniczne odmalowanie, więc zegar nie gwarantuje liczby klatek.
5. Buforować tło, znak, podziałki i statyczne ścieżki według wymiarów, motywu i rzeczywistej skali. Nie buforować całego drzewa z animowanymi dziećmi. Zmniejszyć alokacje w paint, ograniczyć próbki rysunku do rozdzielczości widoku. Ocenić domyślny renderer przed decyzją o akceleracji.

### Skala, dostępność i próby odbiorowe

- Współrzędne logiczne, proporcje w resized, rozmiar przez setResizable i setResizeLimits S75. Rozpocząć od 1200 × 726. Poniżej dostępnej wysokości 726 przejść na krótsze wykresy i boczne wartości, zachować podpisy. Przy 150% ekran 1920 × 1080 daje teoretycznie 1280 × 720 logicznych jeszcze przed paskami. Konieczny kompakt, sama geometria HTML nie wystarczy. Nie mnożyć skali hosta ponownie. Przeliczać trafienia i cache po przeniesieniu między ekranami.
- Cele dla projektu: etykiety 14 px, liczby 15–16, aktywne pola minimum 28 × 28 logicznych, większe uchwyty niż widoczne punkty. WCAG S35,49 jako punkt odniesienia, nie certyfikat wtyczki. Sprawdzić kontrast każdej pary i stany fokusu. JUCE AccessibilityHandler S67 dla ról, odczytów i działań niestandardowych. Kolejność Tab zgodna z wybranym układem, Esc oddaje fokus.
- Testy jednostkowe: formatowanie i powrót wartości, skrajne zakresy, krzywe logarytmiczne, przecinek, NaN, jednostki, zmiana modelu i odrzucone cele. Testy komponentów: utrata chwytu, duplikat trasy, undo, redo, zmiana A/B, pusta lista i zamknięcie okna w trakcie callbacku. Asynchroniczne callbacki używają słabego uchwytu do komponentu.
- Windows + FL VST3: 1080p i 1440p przy 100/125/150/200%, różne DPI monitorów, menu hosta i Last tweaked, zapis automatyzacji oraz odczyt po ponownym otwarciu FLP. Test z zamkniętym GUI i jednoczesnym ruchem MIDI. Sprawdzić obie opcje fokusu wrappera S33, Spację i wpisywanie nazwy.
- Porównać ten sam projekt z zamkniętym GUI, bezczynnością, ciągłym gestem i maksymalnym wspieranym ruchem. Raportować CPU procesu i audio, liczbę przerw, p95 czasu paint, pamięć po wielokrotnym otwarciu i regiony odmalowania. Kryterium wstępne: brak dodatkowych przerw i wycieków względem powtarzalnej próby bazowej. Test regresji guistress z R4 dostosować po utworzeniu celu testowego. Wszystkie te próby są planowane.

## 10 / Do uzgodnienia z Claude

|Potrzebne dane|Co od nich zależy|
|---|---|
|Wersjonowana lista stabilnych ID, nazwa, grupa, typ, jednostka, zakres, krok, domyślna, konwersja, skróty, automatyzowalność|Kontrolki, format, reset i zgodność FLP.|
|Modele i ich możliwości, dostępne instancje, zależności, dopuszczalne kombinacje, zmiana modelu i migracja|Rozmiar selektora i obsługa znikających celów.|
|Źródła i cele, polaryzacja, zakres głębokości, sumowanie, ograniczenia i zasady duplikatów|Macierz, walidacja przed upuszczeniem, łuk i odczyt.|
|Globalne lub na głos, wybór głosu do wizualizacji, liczba i częstotliwość migawek, własność bufora|Prawdziwy znacznik modulacji i koszt odświeżania.|
|Znaczenie unison, rozkładu, panoramy, czasu, synchronizacji, wyzwalania i powrotu wysokości|Wykresy bez fałszywych zależności.|
|Topologia FX, czy kolejność jest stała, bypass, ogony, mapowanie makr|Zakres edycji i bezpieczne porównanie.|
|Wersja stanu, inicjalizacja, zasady presetów, A/B, automatyzacji i historii|Kto wykonuje operację i jak ją cofnąć.|
|Po jednym zatwierdzonym przypadku Pitos, Lead, Hoover, Offbeat z opisem pierwszych zmian|Priorytety na ekranie i późniejsza próba odsłuchowa.|

Bez decyzji o liczbie modułów. Wystarczy najpierw minimalny opis dostępnych funkcji i jednostek, z jednoznacznym oznaczeniem rzeczy otwartych.

## 11 / Pytania do właściciela

1. Który układ wybrałbyś po poprawieniu tego samego pitosa w trzech widokach? Co powinno pozostać zawsze pod ręką?
2. Zaczynasz częściej od Init czy od gotowego brzmienia? Czy potrzebujesz szybkiego przechodzenia po banku podczas gry?
3. Czy „Offbeat Bass” ma dla Ciebie obejmować również osobną kontrę, czy to oddzielne rodziny w banku?
4. Przy jakiej skali Windows pracujesz w FL i ile wysokości zajmują paski? Czy częściej pracujesz nocą?
5. Czy zostawić angielskie nazwy studyjne z pomocą po polsku? Która nazwa nadaje się do dalszego sprawdzenia?

## 12 / Źródła i ślad audytu

S0 • [Xfer, Serum 2 User Guide](https://xferrecords.com/manual/serum-2/docs), Getting Started, operacje na modułach i presetach. Link do dokumentacji zamiast wygasającego adresu PDF.

- S1 • [Modulation | David Vogel](https://davidmvogel.com/docs/Vital/UserGuide/Modulation)
- S2 • [Pigments Play - General Questions – Arturia FAQ](https://support.arturia.com/hc/en-us/articles/28954670323996-Pigments-Play-General-Questions)
- S3 • [Spire Manual ENG](https://static.reveal-sound.com/downloads/manuals/Spire_Manual_ENG.pdf#page=18)
- S4 • [LennarDigital, Sylenth1 User Manual](https://www.lennardigital.com/files/Sylenth1Manual.pdf#page=20)
- S5 • [Serum 2: Advanced Hybrid Synthesizer](https://www.xferrecords.com/products/serum-2)
- S6 • [Vital - Spectral Warping Wavetable Synth](https://vital.audio/index.html)
- S7 • [Pigments Virtual Synthesizer | Arturia | Arturia](https://www.arturia.com/store/software-instruments/pigments)
- S8 • [Spire Manual ENG](https://reveal-sound.com/downloads/manuals/Spire_Manual_ENG.pdf#page=11)
- S9 • [System requirements | LennarDigital](https://www.lennardigital.com/sylenth1/specs.php)
- S10 • [Kilohearts Docs - Phase Plant](https://kilohearts.com/docs/phase_plant)
- S11 • [Hive 2: Sleek, streamlined, supercharged | u-he](https://u-he.com/products/hive/)
- S12 • [Diva | u-he](https://u-he.com/products/plug-ins/diva/index.html)
- S13 • [Synapse Audio Software DUNE 3](https://www.synapse-audio.com/dune3.html)
- S14 • [Play View | Current Manual | Minimal Audio](https://manual.minimal.audio/current-manual/overview-and-navigation/play-view)
- S15 • [Performers](https://docs.native-instruments.com/online-guides/massive-x-manual/en/performers)
- S16 • [Vengeance Sound – Mother of Synthesis](https://www.vengeance-sound.com/plugins/vengeance-producer-suite-avenger-2)
- S17 • [ANA 2.5 Software Synthesizer Plugin | Sonic Academy](https://www.sonicacademy.com/products/ana-2)
- S19 • [Roland - JP-8000 | Synthesizer](https://www.roland.com/pl/products/jp-8000/)
- S20 • [Compatibility information | The Virus TI - Totally Integrated Synthesizers](https://www.virus.info/virusti/compatibility)
- S21 • [Música mákina: origen, historia y discotecas](https://stoom.es/revista/musica-makina)
- S22 • [Flyers; El arte impreso de barra de bar de los años 90. - Makineros 90's | Web y tienda Oficial](https://makineros.com/flyers-el-arte-impreso-de-barra-de-bar-de-los-anos-90/)
- S23 • [Ruta gráfica – Tienda IVAM](https://tienda.ivam.es/es/producto/ruta-grafica/)
- S26 • [flyer discoteca xque girona techno pastis buenr - Compra venta en todocoleccion](https://www.todocoleccion.net/musica-coleccion/flyer-discoteca-xque-girona-techno-pastis-buenri-frantic-johny-bass-abril-2002~x579776747)
- S28 • [TUTORIAL MAKINA( CAPITULO 9) RAYADAS(pitos,screech) - YouTube](https://www.youtube.com/watch?v=AFZdKwuTb2k)
- S29 • [COMO PRODUCIR MAKINA CLASICA (CAPITULO 1 KICK & BASS) ESTILO PONT AERI, XQUE, CHASIS, SCORPIA - YouT](https://www.youtube.com/watch?v=-mZRC7qcz4U)
- S31 • [JUCE: juce::AudioProcessorValueTreeState::SliderAttachment Class Reference](https://docs.juce.com/master/classjuce_1_1AudioProcessorValueTreeState_1_1SliderAttachment.html)
- S32 • [JUCE: juce::ParameterAttachment Class Reference](https://docs.juce.com/master/classjuce_1_1ParameterAttachment.html)
- S33 • [Plugin Wrapper](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/wrapper.htm)
- S34 • [Menu Bar](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/menu_tools.htm)
- S35 • [Understanding Success Criterion 2.5.7: Dragging Movements | WAI | W3C](https://www.w3.org/WAI/WCAG22/Understanding/dragging-movements)
- S36 • [High CPU usage when GUI is open - Bugs - Vital](https://forum.vital.audio/t/high-cpu-usage-when-gui-is-open/3016)
- S39 • [Reveal Sound Spire review | MusicRadar](https://www.musicradar.com/reviews/tech/reveal-sound-spire-579146)
- S40 • [Lennardigital Sylenth1 review | MusicRadar](https://www.musicradar.com/reviews/tech/lennardigital-sylenth1-22935)
- S42 • ["Ser maquiner és un estil de vida, una evasió total i absoluta. És molt més que anar de festa"](https://www.3cat.cat/3catinfo/ser-maquiner-es-un-estil-de-vida-una-manera-devasio-total-i-absoluta-es-molt-mes-que-anar-de-festa/noticia-amp/3356107/)
- S43 • [EDR : La història de la música màkina arriba al 'Sense Ficció' de 3Cat](https://www.enderrock.cat/edr/numero569/noticia/3471)
- S47 • [FabFilter Simplon Help](https://www.fabfilter.com/downloads/pdf/help/ffsimplon-manual.pdf#page=7)
- S49 • [Understanding Success Criterion 1.4.3 | Understanding WCAG 2.0](https://www.w3.org/WAI/GL/2016/WD-UNDERSTANDING-WCAG20-20160628/visual-audio-contrast-contrast.html)
- S51 • [Push tech specs | Ableton](https://www.ableton.com/en/push/tech-specs/)
- S52 • [HighDPI: Scaling of VST plugins still not working on Windows | Forum](https://forum.image-line.com/viewtopic.php?t=330174)
- S53 • [XferRecords.com Forums: Serum GUI lag](https://xferrecords.com/forums/general/serum-gui-lag)
- S55 • [JUCE: juce::Component Class Reference](https://docs.juce.com/master/classjuce_1_1Component.html)
- S61 • [Pigments Manual 2026 Arturia](https://www.arturia.com/support/downloads-manuals/product/pigments)
- S65 • [La discoteca Chasis obrirà un nou local a Argentona - 3CatInfo](https://www.3cat.cat/3catinfo/la-discoteca-chasis-obrira-un-nou-local-a-argentona/noticia/44696/)
- S66 • [JUCE: juce::AbstractFifo Class Reference](https://docs.juce.com/master/classjuce_1_1AbstractFifo.html)
- S67 • [JUCE: juce::AccessibilityHandler Class Reference](https://docs.juce.com/master/classjuce_1_1AccessibilityHandler.html)
- S69 • [“Pigments is becoming so powerful it risks making the V Collection look obsolete”: Arturia Pigments ](https://www.musicradar.com/music-tech/synths/arturia-pigments-review)
- S70 • [ Chapter 3. Functions that Modify the Sound](https://static.roland.com/assets/media/pdf/JP-8000_OM.pdf#page=55)
- S72 • [How to create a classic '90s hoover sound | MusicRadar](https://www.musicradar.com/how-to/how-to-create-a-classic-90s-hoover-sound)
- S73 • [🔥TUTORIAL MAKINA (TEMPORADA 2) CANCIÓN VOCAL DESDE CERO (LEADS) Parte 1🔥 - YouTube](https://www.youtube.com/watch?v=fpDDWkvF-rA)
- S74 • [🔥TUTORIAL MAKINA (TEMPORADA 2) CANCIÓN VOCAL DESDE CERO (Bajo y Contra)🔥 - YouTube](https://www.youtube.com/watch?v=bhO0Me-IvqI)
- S75 • [JUCE: juce::AudioProcessorEditor Class Reference](https://docs.juce.com/master/classjuce_1_1AudioProcessorEditor.html)
- S76 • [FabFilter Pro-Q Help](https://www.fabfilter.com/downloads/pdf/help/ffproq-manual.pdf#page=6)
- S77 • [Spire Manual ENG](https://static.reveal-sound.com/downloads/manuals/Spire_Manual_ENG.pdf#page=12)
- S80 • [Quiénes somos – Divucsa – Compañía musical independiente](https://divucsa.es/quienes-somos/)
- S82 • [JUCE: juce::AudioProcessorValueTreeState Class Reference](https://docs.juce.com/develop/classjuce_1_1AudioProcessorValueTreeState.html)
- S83 • ["A copy of Serum might be the smartest investment any budding producer makes": Xfer Serum review | M](https://www.musicradar.com/music-tech/plugins/a-copy-of-serum-might-be-the-smartest-investment-any-budding-producer-makes-xfer-serum-2-review)
- S84 • [How to Use Spectral Synthesis in Serum 2](https://www.productionmusiclive.com/blogs/news/how-to-use-spectral-synthesis-in-serum-2)
- S85 • [Vital by Matt Tytel - Wavetable Synth Plugin VST VST3 Audio Unit CLAP LV2](https://www.kvraudio.com/product/vital-by-matt-tytel)
- S86 • [Arturia releases Pigments 6 - Free Update](https://www.kvraudio.com/news/arturia-releases-pigments-6---free-update-62802/)

### DOOMSDAY • baza 2153fba

- R0 • [AGENTS.md](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/AGENTS.md)
- R1 • [CLAUDE.md](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/CLAUDE.md)
- R2 • [Shared/README.md](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/README.md)
- R3 • [Shared/DESIGN.md](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/DESIGN.md)
- R4 • [Shared/LESSONS.md](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/LESSONS.md)
- R5 • [Shared/RESEARCH.md](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/RESEARCH.md)
- R6 • [Shared/Source/DoomsdayUI.h](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/Source/DoomsdayUI.h)
- R7 • [Shared/Source/DoomsdayUI.cpp](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/Source/DoomsdayUI.cpp)
- R8 • [Shared/Source/DoomsdayFlat.h](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/Source/DoomsdayFlat.h)
- R9 • [Shared/Source/DoomsdayFlat.cpp](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/Source/DoomsdayFlat.cpp)
- R10 • [Shared/Source/DoomsdayBrand.h](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/Source/DoomsdayBrand.h)
- R11 • [Shared/Source/DoomsdayParamMenu.h](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/Shared/Source/DoomsdayParamMenu.h)
- R12 • [FourGE/Design/GUI_V2.md](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/FourGE/Design/GUI_V2.md)
- R13 • [FourGE1/CMakeLists.txt](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/FourGE1/CMakeLists.txt)
- R14 • [FourTune/Source/PluginEditor.cpp](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/FourTune/Source/PluginEditor.cpp)
- R15 • [ScreamAlpha/Source/PluginEditor.cpp](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/ScreamAlpha/Source/PluginEditor.cpp)
- R16 • [FourGE1/Source/GUI/PluginEditor.h](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/FourGE1/Source/GUI/PluginEditor.h)
- R17 • [FourGE1/Source/GUI/PluginEditor.cpp](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/FourGE1/Source/GUI/PluginEditor.cpp)
- R18 • [FourGE1/Source/GUI/LaneDock.h](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/FourGE1/Source/GUI/LaneDock.h)
- R19 • [FourGE1/Source/GUI/SidePanels.h](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/FourGE1/Source/GUI/SidePanels.h)
- R20 • [FourGE1/Source/GUI/VersionPanel.h](https://github.com/ssonicsystemss/Doomsday/blob/2153fba221ee4e4ce883d21742adbde1d9e5cc37/FourGE1/Source/GUI/VersionPanel.h)
