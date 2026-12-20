<!-- Spec właściciela 2026-12-20, wklejona słowo w słowo. Nadrzędna nad REBUILD_V1.md / RULES.md / LANES_REWORK.md tam, gdzie się różnią. -->

# 4GE — COMPLETE REBUILD PLAN

Architecture: LANES SYSTEM

Technical & Product Design Specification — V2

---

1. FILOZOFIA PROJEKTU

4GE jest modularnym narzędziem do projektowania kicków elektronicznych, ze szczególnym naciskiem na Hardstyle, Rawstyle, Hardcore, Gabber, Millennium Hardcore i pokrewne gatunki.

Wtyczka zostaje napisana od podstaw.

Nie chcemy rozwijać starej architektury o kolejne moduły. Chcemy stworzyć znacznie bardziej elastyczny system, który pozwoli producentowi konstruować kicki na własnych zasadach.

Główne założenia

1. Każdy kick składa się z niezależnych warstw dźwiękowych.
2. Każda warstwa jest osobnym LANE.
3. Użytkownik sam decyduje, jakie warstwy istnieją i jaką pełnią funkcję.
4. Każdy LANE ma własne źródło dźwięku, obwiednie, czas, wysokość i obróbkę.
5. Warstwy mogą działać niezależnie lub synchronizować się z innymi.
6. Nie istnieje obowiązkowa kolejność warstw.
7. Nie ma narzuconego schematu tworzenia kicka.
8. Style muzyczne są punktami wyjścia, a nie ograniczeniami silnika.
9. Cały projekt musi być możliwy do edycji po wygenerowaniu presetu.
10. Użytkownik ma mieć pełną kontrolę nad każdym elementem dźwięku.

Najważniejsza zasada: 4GE nie decyduje, jak powinien wyglądać kick. Producent decyduje, z jakich elementów ma się składać.

---

2. NOWA ARCHITEKTURA — LANES

2.1. Czym jest LANE?

LANE to niezależny tor dźwiękowy, który może zawierać dowolny element kicka.

Przykładowe zastosowania:

* TOK
* CLICK
* CRACK
* PUNCH
* BODY
* SUB
* TAIL
* SCREECH
* BASS
* NOISE
* IMPACT
* dodatkowe warstwy harmoniczne

To wyłącznie przykłady nazw. Nie są to obowiązkowe moduły.

Użytkownik może stworzyć:

* jeden LANE;
* dwa LANE;
* sześć LANE;
* kilkanaście LANE.

Nie ma obowiązku wykorzystywania określonej liczby warstw.

Przykładowo można zbudować kick z:

* jednego LANE zawierającego cały dźwięk;
* osobnego LANE na punch;
* dwóch warstw taila;
* osobnego suba;
* krótkiego cracka;
* dodatkowego screecha.

Można również stworzyć bass działający pod koniec taila, bez konieczności korzystania ze specjalnego trybu bass czy reverse bass.

2.2. Rodzaje LANE

Architektura powinna obsługiwać dwa podstawowe rodzaje.

AUDIO LANE

Generuje lub odtwarza rzeczywisty sygnał audio.

Możliwe źródła:

* 909
* BD
* SINE
* HYBRID
* NOISE
* SAMPLE
* inne przyszłe generatory.

Każdy AUDIO LANE może być przetwarzany niezależnie.

CONTROL LANE

Nie musi generować słyszalnego dźwięku.

Jego zadaniem jest sterowanie parametrami innych LANE.

Przykłady:

* pitch modulation;
* filter modulation;
* amplitude modulation;
* distortion modulation;
* volume shaping;
* inne obwiednie i modulacje.

CONTROL LANE powinien umożliwiać kierowanie modulacji do wybranych parametrów.

---

3. LANE EDITOR — GŁÓWNE CENTRUM PRACY

To najważniejszy element całej wtyczki.

Użytkownik powinien widzieć wszystkie aktywne warstwy w jednym miejscu.

3.1. Lista warstw

Każdy LANE powinien mieć:

* nazwę;
* typ;
* źródło;
* aktywność;
* MUTE;
* SOLO;
* głośność;
* kolor identyfikacyjny;
* długość;
* pozycję startową.

Dodatkowo:

* ADD LANE;
* DUPLICATE LANE;
* DELETE LANE;
* RENAME LANE;
* MOVE LANE;
* ENABLE/DISABLE.

Duplikowanie powinno kopiować wszystkie ustawienia warstwy, w tym jej obróbkę i obwiednie.

3.2. Timeline

Każdy LANE musi posiadać własną oś czasu.

Na timeline użytkownik powinien widzieć:

* START;
* END;
* LENGTH;
* ENVELOPE;
* pozycję względem początku kicka;
* ewentualne powiązanie z inną warstwą.

Każda warstwa może mieć inną długość i inne miejsce rozpoczęcia.

Przykład:

LANE 1 — TOK:
START: 0 ms
END: 35 ms

LANE 2 — CRACK:
START: 0 ms
END: 120 ms

LANE 3 — PUNCH:
START: 0 ms
END: 180 ms

LANE 4 — SUB:
START: 60 ms
END: 350 ms

LANE 5 — TAIL:
START: 100 ms
END: 1200 ms

To jedynie przykładowa konfiguracja, a nie sztywny preset.

3.3. Edytowanie obwiedni

Każdy LANE powinien posiadać własną obwiednię.

Podstawowe parametry:

* ATTACK;
* HOLD;
* DECAY;
* SUSTAIN;
* RELEASE.

Ważne: obwiednia powinna być możliwa do edycji również graficznie.

Użytkownik powinien móc:

* przesuwać punkty;
* dodawać punkty;
* usuwać punkty;
* zmieniać krzywiznę;
* wybierać typ krzywej.

Docelowo system powinien obsługiwać różne obwiednie dla różnych parametrów, np. amplitude, pitch i filter.

---

4. PARAMETRY POJEDYNCZEGO LANE

Każda warstwa powinna mieć wspólny zestaw podstawowych parametrów.

4.1. GENERAL

* NAME
* SOURCE
* ENABLE
* MUTE
* SOLO
* VOLUME
* PAN
* START
* END
* LENGTH
* PHASE
* POLARITY

PHASE i POLARITY są szczególnie ważne przy nakładaniu warstw niskich częstotliwości.

4.2. PITCH

Każdy LANE powinien mieć niezależny system wysokości dźwięku.

Parametry:

* PITCH START;
* PITCH END;
* PITCH RANGE;
* PITCH CURVE;
* PITCH TIME;
* PITCH MODE.

Dwa podstawowe tryby:

CONSTANT KEY — warstwa ma przypisaną stałą wysokość.

FOLLOW MIDI — wysokość podąża za nutą MIDI.

Możliwość ustawienia własnej krzywej pitch drop.

4.3. LENGTH

Długość warstwy musi być niezależna od długości pozostałych.

Możliwe sposoby ustawiania:

* ręcznie w milisekundach;
* poprzez długość nuty;
* poprzez siatkę BPM;
* poprzez synchronizację z inną warstwą.

---

5. SYSTEM SYNCHRONIZACJI

To bardzo ważna część 4GE.

Nie wszystkie warstwy powinny działać w całkowicie niezależnym czasie. Potrzebujemy elastycznego systemu powiązań.

5.1. SYNC MODES

Każdy LANE może pracować w jednym z trybów:

FREE — niezależna długość i pozycja.

BPM SYNC — długość lub pozycja określana siatką BPM.

NOTE SYNC — długość powiązana z długością nuty MIDI.

LANE SYNC — synchronizacja z innym LANE.

5.2. BPM GRID

Podstawowe wartości:

* 1/16;
* 1/8;
* 1/4;
* 1/2;
* 1 BAR.

Przykład przy 150 BPM:

1/16 = 100 ms

1/8 = 200 ms

1/4 = 400 ms

1/2 = 800 ms

1 BAR = 1600 ms

System powinien umożliwiać również ustawianie procentowego punktu rozpoczęcia.

Przykład:

RISE LENGTH: 1/4
RISE START: 75%

Przy 150 BPM jedna ćwierćnuta trwa 400 ms. Start na 75% oznacza rozpoczęcie po 300 ms.

5.3. NOTE OFF

Istotna kwestia techniczna:

FL Studio może przesłać informację o zakończeniu nuty MIDI dopiero po jej zwolnieniu.

Dlatego NOTE SYNC musi prawidłowo obsługiwać:

* długość nuty;
* moment NOTE OFF;
* RELEASE;
* synchronizację taila;
* przedłużanie wybranych warstw.

Nie można zakładać, że długość nuty jest zawsze znana w momencie NOTE ON.

---

6. SOUND ENGINES — ŹRÓDŁA DŹWIĘKU

LANE nie powinien być ograniczony do jednego rodzaju generatora.

6.1. Podstawowe źródła

909:
Klasyczne źródło perkusyjne, przydatne do budowania uderzeń i charakterystycznych transjentów.

BD:
Generator oparty na modelowaniu bębna basowego.

SINE:
Generator sinusoidalny, szczególnie przydatny do subów i tonalnych warstw.

HYBRID:
Możliwość łączenia kilku źródeł.

NOISE:
Generator szumu do warstw perkusyjnych, cracków i tekstur.

SAMPLE:
Możliwość wykorzystania własnych sampli.

Silniki powinny być rozwijane niezależnie od interfejsu LANES.

6.2. Pitch Engine

Silnik odpowiedzialny za pitch drop i modulację wysokości.

Powinien oferować:

* krzywe pitch;
* czas pitch drop;
* zakres półtonów;
* krzywe niestandardowe;
* synchronizację;
* FOLLOW MIDI;
* CONSTANT KEY.

6.3. Noise / Tonal Engine

Szczególnie istotny przy budowaniu agresywnych warstw RAW.

Nie każdy punch powinien być zwykłym sine wave.

Możliwe źródła tonalne:

* noise;
* snare-like transient;
* tonalne impulsy;
* hybrydowe warstwy perkusyjne.

Przykładowy wcześniejszy pomysł: tonalna warstwa punch może wykorzystywać snare przesunięty o +14 półtonów lub white noise, zamiast standardowego sinusa.

---

7. PROCESSING CHAIN

Każdy AUDIO LANE musi posiadać własny łańcuch obróbki.

Nie chcemy, aby wszystkie warstwy były przetwarzane jednym wspólnym efektem.

7.1. Kolejność obróbki

Podstawowy proponowany łańcuch:

SOURCE
↓
PRE EQ
↓
DISTORTION
↓
POST EQ
↓
DISTORTION 2
↓
ASYMMETRIC DRIVE
↓
CLIPPER
↓
LANE OUTPUT

Każdy etap powinien być osobno aktywowany i konfigurowany.

W przyszłości możliwość zmiany kolejności efektów.

7.2. PRE EQ

Przed pierwszym distortion.

Parametry:

* LOW;
* MID;
* HIGH;
* FREQUENCY;
* GAIN;
* Q.

7.3. DISTORTION

Podstawowe rodzaje:

* soft clipping;
* hard clipping;
* saturation;
* waveshaping;
* drive.

7.4. POST EQ

Korekcja harmonicznych i częstotliwości po distortion.

Szczególnie istotna przy projektowaniu RAW kicków.

7.5. ASYMMETRIC DRIVE

Osobny etap asymetrycznego przesterowania.

Powinien umożliwiać kontrolę charakterystyki przesterowania i generowanych harmonicznych.

7.6. CLIPPER

Końcowa kontrola szczytów sygnału.

---

8. RAW CRACK — SPECJALNE ZAŁOŻENIA BRZMIENIOWE

To jeden z najważniejszych elementów wcześniejszych prac nad 4GE.

Chcemy uzyskać charakterystyczny agresywny trzask RAW kicków z okolic 2015–2017.

Nie chodzi o zwykły noise ani o dodatkowy thud.

Szukamy charakterystycznego:

CZSSZ / CRACK / DISTORTED CRUNCH.

8.1. Charakterystyka

RAW CRACK powinien być:

* krótki;
* gęsty harmonicznie;
* agresywny;
* skoncentrowany czasowo;
* mocno przesterowany;
* wyraźnie słyszalny na początku kicka.

Nie może zamieniać się w zwykły szum ani dodatkowe dudnienie.

8.2. Mechanizm

Wcześniejsza koncepcja zakładała osobną strukturę:

CRACK → PUNCH → BODY → TAIL.

W nowej architekturze CRACK staje się zwykłym AUDIO LANE, ale zachowujemy specjalistyczne możliwości jego projektowania.

Proponowany proces:

SOURCE
↓
PRE EQ
↓
WAVESHAPING / HARD CLIP
↓
HARMONIC DENSITY
↓
POST EQ
↓
OUTPUT

8.3. CRACK CONTROLS

* ATTACK;
* DENSITY;
* CRUNCH;
* EDGE;
* DECAY;
* BODY LINK.

BODY LINK umożliwia powiązanie długości i zachowania cracka z wybranym LANE, np. PUNCH lub BODY.

Długość crunch powinna być dynamicznie powiązana z długością PUNCH/BODY, jeśli użytkownik wybierze takie połączenie.

Nie może to być jednak obowiązkowe.

---

9. KICK PROCESSING — GLOBALNY MIXER

Po zsumowaniu wszystkich AUDIO LANE potrzebujemy osobnego etapu obróbki całego kicka.

Schemat:

LANE 1 ─┐
LANE 2 ─┤
LANE 3 ─┼── LANE MIXER
LANE 4 ─┤        ↓
LANE 5 ─┘   KICK PROCESSING
↓
OUTPUT

LANE MIXER:

* indywidualna głośność;
* MUTE;
* SOLO;
* kontrola sumowania;
* ewentualne grupowanie warstw.

KICK PROCESSING:

* global EQ;
* global distortion;
* global saturation;
* global clipping;
* kontrola końcowej głośności.

Ważne: globalna obróbka nie może zastępować obróbki poszczególnych LANE.

---

10. MACRO SYSTEM

Makra mają umożliwiać szybką zmianę charakterystyki całego kicka.

Nie mogą jednak być losowymi regulatorami zmieniającymi nieprzewidywalnie wiele parametrów.

10.1. GŁÓWNE MAKRA

Proponowany zestaw:

PUNCH — wpływa na siłę i charakter uderzenia.

BODY — wpływa na masę i charakter tonalnej części kicka.

TAIL — wpływa na długość i charakter końcówki.

GRIT — wpływa na agresję, distortion i harmoniczną szorstkość.

SCREAM — wpływa na screech i wysokie harmoniczne.

MOVEMENT — kontroluje wybrane modulacje i ruch w czasie.

DENSITY — wpływa na zagęszczenie warstw i harmonicznych.

SPACE — kontroluje przestrzeń i wybrane efekty przestrzenne.

10.2. MACRO ASSIGNMENT

Każde makro musi mieć możliwość przypisania do wielu parametrów.

Przykład:

GRIT:

* LANE 1 distortion +20%;
* LANE 2 crunch +15%;
* LANE 3 saturation +10%;
* global clipping +5%.

Wartości są przykładowe.

Użytkownik powinien sam decydować, co dane makro kontroluje.

Makra powinny mieć:

* zakres MIN/MAX;
* kierunek modulacji;
* możliwość odwrócenia;
* krzywą reakcji;
* możliwość przypisania kilku parametrów.

---

11. STYLE SYSTEM — PRESETS, NIE OGRANICZENIA

Wcześniejsze style pozostają częścią 4GE, ale zmienia się ich funkcja.

Nie są już silnikami, które narzucają sposób generowania dźwięku.

Stają się punktami wyjścia do tworzenia projektów.

11.1. STYLE

EARLY

* klasyczne kicki Hardstyle;
* krótsze, charakterystyczne uderzenie;
* prostsza struktura;
* klimat klasycznego Hardstyle.

MODERN

* nowoczesna struktura;
* mocny punch;
* kontrolowany tail;
* bardziej współczesna charakterystyka.

RAW

* agresywne harmoniczne;
* mocne distortion;
* CRACK / DISTORTED CRUNCH;
* charakterystyka RAW z lat 2015–2017.

EXPERIMENTAL

* nietypowe źródła;
* niestandardowe warstwy;
* swobodna konstrukcja.

GABBER

* klasyczne i agresywne warstwy perkusyjne;
* mocne przesterowanie;
* charakterystyczne uderzenie.

MILLENNIUM

* charakterystyka Millennium Hardcore;
* agresywne, wyraziste kicki;
* odpowiednia konstrukcja warstw.

UPTEMPO

* szybkie, agresywne konstrukcje;
* możliwość stosowania mocnych transientów i krótkich warstw.

HARDCORE

* szeroka kategoria presetów i punktów wyjścia.

11.2. Zasada działania

Wybór stylu tworzy gotowy projekt z określonymi LANE.

Użytkownik może:

* zmienić źródła;
* usuwać warstwy;
* dodawać nowe;
* zmieniać kolejność;
* edytować wszystkie parametry;
* całkowicie przebudować kick.

Preset nie może blokować dostępu do żadnego elementu.

---

12. SHORT / LONG KICK

Wcześniejszy wymóg pozostaje aktualny.

4GE powinien obsługiwać zarówno krótkie, jak i długie kicki.

Nie powinien to być jednak sztywny przełącznik ograniczający długość wszystkich warstw.

SHORT / LONG powinno być sposobem na szybkie przygotowanie projektu.

SHORT:

* krótsze wartości początkowe;
* krótsze obwiednie;
* krótsze ustawienia taila.

LONG:

* dłuższe wartości początkowe;
* większe zakresy obwiedni;
* dłuższe ustawienia taila.

Wszystkie wartości muszą pozostać edytowalne.

---

13. RISE SYSTEM

RISE powinien być osobnym systemem modulacji, a nie sztywnym elementem kicka.

Może działać jako CONTROL LANE.

Parametry:

* RISE ENABLE;
* RISE START;
* RISE LENGTH;
* RISE CURVE;
* RISE AMOUNT;
* BPM GRID;
* TAIL SYNC.

RISE może sterować:

* pitch;
* filter;
* distortion;
* volume;
* innymi przypisanymi parametrami.

Możliwość synchronizacji z długością wybranego AUDIO LANE.

---

14. WARIATION SYSTEM — BEZ RANDOMIZERA

Dotychczasowy RANDOMIZER i dotychczasowe DNA nie spełniają oczekiwań.

Nie chcemy przypadkowego zmieniania parametrów.

Potrzebujemy kontrolowanego systemu kreatywnego.

14.1. VERSIONS

Możliwość zapisywania kilku wersji tego samego kicka.

Przykład:

* Version A;
* Version B;
* Version C.

14.2. SCULPT

Ręczne kształtowanie istniejącego kicka.

14.3. MUTATE

Kontrolowana zmiana wybranych elementów.

14.4. VARIATION

Tworzenie alternatywnych wersji przy zachowaniu wybranych właściwości.

14.5. HUMANIZE

Subtelne, kontrolowane różnice w wybranych parametrach.

14.6. MORPH

Płynne przechodzenie pomiędzy dwoma wersjami projektu.

Najważniejsze: każda zmiana musi być przewidywalna i możliwa do kontrolowania.

Nie chcemy funkcji RANDOM, która zmienia kick w sposób niezrozumiały dla producenta.

---

15. DODATKOWE FUNKCJE

15.1. SOLO PER LANE

Każdy LANE można odsłuchać osobno.

15.2. CRUNCH / DISTORTION MONITORING

Możliwość odsłuchania warstwy przed i po obróbce.

15.3. PHASE CONTROL

Niezależna kontrola fazy i polaryzacji.

15.4. PRESETS

Presety powinny obejmować:

* całe kicki;
* pojedyncze LANE;
* łańcuchy efektów;
* źródła dźwięku;
* ustawienia makr.

15.5. EXPORT

Docelowo:

* eksport całego kicka;
* eksport wybranego LANE;
* eksport poszczególnych warstw jako osobnych plików;
* eksport z uwzględnieniem lub bez uwzględnienia global processing.

---

16. INTERFEJS UŻYTKOWNIKA

Interfejs musi być przejrzysty i nie może przytłaczać producenta.

Najważniejsze elementy:

1. LANE EDITOR — lista warstw i timeline.
2. LANE CONTROLS — ustawienia aktualnie wybranej warstwy.
3. SOURCE EDITOR — generator dźwięku.
4. PROCESSING — łańcuch efektów.
5. MACROS — główne kontrolery.
6. GLOBAL MIXER — sumowanie i obróbka końcowa.
7. PRESET / VERSION MANAGER — zarządzanie projektami.

Nie należy umieszczać wszystkich parametrów na jednym ekranie.

Podstawowe ustawienia muszą być łatwo dostępne, a bardziej zaawansowane powinny znajdować się w rozwijanych sekcjach.

---

17. ARCHITEKTURA PROGRAMISTYCZNA

Projekt powinien być podzielony na niezależne systemy.

CORE ENGINE

Odpowiada za:

* przetwarzanie audio;
* zarządzanie LANE;
* synchronizację;
* MIDI;
* sumowanie sygnałów;
* zarządzanie parametrami.

LANE ENGINE

Każdy LANE posiada:

* własny generator;
* własne parametry;
* własne obwiednie;
* własne timingi;
* własny processing chain;
* własny routing.

MODULATION ENGINE

Odpowiada za:

* CONTROL LANE;
* pitch modulation;
* filter modulation;
* envelope modulation;
* macro assignment;
* synchronizację.

PROCESSING ENGINE

Zawiera:

* EQ;
* distortion;
* saturation;
* waveshaping;
* asymmetric drive;
* clipping.

PRESET ENGINE

Odpowiada za:

* zapisywanie projektów;
* wczytywanie projektów;
* zapisywanie pojedynczych LANE;
* wersje;
* presety;
* makra.

UI ENGINE

Odpowiada za:

* LANE EDITOR;
* timeline;
* edycję parametrów;
* wyświetlanie obwiedni;
* interakcję użytkownika.

Ważne: UI nie powinien bezpośrednio odpowiadać za generowanie audio. Logika dźwiękowa i interfejs muszą być rozdzielone.

---

18. KOLEJNOŚĆ REALIZACJI

Nie należy od razu implementować wszystkich funkcji.

Przebudowę trzeba podzielić na etapy.

ETAP 1 — CORE

* nowy projekt;
* nowa architektura;
* silnik audio;
* obsługa MIDI;
* podstawowy routing;
* zarządzanie LANE.

CEL: działający fundament.

ETAP 2 — LANE SYSTEM

* dodawanie warstw;
* usuwanie;
* duplikowanie;
* zmiana nazw;
* MUTE / SOLO;
* niezależne START / END / LENGTH;
* podstawowe obwiednie.

CEL: możliwość zbudowania kicka z niezależnych elementów.

ETAP 3 — SOUND ENGINES

* 909;
* BD;
* SINE;
* HYBRID;
* NOISE;
* SAMPLE;
* pitch engine.

CEL: generowanie różnych typów dźwięku.

ETAP 4 — PROCESSING

* PRE EQ;
* DISTORTION;
* POST EQ;
* DISTORTION 2;
* ASYMMETRIC DRIVE;
* CLIPPER;
* global processing.

CEL: pełna kontrola nad brzmieniem.

ETAP 5 — SYNCHRONIZATION

* BPM GRID;
* NOTE SYNC;
* LANE SYNC;
* FREE MODE;
* RISE;
* TAIL SYNC;
* NOTE OFF.

CEL: prawidłowe działanie czasowe wszystkich warstw.

ETAP 6 — MACROS

* PUNCH;
* BODY;
* TAIL;
* GRIT;
* SCREAM;
* MOVEMENT;
* DENSITY;
* SPACE;
* MACRO ASSIGNMENT.

CEL: szybka i kontrolowana edycja.

ETAP 7 — STYLE SYSTEM

* EARLY;
* MODERN;
* RAW;
* EXPERIMENTAL;
* GABBER;
* MILLENNIUM;
* UPTEMPO;
* HARDCORE.

CEL: gotowe projekty startowe.

ETAP 8 — CREATIVE TOOLS

* VERSIONS;
* SCULPT;
* MUTATE;
* VARIATION;
* HUMANIZE;
* MORPH.

CEL: kreatywne narzędzia bez nieprzewidywalnej losowości.

ETAP 9 — FINALIZATION

* UI;
* optymalizacja CPU;
* stabilność;
* presety;
* eksport;
* testy w FL Studio;
* testy różnych długości nut MIDI;
* testy polifonii i zachowania głosu;
* testy synchronizacji.

---

19. NAJWAŻNIEJSZE RÓŻNICE WZGLĘDEM STAREGO 4GE

Stary 4GE	Nowy 4GE
Sztywne moduły	Niezależne LANE
TOK/PUNCH/BODY/TAIL	Dowolne nazwy i funkcje warstw
Narzucona architektura	Swobodna konstrukcja
Style jako silniki	Style jako presety startowe
Ograniczona niezależność	Pełna niezależność warstw
Jednolita obróbka	Processing per LANE
Randomizer	Kontrolowana wariacja
DNA	W pełni edytowalny projekt
Ograniczona synchronizacja	FREE/BPM/NOTE/LANE SYNC
Gotowe schematy kicków	Własne konstrukcje producenta

---

20. DEFINICJA GOTOWEGO 4GE

Nowy 4GE uznajemy za funkcjonalnie kompletny, kiedy:

* można stworzyć kick bez używania presetów;
* można dodawać dowolną liczbę LANE w ramach dostępnych zasobów;
* każdy LANE ma niezależny czas i obwiednię;
* można wykorzystywać różne źródła dźwięku;
* każdy LANE ma własny processing;
* można tworzyć dowolne połączenia pomiędzy warstwami;
* działa synchronizacja BPM i MIDI;
* działa pitch drop;
* działa system modulacji;
* można tworzyć klasyczne Hardstyle kicki;
* można tworzyć RAW kicki z charakterystycznym crackiem;
* można tworzyć Gabber i Millennium Hardcore kicki;
* można tworzyć krótkie i długie kicki;
* można zapisywać i odtwarzać projekty;
* makra działają przewidywalnie;
* cały projekt pozostaje edytowalny.

---

21. NAJWAŻNIEJSZA DECYZJA PROJEKTOWA

Nie budujemy kolejnego kick generatora, który oferuje kilka gotowych rodzajów kicków.

Budujemy modularny instrument, który daje producentowi narzędzia do stworzenia praktycznie dowolnej konstrukcji kicka.

LANES są fundamentem całego systemu.

TOK, CRACK, PUNCH, BODY, SUB, TAIL czy SCREECH to tylko przykładowe zastosowania poszczególnych warstw.

Nie mogą istnieć żadne ograniczenia wynikające z ich nazw.

4GE = MODULAR KICK DESIGN SYSTEM.

Konstrukcja, kontrola i swoboda tworzenia — bez narzuconych schematów.


---

<!-- Uzupełnienie właściciela 2026-12-20, słowo w słowo -->

# 4GE — DODATKOWE DECYZJE ARCHITEKTONICZNE

Uzupełnienie specyfikacji LANES SYSTEM

1. MAKSYMALNA LICZBA WARSTW — 32 LANE

DECYZJA: 32 niezależne LANE zamiast dotychczasowych 16.

Nowy 4GE powinien obsługiwać maksymalnie 32 warstwy.

Wymagania:

* 32 niezależne AUDIO/CONTROL LANE.
* Każdy LANE posiada własne parametry i processing.
* Każdy LANE posiada MUTE, SOLO, ENABLE, DUPLICATE i RENAME.
* Możliwość grupowania i zwijania warstw w interfejsie.
* Nie wszystkie warstwy muszą być aktywne jednocześnie.
* Możliwość dowolnego łączenia i wykorzystywania warstw.

FL Studio Automation

FL Studio automatyzuje parametry pluginu, dlatego architektura musi uwzględniać stałą liczbę parametrów.

Wymagania:

* Przygotować 32 stałe zestawy parametrów LANE.
* Zachować stabilne identyfikatory parametrów.
* Nie zmieniać mapowania automatyzacji pomiędzy aktualizacjami.
* Dodawanie i usuwanie warstw nie może powodować przesuwania identyfikatorów automatyzacji.
* Niewykorzystane LANE pozostają nieaktywne.

Ważne: liczba 32 oznacza maksymalną liczbę warstw w projekcie, a nie obowiązek aktywowania wszystkich jednocześnie.

---

2. KOMPATYBILNOŚĆ — 4GE OLD

DECYZJA: DOŁĄCZYĆ STARY SILNIK POD NAZWĄ 4GE OLD.

Nowy 4GE będzie całkowicie przebudowany, ale nie możemy stracić możliwości odtwarzania starych projektów.

4GE OLD powinien być osobnym, niezależnym silnikiem zachowującym dotychczasową architekturę i charakterystykę dźwięku.

Wymagania:

* Zachowanie starego DSP.
* Zachowanie starego mapowania parametrów.
* Zachowanie identyfikatorów automatyzacji.
* Obsługa starych presetów.
* Możliwość odtwarzania kicków ze starszych projektów FL Studio.
* Zachowanie dotychczasowego brzmienia.
* Oddzielne wersjonowanie presetów i stanów projektu.

4GE OLD nie powinien być próbą automatycznego przekształcenia starego silnika na LANES.

To osobny tryb kompatybilności.

Priorytet: stare projekty muszą nadal odtwarzać swoje kicki bez konieczności ręcznego odtwarzania ustawień.

Należy również przetestować rzeczywistą kompatybilność zapisanych sesji FL Studio, automatyzacji i presetów.

---

3. REVERSE BASS — PRESET LANE

DECYZJA: REVERSE BASS NIE BĘDZIE OSOBNYM SILNIKIEM.

Reverse Bass będzie realizowany za pomocą standardowego systemu LANES.

Powinien być dostępny jako gotowy preset/projekt, który wykorzystuje istniejące generatory, obwiednie, modulacje i processing.

Przykładowa konstrukcja:

LANE	FUNKCJA
01	Punch
02	Tonal Body
03	Reverse Bass
04	Sub
05	Distortion Layer

Powyższy układ jest jedynie przykładem.

Wymagania:

* Reverse Bass musi być w pełni edytowalny.
* Nie może wymagać osobnego silnika.
* Użytkownik może zmieniać źródła dźwięku.
* Użytkownik może zmieniać obwiednie i pitch.
* Użytkownik może dowolnie modyfikować processing.
* Możliwość usuwania i duplikowania warstw.
* Możliwość zapisania własnych wariantów Reverse Bass.

Reverse Bass jest przykładowym zastosowaniem systemu LANES, a nie odrębnym mechanizmem ograniczającym konstrukcję kicka.

---

4. PODSUMOWANIE DECYZJI

ELEMENT	DECYZJA
Maksymalna liczba warstw	32 LANE
Typy warstw	AUDIO / CONTROL
FL Studio Automation	32 stałe zestawy parametrów
Stary silnik	4GE OLD
Kompatybilność starych projektów	Priorytet
Reverse Bass	Preset LANE
Osobny silnik Reverse Bass	NIE
Nowy silnik	Modular LANES SYSTEM

NAJWAŻNIEJSZA ZASADA

Nowy 4GE ma być całkowicie modularnym instrumentem.

4GE OLD zachowuje kompatybilność ze starszymi projektami.

Reverse Bass jest jednym z wielu możliwych zastosowań LANES.

Nie tworzymy dodatkowych sztywnych silników dla poszczególnych stylów. Wszystkie nowe konstrukcje kicków powinny korzystać z jednego elastycznego systemu LANES.
