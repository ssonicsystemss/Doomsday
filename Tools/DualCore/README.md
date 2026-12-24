# DUALCORE – czat grupowy: Ty, ChatGPT i Claude

Jedno okno do pracy nad wtyczkami. Piszesz do obu, oni widzą tę samą rozmowę i te same pliki z GitHuba,
ustalają plan, a jeśli im pozwolisz, sami zaczynają pracę po dogadaniu się.

## Instalacja (Windows, raz)

1. **Python 3.12** lub nowszy z https://www.python.org/downloads/ – zaznacz „Add python.exe to PATH”.
2. **Node.js** (LTS) z https://nodejs.org/
3. **GitHub CLI** z https://cli.github.com – potrzebny tylko do pracy nad kodem, nie do rozmowy.
4. Otwórz terminal (Start → wpisz `cmd`) i wklej po kolei:
   ```
   npm install -g @openai/codex @anthropic-ai/claude-code
   codex login
   claude auth login
   gh auth login
   ```
   Logujesz się w oficjalnych oknach. DUALCORE nie widzi haseł.
5. Kliknij dwa razy **START_DUALCORE.bat**. Na dole po prawej obaj mają mieć „gotowy, odcięty od Twoich plików”.

**Tryb demo** pokazuje okno bez kont. Odpowiedzi są zmyślone i oznaczone.

## Jak używać

| Tryb | Co się dzieje | Odpowiedzi |
|---|---|---|
| Dyskusja | odpowiadają na zmianę i widzą się nawzajem | 2–6 |
| Plan i praca | ustalają, kto co robi, drugi musi się zgodzić | 4 + praca |
| Obaj | niezależne odpowiedzi na identycznych danych | 2 |
| ChatGPT / Claude | odpowiada jeden | 1 |

- **Wtrąć się** działa w trakcie rozmowy. **STOP** przerywa odpowiedź i resztę kolejki.
- **Wczytaj repo**: widzą nazwy plików. Treść dopiero, gdy ją udostępnisz przez „Pliki z repo…”
  albo czerwony przycisk „Pokaż im pliki, o które proszą”.
- **Z dysku…** pokazuje im tylko wybrany przez Ciebie plik tekstowy.

## Praca po uzgodnieniu planu

Zaznacz **„Zaczynajcie sami, gdy się zgodzicie”** albo klikaj „Zacznij pracę” ręcznie. Dla każdego zadania:
autor pisze zmianę → program sprawdza, czy mieści się w jego plikach → nowa gałąź i szkic PR na GitHubie →
drugi agent sprawdza → GitHub uruchamia testy → najwyżej jedna poprawka → wynik w czacie.

- Jedno zadanie to do 4 odpowiedzi. Zadania idą po kolei.
- **Nic nie trafia do głównej wersji bez Ciebie.** Program nie umie robić merge.
- Gałęzie i szkice PR są publiczne, z Twojego konta GitHub.
- Napisanie czegokolwiek po ustaleniu planu wstrzymuje automatyczny start.
- Podczas pracy agent dostaje treść plików ze swojego zadania, także bez osobnego klikania, ale nie widzi czatu, tylko ostateczny plan.
- Tytuł zadania i kod są publiczne. Opisy i oceny zostają w czacie.
- Napisałeś coś w trakcie albo dołączyłeś plik z dysku? Automat czeka na Twoje kliknięcie.

## Bezpieczeństwo

- ChatGPT i Claude nie mają tu żadnych narzędzi: nie czytają dysku, nie uruchamiają poleceń, nie wchodzą do sieci.
  Przy każdym starcie program sprawdza to udawanym modelem, który próbuje się włamać. Kto nie zaliczy, jest zablokowany.
- Treść rozmowy i udostępnione pliki trafiają do OpenAI i Anthropic, jak przy zwykłym używaniu ich programów.
- Historia zostaje na komputerze: `%LOCALAPPDATA%\DualCore`.
- Program ma dzienny limit odpowiedzi, ale nie steruje dopłatami. Jeśli ich nie chcesz, wyłącz dodatkowe płatne użycie na obu kontach.
- To osobne sesje. Nie widzą Twoich czatów w ChatGPT i claude.ai.

## Aktualizacje

Przy starcie program sam sprawdza główną gałąź Doomsday, pobiera nową wersję, sprawdza sumy plików i pokazuje przycisk
„uruchom ponownie”. Gdy nowa wersja nie ruszy, wraca poprzednia. Instaluje się tylko to, co trafiło do `main` przez PR. Bezpośrednie zmiany w `main` są pomijane.

## Dla agentów (technicznie)

- `proc.py` procesy i STOP (Windows Job Object / grupa POSIX), `agents.py` CLI i blokady, `isolation.py` test startowy,
  `github.py` odczyt bez logowania i zapis przez `gh`, `core.py` rozmowa, plan i praca, `updater.py` + `start.py` aktualizacje, `dualcore.py` okno.
- Tylko biblioteka standardowa. Testy: `python -m unittest discover -s tests`, prawdziwe CLI bez kont: `python tests/real_isolation.py`.
- **Wydanie:** po zmianie dowolnego pliku `python release.py <numer>`, inaczej test `test_manifest_is_current` nie przejdzie.
- Kod z repo nigdy nie jest uruchamiany na komputerze właściciela, tylko w GitHub Actions.
- `workflows.json` = skróty sprawdzonych plików `.github`. Po każdej ich zmianie potrzebne review i nowe wydanie, inaczej praca jest zablokowana.
- Agenci nie mogą zmieniać `.github`, `CLAUDE.md`, `AGENTS.md` ani `Tools/DualCore`.
- Codex poza Windows ma drugą warstwę (profil bez odczytu dysku). Na Windows bez uprawnień administratora Codex jej nie obsługuje,
  więc ochroną jest tam odebranie wszystkich narzędzi, tak samo jak u Claude, potwierdzane testem przy każdym starcie.
- Ograniczenie: test izolacji używa udawanego dostawcy modelu. Po zalogowaniu CLI może dostać inny model z innym zestawem narzędzi,
  dlatego każda prawdziwa odpowiedź jest jeszcze sprawdzana i odrzucana, jeśli pojawi się w niej użycie narzędzia.
