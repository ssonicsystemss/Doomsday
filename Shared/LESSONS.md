# Wnioski – co brzmiało źle i dlaczego (czytaj przed budową nowej wtyczki)

Wiedza, której nie widać w samym kodzie. Każdy wpis: **problem → przyczyna → zasada na przyszłość**.
Dopisuj po każdej uwadze właściciela („brzmi źle”, „słabo działa”, „mało intuicyjne”).

## Brzmienie / DSP
- **Throne: „napierdala przesterem”** → `dyn::saturate` miał wzmocnienie k/tanh(k) dla cichych sygnałów (+3..5 dB),
  więc SAT podbijał poziom i pchał limiter; limiter z lookahead 1,5 ms i szybkim release ruszał gainem w obrębie jednego
  okresu basu. → Każdy przester / saturacja: **wzmocnienie 1:1 dla cichego sygnału** (test: −30 dBFS przed = po).
  Limiter na sumie: lookahead ≥ 3 ms + **hold ≥ jeden okres basu (~20 ms)**; test THD sinusa 55 Hz pod limiterem.
- **Throne: presety za głośne** → presety z LIMIT +8..12 dB zakładały cichy miks; producenci wrzucają już głośne mastery.
  → Presety mastering: zachowawczy LIMIT (2–7 dB), głośność ustawia użytkownik (przycisk LEARN pod cel LUFS).
- **Mirror: „słabo wycina”** → zakres GAIN ±24, a ekran tylko ±18 (myszką max −18 dB, szeroki bell). → Cięcia głębsze niż
  podbicia (−48 / +24, 0 dB na środku gałki), NOTCH = prawdziwy notch, cięcia 96 dB/okt. Skala ekranu musi sięgać zakresu.
- **Forge: kicki „jak millennium hardcore”** → pojedynczy przester na czystej fali daje równy, powtarzalny kwadrat z opadającym
  pitchem (gabber). Nowoczesne kicki mają: **gęsty, nieregularny atak** (szum / pogłos wpuszczony W przester – CHAOS, ROOM INTO DIST),
  **dwa stopnie przesteru z EQ pomiędzy** (STAGE 1 → MID EQ → STAGE 2 = okrągły, gruby ogon), przesterowany punch, OTT.
  Proporcje harmonicznych ogona zgadzały się z referencjami, różnica była w pierwszych ~100 ms.
- **Forge: dopasowanie po widmie to za mało** → miary widma / obwiedni / pitchu nie słyszą „gęstości” ataku ani charakteru.
  Pomaga płaskość widma 100–2000 Hz w pierwszych 150 ms (atak chaotyczny vs okresowy). Ostatecznie decyduje ucho właściciela.
- **Forge: GRIT, SCREAM ciągle brudziły czysty ogon** → powiązane z obwiednią DRIVE (rysowana „linia brudu”), wtedy da się zrobić
  czysty ogon euphoric i reverse bass.
- **Ancient Drums: PITCH zmieniał długość sampla** → WSOLA (ziarna 42 ms z dopasowaniem korelacją) zamiast prostego resamplingu.

## Praca z właścicielem
- Najpierw **porządna wtyczka (silnik, funkcje)**, potem presety. Nie dopasowywać presetów do słabego silnika.
- Testy łapią błędy techniczne, nie to, czy brzmi dobrze. Po zmianie brzmienia daj **plik A/B** (referencja vs wtyczka).
- Interfejs po angielsku, krótkie podpowiedzi na ekranie (np. linia „TOO HOT – DISTORTION”); opisy w README po polsku, prosto.
- „Bebechy” (DSP, UI) zawsze do `Shared/`, z opisem w `Shared/README.md` i testem w którejś wtyczce.

## Forge of Wrath – kicki właściciela (2026-10-22: „nice”, „nice1”, „sgsdg”)
- Wszystkie trzy robią „reverse” obwiednią AMP w samym kicku (spadek do ~0 po 170–420 ms, potem narasta do 0.9–1.0 i znika na końcu),
  LENGTH ~460 ms (= cały beat przy 130 BPM), DRIVE env z dołkiem i powrotem. Lubi: SCREAM wysoko (0.55–1.0, 0.9–1.35 kHz), TONE na skrajach,
  CLIP ~3.5–4.6 dB. Szczyt ~1.16 (ponad 0 dBFS) – zostawione jak ustawił, test dopuszcza dla OWNER.
- „Punch chuja daje”: czysty sinusowy PUNCH ginie przy przesterowanym ogonie; to, co właściciel słyszy jako uderzenie, to początek
  ogona (START × nuta, więc chodzi z nutą). Chce: punch brzmiący jak początek taila, ale ze stałą wysokością → PUNCH INTO DIST
  (punch przez łańcuch przesterów ogona, wysokość tylko z gałek), domyślnie włączony w INIT.
- Wzorce OPS (2026-10-22): kick na C / D / G / A jest **identyczny co do próbki przez pierwsze 105–130 ms**, potem ogon na nucie
  (D1 = 36.7 Hz). W tej „głowie” gra TOK: środek ~300–700 Hz (często rośnie), szpic → dołek ~15 ms → półka → ucięcie po 100–150 ms,
  crest 2–3, centroid 0.8–1.6 kHz; tok ~4 dB ciszej niż ogon. Ogon pod tokiem prawie cichy. → FIXED HEAD + TOK punch (LENGTH)
  + punch z własnym przesterem poza obwiednią AMP. Pomiar: `zero-crossing / DFT` w scratchpadzie, wzorce są właściciela (nie w git).
- Wniosek: reverse w kicku to jego sposób pracy → sekcja REVERSE BASS (v2.1) jako uzupełnienie, nie zamiennik obwiedni.

## Reverse bass „nijaki, brakuje pierdolnięcia basowego” (2026-10-22)
- Pomiar pasm w strefie basu (240–360 ms beatu): FHSP – 30–60 Hz dominuje (~-1 dB względem całości), 60–120 ~-9, 1–2.5 kHz -16…-26,
  crest 1.6–2.7, bas ≈ głośność kicka. Nasz: 2. harmoniczna = podstawa, 1–2.5 kHz -8…-12, crest 1.2 (zgnieciony).
- Przyczyny: (1) kick w presetach BASS miał LENGTH ~490 ms > beat → jego raw ogon (crunch / grit) grał NA basie; (2) bas z samego
  przesterowanego ogona + DRIVE 29 dB. Poprawki: SUB (czysty sinus na nucie, ta sama obwiednia), presety BASS: LENGTH 170 ms,
  DRIVE 10 dB, TONE 900 Hz, SUB 0.8. Narzędzie: pasma + crest w strefie basu, porównanie z wzorcem (skrypt w scratchpadzie, opis tu).

## Reverse bass ma POMPOWAĆ jak sidechain (2026-10-22)
- Właściciel: model „swell w okienku” mało responsywny. Sample FHSP „Reversed Bass Kicks” (beat ~0.4 s): kick → dołek do ~15–25 %
  → powrót w ~50–80 ms → równa półka (często głośniejsza od kicka) → ucięcie w ~20–40 ms przed kolejnym kickiem.
  → `rbass::Params::pump` (release ms + 1-(1-r)^curve, półka, fade ms, cosinus), w Forge domyślnie ON.
- Okno Forge'a v2 (1500 × 1180) nie mieściło się w FL, a zmniejszone było nieczytelne → płaski wygląd jak 5CR34M 4LPH4,
  1400 × 612, trzy zakładki. Zasada: okno ≤ ~1400 × 650 przy 100 %, gałki płaskie 44 px, reszta w zakładkach.
- `fmt::ms` pokazywał „32.0148 ms”: `juce::String (float, 0)` = wszystkie miejsca po przecinku, nie zero – liczby całkowite przez int.

## Reverse bass – „chujowe narastanie”, szczyt nie na końcu (2026-10-22)
- Bas rósł x^CURVE do samego OUT i był ucinany → właściciel: szczyt ma być wcześniej. Poradniki: swell (attack) 100–150 ms, potem
  ~50 ms decay do 0, sustain 0, kick wchodzi w ciszę (beatkey.app; musicproductionwiki: „fade its front so it swells in”).
  → `rbass::Params::peak` (domyślnie 0.75 okna IN..OUT), po szczycie ((1-r)/(1-peak))^1.5 do zera; gałka PEAK w Forge.

## Crash FL: klik w nazwę presetu (przeglądarka) – ZNALEZIONY (2026-10-22)
- `PresetBrowser` (DoomsdayUI.cpp) ustawiał `catModel.owner` PO `catList.setModel (...)`; ListBox od razu pyta model o liczbę wierszy
  → `owner->cats` na nullptr → access violation (odczyt 0x7C4 = przesunięcie pola w obiekcie). Dotyczył każdej wtyczki z `PresetBar`
  (Forge, Throne, Mirror, Dark Serpent, Abyss). Zasada: wskaźniki modelu / właściciela ustawiaj ZANIM podepniesz model do ListBox /
  TableListBox / ComboBox; test `RenderTest guistress` (Forge) otwiera przeglądarkę – nowe okna dialogowe też otwieraj w testach.

## Crash FL w Forge v2.1 (2026-10-22, raz, w wątku okna; po ponownym otwarciu brak)
- Prawdopodobnie wyścig przy ponownym `prepareToPlay` (FL woła je np. przy wczytaniu projektu): bufory / pokój pogłosu realokowane,
  a audio albo GUI je czyta. Poprawka: duże bufory raz w konstruktorze, `prepareLock` (prepare trzyma, processBlock tylko try-lock
  → cisza), GUI czyta obwiednie pod blokadą (`gatherForGui`), nie kopie z wątku audio. CI Windows zapisuje teraz .pdb → następny
  log FL („offset” w module) da się przełożyć na funkcję. Wzór: sonic-toolbox `bugs/fl-replace-crash.md`.
- Toolbox Damiana (`ssonicsystemss/sonic-toolbox`) jest teraz bazą wiedzy: `INDEX.md`, `AVOID.md` (jedna zasada na linię), `bugs/`,
  `dsp/`, `juce/`, `patterns/`, `snippets/` – czytać `AVOID.md` + `bugs/` przy każdej nowej wtyczce (tylko do czytania).

## Z dkd Damiana (`ssonicsystemss/dkd`, 2026-10-22) – technika, której nam brakowało (szczegóły: RESEARCH.md)
- **Oversampler (i inne bufory) tworzyć RAZ w konstruktorze, w `prepare` tylko `reset` / `initProcessing`.** FL przy „Replace” /
  ponownym prepare potrafi mieć jeszcze callback audio w locie – `make_unique` w prepare zwalnia obiekt pod wątkiem audio (crash).
  U nas tak robią: AlphaEngine, ForgeEngine, FortuneEngine, SerpentEngine, KickEngine (Ancient Drums), ScreechEngine (PoS), DoomsdayDrive
  `OverSampler` – do poprawki. Do tego flaga `prepared` (atomic) – processBlock bez prepare = cisza.
- **Latencja oversamplingu zgłaszana hostowi** (`setLatencySamples`) – u nas tylko Throne. Część sygnału omijająca oversampler
  (np. CLICK) opóźniona o tę samą latencję.
- `apvts.getRawParameterValue ("id")` w processBlock buduje `juce::String` (może alokować) → `host::ParamCache` albo wskaźniki zapisane raz.
- `setStateInformation`: `host::sanitizeState (xml)` przed `replaceState` (NaN z zepsutego projektu = cisza / trzaski).
- Zegar tempa: przy skoku pętli / przewinięciu ustaw „poprzednią pozycję” tuż przed beatem, na który host skoczył, inaczej pierwszy kick
  po pętli znika (`host::BeatClock`).
- FL nie daje wtyczce pozycji „automation” w menu parametru → „last tweaked” (pusty gest) + podpowiedź „Tools > Last tweaked > Create
  automation clip”. RANDOM jako animacja w gestach = FL może nagrać zmianę.
- Testy renderu z **udawanym hostem** (`AudioPlayHead`, transport gra) i **sprawdzające muzykę** (uderzenie na każdy beat, cisza przed
  kickiem, wysokość nuty), plus **głośność niezależna od sample rate** (44.1 / 48 / 96 kHz ±0.5 dB; współczynniki DC / wygładzania liczone
  od sample rate). Nasze testy prawie nie ustawiają playheada.
- Przy okazji: test `VolumeShaper` w `Shared/Tests` czytał poza wektorem (przechodził przypadkiem) – poprawione. Przy `juce_dsp`
  w tym samym pliku `juce::jmin<juce::int64>` się nie kompiluje (SIMDRegister) – użyć `std::min`.

## Z toolboxa Damiana (ssonicsystemss/sonic-toolbox, `screens/CLAUDE.md`) – do stosowania u nas
- Ekrany / wyświetlacze: **trzy warstwy** – statyczne tło w cache'owanym obrazie (ramka, szkło, skale), warstwa „live”
  (tylko to, co się rusza) i nakładka (odbicia, scanlines). U nas tak robi już tło canvasu; THE ANVIL / spektrum mogą też.
- **Glow = szeroki półprzezroczysty obrys pod ostrym kształtem**, nigdy blur / DropShadow / GlowEffect (drogie, źle się skalują).
- **Odświeżanie 30 Hz** wystarcza; `repaint()` tylko gdy obraz się zmienił (porównuj wartości / sformatowany tekst). 60 Hz tylko oscyloskopy.
- Ścieżki (`juce::Path`) jako składowe, `clear()` i wypełnianie od nowa – bez alokacji po rozgrzaniu; jedno `fillPath` na kolor.
- Wskazówki / mierniki z balistyką liczoną w czasie (`1 - exp(-dt / tau)`), dt ograniczone (ukryte okno nie „skacze”).
- Dane audio → GUI przez lock-free bufor; GUI kopiuje do własnej tablicy w timerze (u nas: `AnalyzerTap`, `LevelFeed`, `hitBuf`).
- Galeria 20 ekranów (`screens/gallery/screen-bench.html`) + `ScreenKit.h` – gotowe wzory na liczniki BPM / Hz / poziomu (VFD, nixie, VU, LED ladder, scope…).

## Z analizy Serum 2 (Xfer, 2025) – co robi go popularnym i co z tego bierzemy
Źródła: Xfer „Serum 2 What's New” (PDF), recenzja MusicTech (8/10), MusicTech news, KVR.
Co chwalą: **wszystko widać i da się złapać myszką** (krzywe, filtry, splittery, modulacje rysowane na gałkach),
undo / redo, przeglądarka presetów (szukanie, kategorie, tagi, oceny, podgląd, przewijanie kółkiem nad nazwą), kopiuj / wklej
modułów, makra, LFO rysowane z siatką i trybami chaos (Lorenz / Rossler), splittery FX (L/H, L/M/H, M/S), tryb „clean” drive, tryb HQ.
Co krytykują: **ciężki dla CPU i RAM**, dużo funkcji ukrytych w menu pod prawym przyciskiem, cena.

Wnioski dla Doomsday (kolejność = opłacalność):
1. **Przeglądarka presetów** we wszystkich wtyczkach: kategorie z prefiksu nazwy (RAW / HARD …), szukanie, ulubione,
   zmiana presetu kółkiem nad nazwą. Jeden klocek w `DoomsdayUI` (PresetBar v2) – zyskują wszystkie wtyczki naraz.
2. **Undo / redo** (Ctrl+Z): `AudioProcessorValueTreeState` przyjmuje `UndoManager` – tani zysk; obwiednie (`Shape`) też przez undo.
3. **Modulacja „przeciągnij na gałkę”** z pierścieniem zakresu na gałce: mamy `mod::Matrix` + `mod::Lfo`, brakuje klocka UI.
4. **Splitter pasm w przesterach**: kick / bas – przester tylko powyżej ~100 Hz, sub zostaje czysty (mamy `dyn::Crossover3`).
   W Forge: opcja „CLEAN SUB”. Ogólnie: każdy przester z wyborem pasma.
5. **Makra** (4–8 gałek sterujących kilkoma parametrami) – wygodne pod automatykę w FL.
6. **Tryb HQ** (ADAA + oversampling z `DoomsdayDrive.h`) jako przełącznik: jakość vs CPU. Domyślnie lekko – nie powtarzać błędu Serum z CPU.
7. **Chaos LFO** (Lorenz) w `mod::Lfo` – „żywe”, nieregularne ruchy dla screechy.
8. **Key & scale** w syntezatorach (Prophecy / Fortune / Forge): nuty dociągane do tonacji utworu.
9. **Nie chować funkcji** w prawym przycisku – wszystko ważne widoczne, podpowiedzi na najechanie (tooltipy) zostają.

## Z analizy Sylenth1 (LennarDigital) – czemu od lat rządzi w hardstyle (leady, supersaw)
Źródła: lennardigital.com/sylenth1, recenzja MusicRadar, Splice blog, KVR.
Budowa: 4 oscylatory bez aliasingu (part A / B, po 2), każdy do 8 głosów unison w stereo, 2 filtry analogowe 4-stopniowe
z nieliniowym nasyceniem w środku (12 / 24 dB, LP / HP / BP, DRIVE + „Warm Drive”), 2 ADSR + 2 obwiednie AMP, 2 LFO,
arpeggiator ze step sequencerem (pitch / velocity / hold na krok), efekty w małym panelu „LCD” (dist 4x OS, phaser, chorus,
EQ, delay, reverb, kompresor), 16 głosów, wyłącza nieużywane części dla CPU.
Co chwalą: **brzmi świetnie od razu** (ciepło, „analogowo”), **filtry z drive**, **unison**, **bardzo mało CPU**, prosty,
czytelny interfejs – presety podkręca się w sekundy. Co krytykują: prosta modulacja, tylko LP / HP / BP, brak filtrów
szeregowo, widać tylko 2 z 4 oscylatorów naraz.

Wnioski dla Doomsday:
1. **Mniej, ale świetnie brzmiące** – Sylenth wygrywa prostotą i dźwiękiem z pudełka, nie liczbą funkcji (przeciwieństwo Serum).
   Przy każdej wtyczce: domyślny dźwięk ma być już dobry, najważniejsze gałki duże i na wierzchu.
2. **Filtr analogowy z nasyceniem w środku** – ZROBIONE: `filter::Ladder` w `DoomsdayFilter.h` (testy: −12 dB na cutoff, 24 dB/okt,
   samooscylacja dokładnie na cutoff, stabilny przy dzikiej modulacji, DRIVE dokłada harmoniczne). Do wpięcia w leady / screeche.
3. **Unison jak w Sylenth** – SPRAWDZONE: nasz `UnisonBank` ma już nieliniowy rozkład detune, losową fazę i rozłożone stereo.
   Brakowało MIX-u supersawa (głośność bocznych głosów wobec środka) – dodane jako `sides` (domyślnie 1 = stare brzmienie bez zmian).
4. **CPU**: każdy moduł, który jest wyłączony / na 0, nic nie liczy (zasada dla wszystkich klocków) + przełącznik HQ (z Serum).
5. **Arpeggiator ze step sequencerem** (pitch / velocity / hold na krok) – przyda się w syntezatorach melodii.
6. **Kompaktowy panel efektów** w stylu wyświetlacza (tu pasują ekrany z toolboxa Damiana).

## Kolejne analizy (szczegóły w `RESEARCH.md`)
Kick 2 → Forge: EXPORT WAV w tonacji, pitch w nazwach nut, warstwy osobno na podglądzie, więcej warstw sampla.
Pro-Q 4 → Mirror: dynamic z auto-progiem, EQ MATCH do referencji, rysowanie krzywej. Pro-L 2 → Throne: AUDITION / DELTA,
style limitera, wykres redukcji w czasie. Valhalla → Abyss: tryby o wyraźnym charakterze, ATTACK, losowa modulacja bez falowania
wysokości. Spire → syntezatory: wzór „TRYB + CTRL A / CTRL B”, unison z akordami, dwa filtry szeregowo / równolegle.
Vital → warpy harmonicznych, animowane wskaźniki modulacji, randomizery Perlin / Lorenz. ShaperBox → wtyczka shaper z AUDIO TRIGGER
od kicka i podziałem na pasma. soothe2 → tryb RESONANCE w Mirror + DELTA. OTT → domyślnie nisko (~20 %), reverb / delay po OTT.
Ozone 12 → asystent „gatunek + cel” w Throne. Saturn 2 / Trash 2 → przestery wielopasmowe, DYNAMICS, rysowany waveshaper,
filtr samogłoskowy. Gross Beat → wtyczka build-up / FX (tape stop, stutter). Maximus → Throne z rysowaną krzywą kompresji, REL + REL2.
Kickstart 2 → prosty tryb sidechaina (gotowe krzywe + jedna gałka + audio trigger + tylko dół). Diva → „slop” między głosami, tryby
dokładności. Decapitator → AUTO-GAIN, PUNISH, THUMP, STEEP. Pro-C 2 → styl PUMPING, HOLD, przewijana fala z redukcją. Sytrus → FM
operatorów na screeche. Massive → INTENSITY z trybami (SPECTRUM / BEND / FORMANT), oscylator modulujący RING / PHASE / FILTER FM,
pętla FEEDBACK przez filtry, PERFORMER (sekwencje krzywych), filtry szeregowo ↔ równolegle. **Technika kicka (NI): EQ przed przesterem tnie dół i podbija 300–400 Hz, między przesterami kolejny EQ,
bitcrush na ogonie, punch strojony do ogona, ogon ściszany od punchu.** **Pełna lista pomysłów: koniec `RESEARCH.md`.**

## Prophecy of Scream – zamknięty po v3.1 (2026-10-21)
- Właściciel: presety „chujowe”, w jego własnych presetach (a1–a5) „brakuje polotu”. Prototyp LIFT (vibrato z opóźnieniem, RISE filtra /
  formantu, AIR = piła oktawę wyżej, SHIMMER = chorus z feedbackiem) w A/B: „nie o to chodzi” – ruch i szerokość to nie to.
- Pomiar vs jego wzorce (Massive / Sylenth / Serum, FHSP): centroid wzorców ~2–3 kHz z dużym ruchem; PoS a2–a5 w tym zakresie, a1 ~6 kHz
  (za dużo szumu + OTT). Preset 3 (najbardziej „środkowy”) podobał mu się najbardziej. Wniosek: brakuje bogactwa źródła / łańcucha
  (wavetable, comb, kilka przesterów, formanty), nie modulacji – silnik saw/square + FM + 1 przester ma za mały sufit.
- Decyzja właściciela: PoS zamrożony (ostatnia zmiana PoS: commit `f745e5e`; tagów nie da się wypchnąć z tego środowiska), nowy syntezator screechy pisany od zera na wiedzy z `RESEARCH.md` i klockach `Shared/`.
  Przed budową: poprosić o 1 przykład z „polotem” i porównać w tej samej nucie.

## 5CR34M 4LPH4 – pierwsze A/B (2026-10-21)
- Dopasowanie automatem (CMA-ES na kształt widma + płaskość) dało „**odkurzacz**”: automat podrobił gęstą górę wzorców SZUMEM
  (chaos = szum w fazie). Ucho słyszy „czysty ton + syk”. → CHAOS w silniku to teraz pływanie wysokości każdego głosu (dźwięk dalej ma nutę),
  szum tylko jako mały GRIT; matcher mierzy tonalność pasm i karze szum w paśmie głosu (400–1600 Hz). Właściciel: zrób z tego hoovery → v0.1.

## 5CR34M 4LPH4 – co właścicielowi się podoba (jego presety „6”, „7”, „8”, 2026-10-22: „świetnie brzmią”)
- Szerokie rozstrojone piły (4–7 głosów, detune 45–52 ct, SAW 0.75–0.9) + CHAOS 0.33–0.58 przy 10 Hz, GRIT 0, bez comb.
- DRIVE 1 SOFT/FOLD ~20–23 dB → DRIVE 2 TUBE; formant lekki (~1.35 kHz, +1…4 dB); FORTUNE 0.44–0.86; OTT 0.35–0.47, delay ~0.21, reverb 0.28–0.35.
- Rzut nuty: +3 st / 280 ms albo −6 st / 450 ms; glide 42 ms albo bardzo długi (550 ms).
- Preset „8” (2026-10-22) to drugi, „wokalny” klimat: 3 głosy, detune 14 ct, mocny CORE (0.85, shape 0.77), COMB 0.28 ×2,
  formant mocny i otwarty (~1.08 kHz, +10 dB, Q 2), DRIVE 1 łagodny (6 dB) → DRIVE 2 TUBE ~10 dB, FORTUNE 1.0, OTT ~0, chorus 0.44, low cut 125 Hz.
  Wniosek: nie ma jednego „jego” brzmienia – są (na razie) dwa kierunki; RANDOM musi losować kierunek, a nie uśredniać zakresy.
- RANDOM: 45 % kierunek A (6 / 7), 30 % kierunek B (8), 25 % „dziko”.
- Filtr ladder (doomsday::filter) NIE jest przezroczysty nawet na 20 kHz – ma własne nasycenie (~2.5 dB mniej szczytów).
  Presety 6 / 7 grały przez niego (Wobble + Depth na otwartym filtrze), więc MOD na CUTOFF zawsze trzyma ladder włączony.
  Przy zmianach toru: porównać RMS / peak fabrycznych presetów przed i po (RenderTest wypisuje je). Uwaga: Wobble z Cutoff 20 kHz i Depth + nic nie robi (filtr i tak otwarty).

## Forge of Wrath – zamknięty po v2.1, następca 4GE (2026-10-23)
- Właściciel przeanalizował architekturę hardstyle kicka (dokument w częściach, porównanie w `RESEARCH.md`) i zdecydował:
  Forge zamrożony, nowy kick synth **4GE** (`FourGE/`) na silniku Forge + brakujące moduły. Kompatybilność z presetami `.fow`
  **niepotrzebna** („prościej będzie”), ale jego kicki przeniesione jako presety fabryczne (te same nazwy parametrów, AUTO GAIN off,
  ROOM LOW CUT otwarty → brzmią jak w Forge).
- **Reverse bass: domyślnie NIE wycinamy dołu** (właściciel, 2026-10-23; wcześniej: „brakuje pierdolnięcia basowego”). Zintegrowany
  kick + bas: low cut wyłączony, SUB pełny; low cut działa tylko na przesterowanej części, nigdy na czystym subie. Dół zabiera tylko świadomie ustawiona gałka.
- Smaczki z Forge, które mają zostać w 4GE: tok jak początek taila (INTO DIST), FIXED HEAD, reverse bass z odwróconego taila z wczesnym
  szczytem / PUMP + SUB, krótki kick (~170 ms) pod reverse bassem.

## RE4GE – pierwsze basy właściciela (2026-10-28: „w miarę spoko”, presety OWNER - 1 / 2)
- Wybrał **SYNTH, nie TAIL**; bas **oktawę wyżej** (TUNE +12) z czystym **SUB ~85 Hz** pod spodem (dół z subu, charakter oktawę wyżej).
- Pitch **BOUNCE −24 st** (start z dołu, szybki podjazd 8–80 ms + zjazd na końcu); 1/4; narastanie wolne (~140 ms, krzywa „późna”),
  opadanie do ~40 % krzywą „trzyma, potem spada” (dec curve 6).
- TUBE ~15 dB + ASYM ~0.3 + CLIP ~65 %; **jasny BELL +8 dB przy ~2 kHz, góra otwarta** (high cut 16 kHz) – czyli wbrew założeniu
  z pomiarów FHSP („ciemno powyżej 2 kHz”): jemu podoba się obecność ~2 kHz. Szablony / RANDOM nie mają przyciemniać na siłę.
- Mały PHASE WARP (SYNC 0.17 / BEND 0.28).

## 4GE / RE4GE „drętwe” (2026-10-28)
- Właściciel: „scream alpha ma taki pełny dźwięk, a te kicki i basy są takie drętwe; na ten moment wolałbym używać sampli niż tych 2 wtyczek”.
- Różnica w silnikach: 5CR34M 4LPH4 = unison z detune, CHAOS (pływanie wysokości głosów), kilka przesterów, formant, OTT, chorus / delay / reverb, stereo.
  4GE / RE4GE = jeden oscylator, mono, statyczna barwa (identyczne uderzenia, zero ruchu), jeden-dwa przestery, brak „kleju”; ogon w RE4GE
  liczony bez oversamplingu (aliasing). Sample z paczek przechodzą przez długie łańcuchy (resampling, OTT, saturacja wielopasmowa, pogłos).
- Wniosek: sama poprawność (pitch, obwiednie, testy) nie wystarcza – brakuje gęstości i ruchu w średnicy / górze (dół zostaje mono i czysty).
  Najpierw prototyp offline + A/B z jego samplami, dopiero potem zmiany we wtyczkach.
- Pomiar jego „pełnych” sampli (kick_hardstyle_28 / 84, Attack07, Bass_15 / 16) vs nasze: (1) **stereo od ~400 Hz w górę** (side 9–15 dB pod
  mid, dół mono), my 100 % mono; (2) kicki **oddychają** (crest 2.3–3.0, ogon opada), nasz QL = crest 1.2 (kwadrat od clippera + OUTPUT +5.5);
  (3) pełne **150–400 Hz** (u nas CLEAN SUB 209 Hz zamieniał je w sinus), mniej 1–2.5 kHz niż u nas; (4) basy **jasne i gęste** do 8 kHz
  (2.5–6 kHz ~−20 dB, płaskość widma 0.18–0.30), nasze ciemne (HIGH CUT 900 Hz, 2.5–6 kHz −45…−65 dB, płaskość ~0.00);
  (5) RE4GE: przy TUNE +12 sub szedł oktawę w górę i crossover go wycinał (OWNER - 1 bez dołu).
- Zrobione (właściciel po A/B prototypu: „wprowadźmy to do wtyczek”): UNISON (detune + drift, kopie L / R, środek bez nich → dół mono,
  stabilny) + WIDTH od 350 Hz w 4GE i RE4GE, presety FULL w 4GE (clean sub 70 Hz, lżejszy clip), w RE4GE sub zostaje na nucie (oktawy z TUNE
  pomijane), ROOM na ogonie przed odwróceniem, presety ogonów z otwartą górą (HIGH CUT 9 kHz).

## RE4GE – dokument architektury właściciela (2026-11-01) – wnioski ogólne
- **Specjalizacja > rozmiar.** Wartością wtyczki jest kilka dopracowanych funkcji-znaków rozpoznawczych, nie liczba modułów
  („lepiej pięć naprawdę dobrych modułów niż dwadzieścia niedopracowanych”). Kolejny moduł dopiero, gdy poprzedni brzmi – bramka uchem + A/B.
- **Klasyka łatwa, ale nie klatka.** Gotowy klasyczny brzmienie jednym kliknięciem, a cała reszta ma pozwalać zrobić coś nowego.
- **Brzmienie gatunkowe ≠ trik techniczny.** Reverse bass to ruch (narastanie, podjazd, reset fazy, otwierające się harmoniczne, cisza przed
  kickiem), a nie odwrócony sampel – odwracanie to jedno ze źródeł. Ten sam błąd groził w RE4GE v0.1 / v0.2 (INIT i presety na TAIL).
- **Każda widoczna gałka musi zmieniać dźwięk** – sprawdzać testem min vs max dla każdego parametru (atrapy w GUI = błąd produktu).
- **Przewidywalność**: ten sam preset / MIDI / tempo = ten sam wynik co do próbki; losowość ze stałym zarodkiem, domyślnie wyłączona;
  wynik nie zależy od rozmiaru bufora (stałe kawałki wewnętrzne) ani od SR.
- **Kierunek obwiedni**: klasyczny ruch reverse bassu jest PRZED kickiem – obwiednie potrzebują ANCHOR END (liczone wstecz od końca kroku),
  zwykłe AHDSR od startu nuty tego nie zrobi.
- **Wartości z dokumentu sprawdzać fizyką**: PITCH / PHASE sterują oscylatorami (nie obrabiają gotowego dźwięku), PRE EQ musi być przed
  przesterem, odwrócenie audio na żywo wymaga przeszłości (ogon poprzedniego kicka / CAPTURE), lookahead = opóźnienie, szeroki sub = dziury w mono.
- **Zbyt wiele zakładek = nieczytelne** (4GE): główny ekran z makrami + szybkie gałki musi wystarczyć do większości pracy.

## RE4GE – reverse wchodził za szybko (2026-11-02)
- Preset dopasowany do sampli (Bass_15 / 16) zaczynał narastanie od razu po kicku, bo sample referencyjne startują od −33 dB na początku beatu.
  **Z kickiem na wierzchu** bas wchodził pod jego ogon („wchodzi trochę za szybko”). Właściciel z A/B: najlepsze starty po 15–25 % kroku,
  33 % też OK. → Dopasowanie do sampli robić **na solo**, ale moment wejścia sprawdzać **z kickiem**. W A/B zawsze dawać wersję z kickiem.
- Drugi raz (2026-11-02, kick_hardstyle_84 od tyłu przy 20 %): „znów wchodzi za wcześnie”. → Domyślnie **~28 % kroku** (Late: 38 %),
  a DELAY jest teraz na MAIN, żeby właściciel sam dosuwał. Zasada: przy wątpliwości bas raczej później niż wcześniej.

- **4GE – TOK to faza, nie klik; SUB nie czeka na tok (owner, 2026-11-10)** – w MODERN / RAW tok trwa 80–150 ms, więc „PUNCH = 18 ms”
  było złym założeniem: długość toka = parametr stylu (EARLY 15–50, MODERN 80–140, RAW 80–150, EXP 5–300 jako zakres projektowy).
  TAIL START = koniec toka tylko domyślnie (AFTER TOK), a nie twarda reguła – INDEPENDENT pozwala na świadomy overlap. SUB ma
  własny START i wchodzi pod tok (55–75 ms) – to część charakteru RAW. Tok nie musi mieć stałej głośności: TOK DECAY = mocny
  początek, łagodny spadek, ogon przejmuje energię na końcu. Wniosek: relacje czasowe między warstwami to parametry, nie reguły.
  Uwaga: zakresy RANDOMIZE muszą iść za szablonami stylu (losowanie dawało tok 15–45 ms przy szablonie 110–125 ms).

- **4GE – „EARLY bez pup pup” + „toki za mocne względem taila” (owner, 2026-11-10)** – EARLY to klasyczny PUNCH (krótkie uderzenie
  zjeżdżające w kick, ogon od uderzenia), tonalny tok to cecha MODERN / RAW. Toki były „tak głośne jak ogon” wg RMS całego pasma,
  ale RMS liczy też sub pod tokiem – w paśmie 300 Hz – 6 kHz (tam ucho słyszy tok) były 5–15 dB nad ogonem. Mierzyć głośność warstw
  w paśmie słyszalnym, nie RMS całości; cel: tok ≤ ~3 dB nad ogonem w 300 Hz – 6 kHz.

- **4GE – „MODERN za dzikie, w randomie wychodzą jak RAW” + 5 przykładów MODERN (OPS FREE KICK 1–5, owner, 2026-11-10)** –
  losowanie MODERN brało charakter ogona DIRTY / SCREAM, tonalne BODY (SAW / SQUARE), HARD CLIP i screech = cechy RAW. MODERN
  w losowaniu: CLEAN / TONAL, BODY szum, SOFT / TUBE, bez screecha, mniejsze drive / detune. Pomiar referencji (`tk.py` / `kq.py`):
  pod tokiem JEST bas (30–150 Hz w 20–80 ms ok. −8 dB; u nas było −29 = tok „wisiał w powietrzu”), tail jasny i obecny w środku
  (300 Hz–6 kHz w 150–300 ms ok. −12 dB, u nas −19; >2 kHz −14…−18 dB), tok tylko ~+1…+9 dB nad tailem w środku pasma.
  Poprawka MODERN: SUB START 25 ms + attack 50 ms (bas pod tokiem), tail SAW głośniej (−3 dB) przy małym przesterze, tok ~−10 dB.
  Wniosek: „czysto” ≠ ciemno i cicho – czysty MODERN to jasny, gęsty (unison) tail bez ciężkiego przesteru + bas pod tokiem.

- **4GE – EARLY = 909 + pokój przed przesterem / euphoric 2009–12 (owner, 2026-11-12)** – early kick (2004–08): punch 909 bez
  tonalnego toka, płynny zjazd z 220–420 Hz do nuty w 100–150 ms, REVERB PRZED przesterem (przester zjada pogłos = pełny „gated”
  ogon). Euphoric 2009–12 (Wildstylez / NC / Zatox – pomiar): krótki tok 520–700 Hz ~20 ms, zjazd ~100 ms, bas późno (~100–130 ms),
  gęsty ogon najgłośniejszy i płaski. W obu ogon w 150–300 ms to GŁÓWNIE PODSTAWA (harmoniczne 15–25 dB niżej) – u nas było o 8–12 dB
  za dużo powyżej 120 Hz; limiter wyrównuje głośność, więc zmiany drive'u nic nie dają – trzeba zmienić proporcję tail (ton) / sub.
  Mierzyć widmo ogona względem 30–120 Hz, nie RMS. Pokój: wet gaśnie z końcem kicka (KICK END), żeby nie wydłużał kicka.

- **4GE – „early euphoric: piep zamiast trzasku” (owner, 2026-11-12)** – tok 520–700 Hz z czystego tonu = „piep”. W referencjach
  (Wildstylez / NC / Zatox) pierwsze 25 ms to szum z wysokością: płaskość widma 500 Hz–10 kHz −9…−11 dB (nasz czysty tok −19).
  Poprawka: różowy szum na WŁASNEJ krótkiej obwiedni (atak 0.2 ms, zanik ~25 ms) wpuszczony w tok (+6 dB) i przez przester toka.
  Pułapka: szum na obwiedni TAIL AMP jest w trybie TOK cichy przez cały tok (tail startuje po toku) – zmiana poziomu nic nie dawała.

- **4GE – „dalej piep, ma trzaskać” (owner, 2026-11-12, druga runda)** – wykres: w referencjach (Wildstylez / NC) szum / chrzęst JEDZIE PO FALI
  przez ~150 ms i dalej w ogon (przesterowany pogłos + szum), fala „włochata”, nie ścięta. U nas tok był równym PROSTOKĄTEM: łańcuch
  przesteru toka (SOFT / TUBE skopiowany z taila przy poprawce szwu) ścina ton w kwadrat i wycina szum = „piep”. Poprawka EUPHORIC:
  tok 10 ms bez łańcucha prostokątnego, POKÓJ także na toku (TAIL ROOM INPUT = TOK + TAIL), wet ~100 %, jasny, krótki (350 ms),
  szum biały +12 dB w tok i +9 dB w ogon na własnej obwiedni ~400 ms. Gęstość 30–300 ms −5…−6 dB (refs −4…−5,5).
  Wniosek: „trzask” = nieregularny sygnał (pogłos / szum) PRZED umiarkowanym przesterem; twardy clip czystego tonu = pisk.
  Pliki A/B: przycinać ciszę na końcu renderów (inaczej długie przerwy między kickami).
  Dopracowanie (pasma vs refs): refs mają REZONANS ŚRODKA ~600–800 Hz przez cały kick (toku i ogona) = tail mid EQ +12 dB przed
  przesterem; szum w ogonie ciemniejszy (LP ~3,5 kHz) i krótszy (~250 ms), inaczej ogon syczy (2–8 kHz o 6–10 dB za dużo); bas później.

- **4GE – EUPHORIC jako osobny styl + notatki ownera o kicku 2012 (owner, 2026-11-12)** – trzask = szybki pitch drop + nieliniowość na
  transjencie (nie osobny klik); BODY = przejście z energią 100–1000 Hz; barwa taila = źródło + pitch env + typ / krzywa przesteru + EQ PO
  przesterze (który harmoniczny zostaje: BOOM / GRRRAAANG / KRAAASH) – stąd TAIL COLOR z KEY TRACK. Euphoric = kontrolowany przester,
  uporządkowane harmoniczne, sub obecny (RAW = ekstremalny, gęsty). Strojenie pasmami ownera (40–65 / 70–150 / 150–500 / 500–1.5k / 1.5–6k)
  w oknach TOK 0–20 / BODY 20–100 / TAIL 100–300 ms: refs mają TOK w 500–1500 Hz (tok ~650 Hz, nie 180), BODY w 70–150 Hz, TAIL = podstawa.
  Pułapka: silnik stylów nie ustawia parametrów *_decay / *_length (długość kicka) – zanik szumu był domyślny (60 ms) i ziarno znikało;
  wyjątek dla noise* (charakter, nie długość). Pokrętła w karcie TAIL się nie mieściły – druga zakładka ROOM / COLOR.

## Technika (pułapki)
- **Filtr DC ze stałym współczynnikiem** (`y = x - x1 + 0.9995 * y1`) zależy od częstotliwości próbkowania: w Forge (4× oversampling)
  odcinał 14 Hz przy 44.1 kHz, ale 30 Hz przy 96 kHz – kick na 96 kHz tracił ~1 dB fundamentu. → Współczynnik z częstotliwości:
  `R = exp (-2π · 5 Hz / rate)`. Test „44.1 / 48 / 96 kHz brzmią tak samo” (4GE RenderTest) to wyłapał.
- **RANDOMIZE bez wyrównania głośności** (PoS do v3.1): losowe brzmienia wychodziły 10–20 dB ciszej niż presety (filtr BAND, formant,
  FOLD) – właściciel: „tych z randomu wgl nie słychać”. → Po losowaniu zmierz brzmienie offline (prywatny silnik, 2 trzymane nuty,
  RMS) i ustaw VOLUME na cel (2 przejścia, bo soft clip nie jest liniowy). Test: `randomize level` w RenderTest PoS.
- **Podział pasm przez odejmowanie** (`high = x - lowpass (x)`) daje garb przy częstotliwości podziału (przesunięcie fazy) –
  CLEAN SUB w Forge podbijał 3. harmoniczną o +6 dB. → Zawsze **Linkwitz-Riley 24 dB** (2x Butterworth LP / HP, `Svf lp / hp`).
- **Clipper za czystym subem zjada efekt** (sub znów robi się kwadratem). → Przy CLEAN SUB clipper dostaje tylko górę, sub idzie obok
  (miękkie kolano tuż pod 0 dBFS jako zabezpieczenie).
- **Odwracany ogon renderowany przy nucie = skok CPU** (RE4GE v0.2: ~0.4 s ogona liczone w jednym bloku, ~2 ms; przy buforze 64 próbek
  to trzask). → Render rozłożony na kawałki w ciszy przed basem (DELAY) do drugiego bufora, zamiana, gdy gotowy (`Re4GE/Source/DSP/KickTail.h`).
  Pułapka przy tym: **głowica czytająca musi iść dalej, nawet gdy bufor jest jeszcze pusty**. W pierwszej wersji `return 0` przed
  `readPos += inc` przesunął cały pierwszy bas (test porównania próbka po próbce ze starą wersją to złapał).
- **Wynik zależny od bufora hosta**: ustawienia i współczynniki brane co blok hosta = inny dźwięk przy innym buforze. → Stała siatka
  32 próbek w silniku (ustawienia tylko na niej), test: bufory 1 / 7 / 64 / 333 / 4096 / losowe = te same próbki.
- **Przebudowa „bez zmiany brzmienia”**: najpierw zrzut renderów starej wersji (solo WAV-y z RenderTest), potem porównanie próbka po próbce.
  Bez tego drobne błędy (jak ten z głowicą) przechodzą testy ogólne („czy gra”, „czy głośność OK”).
- `juce::AudioBuffer` po utworzeniu ma śmieci → zawsze `clear()` (niestabilne testy).
- W pluginach z `using namespace doomsday` niektóre `jmin / jmax<int64>` łapią przeciążenia z `juce::dsp::SIMDRegister` → użyj `std::min`.
- Nazwa składowej klasy = nazwa z `ParamIDs` (np. `band`, `distType`) przesłania ID → pisz `ParamIDs::...`.
- `KickVoice::prepare()` alokuje (bufory ROOM) → nigdy w wątku audio; w `trigger()` tylko reset.
- Parametry DSP liczone raz na blok (`KickParams::cook`), nie co próbkę.
- Zmiana zakresu parametru (np. GAIN −48..+24) nie psuje zapisanych projektów (stan trzyma wartości), ale automatyzacja hosta jest w 0..1.
- `juce::String` z `"..."` traktuje bajty jak ASCII: „·”, „–”, polskie litery wychodzą jako krzaki („Â·”) → `String (CharPointer_UTF8 ("\xc2\xb7"))`
  albo tekst bez znaków spoza ASCII.
- Fonty Google / systemowe OTF (CFF) do BinaryData: przycięte do łaciny + polskich znaków i przerobione na TTF (fontTools: subset + cu2qu)
  – 3 grubości Inter = ~170 KB zamiast ~1.9 MB, pewne renderowanie na Windows.
- `Graphics::drawImage` rysuje z przezroczystością **aktualnego koloru** (np. po `setColour (white.withAlpha (0.03f))` obraz jest prawie niewidoczny)
  → `g.setOpacity (1.f)` tuż przed `drawImage` (film promo v3.1 wyszedł przez to ciemny).
- `TabStrip` / zakładki: przyciski włącznika wszystkich zakładek w tym samym miejscu → `removeFromRight` liczyć RAZ, nie w pętli (zjadało pasek zakładek).
- **APVTS + UNDO: many parameter changes as ONE undo step (RE4GE Randomizer, 2026-11-02).** APVTS copies parameter values into its
  state tree later, on a timer – so a burst of `setValueNotifyingHost` lands in whatever undo transaction is open then (or none), and the
  undo "before" value can be stale (a preset loaded a moment ago). Fix: first copy the current values into the tree WITHOUT undo, then
  `beginNewTransaction`, then for each change set the parameter (host gesture) AND `node.setProperty ("value", v, &undo)` at once.
  Also: a randomizer must never pick a filter that removes the fundamental (HP / BP before the drive) outside EXPERIMENTAL – such rolls
  came out 20+ dB quieter; weak rolls are rolled again (loudness measured by an offline render).
- **„Jakby ktoś zaciągał ślinę” (owner o RE4GE Randomizer EXPERIMENTAL, 2026-11-02)** = wąski BAND-PASS nisko (~200 Hz) przesuwany obwiednią
  (+1,4 oct) przed przesterem, do tego SMEAR 100 %, SQUEEZE z ENV i high cut 2,7 kHz → mokry, „ciamkający” formant. Randomizer: tylko LP / OFF
  we wszystkich stylach, EXPERIMENTAL z węższymi zakresami (pre filtr od 900 Hz, ENV −1..+2,5 oct, smear ≤ 60 %, high cut od 3,5 kHz).
- **RE4GE demo MORPH B (owner, 2026-11-02): „cały ten kick w 2 części do wyrzucenia”** – bas na 1/8 (krótkie ~100 ms zrywy) + pitch BOUNCE
  ±12 st + SYNC warp 60 % + WAVEFOLD w 1. stopniu, na tle stopy na 1/4. Za krótkie, szarpane i metaliczne – reverse ma narastać przez
  cały beat. Do demo / presetów nie łączyć 1/8 z BOUNCE + fold; wariacje robić na 1/4 (drive, EQ, layers), nie przez siekanie.
  MORPH od v0.15: przełączniki zmieniają się w połowie z A na B (nie przechodzą przez opcje pomiędzy).
- **A/B z kickiem właściciela (2026-11-02): „w tym 33 coś zjebane”** – kick_hardstyle_84 ma root 53,6 Hz = A1 −45 centów (prawie pół tonu
  od A), a bas grał czyste A → zgrzyt. Do demo zawsze: `RenderTest --analyse` na kicku → nuta + FINE w centach (na obu slotach A / B),
  kick ucinany na beat z fade 6 ms (KICK2_D ma 0,84 s ogona i trzyma pełny poziom na 0,4 s – twarde cięcie = klik).
- **4GE v0.5 (przebudowa) – A/B rdzenia z kickami właściciela (2026-11-04): „ni chuja nie przypominają referencyjnych”** –
  jeden goły oscylator na część + jeden prosty przester = czyste, równe prążki w spektrogramie (sterylny ton), a referencje mają gęste,
  brudne widmo. DIRTY z 24 dB gainu ma za miękkie krawędzie (góra kończy się ~1 kHz) – hardstyle'owy ogon potrzebuje ~40 dB+.
  Wniosek: przy przebudowie NIE dawać właścicielowi A/B samego szkieletu; najpierw przenieść sprawdzony tor (unison + dryf na L / R,
  dół mono, 2 stopnie z EQ pomiędzy, czysty sub obok clipu, clip na wyjściu), dopiero potem porównywać. Moduły z planu mogą poczekać,
  dźwięk nie.
- **4GE – „brakuje pup pup pup pup” (2026-11-04)** – kicki właściciela (KICK2_D, KICK_G) trzymają na początku tonalny tok na JEDNEJ
  wysokości (~360 / ~870 Hz, nieparzyste harmoniczne) przez ~110–130 ms i dopiero potem w ~10 ms skaczą na nutę. Nasz ciągły zjazd
  pitchu („piuuu”) tego nie daje. Rozwiązanie: PITCH HOLD (offset obwiedni pitchu ogona) + krótki TIME. Po zmianie: „już jest podobne”.
  Zawsze patrzeć na spektrogram pierwszych 200 ms (poziome prążki = trzymany pitch), nie tylko na średnie cechy.
- **4GE – „brakuje powera” (2026-11-04)** – nasze kicki były GŁOŚNIEJSZE (RMS), a mimo to słabsze: tok tak głośny jak ogon (w oryginale
  ~4–5 dB ciszej, więc wejście basu uderza) i ~6 dB za dużo 60–300 Hz (błoto) przy tym samym 25–60 Hz. Power = kontrast tok → ogon
  + czysty dół + wycięte niskie środki, nie głośność. Dodany TOK LEVEL (poziom ogona w czasie HOLD).
- **4GE – „brakuje stuknięcia i głębi, brzmi jak z taniego chińskiego plastiku” (2026-11-04)** – pomiar: (1) referencje mają w pierwszych
  8 ms wyraźny błysk >2 kHz (+6–7 dB ponad resztę) – u nas brak → PUNCH = CLICK; (2) tok referencji jest GĘSTY (płaskość widma
  ~−12 dB: dużo szumu / nieharmonicznych składowych między prążkami), nasz był czystymi prążkami (−37…−41 dB) = „plastik” → pod tokiem
  BODY = NOISE (filtr ~7 kHz, długość = HOLD). Czyste harmoniczne bez szumu zawsze brzmią tanio. A/B dawać w STEREO.
- **4GE – oversampling 16x dawał WIĘCEJ aliasingu niż 4x (2026-11-05, test 19.10)** – `f (shape (a1), shape (a2))`: kolejność liczenia
  argumentów w C++ jest nieokreślona (GCC liczy od prawej), a krzywa z ADAA ma pamięć → próbki szły w złej kolejności. Każde wywołanie
  procesu z pamięcią (ADAA, filtr, obwiednia) w OSOBNEJ instrukcji. Sprawdzać aliasing pomiarem (energia poza harmonicznymi 0–20 kHz).
- **4GE – „kick drewniany” (2026-11-05, przy odsłuchu presetów przesteru M05)** – bazowy kick MODERN dalej brzmi płasko / drewnianie,
  więc nie da się ocenić presetów przesteru. Najpierw poprawić sam kick (właściciel: „będziemy testować poprawki” – później),
  presety przesteru oceniać dopiero na dobrym kicku. Do sprawdzenia: za mało jasnego ataku / szumu w toku, za krótki / za czysty tail.
- **4GE – „za wysoko to gra” (screech, 2026-11-05, plik M06)** – screech RELATIVE grał nutę ×8 (3 oktawy: G1 → 392 Hz) + obwiednia
  pitchu startowała +12 st (~784 Hz). Rejestr screecha = 2 oktawy nad nutą (G1 → 196 Hz, `scr::registerMul`), ABSOLUTE domyślnie 200 Hz.
- **4GE – „dziwnie brzmi”: screech jak osobny synth, nie stroi, cienki, a kick drewniany (2026-11-05)** – (1) screech dodawany OBOK taila
  zawsze brzmi jak doklejony: domyślnie idzie teraz DO ŚRODKA generatora taila (przed CHARACTER drive) – przester skleja oba w jeden dźwięk;
  (2) strój: domyślnie MIDI TRACKED = 4. harmoniczna PRAWDZIWEGO pitchu taila (też w czasie spadku); (3) „drewniany” = zbyt czysty tail:
  gęstość (płaskość widma 1–8 kHz) referencji ~−7 dB, nasz −11…−18 → szum (PINK, obwiednia TAIL) wpuszczony do taila przed przesterem;
  MODERN / RAW dostrojone automatycznie do OPS KICK2_D (D1) / KICK_G (G1). Porównywać zawsze w TONACJI referencji.
- **4GE – „za piskliwe, bez basowego pierdolnięcia” (2026-11-05, A/B po automatycznym dopasowaniu)** – dopasowanie widma w pasmach
  oktawowych przepuściło wąski bell +9…+12 dB przy ~3 kHz + wysoki RESO taila = pisk; a SUB wchodził dopiero po toku (110–125 ms).
  Automat liczy energię, nie pisk ani „uderzenie”: po dopasowaniu zawsze sprawdzić wąskie podbicia (MID GAIN, RESO) i moment wejścia basu.
  Referencja RAW (KICK_G) ma krótki bas już pod tokiem (~40–70 ms) – to ten „cios”.
- **4GE – „wszystkie kicki brzmią mocno rawowo” (2026-11-08, pierwsze granie v0.5 w FL)** – prosty RANDOM z ekranu głównego zawsze daje
  TAIL DRIVE 0.35–0.9, nigdy CLEAN, TONE do 14 kHz i losuje na wierzchu aktualnego presetu (łańcuchy distortion z MODERN / RAW) –
  więc każdy wynik ląduje w RAW. Losowanie musi znać STYL (EARLY = czysty / tonalny ogon, mało drive) – randomizer ze stylami w module 09.
  Wybrane przez właściciela wyniki (10 sztuk) są presetami „RANDOM - Pick 01…10”: jasne, gęste (centroid 360–850 Hz, płaskość ~ −6 dB).
- **Czas „od uderzenia” jako suma float per blok = inny dźwięk przy innym rozmiarze bloku (2026-11-08, 4GE M09)** – `sinceHitMs += n*1000/rate`
  sumowane co blok dawało różnice 8e-4 między blokami 32 a 256 (M07 spectral / obwiednie w ms). Czas liczyć z licznika próbek (int64)
  w każdej próbce. Tak samo modulacja: siatka ticków restartowana przy każdym kicku, nie na granicach bloków hosta – wtedy realtime = eksport.
- **APVTS + UndoManager: wartość „przyciągnięta” = drugi krok UNDO (4GE M16, 2026-11-09)** – zmiana parametru przez drzewo
  (`setProperty ("value", v, &undo)`) przechodzi do parametru, a timer APVTS zapisuje do drzewa wartość PO zaokrągleniu zakresu
  (float round trip / interwał) – z undo, w nowej (pustej) transakcji otwartej przez PresetBar. Jeden Ctrl+Z cofał tylko tę poprawkę
  (1003.01 zostawało). Po zapisie odczytaj surową wartość parametru i, jeśli różni się od drzewa, zapisz ją w TYM SAMYM kroku (`GeProcessor::setParamInUndoStep`;
  samo `convertFrom0to1 (convertTo0to1 (v))` nie wystarcza – parametr robi jeszcze jedną rundę).
  Druga pułapka tego samego typu: timer APVTS zapisuje zmiany parametrów do drzewa z opóźnieniem (do 500 ms) – z undo – więc spóźniony
  zapis (np. po wczytaniu presetu) trafiał do NOWEJ transakcji po APPLY i to on był cofany. Grupowe zmiany zaczynać od
  `GeProcessor::beginUndoStep` (najpierw `apvts.copyState()` = flush do poprzedniego kroku, potem nowa transakcja).
- **4GE – 24 presety stylów (2026-11-09): co mierzyć, zanim właściciel posłucha** – (1) głośność / crest liczyć TYLKO po kicku (do −40 dB),
  bo cisza na końcu renderu zawyża crest i myli (KickAnalysis ją wliczał); (2) bez limitera kicki 4GE wychodzą z pikami +4…+7 dBFS –
  presety kończy LIMITER 1 na MASTER OUTPUT (PUNCH, −0,3 dB) = RMS −5…−7 / crest 5–7 jak OPS; (3) gęstość ogona (płaskość 1–8 kHz, brak
  wąskich prążków) robi RUCH unisonu (DRIFT / DETUNE ~30), nie przester ani rezonans – bez niego długie ogony mają „pisk” prążków;
  (4) szerokość przez dekorelację (STEREO DECOR) daje grzebień w mono = pisk – szerokość dawać WIDTH ogona; (5) sprawdzać też na D1 / D2.
  Narzędzia: `RenderTest <out> --presetlab <spec>` (render jak eksport + analiza + porównanie + linia C++), `FourGE/Tools/kq.py` metryki
  (gęstość / pisk / wejście basu / kontrast toku / góra); spec presetów: `FourGE/Tools/presets_v06.txt`.
- **4GE – „EXPERIMENTAL tragedia, MODERN praktycznie każdy brzmi tak samo” (owner, 2026-11-09, odsłuch MP3 24 presetów)** –
  (1) 6 presetów z JEDNEGO szablonu + drobne zmiany (długość, ton, szerokość) = jeden dźwięk 6 razy: wariant musi zmieniać to, co
  słychać najpierw – wysokość i długość toku (pe_start / HOLD), kształt spadku, źródło + CHARACTER ogona, rodzaj uderzenia, screech;
  sprawdzać odległość między presetami (pasma + krzywa pitchu), nie tylko zgodność z referencją. (2) EXPERIMENTAL z szablonu „metal fold +
  rectifier + custom + noise” = sam wysoki szum bez kicka: eksperyment = DZIAŁAJĄCY kick (rdzeń MODERN / RAW) + JEDEN nietypowy element.
- **4GE – „to co powinno być punchem jest początkiem taila, pitch zmienia się z nutą” (owner, 2026-11-09)** – z PITCH TRACKING cały
  kick (też START = tok) był transponowany o zagraną nutę. W hardstyle tok („pup pup”) gra STAŁĄ nutę (np. G „choćby skały srały”),
  a za MIDI idzie tylko ogon / sub; przełącznik, bo czasem tok ma chodzić z MIDI. → `pe_start_mode` FIXED / FOLLOW MIDI (głębokość
  obwiedni pitchu ogona liczona per głos: `Voice::tailScaleFor`), TOK NOTE, nuty w START. Właściciel chce tok tak głośny jak ogon
  (TOK LEVEL 0 dB w presetach; referencje OPS mają −4…−5 dB – gałka zostaje). Domyślnie FOLLOW = stare projekty brzmią bez zmian.
- **4GE – PUNCH / TOK → BODY + TAIL (owner, 2026-11-09)** – tok jako „HOLD ogona” mieszał pitch z czasem startu i dawał tokowi barwę
  ogona. Właściciel: dwa elementy, nie trzy – PUNCH/TOK (wewnątrz: TRANSIENT = krótki klik + TOK CORE = „pup”) i po nim BODY + TAIL,
  każdy z własnymi obwiedniami; start BODY / TAIL = jawna relacja czasowa (koniec PUNCH − OVERLAP), nie HOLD (`punch_mode` TOK,
  `KickConfig::tailStartMs`). Nuta toku FIXED / FOLLOW MIDI.
- **4GE – „BODY cały czas robi łup łup, goofy as fuck”; „przy randomie w RAW nic się w nim nie zmienia” (owner, 2026-11-09)** – BODY
  miało własny pitch 150–190 Hz zjeżdżający na nutę (808-owy „boing”). BODY idzie teraz za ogonem w stałym interwale (FOLLOW, depth 0,
  offset 0 / 7 / 12 st), w MODERN / RAW = szum (gęstość ogona; tonalne BODY w tym miejscu dało czyste prążki = pisk). Randomizer losuje
  interwał / źródło / drive / barwę / poziom BODY z szerokimi zakresami w RAW.
- **4GE – „słychać mocno moment przejścia z toka na tail” (owner, 2026-11-10)** – osobny PUNCH/TOK + osobny TAIL = szew: skok
  wysokości (tok 494 Hz → ogon od 110 Hz), dwa niezależne oscylatory (faza), inna barwa (tok bez przesteru ogona), 4 ms przejścia.
  Fix: w trybie TOK ogon zaczyna zjazd Z NUTY TOKU (`cfg.startHz = punch_pitch`), startuje w fazie z tokiem, przejście = crossfade
  równej mocy (cos / sin) przez OVERLAP 20 ms (domyślnie), łańcuch distortion stylu także na PUNCH. Miernik `FourGE/Tools/seam.py`.
- **4GE – trzask euphoric: „u mnie takie ustawienia sa najbliżej” (owner, 2026-11-13)** – po wielu próbach (klik, tok 470–2500 Hz,
  body 100–300 Hz = werbel / clap) właściciel sam ustawił na INIT: punch 231 Hz / 91 ms / drive 67 % (uderzenie, NIE trzask), BODY
  1.14 kHz / 370 ms / drive 37 % (chrupnięcie = pasmo 500–1500 Hz, długie, pod całym kickiem), ogon START 760 Hz → END 20 Hz w 161 ms
  (krzywa 24 %, -13.6 st) przez drive 63 % (trzask = początek ogona), trzy warstwy prawie równo. Efekty „między H2 i H3”, najlepszy
  wariant BODY 1250 Hz / 50 % / -4 dB, 7. harmoniczna. Lekcja: gdy szukanie brzmienia kręci się w kółko, poprosić właściciela o jego
  własne ustawienia / preset zamiast zgadywać dalej.
- **4GE – trzask euphoric: źródło, nie obróbka (owner, 2026-11-14 „no kurwa mamy to”)** – dni prób na SINUSIE (zjazdy 1–8 kHz,
  przester soft / hard / asym, crunch z ruchomym EQ) dawały „piep” albo goły przester. Pomiar 100 kicków FHSP: 1–8 kHz w połowie szum,
  uderzenie trzyma ~650 Hz, bas od ~54 ms. Rozwiązanie (Eternize): warstwa tonalna z SZEROKOPASMOWEGO źródła (werbel +14 st / szum) →
  podbicie środka → przester → tape stop → volume shaper; click i opóźniony sub osobno = PUNCH MODE SHAPED. Lekcja: gdy obróbka nic
  nie daje, zmienić ŹRÓDŁO; i mierzyć wzorce w strefach czasowych zanim się zgaduje. Punch ginął pod ogonem → +4 dB, ogon / body attack 20 / 15 ms.
- **4GE – ZAAG: „nie brzmią jak zaag”, „w lepszą stronę ale to jeszcze nie to”, „brakuje jebnięcia na początku” (owner, 2026-11-15)** –
  (1) przy przebudowie NIGDY nie zmieniać zatwierdzonego brzmienia: najpierw odtworzyć je 1:1 na nowym kodzie, potem zmieniać;
  dopasowanie liczb (pasma / RMS) do referencji ≠ brzmienie. (2) „Jebnięcie” zaaga = DÓŁ (20–150 Hz) pełny od ~10 ms: start pitchu
  +24 st (~200 Hz) dawał energię w 150–500 Hz = „pierdnięcie”; start +12 st + czysty sub od 0 ms + niski THUMP (130 Hz) = jak OPS.
  (3) Kaskada: za duży drive / za gorący końcowy clip robi z każdego wejścia kwadrat na f0 – wtedy DIST 1 / 2 / 3 nic nie zmieniają
  i góra jest ciemna (1/n); etapy mają pracować umiarkowanie, a test ZAAG CASCADE pilnuje, że DIST 1 zmienia wynik. (4) Wstawiając
  kod do łańcucha `if / else if` w pętli części, nie rozrywać go – wstawka „if” przed `else if (wideTail)` nadpisywała wyjście
  silnika ZAAG klasycznym ogonem (wszystkie renderingi identyczne). Sprawdzać: zmiana gałki silnika musi zmienić plik.


## 4GE TAIL RAW: "wychodzi jakiś acidowy" (owner 2026-11-16)
- Pierwszy RAW: band-pass sweep ZASTĘPOWAŁ sygnał (mix 0.8) przy wysokim Q (do 18) i szybkim zjeździe 2.5 kHz → 450 Hz = filtr
  TB-303 (acid squelch), nie rawowy growl. Poprawka: sweep jako EMFAZA na pełnym stosie (x += mix · bp(x)), szerokie Q (max 8,
  ruchomy formant), węższy zakres 1.8 kHz → 600 Hz, wolniej (80 % ogona), mocniejszy DIST 3 po filtrze. Zasada: w kicku ruchomy
  filtr ma kolorować gęsty przester, nigdy nie zostawiać samego wąskiego pasma z rezonansem.
- (Dobre od razu) PUNCH TYPE CLASSIC dopasowany pomiarami do 20 referencji EARLY (pitch w 3 etapach, widmo w oknach 0-4 / 4-15 /
  15-40 / 40-100 ms): „classic punche git” – mierzyć referencje w oknach czasowych, zanim się stroi na słuch.

## 4GE EARLY "drapie przy punchu" (owner 2026-11-16)
- A whole-kick fit scored on third-octave spectra up to ~5 kHz happily stacked distortions (CLASSIC punch sat 32 dB + HARD shaper,
  SOFT -> TUBE on the punch, master clip 7 over punch + sub + body): the score was fine, the first 1.5 ms had +5 dB of 8-20 kHz
  over the refs = a scratch on the hit. Fix the owner picked (D): softer punch shaper (SOFT, sat 24, ws 12 dB), punch top cut 7 kHz,
  no pool distortion on the punch, master clip 3. Rule: a fit score must include the 0-2 ms / 8-20 kHz band, and after a fit check
  the onset alone - the ear hears the first millisecond as "drapanie" long before the averages move.

## 4TUNE demo "midi się rozjechało" (owner 2026-11-17)
- The EVERYBODY SCREAM demo mixed 4GE kicks (44.1 kHz) with a 4TUNE melody (48 kHz); `Shared/Tools/midi_demo.py` took the kick's
  rate for both, so the melody played ~9 % slower and drifted off the beat. Fixed: the mixer resamples the melody to the kick's rate.
  Rule: every mixing / A-B tool checks the sample rate of each input - never assume one rate across plugins.

## 4GE "euphoric się nie randomizuje" (owner 2026-11-18)
- RANDOMIZE uses its own style (state property `vrStyle`); the header STYLE combo set it, but loading a preset only set `style`
  (what the header shows), so after loading a EUPHORIC preset RANDOMIZE still rolled MODERN kicks. Fixed: factory and user presets
  set `vrStyle` too; `RenderTest <out> --rndcheck` checks every style + every factory preset. Rule: one visible setting = one
  source of truth - when two features follow "the style", update both from every path that changes it (header, preset, project).

## 4TUNE "melodie nudnawe, lepiej brzmią jak 2 pierwsze beaty przesunę na koniec" (owner 2026-11-18)
- The generator put the melodic movement at the START of each bar and resolved at the end. The owner's 12 reference MIDIs
  (classic / euphoric / rawphoric hits) do the opposite: the lead sits on a chord tone (classic: often the same note on all 4 beats
  over the triplet bass bounce) and the MOVEMENT is a turn / run on beat 4 (or beats 3-4) that leads INTO the next bar's chord
  (a pick-up). Moving the first 2 beats to the end fixed that by accident. Rebuilt CLASSIC / EUPHORIC / RAWPHORIC from the refs
  (voice-led target note per bar, turn into the next target, 4 bars = A B A' new-end, 8 bars = 4 + 4 with a new last bar, the
  major V) + a SHIFT setting. Rule: derive melody rules from the owner's MIDI (`/home/claude/midtools`-style onset grid per bar:
  top voice + bass), never from theory alone; check WHERE in the bar the motion happens.

## 4TUNE "po długim czasie nieużywania wydaje dźwięk randomowo, jakby wszystkie nuty na raz" (owner 2026-11-18)
- The engine is silent on its own (`RenderTest <out> --idle [min]`: every preset, a chord, minutes of silence = 0.0). The only
  in-plugin note sources were PLAY (an A minor chord held until mouse-up) and the melody PREVIEW (own clock when FL is stopped),
  and both could outlive the window: PREVIEW stayed on after closing the editor, PLAY's chord stayed held if the release got lost
  (FL Smart Disable / audio restart after a long idle), and `reset()` / `releaseResources()` did not kill the voices.
  Fixed: PREVIEW / PLAY only while the window is open (closing it stops both), PLAY lets go after 4 s by itself, host reset /
  release / prepare = every voice off, PREVIEW clamps a garbage host BPM. Rule for every Doomsday instrument: any note the
  plugin makes by itself (audition, preview, sequencer) needs an owner (open window), a timeout and a panic on host reset.

## 4GE "żeby nie wyglądał jak AI slop, tylko kompleksowy VST" – "clean", "czytelne, uporządkowane i nie nasrane" (owner 2026-11-19)
- What read as AI slop: every control the same small knob, dozens of identical cards with a coloured bar on the title,
  explanatory sentences printed on the panels, a web-admin side menu with module numbers, glows / glass, letter-spaced buttons.
  A themed / ornate look (glowing frames, decorated knobs - a TikTok "Screecher") was rejected too: "nie rób takiego".
- Fix (Design/GUI_V2.md): one type family (Barlow Semi Condensed), flat panels with a hairline, colour only on data, no
  sentences on screen (tooltips + a status bar), navigation on top, MAIN = a CONSOLE (one strip per part, the strip name =
  all parameters) with a LANES view. Show the owner rendered PNG mockups (he cannot open canvas links on the phone),
  3 different layouts, then build the one he picks. Rule: a new GUI starts from a mockup PNG he approved, not from code.

## 4GE font: Michroma everywhere, but "ważne, żeby były widoczne" (owner 2026-11-19)
- A wide display font (Michroma) at small sizes is thin and its lower case reads tiny; its "%" looks like "0/0" ("25%" -> "250/0").
  Fix: labels in CAPITALS, producer abbreviations (LEN / ATK / REL / RES / AMT ...), brighter label grey, "%" drawn in a plain
  font, full-size fonts (no shrinking), wider segmented controls. Show the owner fonts on a real crop of the plugin, not names.

## 4GE randomizer "nie pasuje" → KICK VARIATION (2026-11-20/21)
- A professional kick tool does not "randomize knobs". It **designs versions**: DNA (what may change and which way) + STYLE (the sound
  world) + VARIATION (how far) + HUMANIZE (per-hit, never the character). Every version is rendered, measured and checked (the note
  locked, mono low end, the sub, KEEP must *sound* the same, a direction must *measure* that way), and the picks must differ from each other.
- A "kept" part can still change through shared stages (master clip, EQ). Check KEEP by measurement, not only by frozen knobs.
- Measure a part on its own time window: the pitch drop at 15–120 ms, not the start Hz. The first ms belong to the punch.
- Owner's naming: "DNA" for him first meant the STYLE. Ask what a word means before building a whole system on it.

## Note-length sync is impossible live (2026-11-21, TAIL RISE)
- A plugin learns a MIDI note's length only at NOTE OFF; FL's render has no lookahead either. "Rise at 75 % of the note" needs the future.
  Sync to the BPM grid instead (known at NOTE ON, same in playback and render). The owner agreed: NOTE OFF stays independent.

## RAW "trzasku za mało" (owner 2026-11-21, 4GE RAW PUNCH demos)
- A crack folded into the punch is buried by a loud RAW tail (+1.5–3 dB of presence at 5–40 ms). More drive only thickens and muddies it.
- What works: an **own harmonic layer** (saw/square tone tuned against the punch, its own drive / clip / tone and a short envelope),
  added **after the master clip** so the kick's drive cannot squash it. Plus SNAP in parallel, and BODY COUPLING so it does not sound glued on.
- The owner wrote three specs in an hour that partly contradicted each other (separate engines → one engine → an extension of RAW).
  When specs collide, ask which one wins before building. He answered clearly: an extension, never a second RAW engine.

## The RAW crunch is a TONE, not noise / impulses (owner 2026-11-21, 4 RAW references)
- Noise or impulse series through distortion = "SSSS" or ticking. RAW tutorials and the owner's refs: the crunch is its own **tonal
  oscillator** (a sine, below the punch, ~400-800 Hz by key), held ~100-150 ms, driven into **tube + asymmetric distortion + hard clip**
  (near square, crest 2-4 dB), energy in 200-1500 Hz. The 0-5 ms brightness of the refs is a separate snap.
- Measure the reference first (band per window, crest, f0 track) and fit a tiny Python prototype before touching C++: the fit pointed
  to the answer (a clipped tone with a mid boost) long before more specs did.

## "Trzask" hunt (owner 2026-11-21, 4GE RAW CRACK) - what failed
- A clean tone under the crack (480 Hz sine, even clipped) = "piep". A periodic 70 Hz chop = "bzzz". A long held layer = a 2nd punch.
  Filters AFTER the final hard clip round the square into a saw (no crack). The owner's refs: hard-clipped to the rails, irregular.
- Splitting HIS reference worked where synthesis guesses failed: "is the crack still there without >1.5 kHz?" got a one-word answer.
- When he sends a spec, build THAT, with SOLO / routing switches so he can hear each path; do not tune presets first.
- (later, owner's rawstyle-kick_G_major) The ref punch = a hard-clipped square at ~±0.85, but its cycles are VERY irregular (period
  spread 50-85 %, peaks not harmonic: ~430 / 650-700 / 1300-1700 / 100-150 Hz at once). One tone into a clip = "pup" every time.
  A sketch with 4-5 inharmonic tones + band noise clipped together matched the spread, but sounded "dziwnie" - not solved yet.

## 4GE HARDCORE "basic, nudny w chuj" (owner 2026-11-24)
- Our first HARDCORE / GABBER / MILLENNIUM / UPTEMPO = one 909 tone distorted: a clean pulse train + a tail that faded 30+ dB.
  Measured vs the owner's refs (10 OPS hardcore, 8 Tritone = millennium, 2 uptempo, 2 gabber): MID 15-20 dB too quiet, HIGH 15 dB,
  the hardcore refs stay at FULL level to the cut (crest ~2 dB), the pitch holds high (500-800 Hz) for 50-80 ms.
- What makes the tail live: a 2nd, higher tone (MID SCREAM ~400-800 Hz) clipped TOGETHER with the note's square (spikes / notches
  inside every cycle), small (~0.3-0.4 of the note) - too loud and the note's fundamental disappears (an 800 Hz square).
  Same lesson as the raw crack: several tones in one clip, never one tone.
- Fitting tool: /tmp scripts were throw-away; the method = band energy (5 bands) tail + 15-60 ms window, crest, centroid, level drop,
  coordinate descent over hc_* against the ref group median. RenderTest --energy = per-layer energy.

## FL crash when the 4GE window closes (owner 2026-11-24)
- `GeCanvas` declared `comboAtt` (ComboBoxAttachments) BEFORE `owned` (the ComboBoxes): members die in reverse order, so the combos
  were freed first and each attachment then removed its listener from a dead ComboBox. Windows shows it as an access violation with a
  garbage address from a window message (closing / destroying the plugin window); FL's undo list only shows the last knob changes.
- Rule: attachments must die before the controls they attach to - declare them AFTER the controls, or clear them first in the destructor.
- How it was found: `RenderTest - --guistress [rounds]` (editor open, every preset + RANDOMIZE + STYLE, then close) in an ASan build
  (`-fsanitize=address`, `ulimit -s unlimited` because RenderTest's main has a huge frame). Run it after GUI changes.

## HARDCORE from ONE ref, step by step (owner 2026-11-24: "w miare podobnie", after "chujnia" for the fitted profiles)
- Fitting the 4 styles to band medians of a ref group failed; rebuilding ONE ref (OPS 31_G) by its structure worked: measure the pitch by
  zero crossings (a hard-clipped square has no usable spectrum peaks early), the crossings per 20 ms (how much a 2nd tone breaks the square)
  and the windowed bands; sketch it in Python (sin(note) + r(t) * sin(12th harmonic) -> clip), then the same in the engine.
- The metric fit argued for wrong values twice (drop +70 st / harmonic 14 vs the measured +64 / 12): measure directly, fit only the rest.
- Give 2-3 variants in one A/B file and let him pick ("2 i 3 lepiej") instead of arguing with numbers.

## 4GE GABBER "git wyszedl" (owner 2026-11-28, ref hardcore-gabber-kick-8)
- Rounds of fitting numbers (bands / RMS) gave "zla barwa"; DOOMSCOPE compare showed WHY: our THD 89 %, 250-500 Hz 18 % vs 8 %,
  a drifting tail (the analyser lost the octave) vs the ref's steady odd-dominant note. Fix = a steady pitch (one slow 20 st glide),
  MID SCREAM FOLLOW PITCH 2x (clicks twice per cycle = the "e / a" honk), ONE soft drive stage, no between EQ / no 2nd drive.
- Range trap: hc_time max = 100 ms - CLI values above it are clamped silently; write the clamped value into the profile.
- RenderTest pitch checks by zero crossings must low-pass first: odd-heavy tails cross zero at 3x the note.
- Owner tip: Ancient Drums "Marble Snap" punch (sine 1.76 kHz -> 120 Hz in 12 ms + a 2 ms HP noise burst, through tanh) = a crack
  source; candidate for the gabber's missing 0-30 ms percussive share (ref 53 %, ours 8 %).
- **4GE MILLENNIUM punch (owner 2026-11-28):** the DOOMSCOPE fit "spoko" but "punch jak dluga szeroka plastikowa rura" = a held low
  tone (~117 Hz, 74 ms) made of pitch-synced clicks. Matching the ref's pitch (400 Hz glide) = "w zla strone". He wants the punch to be
  the consonant "CZ" = noise distorted together with the tone -> PRE NOISE (noise BEFORE the drive), never a cleaner / higher tone.
- **4GE LANES (owner 2026-11-28):** the owner asked to stop bolting special systems ("bass under tail") onto the fixed-part engine and
  rebuild 4GE as LANES (LANES_REWORK.md). First lane patch "MILLENNIUM - Lanes T": HARDCORE (B2) + SINE bass under the tail + the foot.
  The foot had to be the consonant "T" = a hard CLICK + a 25 ms falling tone (not a harder / fatter sine: both "nie ta strona").
  Registry trap: a CHOICE's ParamDef has min = max = 0 - its real range is 0..choices-1 (lanes::rangeMax); a QUICK knob mapped with
  def.min/max silently stuck every choice on its first item.
- **4GE opening stalls FL (owner 2026-12-03: "przy otwieraniu kolejnych 4ge mocno zacina calego fl"):** `RenderTest <out> --openbench`
  measures ctor / prepare / editor / delete. Causes found: (1) the editor compiled std::regex per param x 17 rules (now once, static,
  only `_on` params); (2) every Knob's 4 setColour calls rebuilt the Slider text box 4x (DoomsdayFlat `QuietSlider` = 1x);
  (3) the 4 inner CLASSIC engines each prepared 16 empty lanes with every tail unit (inner engines never play lanes: skipped);
  (4) hidden scope pages (DIST / EQ / DYN / SCREECH) each rendered a kick at editor open and the editor's delete waited for them
  (now only when the page is shown). Editor open 1.4 s -> ~0.2 s, prepare 0.3 s -> 0.05-0.13 s. Rule: no heavy work in hidden pages,
  no per-instance work that scales with lanes x engines.

## 2026-12-04 – demo mix distorted ("uszy mnie bola, taki przester")
- Asked for a louder melody in the EVERYBODY SCREAM demo, I raised the melody to +5 dB RMS over the kicks and `midi_demo.py`
  pushed the sum through `tanh` -> the whole demo distorted. The kicks themselves were identical (null -240 dB).
- Rule: a demo / A/B mix is a CLEAN sum scaled by peak (no saturation, no limiter): the owner must hear the plugin, not my mixbus.
  When something "sounds broken" after a change, null-test the plugin render first, then check the mix tool.

## 2026-12-20 – 4GE v1: a safety clip BEFORE the down-sampler does not hold the output (found by a test, not by the owner)
- The master safety clip ran at 4x, then the IIR half-band down-sampler: a hard-driven kick (sine fold / hard clip, lots of energy
  near the top) came out at +4 dB peak (1.64). Also a 32-bit int WAV writer hid it (samples clipped at 1.0 in the file).
- Rule: the last safety stage of an oversampled engine runs again AFTER the down-sampling (host rate); tests check the real
  float peak, never a clipped WAV.

## 2026-12-20 – 4GE v1 factory kicks: "stary brzmi o wiele lepiej w kazdym przypadku"
- I rebuilt the 5 accepted old 4GE sounds (HARDCORE OPS 31, GABBER Kick 8, EUPHORIC, MILLENNIUM, RAW 2016) with GENERIC lanes
  (SINE / BD / 909 / NOISE + EQ / clip / asym) fitted by CMA-ES to a spectrogram of one hit. Numbers looked close (3-7 dB per band),
  but every one sounded clearly worse: the old sounds live in their dedicated engines (HardcoreKick, RawPunch, Crack, CZ ROOM ...),
  months of the owner's tuning that a generic chain + a spectral distance does not reproduce.
- Rule: an ACCEPTED sound is moved 1:1 (its DSP code ported, null test vs the old render), never re-approximated by fitting.
  Spectral fitting is only for NEW targets (a reference WAV with no engine behind it), and a fit is never presented as "the same sound".

## 2026-12-20 – 4GE v1 after stage 4: "troche zawiedziony, tyle czasu ... a to wyglada nijak"
- Four stages of the rebuild went into infrastructure (registry, 32 lanes, undo, chains, fitter, a new DRIVE ENGINE) while the
  owner still had nothing that sounds or looks better than old 4GE. Each step passed its tests; none was judged by his ears early.
- Rule: in a rebuild, the FIRST deliverable is one kick the owner likes as much as the old one, on screen and in the track;
  infrastructure only grows behind a sound he already accepted. Short loops (one change -> A/B -> his verdict), no long silent
  builds, and no new engine presented without at least one accepted sound on it.

## 2026-12-21 – 4GE v1 RISE demo: "ciezko powiedziec bo brzmi to jak zwykly kick"
- The first RISE demo moved TAIL DRIVE 10 -> 30 dB only in the last 100 ms of each beat (1/4 @ 75 %). The tail was already soft-clipped
  and fading there, so the difference was -21 dB of the signal = inaudible. Tests passing ≠ the feature can be heard.
- Rule: a demo of a modulation feature must move something the ear catches (pitch, level, brightness) over a long enough stretch
  (e.g. 1/4 @ 50 %), measured before sending (level / pitch of the window vs the plain kick). Drive on an already saturated layer = nothing.
