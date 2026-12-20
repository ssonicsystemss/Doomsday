# 4GE — LANES SYSTEM: uzupełnienie specyfikacji (właściciel, 2026-12-20)

Streszczenie wiadomości właściciela (obowiązuje dla `FourGE1/`).

## 1. Generatory
SINE / TRIANGLE / SAW / SQUARE (WIDTH = pulse width) / NOISE / SAMPLE (własne pliki). Generator należy do jednego lane,
każdy działa niezależnie, zmiana w jednym lane nie wpływa na inne.

## 2. Budowa lane
- A. GENERATOR
- B. PITCH: START, END, DROP, TIME, obwiednia pitchu (zjazd z wysokiego tonu w dół)
- C. AMP: obwiednia ATTACK / HOLD / DECAY / SUSTAIN / RELEASE, edycja graficzna
- D. LANE FX: 1 EQ, 2 DISTORTION, 3 CLIP – niezależnie dla każdej warstwy

## 3. KICK PROCESSING
Suma aktywnych lane → 1 EQ → 2 DISTORTION → 3 SATURATION → 4 CLIPPER → OUTPUT.
Cztery kafelki w kolejności przepływu sygnału, każdy otwiera swój panel. Kolejność stała.

## 4. NEW KICK
| LANE | NAZWA | GENERATOR | CHARAKTER |
|---|---|---|---|
| 01 | TOK | TRIANGLE | krótki transjent, krótka obwiednia, własny pitch drop |
| 02 | PUNCH | SINE | główne uderzenie, mocny początek, własny pitch drop |
| 03 | TAIL | TRIANGLE | tonalny ogon, dłuższa obwiednia, lekki DISTORTION (można zwiększać) |
| 04 | SUB | SINE | niskie częstotliwości, własny pitch, START może być opóźniony |
| 05 | CRACK | NOISE | krótki, agresywny szum, własny processing (RAW CRACK / DISTORTED CRUNCH) |

## 5. Zasada
NEW KICK to punkt wyjścia, nie zamknięty schemat: zmiana generatorów, nazw, kolejności, dodawanie / usuwanie /
duplikowanie lane, PITCH, AMP, efekty. Żaden z pięciu lane nie jest obowiązkowy.
