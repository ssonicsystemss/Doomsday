# 4GE v1.0 (przebudowa od zera) – wersja testowa

Nowy 4GE zbudowany od nowa według Twojego planu „4GE — COMPLETE REBUILD PLAN V2”
(`FourGE/REBUILD_SPEC_V2.md`, plan wykonania `FourGE/REBUILD_V1.md`).

## Co już jest (ETAP 1 — CORE)
- **32 LANE** – 32 stałe zestawy parametrów (`l1_…` do `l32_…`), identyfikatory nigdy się nie przesuwają,
  więc automatyka w FL zostaje na swoim miejscu.
- Lane: typ (AUDIO / CONTROL), ON, MUTE, SOLO, źródło, głośność, panorama, START, LENGTH, faza, odwrócenie fazy.
- **PITCH** per lane: FOLLOW MIDI albo CONSTANT KEY, zjazd pitchu (start → koniec, czas, krzywa, zakres).
- **Obwiednia AHDSR** per lane.
- **SYNC** per lane: FREE / BPM / NOTE (koniec = puszczenie nuty) / LANE (podąża za innym lane).
- Dodaj / duplikuj / usuń / zmień nazwę / kolor / kolejność lane, wszystko z cofaniem (Ctrl+Z).
- Silnik 4x oversampling, wynik nie zależy od rozmiaru bufora.

## Ekran KICK (ETAP 2, makieta C2 zaakceptowana 2026-12-20)
- Na górze **fala całego kicka** pokolorowana według najgłośniejszego lane + biała linia pitchu zaznaczonego lane.
- **LANES**: klik = wybór, przeciągnij klocek = START, krawędzie = LENGTH (Alt = dokładnie), suwak głośności w wierszu,
  M / S, podwójny klik na nazwie = zmiana nazwy, prawy klik = menu (duplikuj / usuń / w górę / w dół / kolor), **+ ADD LANE**.
- **Panel lane** na dole: źródło, FOLLOW MIDI / CONSTANT KEY, SYNC, INV, zakładki LANE / PITCH / AMP z gałkami
  oraz **wykres obwiedni** – przeciągasz punkty AMP (atak, hold, decay + sustain, release) i PITCH (start, czas + koniec).
- **MASTER**: OUT, VEL, BPM, CLIP, mierniki, widmo uderzenia, LUFS / PEAK / długość.
- MACROS: 8 gałek makr (opis niżej, rozdział **Makra**).
- **NEW KICK** = świeży kick z prostych generatorów: TOK (TRIANGLE) / PUNCH (SINE) / TAIL (TRIANGLE + lekki SOFT CLIP) / SUB (SINE) / CRACK (NOISE + HARD CLIP, EQ tnie doły). Żaden lane nie jest obowiązkowy. **SAVE** / lista presetów (pliki `.4ge`).
- **SET**: oktawa klawiatury, cofnij / ponów. Ctrl+Z / Ctrl+Y, strzałki = poprzedni / następny lane, Delete = usuń lane.
- Dolny pasek podpowiada, co robi rzecz pod myszką.

## Generatory i pitch
- Zasada (właściciel 2026-12-20): **proste generatory + efekty + modulacje**. Charakter kicka robisz pitchem, obwiednią i FX,
  a nie gotowymi bębnami schowanymi w generatorze.
- Każdy lane ma **generator** (panel lane, zakładka SOURCE), zawsze z TUNE / FINE:
  - **SINE** – SHAPE (50 % = czysty sinus, w lewo w stronę trójkąta, w prawo przester).
  - **TRIANGLE**, **SAW** – czyste fale.
  - **SQUARE** – WIDTH (szerokość impulsu, 50 % = kwadrat).
  - **NOISE** – WHITE / PINK: FREQ, WIDTH (0 = low-pass, w górę = wąskie pasmo).
  - **SAMPLE** – przeciągnij WAV na lane albo LOAD: START, TRACK (podąża za nutą, ROOT = nuta sampla), REV (od tyłu).
    Sample jest zapisany w projekcie i presecie.
- **PITCH**: START, END, DROP (ile zjazdu, 0 – 200 %), TIME, wykres; kształt zjazdu FALL / S-CURVE / SLOW START / TWO STAGE / LINEAR, HOLD (trzyma wysoki ton przed zjazdem), czas FREE albo zsynchronizowany
  z długością lane albo z siatką 1/16 – 1/2.
- WAV przeciągnięty na pusty obszar = nowy lane SAMPLE.

## Obróbka (ETAP 4, część 1)
- Każdy lane ma **własne FX** (panel lane → zakładka **FX**): 1 EQ → 2 DISTORTION → 3 CLIP.
  Każdy ma swoje ON, klik w wiersz pokazuje jego gałki.
  - EQ: LOW (półka 100 Hz), środek FREQ / GAIN / Q, HIGH (półka 5 kHz).
  - DISTORTION = moduł przesteru (niżej), w panelu widać DRIVE każdego włączonego stopnia + przycisk **EDIT DISTORTION**.
  - CLIP: CEILING, KNEE.
- **KICK PROCESSING** (prawa kolumna) = obróbka całego kicka po zsumowaniu: EQ → DISTORTION → SATURATION → CLIPPER.
  Klik w kafelek otwiera jego gałki (DISTORTION = ten sam edytor przesteru co w lane, ale osobny, na całym kicku).
  + piąty kafelek **SPACE** (pogłos + stereo).

## Saturacja (KICK PROCESSING 3)
- **TYPE:** TAPE (okrągła, „taśmowa”), TUBE (ciepła, parzyste harmoniczne), TRANSFORMER (najpierw nasycają się doły), SOFT (czysty tanh =
  dawna saturacja z jedną gałką – stare projekty brzmią tak samo).
- **DRIVE**, **CHARACTER** (TAPE: AGE = wybrzuszenie ~65 Hz + ciemniejsza góra, TUBE: BIAS = więcej parzystych, TRANSFORMER: LOW = doły
  mocniej), **MIX** (równolegle), **OUT**, **AUTO GAIN** (głośność zostaje ta sama przy większym DRIVE).

## SPACE – pogłos i stereo (KICK PROCESSING 5)
- **REVERB:** pokój, do którego lane'y wysyłają sygnał gałką **SEND** (zakładka LANE, domyślnie 100 %, w NEW KICK SUB = 0).
  **PRE** = pogłos wchodzi w EQ / DISTORTION kicka (przesterowany razem z kickiem – hardstyle'owy „room”), **POST** = czysty pogłos na końcu.
  MIX, DECAY, SIZE, PRE-DLY, DAMP (góra gaśnie), LOW CUT (sub nie wchodzi do pogłosu), R.WIDTH (szerokość pogłosu).
- **STEREO** całego kicka: **WIDTH** (0 = mono, 100 % = jak jest, 200 % = szerzej) i **MONO <** (wszystko poniżej jest mono – sub nigdy
  nie idzie na boki).
- Każdy lane ma też **WIDTH** (zakładka LANE): szerokość powyżej ~150 Hz; po zsumowaniu do mono nic się nie zmienia.
- NEW KICK: SPACE włączony z MIX 0 (cisza) – makro **SPACE** dokręca pogłos (MIX, DECAY) i szerokość CRACK / TAIL.

## Przester (DISTORTION MODULE)
- Każdy lane ma **własny** moduł, KICK PROCESSING ma **swój** – niezależne od siebie, ten sam silnik.
- **3 stopnie po kolei** (STAGE 1 → 2 → 3), każdy z własnym ON (wyłączony = omijany) i TYPEM:
  - CLASSIC: HARD CLIP, SOFT CLIP, TUBE, DIODE, OVERDRIVE;
  - WAVESHAPING: ASYMMETRIC, FOLDBACK, RECTIFY, SINE FOLD, **CUSTOM** (krzywą rysujesz sam);
  - DIGITAL: BITCRUSH, DOWNSAMPLE, DIGITAL CRUSH.
- Gałki stopnia: **INPUT** (ile wchodzi), **DRIVE** (jak mocno), **MIX** (0 % = czysty), **OUTPUT**, **SYMMETRY** (więcej przesteru
  na górnej / dolnej połówce), **BIAS** (przesuwa punkt pracy krzywej), gałka typu (KNEE / EVEN / HARDNESS / NEG / THRESH / RECTIFY /
  FOLDS / BITS / RATE / CRUSH – pokazuje się tylko tam, gdzie coś robi).
- **PRE FILTER** (HP / LP / RES – co wchodzi w przester, np. HP 150 Hz = sub zostaje czysty) i **POST FILTER** (co wychodzi).
  Nic nie tnie dołu automatycznie – decydujesz Ty.
- Cały moduł: **OVERSAMPLING** OFF / 2x / **4x** (domyślnie, bez dodatkowego CPU) / 8x (czystsze góry), **DC** (zdejmuje przesunięcie
  od asymetrii / BIAS / RECTIFY; symetrycznego clipa nie rusza), **AUTO GAIN** (głośność zostaje podobna przy kręceniu DRIVE).
- Po prawej **krzywa przejścia** (wejście → wyjście) i jeden okres sinusa przed / po. W **CUSTOM** rysujesz ją: przeciągasz punkty,
  dwuklik = dodaj / usuń, prawy klik = usuń, małe kółka = wygięcie; **LOAD** (gotowe krzywe), **SYMMETRIC** (lewa połowa = odbicie
  prawej, bez DC) albo osobno górna i dolna połówka, **RESET**.
- Każda gałka przesteru ma automatyzację w FL (stałe ID) i LFO (prawy klik). Stare projekty: dawny jednogałkowy przester trafia do STAGE 1.

## Presety lane
- **Preset lane** = jeden lane razem z generatorem, pitchem, obwiednią, czasem i swoim łańcuchem FX.
  - Prawy klik na lane → **Save as lane preset...** (pliki `.4gl` w folderze `Lane Presets`).
  - **+ ADD LANE** otwiera menu: nowy lane z wybranym generatorem albo **My lane presets**.

## LFO (modulacja)
- **Prawy klik na dowolnej gałce** → edytor LFO. Rysujesz przebieg (przeciągasz punkty, dwuklik = dodaj / usuń punkt,
  prawy klik na punkcie = usuń, małe kółka między punktami = krzywizna) albo bierzesz gotowy: SINE / TRI / SAW DOWN / SAW UP / SQUARE.
- **RATE** (Hz albo podział taktu przy **BPM SYNC**), **AMOUNT** (−100 … +100 % zakresu gałki), **PHASE**, **DELAY**
  (ile ms po uderzeniu LFO czeka), **RETRIG** (każdy kick zaczyna LFO od początku; wyłączone = LFO leci dalej).
- **ASSIGN** zatwierdza – pod nazwą gałki pojawia się niebieski napis **LFO** (przy kilku: **LFO 2** …). Klik w napis otwiera edytor.
  W edytorze zakładki LFO 1 / LFO 2 / **+** (kolejne LFO na tej samej gałce, każde z własnym AMOUNT), **REMOVE** usuwa.
- Działa na każdej gałce: generator, PITCH, AMP, FX lane'a, KICK PROCESSING, MASTER. Podgląd fali pokazuje modulację.
- LFO zapisuje się w projekcie i presecie, przechodzi z lane'em przy duplikowaniu / presetach lane, Ctrl+Z cofa.
- **ENV (obwiednia jako modulacja):** w edytorze **+** → **New ENV**. ENV to jedno przejście narysowanego kształtu od uderzenia
  przez **TIME** (albo podział taktu przy BPM SYNC), potem trzyma koniec – np. przester mocny na ataku i spokojniejszy w ogonie.
  Gotowe kształty: DECAY / ATT-DEC / RISE / PLUCK / HOLD-DROP. Pod gałką napis **ENV**. Można mieszać LFO i ENV na jednej gałce.

## Makra
- 8 gałek **MACROS** po prawej: PUNCH / BODY / TAIL / GRIT / SCREAM / MOVEMENT / DENSITY / SPACE. Jedno makro kręci wieloma gałkami naraz.
- **Przypisanie:** prawy klik na dowolnej gałce → **Assign to macro** → wybierasz makro (ponowny wybór = usuń).
  Pod gałką pojawia się bursztynowy napis z nazwą makra, a bursztynowa kropka na pierścieniu pokazuje, gdzie makro ją teraz ustawia.
- **EDIT** (albo klik w bursztynowy napis) otwiera edytor makr: zmiana nazwy, **ON**, **BIPOLAR** (środek = neutralnie, w lewo → MIN,
  w prawo → MAX), lista gałek z **MIN / MAX / AMOUNT / CURVE / INV / ON / RESET / X**, **+ ADD PARAMETER**, szukajka.
- Zasada: ustawienie gałki to punkt startu. Makro na 0 % nic nie zmienia, na 100 % gałka dochodzi do MAX (z INV – do MIN).
  Twoje ustawienie gałki się nie zmienia, więc po zjechaniu makrem na 0 wraca dokładnie to samo.
- NEW KICK ma gotową mapę (np. GRIT = drive TAIL i CRACK, TAIL = decay + sustain TAILa, SPACE = pogłos + szerokość).
- Makra mają automatyzację w FL (Macro 1–8) i można je podpiąć pod kontroler (Link to controller). Zmiana nazwy nie psuje automatyzacji.

## RISE – lane'y CONTROL
- **ADD LANE → CONTROL (RISE)**: lane, który **nie gra**. W swoim oknie czasu narasta od 0 do 100 % i kręci gałkami innych lane'ów
  (np. drive TAILa, tune, pogłos) – jak makro, tylko samo w rytm.
- Nowy lane CONTROL od razu = **RISE 1/4 @ 75 %**: przy 150 BPM narasta od 300 do 400 ms (ostatnia 1/16 ćwierćnuty). Zmiana tempa = okno się przesuwa.
- **SYNC**: FREE (START + LEN w ms), BPM (siatka + SYNC %), NOTE (narasta przez RISE ms, puszczenie klawisza = koniec),
  LANE (okno innego lane'a – np. cały ogon = „tail sync”).
- **CURVE** LINEAR / EXPONENTIAL (wolno, potem szybko) / LOGARITHMIC / S-CURVE, **END** po oknie: HOLD (zostaje na górze) /
  RELEASE (wraca przez REL) / DROP (od razu wraca). **AMOUNT** = jak daleko (też na pasku w wierszu lane'a).
- **Cele:** w docku **+ ADD TARGET** albo prawy klik na dowolnej gałce → **Assign to control lane** (tam też „+ New control lane”).
  Każdy cel ma MIN / MAX / AMOUNT / INV / ON. Gałka startuje ze swojego ustawienia i idzie do MAX (z INV do MIN).
  Gałka z celem ma w prawym górnym rogu znaczek **CTL** (klik = pokaż ten lane).
- Krzywa lane'a jest narysowana w jego wierszu i nad listą celów.

## Wersje i MORPH
- Klik w **VERSIONS** w nagłówku: 8 miejsc **A–H** na wersje tego samego kicka (zapisują się w projekcie i w presecie).
- **STORE** = zapisz kick, jaki jest teraz. **Klik w wiersz (RECALL)** = wróć do tej wersji (Ctrl+Z cofa). Dwuklik = nazwa, **X** = usuń.
- Wersja pamięta wszystkie gałki, lane'y, LFO, makra, lane'y CONTROL i krzywe. Nie pamięta sampli (sample zostają, jakie są).
- **MORPH**: wybierasz **FROM** i **TO**, włączasz **ON** i gałką MORPH płynnie przechodzisz z jednej wersji w drugą (gałka ma automatyzację w FL).
  Gałki przechodzą płynnie, przełączniki zmieniają się w połowie, a lane, który jest tylko w jednej wersji, wchodzi / znika głośnością.
- Gałki pokazują dalej twój aktualny kick. **APPLY** wpisuje to, co słychać, w gałki i wyłącza MORPH.
- NEW KICK czyści wersje.

## Czego jeszcze nie ma
- Strony LANE / MASTER / LIBRARY (później).
- SCULPT / MUTATE / VARIATION / HUMANIZE (do ustalenia), eksport.

## up4date
Na razie budowany tylko testowo (CI artefakt `4GE-v1-VST3-Windows`). Przy przełączeniu nowy 4GE
zastąpi stary jako aktualizacja 4GE, a stary zostanie jako **4GE OLD** (stare projekty dalej działają).
