# MÁKINA – rejestr parametrów (PARAMS.md)

Wersja 0.3, 2026-12-26. Autor: Claude (DSP). Odbiorca: ChatGPT (GUI) i właściciel.
Uzasadnienie wyborów: [RESEARCH_DSP.md](RESEARCH_DSP.md).

## 1. Najważniejsze dla GUI

- Rejestr ma **188 parametrów**: **128 w MVP** i **60 dochodzących w V1** (w tym 24 to matryca modulacji).
- **Zakresy i nazwy są nadal propozycją.** „FUNKCJA ZATWIERDZONA” = właściciel chce tej funkcji (BOUNCE, DENSITY). „DO DECYZJI” (13 szt.) = sama funkcja czeka na potwierdzenie.
- Parametry MVP działają w prototypie silnika. Wyjątki i stan modułów: RESEARCH_DSP.md, rozdz. 11.3.
- GUI może już planować układ według modułów i kolumny „GUI”. Nazwy i zakresy mogą się zmienić do pierwszego buildu.
- **Zamrożenie ID:** przy pierwszym buildzie, który właściciel zapisze w projekcie FL. Od tej chwili ID się nie zmienia, a nowe parametry dopisujemy na końcu listy. Kolejność w kodzie: najpierw wszystkie MVP, potem V1.
- GUI nie liczy dźwięku i nie zgaduje wartości. Tekst na gałce pochodzi z funkcji formatującej parametru.

### Kolumny

| Kolumna | Znaczenie |
|---|---|
| Krzywa | „log, środek X” = w połowie obrotu gałki jest X. „x²” = dokładniej przy małych wartościach. |
| Mod / Zakres mod | Czy matryca może ruszać parametrem i ile daje 100 % siły. Wynik jest zawsze przycinany do Min–Max. |
| Automat. | „nie” = ukryty przed automatyką FL, bo zmiana przebudowuje silnik. |
| Wygładzanie | Czas dojścia do nowej wartości. „od nowej nuty” = trwająca nuta się nie zmienia. |
| Zależności | Kiedy parametr działa. Gdy warunek nie jest spełniony, GUI powinno go przygasić, ale nie blokować. |
| GUI | 1 = kandydat na ekran główny. 2 = widok modułu. 3 = zaawansowane. |
| Etap | MVP = pierwszy prototyp. V1 = pełna pierwsza wersja. |

**Uwaga o priorytecie 1:** oznaczyłem tak 33 parametrów (30 w MVP). To lista kandydatów, nie wymóg pokazania wszystkich naraz. W 4GE za dużo zakładek było problemem (`Shared/LESSONS.md`).

## 2. Tabela parametrów

### OSC A

Dwa identyczne oscylatory. OSC B dodatkowo steruje CROSS.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `oa_on` | Osc A On | OSC A | bool | 0 | 1 | ON | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza oscylator. OFF = zero kosztu CPU. | 2 moduł | MVP | PROPOZYCJA |
| `oa_wave` | Osc A Wave | OSC A | choice | 0 | 5 | SAW | — | krokowa | SAW / PWM SAW / PULSE / TRIANGLE / SINE / DUO | nie | — | tak | przejście 5 ms | oa_on | Fala. PWM SAW = piła bramkowana impulsem (fundament hoovera). DUO = dwa czyste tony, nuta i wyższa harmoniczna (fundament pito). | 1 główny | MVP | PROPOZYCJA |
| `oa_width` | Osc A Width | OSC A | float | 5 | 95 | 50 | % | liniowa | — | tak | ±45 pkt | tak | 10 ms | oa_wave = PULSE, PWM SAW lub DUO | Szerokość impulsu. W DUO: balans, 5 % = sama nuta, 95 % = sam wyższy ton. | 2 moduł | MVP | PROPOZYCJA |
| `oa_harm` | Osc A Duo Harmonic | OSC A | int | 2 | 8 | 4 | × nuta | krokowa | — | nie | — | tak | 10 ms | oa_wave = DUO | Wysokość drugiego tonu w DUO. 4 = dwie oktawy wyżej. | 2 moduł | MVP | PROPOZYCJA |
| `oa_pwm` | Osc A PWM Depth | OSC A | float | 0 | 100 | 0 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | oa_wave = PULSE lub PWM SAW | Głębokość własnego LFO szerokości impulsu. | 2 moduł | MVP | PROPOZYCJA |
| `oa_pwmrate` | Osc A PWM Rate | OSC A | float | 0.05 | 12 | 1.5 | Hz | log, środek 2 | — | tak | ±3 okt. | tak | 20 ms | oa_pwm > 0 | Szybkość PWM. | 2 moduł | MVP | PROPOZYCJA |
| `oa_oct` | Osc A Octave | OSC A | int | -3 | 3 | 0 | okt. | krokowa | — | nie | — | tak | od nowej nuty | oa_on | Oktawa. | 1 główny | MVP | PROPOZYCJA |
| `oa_semi` | Osc A Semitone | OSC A | int | -12 | 12 | 0 | st | krokowa | — | nie | — | tak | od nowej nuty | oa_on | Półtony. | 2 moduł | MVP | PROPOZYCJA |
| `oa_fine` | Osc A Fine | OSC A | float | -100 | 100 | 0 | ct | liniowa | — | tak | ±100 ct | tak | 5 ms | oa_on | Dokładny strój. | 2 moduł | MVP | PROPOZYCJA |
| `oa_level` | Osc A Level | OSC A | float | 0 | 100 | 80 | % | kwadratowa (głośność) | — | tak | ±100 pkt | tak | 10 ms | oa_on | Poziom. | 1 główny | MVP | PROPOZYCJA |
| `oa_voices` | Osc A Voices | OSC A | int | 1 | 9 | 1 | głosy | krokowa | — | nie | — | tak | od nowej nuty | oa_on | Liczba pił unison. 1 = klasyczne, suche brzmienie. | 1 główny | MVP | PROPOZYCJA |
| `oa_detune` | Osc A Detune | OSC A | float | 0 | 100 | 18 | ct | wolny początek (x²) | — | tak | ±50 ct | tak | 10 ms | oa_voices > 1 | Odległość skrajnej piły od środka. | 1 główny | MVP | PROPOZYCJA |
| `oa_side` | Osc A Side Mix | OSC A | float | 0 | 100 | 75 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | oa_voices > 1 | Głośność pił bocznych względem środkowej. | 2 moduł | MVP | PROPOZYCJA |
| `oa_spread` | Osc A Spread | OSC A | float | 0 | 100 | 0 | % | liniowa | — | tak | ±100 pkt | tak | 20 ms | oa_voices > 1 | Szerokość stereo unisonu. | 2 moduł | MVP | PROPOZYCJA |
| `oa_phmode` | Osc A Phase Mode | OSC A | choice | 0 | 2 | RESET | — | krokowa | RESET / RANDOM / FREE | nie | — | tak | od nowej nuty | oa_on | RESET = wszystkie głosy startują razem, każdy atak taki sam. RANDOM = losowa faza z ustalonego ziarna. FREE = faza biegnie dalej. | 3 zaawans. | MVP | PROPOZYCJA |
| `oa_phase` | Osc A Phase | OSC A | float | 0 | 360 | 0 | ° | liniowa | — | nie | — | tak | od nowej nuty | oa_phmode = RESET | Faza startowa. | 3 zaawans. | MVP | PROPOZYCJA |

### OSC B

Dwa identyczne oscylatory. OSC B dodatkowo steruje CROSS.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `ob_on` | Osc B On | OSC B | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza oscylator. OFF = zero kosztu CPU. | 2 moduł | MVP | PROPOZYCJA |
| `ob_wave` | Osc B Wave | OSC B | choice | 0 | 5 | SAW | — | krokowa | SAW / PWM SAW / PULSE / TRIANGLE / SINE / DUO | nie | — | tak | przejście 5 ms | ob_on | Fala. PWM SAW = piła bramkowana impulsem (fundament hoovera). DUO = dwa czyste tony, nuta i wyższa harmoniczna (fundament pito). | 2 moduł | MVP | PROPOZYCJA |
| `ob_width` | Osc B Width | OSC B | float | 5 | 95 | 50 | % | liniowa | — | tak | ±45 pkt | tak | 10 ms | ob_wave = PULSE, PWM SAW lub DUO | Szerokość impulsu. W DUO: balans, 5 % = sama nuta, 95 % = sam wyższy ton. | 2 moduł | MVP | PROPOZYCJA |
| `ob_harm` | Osc B Duo Harmonic | OSC B | int | 2 | 8 | 4 | × nuta | krokowa | — | nie | — | tak | 10 ms | ob_wave = DUO | Wysokość drugiego tonu w DUO. 4 = dwie oktawy wyżej. | 2 moduł | MVP | PROPOZYCJA |
| `ob_pwm` | Osc B PWM Depth | OSC B | float | 0 | 100 | 0 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | ob_wave = PULSE lub PWM SAW | Głębokość własnego LFO szerokości impulsu. | 2 moduł | MVP | PROPOZYCJA |
| `ob_pwmrate` | Osc B PWM Rate | OSC B | float | 0.05 | 12 | 1.5 | Hz | log, środek 2 | — | tak | ±3 okt. | tak | 20 ms | ob_pwm > 0 | Szybkość PWM. | 2 moduł | MVP | PROPOZYCJA |
| `ob_oct` | Osc B Octave | OSC B | int | -3 | 3 | 0 | okt. | krokowa | — | nie | — | tak | od nowej nuty | ob_on | Oktawa. | 2 moduł | MVP | PROPOZYCJA |
| `ob_semi` | Osc B Semitone | OSC B | int | -12 | 12 | 0 | st | krokowa | — | nie | — | tak | od nowej nuty | ob_on | Półtony. | 2 moduł | MVP | PROPOZYCJA |
| `ob_fine` | Osc B Fine | OSC B | float | -100 | 100 | 7 | ct | liniowa | — | tak | ±100 ct | tak | 5 ms | ob_on | Dokładny strój. | 2 moduł | MVP | PROPOZYCJA |
| `ob_level` | Osc B Level | OSC B | float | 0 | 100 | 60 | % | kwadratowa (głośność) | — | tak | ±100 pkt | tak | 10 ms | ob_on | Poziom. | 2 moduł | MVP | PROPOZYCJA |
| `ob_voices` | Osc B Voices | OSC B | int | 1 | 9 | 1 | głosy | krokowa | — | nie | — | tak | od nowej nuty | ob_on | Liczba pił unison. 1 = klasyczne, suche brzmienie. | 2 moduł | MVP | PROPOZYCJA |
| `ob_detune` | Osc B Detune | OSC B | float | 0 | 100 | 18 | ct | wolny początek (x²) | — | tak | ±50 ct | tak | 10 ms | ob_voices > 1 | Odległość skrajnej piły od środka. | 2 moduł | MVP | PROPOZYCJA |
| `ob_side` | Osc B Side Mix | OSC B | float | 0 | 100 | 75 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | ob_voices > 1 | Głośność pił bocznych względem środkowej. | 2 moduł | MVP | PROPOZYCJA |
| `ob_spread` | Osc B Spread | OSC B | float | 0 | 100 | 0 | % | liniowa | — | tak | ±100 pkt | tak | 20 ms | ob_voices > 1 | Szerokość stereo unisonu. | 2 moduł | MVP | PROPOZYCJA |
| `ob_phmode` | Osc B Phase Mode | OSC B | choice | 0 | 2 | RESET | — | krokowa | RESET / RANDOM / FREE | nie | — | tak | od nowej nuty | ob_on | RESET = wszystkie głosy startują razem, każdy atak taki sam. RANDOM = losowa faza z ustalonego ziarna. FREE = faza biegnie dalej. | 3 zaawans. | MVP | PROPOZYCJA |
| `ob_phase` | Osc B Phase | OSC B | float | 0 | 360 | 0 | ° | liniowa | — | nie | — | tak | od nowej nuty | ob_phmode = RESET | Faza startowa. | 3 zaawans. | MVP | PROPOZYCJA |
| `ob_link` | B Phase Lock | OSC B | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | ob_on; oa_wave, ob_wave | Faza B związana z A (jak fale z jednego DCO). Potrzebne w hooverze. | 2 moduł | MVP | PROPOZYCJA |
| `uni_law` | Unison Law | OSC B | choice | 0 | 1 | CLASSIC | — | krokowa | CLASSIC / EVEN | nie | — | tak | od nowej nuty | oa_voices lub ob_voices > 1 | CLASSIC = nierówny, asymetryczny rozkład pił jak w modelu JP-8000. EVEN = równe odstępy. | 3 zaawans. | V1 | PROPOZYCJA |

### CROSS

OSC B wpływa na OSC A.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `x_mode` | Cross Mode | CROSS | choice | 0 | 3 | OFF | — | krokowa | OFF / SYNC / PM / RING | nie | — | tak | przejście 5 ms | oa_on, ob_on | SYNC = A restartuje w rytmie B. PM = B moduluje fazę A. RING = mnożenie. B działa także przy ob_level = 0. | 2 moduł | V1 | PROPOZYCJA |
| `x_amt` | Cross Amount | CROSS | float | 0 | 100 | 0 | % | liniowa | — | tak | ±100 pkt | tak | 5 ms | x_mode ≠ OFF | Siła efektu. Przy SYNC: przestrojenie A 0–36 st. | 2 moduł | V1 | PROPOZYCJA |

### SUB / NOISE

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `sub_on` | Sub On | SUB / NOISE | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza sub. Zawsze mono, środek. | 2 moduł | MVP | PROPOZYCJA |
| `sub_wave` | Sub Wave | SUB / NOISE | choice | 0 | 2 | SINE | — | krokowa | SINE / SQUARE / PULSE 25 | nie | — | tak | przejście 5 ms | sub_on | Fala subu. | 2 moduł | MVP | PROPOZYCJA |
| `sub_oct` | Sub Octave | SUB / NOISE | choice | 0 | 1 | -1 | — | krokowa | -1 / -2 | nie | — | tak | od nowej nuty | sub_on | Oktawa pod nutą. | 2 moduł | MVP | PROPOZYCJA |
| `sub_level` | Sub Level | SUB / NOISE | float | 0 | 100 | 50 | % | kwadratowa (głośność) | — | tak | ±100 pkt | tak | 10 ms | sub_on | Poziom subu. | 2 moduł | MVP | PROPOZYCJA |
| `nse_level` | Noise Level | SUB / NOISE | float | 0 | 100 | 0 | % | kwadratowa (głośność) | — | tak | ±100 pkt | tak | 10 ms | — | Poziom szumu. | 2 moduł | MVP | PROPOZYCJA |
| `nse_tone` | Noise Tone | SUB / NOISE | float | 200 | 16000 | 6000 | Hz | log, środek 3000 | — | tak | ±4 okt. | tak | 10 ms | nse_level > 0 | Jasność szumu. | 3 zaawans. | V1 | PROPOZYCJA |

### THROW (gest wysokości)

Autorski moduł: start, lądowanie i zakończenie nuty.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `thr_on` | Throw On | THROW (gest wysokości) | bool | 0 | 1 | ON | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza gest wysokości. | 1 główny | MVP | PROPOZYCJA |
| `thr_start` | Throw Start | THROW (gest wysokości) | float | -60 | 60 | 12 | st | liniowa (0 na środku) | — | tak | ±24 st | tak | od nowej nuty | thr_on | Skąd nuta startuje względem zagranej. Minus = wjazd z dołu. | 1 główny | MVP | PROPOZYCJA |
| `thr_time` | Throw Time | THROW (gest wysokości) | float | 1 | 500 | 35 | ms | log, środek 60 | — | tak | ±2 okt. | tak | od nowej nuty | thr_on; thr_sync = OFF | Czas dojścia do nuty. | 1 główny | MVP | PROPOZYCJA |
| `thr_sync` | Throw Sync | THROW (gest wysokości) | choice | 0 | 4 | OFF | — | krokowa | OFF / 1/64 / 1/32 / 1/16 / 1/8 | nie | — | tak | od nowej nuty | thr_on | Czas gestu w rytmie FL zamiast w ms. | 2 moduł | MVP | PROPOZYCJA |
| `thr_curve` | Throw Curve | THROW (gest wysokości) | float | -100 | 100 | 50 | % | liniowa | — | nie | — | tak | od nowej nuty | thr_on | Plus = szybki początek i miękkie lądowanie. Minus = odwrotnie. | 2 moduł | MVP | PROPOZYCJA |
| `thr_trig` | Throw Trigger | THROW (gest wysokości) | choice | 0 | 1 | EVERY NOTE | — | krokowa | EVERY NOTE / NEW PHRASE | nie | — | tak | od nowej nuty | thr_on; play_mode | NEW PHRASE = gest tylko po przerwie, nie w legato. | 2 moduł | MVP | PROPOZYCJA |
| `thr_fall` | Fall Amount | THROW (gest wysokości) | float | -36 | 36 | 0 | st | liniowa (0 na środku) | — | tak | ±24 st | tak | od puszczenia nuty | thr_on; ae_r | Dokąd wysokość odjeżdża po puszczeniu nuty. | 2 moduł | MVP | PROPOZYCJA |
| `thr_falltime` | Fall Time | THROW (gest wysokości) | float | 5 | 1000 | 90 | ms | log, środek 100 | — | nie | — | tak | od puszczenia nuty | thr_fall ≠ 0 | Czas odjazdu. Słyszalny tylko w czasie trwania RELEASE. | 2 moduł | MVP | PROPOZYCJA |
| `vib_depth` | Vibrato Depth | THROW (gest wysokości) | float | 0 | 200 | 0 | ct | wolny początek (x²) | — | tak | ±100 ct | tak | 20 ms | — | Głębokość vibrato. | 2 moduł | MVP | PROPOZYCJA |
| `vib_rate` | Vibrato Rate | THROW (gest wysokości) | float | 0.5 | 12 | 5.5 | Hz | log, środek 5 | — | tak | ±1 okt. | tak | 20 ms | vib_depth > 0 | Szybkość vibrato. | 3 zaawans. | MVP | PROPOZYCJA |
| `vib_delay` | Vibrato Delay | THROW (gest wysokości) | float | 0 | 1500 | 180 | ms | log, środek 250 | — | nie | — | tak | od nowej nuty | vib_depth > 0 | Po jakim czasie vibrato narasta. | 3 zaawans. | MVP | PROPOZYCJA |

### FILTER

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `flt_type` | Filter Type | FILTER | choice | 0 | 3 | LP 24 | — | krokowa | LP 24 / LP 12 / BP 12 / HP 12 | nie | — | tak | przejście 5 ms | — | LP 24 = drabinka z nasyceniem. Pozostałe = czysty SVF. | 1 główny | MVP | PROPOZYCJA |
| `flt_cut` | Cutoff | FILTER | float | 20 | 20000 | 9000 | Hz | log, środek 1000 | — | tak | ±8 okt. | tak | 5 ms | — | Częstotliwość odcięcia. | 1 główny | MVP | PROPOZYCJA |
| `flt_res` | Resonance | FILTER | float | 0 | 100 | 12 | % | liniowa | — | tak | ±100 pkt | tak | 5 ms | — | Rezonans. | 1 główny | MVP | PROPOZYCJA |
| `flt_drive` | Filter Drive | FILTER | float | 0 | 24 | 3 | dB | liniowa | — | tak | ±24 dB | tak | 10 ms | flt_type = LP 24 | Nasycenie w pętli filtra. Głośność kompensowana. | 2 moduł | MVP | PROPOZYCJA |
| `flt_key` | Key Track | FILTER | float | 0 | 100 | 60 | % | liniowa | — | nie | — | tak | od nowej nuty | — | Jak bardzo cutoff idzie za nutą. 100 % = pełne śledzenie, środek C4. | 2 moduł | MVP | PROPOZYCJA |
| `flt_env` | Filter Env | FILTER | float | -8 | 8 | 0 | okt. | liniowa (0 na środku) | — | tak | ±8 okt. | tak | 5 ms | fe_* | Siła obwiedni filtra. | 1 główny | MVP | PROPOZYCJA |
| `flt_vel` | Velocity > Cutoff | FILTER | float | 0 | 4 | 0 | okt. | liniowa | — | nie | — | tak | od nowej nuty | — | Mocniejsze uderzenie = jaśniej. | 3 zaawans. | V1 | PROPOZYCJA |
| `flt_bass` | Bass Keep | FILTER | float | 0 | 100 | 70 | % | liniowa | — | nie | — | tak | 20 ms | flt_type = LP 24; flt_res | Oddaje dół zabrany przez rezonans. | 3 zaawans. | MVP | PROPOZYCJA |
| `hp_mode` | Low Cut Mode | FILTER | choice | 0 | 2 | KEY | — | krokowa | OFF / FIXED / KEY | nie | — | tak | przejście 5 ms | — | KEY = low cut idzie za nutą i zostawia miejsce na kick. | 2 moduł | MVP | PROPOZYCJA |
| `hp_cut` | Low Cut | FILTER | float | 20 | 2000 | 150 | Hz | log, środek 200 | — | tak | ±4 okt. | tak | 10 ms | hp_mode = FIXED | Low cut w Hz, 12 dB/okt. | 2 moduł | MVP | PROPOZYCJA |
| `hp_ratio` | Low Cut Key Ratio | FILTER | float | 0.25 | 4 | 0.8 | × nuta | log, środek 1 | — | nie | — | tak | 10 ms | hp_mode = KEY | 1.00 = cięcie na podstawie nuty. | 3 zaawans. | MVP | PROPOZYCJA |

### AMP ENV

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `ae_a` | Amp Attack | AMP ENV | float | 0 | 2000 | 1 | ms | log, środek 60 | — | nie | — | tak | od nowej nuty | — | Narastanie. Silnik pilnuje minimum 0,3 ms. | 1 główny | MVP | PROPOZYCJA |
| `ae_h` | Amp Hold | AMP ENV | float | 0 | 1000 | 0 | ms | log, środek 80 | — | nie | — | tak | od nowej nuty | — | Trzymanie szczytu. | 3 zaawans. | MVP | PROPOZYCJA |
| `ae_d` | Amp Decay | AMP ENV | float | 1 | 5000 | 350 | ms | log, środek 250 | — | tak | ±3 okt. | tak | 10 ms | — | Opadanie do SUSTAIN. | 1 główny | MVP | PROPOZYCJA |
| `ae_s` | Amp Sustain | AMP ENV | float | 0 | 100 | 70 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | — | Poziom trzymanej nuty. | 1 główny | MVP | PROPOZYCJA |
| `ae_r` | Amp Release | AMP ENV | float | 1 | 5000 | 60 | ms | log, środek 200 | — | nie | — | tak | od puszczenia nuty | — | Wybrzmienie. | 1 główny | MVP | PROPOZYCJA |
| `ae_curve` | Amp Curve | AMP ENV | float | -100 | 100 | 40 | % | liniowa | — | nie | — | tak | od nowej nuty | — | Plus = szybki początek, długi koniec. | 3 zaawans. | MVP | PROPOZYCJA |
| `ae_vel` | Velocity > Volume | AMP ENV | float | 0 | 100 | 30 | % | liniowa | — | nie | — | tak | od nowej nuty | — | Czułość głośności na siłę uderzenia. | 3 zaawans. | MVP | PROPOZYCJA |

### FILTER ENV

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `fe_a` | Filter Attack | FILTER ENV | float | 0 | 2000 | 0 | ms | log, środek 60 | — | nie | — | tak | od nowej nuty | — | Narastanie. Silnik pilnuje minimum 0,3 ms. | 2 moduł | MVP | PROPOZYCJA |
| `fe_h` | Filter Hold | FILTER ENV | float | 0 | 1000 | 0 | ms | log, środek 80 | — | nie | — | tak | od nowej nuty | — | Trzymanie szczytu. | 3 zaawans. | MVP | PROPOZYCJA |
| `fe_d` | Filter Decay | FILTER ENV | float | 1 | 5000 | 180 | ms | log, środek 250 | — | tak | ±3 okt. | tak | 10 ms | — | Opadanie do SUSTAIN. | 2 moduł | MVP | PROPOZYCJA |
| `fe_s` | Filter Sustain | FILTER ENV | float | 0 | 100 | 0 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | — | Poziom trzymanej nuty. | 2 moduł | MVP | PROPOZYCJA |
| `fe_r` | Filter Release | FILTER ENV | float | 1 | 5000 | 80 | ms | log, środek 200 | — | nie | — | tak | od puszczenia nuty | — | Wybrzmienie. | 2 moduł | MVP | PROPOZYCJA |
| `fe_curve` | Filter Curve | FILTER ENV | float | -100 | 100 | 50 | % | liniowa | — | nie | — | tak | od nowej nuty | — | Plus = szybki początek, długi koniec. | 3 zaawans. | MVP | PROPOZYCJA |

### MOD ENV

Trzecia obwiednia, do dowolnego celu w matrycy.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `me_a` | Mod Attack | MOD ENV | float | 0 | 2000 | 0 | ms | log, środek 60 | — | nie | — | tak | od nowej nuty | — | Narastanie. Silnik pilnuje minimum 0,3 ms. | 3 zaawans. | V1 | PROPOZYCJA |
| `me_h` | Mod Hold | MOD ENV | float | 0 | 1000 | 0 | ms | log, środek 80 | — | nie | — | tak | od nowej nuty | — | Trzymanie szczytu. | 3 zaawans. | V1 | PROPOZYCJA |
| `me_d` | Mod Decay | MOD ENV | float | 1 | 5000 | 250 | ms | log, środek 250 | — | tak | ±3 okt. | tak | 10 ms | — | Opadanie do SUSTAIN. | 3 zaawans. | V1 | PROPOZYCJA |
| `me_s` | Mod Sustain | MOD ENV | float | 0 | 100 | 0 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | — | Poziom trzymanej nuty. | 3 zaawans. | V1 | PROPOZYCJA |
| `me_r` | Mod Release | MOD ENV | float | 1 | 5000 | 100 | ms | log, środek 200 | — | nie | — | tak | od puszczenia nuty | — | Wybrzmienie. | 3 zaawans. | V1 | PROPOZYCJA |
| `me_curve` | Mod Curve | MOD ENV | float | -100 | 100 | 50 | % | liniowa | — | nie | — | tak | od nowej nuty | — | Plus = szybki początek, długi koniec. | 3 zaawans. | V1 | PROPOZYCJA |

### LFO 1

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `lfo1_shape` | LFO 1 Shape | LFO 1 | choice | 0 | 6 | SINE | — | krokowa | SINE / TRIANGLE / SAW / RAMP / SQUARE / S&H / SMOOTH | nie | — | tak | przejście 5 ms | matryca | Kształt. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo1_sync` | LFO 1 Sync | LFO 1 | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Tempo z FL zamiast Hz. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo1_rate` | LFO 1 Rate | LFO 1 | float | 0.02 | 40 | 4 | Hz | log, środek 3 | — | tak | ±4 okt. | tak | 20 ms | lfo1_sync = OFF | Szybkość. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo1_div` | LFO 1 Division | LFO 1 | choice | 0 | 18 | 1/8 | — | krokowa | lista PODZIAŁ (niżej) | nie | — | tak | przejście 5 ms | lfo1_sync = ON | Podział rytmiczny. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo1_phase` | LFO 1 Phase | LFO 1 | float | 0 | 360 | 0 | ° | liniowa | — | nie | — | tak | od nowej nuty | lfo1_retrig = ON | Faza startowa. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo1_fade` | LFO 1 Fade In | LFO 1 | float | 0 | 3000 | 0 | ms | log, środek 300 | — | nie | — | tak | od nowej nuty | — | Narastanie LFO. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo1_retrig` | LFO 1 Retrigger | LFO 1 | bool | 0 | 1 | ON | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Restart od każdej nuty. | 3 zaawans. | V1 | PROPOZYCJA |

### LFO 2

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `lfo2_shape` | LFO 2 Shape | LFO 2 | choice | 0 | 6 | SINE | — | krokowa | SINE / TRIANGLE / SAW / RAMP / SQUARE / S&H / SMOOTH | nie | — | tak | przejście 5 ms | matryca | Kształt. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo2_sync` | LFO 2 Sync | LFO 2 | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Tempo z FL zamiast Hz. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo2_rate` | LFO 2 Rate | LFO 2 | float | 0.02 | 40 | 4 | Hz | log, środek 3 | — | tak | ±4 okt. | tak | 20 ms | lfo2_sync = OFF | Szybkość. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo2_div` | LFO 2 Division | LFO 2 | choice | 0 | 18 | 1/8 | — | krokowa | lista PODZIAŁ (niżej) | nie | — | tak | przejście 5 ms | lfo2_sync = ON | Podział rytmiczny. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo2_phase` | LFO 2 Phase | LFO 2 | float | 0 | 360 | 0 | ° | liniowa | — | nie | — | tak | od nowej nuty | lfo2_retrig = ON | Faza startowa. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo2_fade` | LFO 2 Fade In | LFO 2 | float | 0 | 3000 | 0 | ms | log, środek 300 | — | nie | — | tak | od nowej nuty | — | Narastanie LFO. | 3 zaawans. | V1 | PROPOZYCJA |
| `lfo2_retrig` | LFO 2 Retrigger | LFO 2 | bool | 0 | 1 | ON | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Restart od każdej nuty. | 3 zaawans. | V1 | PROPOZYCJA |

### DRIVE

Przester całego instrumentu.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `drv_on` | Drive On | DRIVE | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza przester. | 1 główny | MVP | PROPOZYCJA |
| `drv_type` | Drive Type | DRIVE | choice | 0 | 2 | SOFT | — | krokowa | SOFT / TUBE / HARD | nie | — | tak | przejście 5 ms | drv_on | SOFT = gładko. TUBE = cieplej, parzyste harmoniczne. HARD = ostro. | 2 moduł | MVP | PROPOZYCJA |
| `drv_amt` | Drive | DRIVE | float | 0 | 36 | 8 | dB | liniowa | — | tak | ±24 dB | tak | 10 ms | drv_on | Siła przesteru. Głośność wyrównana stałą tabelą. | 1 główny | MVP | PROPOZYCJA |
| `drv_tone` | Drive Tone | DRIVE | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | tak | ±100 pkt | tak | 10 ms | drv_on | Ciemniej / jaśniej za przesterem. | 2 moduł | MVP | PROPOZYCJA |
| `drv_low` | Clean Low | DRIVE | float | 20 | 400 | 20 | Hz | log, środek 100 | — | nie | — | tak | 20 ms | drv_on | Poniżej tej częstotliwości sygnał omija przester. 20 Hz = wyłączone. | 2 moduł | MVP | PROPOZYCJA |
| `drv_mix` | Drive Mix | DRIVE | float | 0 | 100 | 100 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | drv_on | Proporcja z czystym sygnałem. | 2 moduł | MVP | PROPOZYCJA |

### BOUNCE (bas między kickami)

Autorski moduł. Działa na siatce tempa FL, nie na długości nuty z przyszłości.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `bnc_on` | Bounce On | BOUNCE (bas między kickami) | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Opcjonalne skracanie nut przed następnym kickiem, zsynchronizowane z BPM. | 1 główny | MVP | FUNKCJA ZATWIERDZONA |
| `bnc_mode` | Bounce Mode | BOUNCE (bas między kickami) | choice | 0 | 1 | CUT | — | krokowa | CUT / DUCK | nie | — | tak | przejście 5 ms | bnc_on | CUT = nuta kończy się przed kickiem. DUCK = długa nuta cichnie na kicku i wraca. | 2 moduł | MVP | FUNKCJA ZATWIERDZONA |
| `bnc_grid` | Kick Grid | BOUNCE (bas między kickami) | choice | 0 | 2 | 1/4 | — | krokowa | 1/8 / 1/4 / 1/2 | nie | — | tak | od nowej nuty | bnc_on | Co ile gra kick. | 3 zaawans. | MVP | FUNKCJA ZATWIERDZONA |
| `bnc_amt` | Bounce Amount | BOUNCE (bas między kickami) | float | 0 | 100 | 100 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | bnc_on | Intensywność. 100 % = pełna cisza przed kickiem, 50 % = połowa głośności. | 1 główny | MVP | FUNKCJA ZATWIERDZONA |
| `bnc_gap` | Kick Gap | BOUNCE (bas między kickami) | float | 0 | 50 | 8 | % ćwierćnuty | liniowa | — | nie | — | tak | 10 ms | bnc_on | Odstęp między końcem wygaszenia a kickiem. | 1 główny | MVP | FUNKCJA ZATWIERDZONA |
| `bnc_fade` | Fade Time | BOUNCE (bas między kickami) | float | 1 | 150 | 12 | ms | log, środek 20 | — | nie | — | tak | 10 ms | bnc_on | Czas wygaszania. | 2 moduł | MVP | FUNKCJA ZATWIERDZONA |
| `bnc_shape` | Fade Shape | BOUNCE (bas między kickami) | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 10 ms | bnc_on | Minus = szybko cichnie na początku. 0 = prosto. Plus = trzyma i ucina na końcu. | 2 moduł | MVP | FUNKCJA ZATWIERDZONA |
| `bnc_hold` | Duck Hold | BOUNCE (bas między kickami) | float | 0 | 200 | 60 | ms | log, środek 50 | — | nie | — | tak | 10 ms | bnc_on; bnc_mode = DUCK | Jak długo po kicku dźwięk pozostaje ściszony. | 3 zaawans. | MVP | FUNKCJA ZATWIERDZONA |
| `bnc_oct` | Octave Layer | BOUNCE (bas między kickami) | float | 0 | 100 | 0 | % | kwadratowa (głośność) | — | tak | ±100 pkt | tak | 10 ms | bnc_on | Dodatkowa krótka warstwa oktawę niżej. | 2 moduł | MVP | DO DECYZJI |
| `bnc_octlen` | Octave Length | BOUNCE (bas między kickami) | float | 5 | 100 | 40 | % nuty | liniowa | — | nie | — | tak | od nowej nuty | bnc_oct > 0 | Długość dolnej warstwy względem czasu do ucięcia. | 3 zaawans. | MVP | DO DECYZJI |

### CHORD (stab z jednego klawisza)

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `chd_type` | Chord | CHORD (stab z jednego klawisza) | choice | 0 | 7 | OFF | — | krokowa | OFF / OCTAVE / FIFTH / MINOR / MAJOR / SUS4 / MINOR 7 / MEMORY | nie | — | tak | od nowej nuty | chd_type = MEMORY czyta zapisany akord | Równoległy akord z jednego klawisza. | 2 moduł | MVP | PROPOZYCJA |
| `chd_strum` | Chord Strum | CHORD (stab z jednego klawisza) | float | 0 | 60 | 0 | ms | log, środek 15 | — | nie | — | tak | od nowej nuty | chd_type ≠ OFF | Rozłożenie akordu w czasie. | 3 zaawans. | V1 | PROPOZYCJA |

### EQ

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `eq_on` | EQ On | EQ | bool | 0 | 1 | ON | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza EQ. | 2 moduł | MVP | PROPOZYCJA |
| `eq_low` | EQ Low | EQ | float | -12 | 12 | 0 | dB | liniowa (0 na środku) | — | nie | — | tak | 20 ms | eq_on | Półka 120 Hz. | 2 moduł | MVP | PROPOZYCJA |
| `eq_midhz` | EQ Mid Freq | EQ | float | 200 | 8000 | 2500 | Hz | log, środek 1500 | — | nie | — | tak | 20 ms | eq_on | Środek pasma MID. | 2 moduł | MVP | PROPOZYCJA |
| `eq_mid` | EQ Mid | EQ | float | -12 | 12 | 0 | dB | liniowa (0 na środku) | — | nie | — | tak | 20 ms | eq_on | Dzwon, Q 0,9. | 2 moduł | MVP | PROPOZYCJA |
| `eq_high` | EQ High | EQ | float | -12 | 12 | 0 | dB | liniowa (0 na środku) | — | nie | — | tak | 20 ms | eq_on | Półka 8 kHz. | 2 moduł | MVP | PROPOZYCJA |

### CHORUS

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `cho_on` | Chorus On | CHORUS | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza chorus. | 2 moduł | MVP | PROPOZYCJA |
| `cho_mode` | Chorus Mode | CHORUS | choice | 0 | 1 | CHORUS | — | krokowa | CHORUS / ENSEMBLE | nie | — | tak | przejście 5 ms | cho_on | CHORUS = 2 linie w przeciwfazie. ENSEMBLE = 3 linie, gęściej. | 2 moduł | MVP | PROPOZYCJA |
| `cho_rate` | Chorus Rate | CHORUS | float | 0.05 | 8 | 0.6 | Hz | log, środek 1 | — | tak | ±2 okt. | tak | 20 ms | cho_on | Szybkość. | 2 moduł | MVP | PROPOZYCJA |
| `cho_depth` | Chorus Depth | CHORUS | float | 0 | 100 | 45 | % | liniowa | — | tak | ±100 pkt | tak | 20 ms | cho_on | Głębokość. | 2 moduł | MVP | PROPOZYCJA |
| `cho_mix` | Chorus Mix | CHORUS | float | 0 | 100 | 40 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | cho_on | Ilość. | 1 główny | MVP | PROPOZYCJA |

### PHASER

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `pha_on` | Phaser On | PHASER | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza phaser. | 3 zaawans. | V1 | DO DECYZJI |
| `pha_rate` | Phaser Rate | PHASER | float | 0.02 | 8 | 0.3 | Hz | log, środek 0.5 | — | tak | ±2 okt. | tak | 20 ms | pha_on | Szybkość. | 3 zaawans. | V1 | DO DECYZJI |
| `pha_depth` | Phaser Depth | PHASER | float | 0 | 100 | 60 | % | liniowa | — | tak | ±100 pkt | tak | 20 ms | pha_on | Głębokość. | 3 zaawans. | V1 | DO DECYZJI |
| `pha_fb` | Phaser Feedback | PHASER | float | 0 | 95 | 30 | % | liniowa | — | nie | — | tak | 20 ms | pha_on | Ostrość. | 3 zaawans. | V1 | DO DECYZJI |
| `pha_mix` | Phaser Mix | PHASER | float | 0 | 100 | 50 | % | liniowa | — | tak | ±100 pkt | tak | 10 ms | pha_on | Ilość. | 3 zaawans. | V1 | DO DECYZJI |

### DELAY

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `dly_on` | Delay On | DELAY | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza delay. | 2 moduł | MVP | PROPOZYCJA |
| `dly_div` | Delay Time | DELAY | choice | 0 | 18 | 1/8D | — | krokowa | lista PODZIAŁ (niżej) | nie | — | tak | płynny dojazd 50 ms | dly_on | Czas w rytmie FL. | 2 moduł | MVP | PROPOZYCJA |
| `dly_fb` | Delay Feedback | DELAY | float | 0 | 95 | 32 | % | liniowa | — | tak | ±95 pkt | tak | 20 ms | dly_on | Liczba powtórzeń. | 2 moduł | MVP | PROPOZYCJA |
| `dly_tone` | Delay Tone | DELAY | float | 500 | 16000 | 5000 | Hz | log, środek 3000 | — | nie | — | tak | 20 ms | dly_on | Jasność powtórzeń. | 3 zaawans. | MVP | PROPOZYCJA |
| `dly_pp` | Delay Ping Pong | DELAY | bool | 0 | 1 | ON | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | dly_on | Lewo / prawo. | 3 zaawans. | MVP | PROPOZYCJA |
| `dly_duck` | Delay Duck | DELAY | float | 0 | 100 | 30 | % | liniowa | — | nie | — | tak | 20 ms | dly_on | Ścisza delay, gdy gra nuta. | 3 zaawans. | V1 | PROPOZYCJA |
| `dly_mix` | Delay Mix | DELAY | float | 0 | 100 | 14 | % | kwadratowa (głośność) | — | tak | ±100 pkt | tak | 10 ms | dly_on | Ilość. | 1 główny | MVP | PROPOZYCJA |

### REVERB

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `rvb_on` | Reverb On | REVERB | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | — | Włącza pogłos. | 2 moduł | MVP | PROPOZYCJA |
| `rvb_pre` | Reverb Pre-Delay | REVERB | float | 0 | 200 | 15 | ms | log, środek 40 | — | nie | — | tak | 50 ms | rvb_on | Odstęp przed pogłosem. | 3 zaawans. | MVP | PROPOZYCJA |
| `rvb_size` | Reverb Size | REVERB | float | 0 | 100 | 45 | % | liniowa | — | nie | — | tak | 100 ms | rvb_on | Wielkość. | 2 moduł | MVP | PROPOZYCJA |
| `rvb_decay` | Reverb Decay | REVERB | float | 0.2 | 8 | 1.6 | s | log, środek 1.8 | — | nie | — | tak | 50 ms | rvb_on | Długość. | 2 moduł | MVP | PROPOZYCJA |
| `rvb_damp` | Reverb Damp | REVERB | float | 1000 | 16000 | 7000 | Hz | log, środek 5000 | — | nie | — | tak | 20 ms | rvb_on | Jasność ogona. | 3 zaawans. | MVP | PROPOZYCJA |
| `rvb_low` | Reverb Low Cut | REVERB | float | 80 | 1000 | 250 | Hz | log, środek 250 | — | nie | — | tak | 20 ms | rvb_on | Usuwa dół z pogłosu. | 3 zaawans. | MVP | PROPOZYCJA |
| `rvb_mix` | Reverb Mix | REVERB | float | 0 | 100 | 14 | % | kwadratowa (głośność) | — | tak | ±100 pkt | tak | 10 ms | rvb_on | Ilość. | 1 główny | MVP | PROPOZYCJA |

### DENSITY

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `den_amt` | Density | DENSITY | float | 0 | 100 | 0 | % | wolny początek (x²) | — | nie | — | tak | 20 ms | — | Kompresja 3 pasm w górę i w dół. Domyślnie 0 = całkowicie wyłączona. Do nowoczesnej Mákiny, agresywnych leadów i hooverów. | 1 główny | MVP | FUNKCJA ZATWIERDZONA |

### STEREO / OUTPUT

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `st_width` | Width | STEREO / OUTPUT | float | 0 | 150 | 100 | % | liniowa | — | tak | ±100 pkt | tak | 20 ms | — | Szerokość całości. 0 = mono. | 1 główny | MVP | PROPOZYCJA |
| `st_mono` | Mono Below | STEREO / OUTPUT | float | 20 | 500 | 150 | Hz | log, środek 150 | — | nie | — | tak | 50 ms | — | Poniżej: zawsze mono. 20 Hz = wyłączone. | 2 moduł | MVP | PROPOZYCJA |
| `st_guard` | Mono Guard | STEREO / OUTPUT | bool | 0 | 1 | OFF | — | krokowa | OFF / ON | nie | — | tak | przejście 5 ms | st_width | Zwęża stereo, gdy suma mono traci więcej niż 3 dB. | 2 moduł | MVP | DO DECYZJI |
| `lim_on` | Safety Limiter | STEREO / OUTPUT | bool | 0 | 1 | ON | — | krokowa | OFF / ON | nie | — | nie | przejście 5 ms | — | Ogranicza szczyty do −0,3 dBTP. Dodaje stałą latencję. | 3 zaawans. | MVP | PROPOZYCJA |
| `master` | Master | STEREO / OUTPUT | float | -36 | 12 | 0 | dB | liniowa | — | nie | — | tak | 10 ms | — | Głośność wyjścia. | 1 główny | MVP | PROPOZYCJA |

### MACROS

Makro dodaje przesunięcie do gałek i nigdy ich nie nadpisuje. Mapowanie opisuje RESEARCH_DSP.md, rozdz. 9.4.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `mac_era` | ERA | MACROS | float | 0 | 100 | 0 | % | liniowa | — | nie | — | tak | 20 ms | — | 0 = klasyka 1995–2005: sucho i wąsko. 100 = współczesna Mákina: szeroko i gęsto. Płynne przejście. | 1 główny | MVP | DO DECYZJI |
| `mac_bite` | BITE | MACROS | float | 0 | 100 | 0 | % | liniowa | — | nie | — | tak | 20 ms | drv_on (włączane samo) | Ostrość: cutoff, przester, środek pasma. | 1 główny | V1 | DO DECYZJI |
| `mac_bounce` | SPRING | MACROS | float | 0 | 100 | 0 | % | liniowa | — | nie | — | tak | 20 ms | — | Sprężystość: krótszy decay, głębszy ruch filtra i wysokości. | 1 główny | V1 | DO DECYZJI |
| `mac_space` | SPACE | MACROS | float | 0 | 100 | 0 | % | liniowa | — | nie | — | tak | 20 ms | dly_on, rvb_on (włączane same) | Delay i pogłos jedną gałką, bez zalewania dołu. | 1 główny | V1 | DO DECYZJI |

### GLOBAL

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `play_mode` | Play Mode | GLOBAL | choice | 0 | 2 | MONO | — | krokowa | POLY / MONO / LEGATO | nie | — | tak | przejście 5 ms | — | MONO = każda nuta uderza od nowa. LEGATO = łączone nuty płyną. | 1 główny | MVP | PROPOZYCJA |
| `poly` | Polyphony | GLOBAL | int | 1 | 16 | 8 | głosy | krokowa | — | nie | — | nie | od nowej nuty | play_mode = POLY | Limit głosów. | 3 zaawans. | MVP | PROPOZYCJA |
| `glide` | Glide | GLOBAL | float | 0 | 1000 | 0 | ms | log, środek 80 | — | nie | — | tak | od nowej nuty | glide_mode | Czas przejścia między nutami. | 1 główny | MVP | PROPOZYCJA |
| `glide_mode` | Glide Mode | GLOBAL | choice | 0 | 1 | LEGATO ONLY | — | krokowa | ALWAYS / LEGATO ONLY | nie | — | tak | od nowej nuty | glide > 0 | Kiedy działa glide. | 2 moduł | MVP | PROPOZYCJA |
| `bend` | Bend Range | GLOBAL | int | 0 | 24 | 2 | st | krokowa | — | nie | — | nie | 10 ms | — | Zakres pitch bend. | 3 zaawans. | MVP | PROPOZYCJA |
| `transpose` | Transpose | GLOBAL | int | -24 | 24 | 0 | st | krokowa | — | nie | — | tak | od nowej nuty | — | Transpozycja. | 2 moduł | MVP | PROPOZYCJA |
| `tune` | Master Tune | GLOBAL | float | -100 | 100 | 0 | ct | liniowa | — | nie | — | tak | 20 ms | — | Dostrojenie całości. | 3 zaawans. | MVP | PROPOZYCJA |
| `drift` | Drift | GLOBAL | float | 0 | 100 | 0 | % | wolny początek (x²) | — | nie | — | tak | brak (samo jest wolne) | — | Pływanie stroju głosów, maks. ±6 ct. Ziarno ustalone, więc powtarzalne. | 3 zaawans. | MVP | PROPOZYCJA |
| `quality` | Quality | GLOBAL | choice | 0 | 2 | NORMAL 2x | — | krokowa | DRAFT 1x / NORMAL 2x / HIGH 4x | nie | — | nie | wyciszenie i restart | — | Oversampling silnika przy graniu. Zmienia CPU i latencję. | 3 zaawans. | MVP | PROPOZYCJA |
| `hq_render` | HQ on Render | GLOBAL | bool | 0 | 1 | ON | — | krokowa | OFF / ON | nie | — | nie | przejście 5 ms | — | Przy eksporcie z FL zawsze HIGH 4x. | 3 zaawans. | V1 | DO DECYZJI |

### MOD MATRIX

8 slotów. Numery zapisują się w projekcie, więc nowe pozycje tylko dopisujemy na końcu.

| Parameter ID | Nazwa | Moduł | Typ | Min | Max | Domyślna | Jedn. | Krzywa | Opcje | Mod | Zakres mod | Automat. | Wygładzanie | Zależności | Opis | GUI | Etap | Status |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `mm1_src` | Mod 1 Source | MOD MATRIX | choice | 0 | 10 | NONE | — | krokowa | lista ŹRÓDŁO (niżej) | nie | — | tak | przejście 5 ms | — | Źródło. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm1_dst` | Mod 1 Destination | MOD MATRIX | choice | 0 | 54 | NONE | — | krokowa | lista CEL (niżej) | nie | — | tak | przejście 5 ms | mm1_src ≠ NONE | Cel: PITCH (±24 st) albo parametr z „Mod: tak”. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm1_amt` | Mod 1 Amount | MOD MATRIX | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 5 ms | mm1_dst ≠ NONE | Siła. 100 % = pełny zakres celu. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm2_src` | Mod 2 Source | MOD MATRIX | choice | 0 | 10 | NONE | — | krokowa | lista ŹRÓDŁO (niżej) | nie | — | tak | przejście 5 ms | — | Źródło. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm2_dst` | Mod 2 Destination | MOD MATRIX | choice | 0 | 54 | NONE | — | krokowa | lista CEL (niżej) | nie | — | tak | przejście 5 ms | mm2_src ≠ NONE | Cel: PITCH (±24 st) albo parametr z „Mod: tak”. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm2_amt` | Mod 2 Amount | MOD MATRIX | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 5 ms | mm2_dst ≠ NONE | Siła. 100 % = pełny zakres celu. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm3_src` | Mod 3 Source | MOD MATRIX | choice | 0 | 10 | NONE | — | krokowa | lista ŹRÓDŁO (niżej) | nie | — | tak | przejście 5 ms | — | Źródło. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm3_dst` | Mod 3 Destination | MOD MATRIX | choice | 0 | 54 | NONE | — | krokowa | lista CEL (niżej) | nie | — | tak | przejście 5 ms | mm3_src ≠ NONE | Cel: PITCH (±24 st) albo parametr z „Mod: tak”. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm3_amt` | Mod 3 Amount | MOD MATRIX | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 5 ms | mm3_dst ≠ NONE | Siła. 100 % = pełny zakres celu. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm4_src` | Mod 4 Source | MOD MATRIX | choice | 0 | 10 | NONE | — | krokowa | lista ŹRÓDŁO (niżej) | nie | — | tak | przejście 5 ms | — | Źródło. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm4_dst` | Mod 4 Destination | MOD MATRIX | choice | 0 | 54 | NONE | — | krokowa | lista CEL (niżej) | nie | — | tak | przejście 5 ms | mm4_src ≠ NONE | Cel: PITCH (±24 st) albo parametr z „Mod: tak”. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm4_amt` | Mod 4 Amount | MOD MATRIX | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 5 ms | mm4_dst ≠ NONE | Siła. 100 % = pełny zakres celu. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm5_src` | Mod 5 Source | MOD MATRIX | choice | 0 | 10 | NONE | — | krokowa | lista ŹRÓDŁO (niżej) | nie | — | tak | przejście 5 ms | — | Źródło. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm5_dst` | Mod 5 Destination | MOD MATRIX | choice | 0 | 54 | NONE | — | krokowa | lista CEL (niżej) | nie | — | tak | przejście 5 ms | mm5_src ≠ NONE | Cel: PITCH (±24 st) albo parametr z „Mod: tak”. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm5_amt` | Mod 5 Amount | MOD MATRIX | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 5 ms | mm5_dst ≠ NONE | Siła. 100 % = pełny zakres celu. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm6_src` | Mod 6 Source | MOD MATRIX | choice | 0 | 10 | NONE | — | krokowa | lista ŹRÓDŁO (niżej) | nie | — | tak | przejście 5 ms | — | Źródło. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm6_dst` | Mod 6 Destination | MOD MATRIX | choice | 0 | 54 | NONE | — | krokowa | lista CEL (niżej) | nie | — | tak | przejście 5 ms | mm6_src ≠ NONE | Cel: PITCH (±24 st) albo parametr z „Mod: tak”. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm6_amt` | Mod 6 Amount | MOD MATRIX | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 5 ms | mm6_dst ≠ NONE | Siła. 100 % = pełny zakres celu. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm7_src` | Mod 7 Source | MOD MATRIX | choice | 0 | 10 | NONE | — | krokowa | lista ŹRÓDŁO (niżej) | nie | — | tak | przejście 5 ms | — | Źródło. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm7_dst` | Mod 7 Destination | MOD MATRIX | choice | 0 | 54 | NONE | — | krokowa | lista CEL (niżej) | nie | — | tak | przejście 5 ms | mm7_src ≠ NONE | Cel: PITCH (±24 st) albo parametr z „Mod: tak”. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm7_amt` | Mod 7 Amount | MOD MATRIX | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 5 ms | mm7_dst ≠ NONE | Siła. 100 % = pełny zakres celu. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm8_src` | Mod 8 Source | MOD MATRIX | choice | 0 | 10 | NONE | — | krokowa | lista ŹRÓDŁO (niżej) | nie | — | tak | przejście 5 ms | — | Źródło. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm8_dst` | Mod 8 Destination | MOD MATRIX | choice | 0 | 54 | NONE | — | krokowa | lista CEL (niżej) | nie | — | tak | przejście 5 ms | mm8_src ≠ NONE | Cel: PITCH (±24 st) albo parametr z „Mod: tak”. | 3 zaawans. | V1 | PROPOZYCJA |
| `mm8_amt` | Mod 8 Amount | MOD MATRIX | float | -100 | 100 | 0 | % | liniowa (0 na środku) | — | nie | — | tak | 5 ms | mm8_dst ≠ NONE | Siła. 100 % = pełny zakres celu. | 3 zaawans. | V1 | PROPOZYCJA |

## 3. Listy opcji

Numer pozycji zapisuje się w projekcie. Nowe pozycje dopisujemy tylko na końcu.

- **PODZIAŁ:** 1/64, 1/32, 1/16T, 1/16, 1/16D, 1/8T, 1/8, 1/8D, 1/4T, 1/4, 1/4D, 1/2T, 1/2, 1/2D, 1 BAR, 2 BARS, 4 BARS, 8 BARS, 16 BARS
- **ŹRÓDŁO:** NONE, AMP ENV, FILTER ENV, MOD ENV, LFO 1, LFO 2, VELOCITY, KEY, MOD WHEEL, AFTERTOUCH, RANDOM
- **CEL:** NONE, PITCH, Osc A Width, Osc A PWM Depth, Osc A PWM Rate, Osc A Fine, Osc A Level, Osc A Detune, Osc A Side Mix, Osc A Spread, Osc B Width, Osc B PWM Depth, Osc B PWM Rate, Osc B Fine, Osc B Level, Osc B Detune, Osc B Side Mix, Osc B Spread, Cross Amount, Sub Level, Noise Level, Noise Tone, Throw Start, Throw Time, Fall Amount, Vibrato Depth, Vibrato Rate, Cutoff, Resonance, Filter Drive, Filter Env, Low Cut, Amp Decay, Amp Sustain, Filter Decay, Filter Sustain, Mod Decay, Mod Sustain, LFO 1 Rate, LFO 2 Rate, Drive, Drive Tone, Drive Mix, Bounce Amount, Octave Layer, Chorus Rate, Chorus Depth, Chorus Mix, Phaser Rate, Phaser Depth, Phaser Mix, Delay Feedback, Delay Mix, Reverb Mix, Width

## 4. Zależności do pokazania w GUI

| Sytuacja | Co powinno się stać |
|---|---|
| `oa_wave` / `ob_wave` = PWM SAW lub PULSE | aktywne WIDTH i PWM |
| `oa_voices` / `ob_voices` = 1 | przygaszone DETUNE, SIDE MIX, SPREAD |
| `ob_link` = ON, a B jest rozstrojone względem A (`ob_fine` ≠ `oa_fine`) | podpowiedź: blokada fazy działa w pełni dopiero przy równym stroju |
| `oa_wave` / `ob_wave` = DUO | aktywne DUO HARMONIC, a WIDTH działa jako balans dwóch tonów |
| `thr_sync` ≠ OFF | przygaszony THROW TIME |
| `hp_mode` = KEY / FIXED | widoczna tylko jedna gałka: RATIO albo LOW CUT |
| `flt_type` ≠ LP 24 | przygaszone FILTER DRIVE i BASS KEEP |
| `thr_fall` ≠ 0, a `ae_r` krótsze niż `thr_falltime` | ostrzeżenie: odjazd zostanie ucięty |
| `bnc_on` = OFF | przygaszony cały moduł BOUNCE |
| `bnc_mode` = CUT | przygaszony DUCK HOLD |
| `play_mode` ≠ POLY | przygaszone POLYPHONY i CHORD STRUM |
| `lfo1_sync` / `lfo2_sync` | RATE albo DIVISION |
| makro > 0 | na gałce widać dwie rzeczy: wartość ustawioną ręcznie i wartość po makrze |

## 5. Dane z DSP do GUI (wizualizacje)

Zasady: wątek audio tylko zapisuje do gotowych buforów, bez blokad i bez alokacji. GUI czyta z własnego timera. Zgubiona klatka jest dozwolona. Zatrzymanie okna nie wpływa na dźwięk.

| ID danych | Zawartość | Format | Odświeżanie | Etap | Istniejący klocek |
|---|---|---|---|---|---|
| `viz_scope` | przebieg wyjścia L / R, ostatnie 4096 próbek, z numerem próbki ostatniego początku okresu do stabilnego obrazu | float × 2 | 30 Hz | MVP | `AnalyzerTap` – rozszerzyć do stereo |
| `viz_spectrum` | te same próbki, FFT 4096 po stronie GUI | dB na częstotliwość | 30 Hz | MVP | `Spectrum` |
| `viz_pitch` | wysokość najnowszego głosu po THROW, glide i vibrato, historia 500 ms co 1 ms | półtony względem nuty | 30 Hz | MVP | nowy |
| `viz_env` | pozycja i poziom AMP, FILTER i MOD ENV najnowszego głosu | etap 0–5, czas 0–1, poziom 0–1 | 30 Hz | MVP | nowy |
| `viz_cutoff` | cutoff po obwiedni, key track, makrach i matrycy | Hz | 30 Hz | MVP | nowy |
| `viz_mod[ID]` | aktualna wartość końcowa każdego parametru z „Mod: tak” | wartość 0–1 | 30 Hz | V1 | nowy |
| `viz_voices` | liczba grających głosów, nuty MIDI | int, do 16 nut | 15 Hz | MVP | `VoiceManager::playing()` |
| `viz_meter` | szczyt i RMS L / R, redukcja limitera | dB | 30 Hz | MVP | `Limiter::gainReductionDb()` |
| `viz_corr` | korelacja L / R (okno 600 ms) i strata po zsumowaniu do mono | −1…+1, dB | 10 Hz | MVP | nowy; wzór jak w DOOMSCOPE |
| `viz_guard` | ile MONO GUARD zwęził stereo | % | 10 Hz | MVP | nowy |
| `viz_bounce` | pozycja w siatce kicka, moment ucięcia, aktualne wzmocnienie BOUNCE | 0–1 | 30 Hz | MVP | nowy |
| `viz_density` | podbicie lub ściszenie w 3 pasmach | dB × 3 | 30 Hz | MVP | nowy |
| `viz_cpu` | czas liczenia bloku / czas bloku, średnia 1 s | % | 2 Hz | MVP | nowy |

**Krzywe rysowane przez GUI bez audio** (obwiednie, THROW, filtr, EQ, kształt przesteru): DSP udostępni czyste funkcje, których używa sam silnik. Dzięki temu obraz zawsze zgadza się z dźwiękiem i GUI nie pisze własnych wzorów.

| Funkcja (propozycja) | Zwraca |
|---|---|
| `throwCurve(parametry, ms)` | półtony |
| `bounceGain(parametry, pozycja w takcie)` | 0–1, kształt wygaszania względem kicka |
| `envCurve(parametry, ms)` | 0–1 |
| `filterMagnitude(parametry, Hz)` | dB |
| `eqMagnitude(parametry, Hz)` | dB |
| `driveCurve(parametry, wejście)` | wyjście |
| `oscWave(parametry, faza)` | −1…+1, do podglądu fali |

## 6. Czego GUI potrzebuje poza parametrami

- **Preset:** nazwa, kategoria, autor, ulubiony, wczytaj, zapisz, następny, poprzedni. Lista kategorii jest w RESEARCH_DSP.md, rozdz. 14.
- **Akcje:** UNDO / REDO, PANIC, INIT, LEARN CHORD (zapis akordu MEMORY).
- **Stan akordu MEMORY** to do 8 nut względem prymy. Zapisuje się w stanie projektu, nie jako parametr.

## 7. Zmiany

| Data | Wersja | Zmiana |
|---|---|---|
| 2026-12-25 | 0.1 | Pierwsza propozycja |
| 2026-12-25 | 0.2 | BOUNCE zatwierdzony i rozbudowany: `bnc_mode`, `bnc_grid`, `bnc_amt`, `bnc_shape`, `bnc_hold`; `bnc_fade` do 150 ms. DENSITY zatwierdzona. Do MVP przeszły BOUNCE, DENSITY, ERA, CHORD i MONO GUARD |
| 2026-12-26 | 0.3 | Po pomiarze pito 01: fala DUO + `oa_harm` / `ob_harm`, `thr_sync`, `thr_start` do ±60 st. `master` do +12 dB |
