# DUALCORE – komunikator: Ty, ChatGPT/Codex i Claude w jednym oknie

Służy do dzielenia się pracą nad wtyczkami. Piszesz, co chcesz zrobić, agenci ustalają, kto co robi,
a po prawej powstaje lista zadań. Gdy obaj dostaną te same pliki, program ostrzega.

## Instalacja (Windows, raz)

1. **Python 3.10+** z https://www.python.org/downloads/ – zaznacz „Add python.exe to PATH”.
2. **Node.js** (LTS) z https://nodejs.org/
3. Otwórz terminal (Start → wpisz `cmd`) i wklej po kolei:
   ```
   npm install -g @openai/codex
   npm install -g @anthropic-ai/claude-code
   codex login
   claude auth login
   ```
   Logujesz się zwykłymi kontami, w oficjalnych oknach. DUALCORE nie widzi haseł.
4. Kliknij dwa razy **START_DUALCORE.bat**. Po prawej, w „Połączenia”, oba mają mieć „gotowe”.

Bez instalowania CLI możesz kliknąć **Tryb demo**: pokazuje okno, odpowiedzi są zmyślone i oznaczone.

## Jak używać

| Tryb | Co się dzieje | Ile odpowiedzi |
|---|---|---|
| Podział pracy | jeden proponuje podział, drugi poprawia, pierwszy zamyka listę | 3 |
| Dyskusja | odpowiadają sobie na zmianę | 2–6 (maks. 3 na agenta) |
| Obaj | każdy odpowiada osobno | 2 |
| ChatGPT / Claude | odpowiada jeden | 1 |

- **Wybierz folder** Doomsday i zaznacz „Agenci mogą czytać pliki”, żeby podział opierał się na kodzie.
- **Kopiuj zlecenie** daje gotowy tekst zadania. Wklej go w Claude Code albo Codex: tam agent zmienia kod.
- **STOP** przerywa odpowiedź i resztę kolejki. Enter wysyła, Shift+Enter robi nową linię.

## Co warto wiedzieć

- To osobne sesje Codex CLI i Claude Code. Nie widzą czatów z ChatGPT i claude.ai.
- Odpowiedzi zużywają limity Twoich planów. Program nie ponawia błędów i ma dzienny limit odpowiedzi,
  ale nie steruje dopłatami: jeśli ich nie chcesz, wyłącz dodatkowe płatne użycie na obu kontach.
- W tym oknie agenci tylko rozmawiają i czytają. Nie zmieniają plików, nie robią commitów ani merge.
- Historia zostaje na komputerze: `%LOCALAPPDATA%\DualCore`. Nic nie jest publikowane na GitHubie.
  Treść rozmowy i czytane pliki trafiają do OpenAI i Anthropic, jak przy zwykłym używaniu ich programów.

## Dla agentów (technicznie)

- `core.py` = silnik bez GUI, `dualcore.py` = okno Tkinter. Tylko biblioteka standardowa.
- Testy z atrapami CLI: `python -m unittest discover -s tests` (nie wykonują prawdziwych wywołań).
- Claude: `--restricted --safe-mode --strict-mcp-config --tools Read,Grep,Glob` – pliki tylko z wybranego folderu.
- Codex: `--sandbox read-only --ignore-user-config --ignore-rules --ephemeral`.
- **Ograniczenie:** `read-only` w Codex blokuje zapis, ale nie gwarantuje, że odczyt ogranicza się do folderu projektu.
  Dotyczy to też trybu bez folderu. Do sprawdzenia przy review.
- Klucze i tokeny są usuwane ze środowiska procesów; pliki logowania innych programów na dysku zostają tam, gdzie były.
