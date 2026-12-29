"""DUALCORE - okno czatu grupowego (Tkinter). Uruchom: START_DUALCORE.bat albo python start.py [--demo]"""
import queue
import re
import subprocess
import sys
import threading
from pathlib import Path

try:
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
except ImportError:
    sys.exit("Brakuje Tkinter. Na Windows zainstaluj Pythona z python.org (opcja tcl/tk zaznaczona).")

import core
import updater
from agents import ClaudeCode, Codex, Demo
from github import MAX_FILE, decode
from proc import WINDOWS, CallError

BG, PANEL, FIELD, LINE = "#101114", "#17191d", "#1f2227", "#2c3037"
TEXT, DIM, RED = "#e8e9ec", "#8d939e", "#e5484d"
COLOR = {core.USER: "#e8e9ec", core.CHATGPT: "#00f5c8", core.CLAUDE: "#ff7a1a", core.SYSTEM: "#8d939e"}
FONT = "Segoe UI" if WINDOWS else "DejaVu Sans"
HINT = {"Dyskusja": "Piszesz do obu. Odpowiadają na zmianę i widzą się nawzajem. Możesz się wtrącić w trakcie.",
        "Plan i praca": "Ustalają, kto co robi. Po zgodzie obu mogą zacząć pracę na GitHubie.",
        "Obaj": "Każdy odpowiada niezależnie, na tych samych danych.",
        "ChatGPT": "Odpowiada tylko ChatGPT.", "Claude": "Odpowiada tylko Claude."}
AUTO_INFO = ("Po włączeniu, gdy ChatGPT i Claude zgodzą się na plan, sami zaczną pracę w repo:\n\n"
             "• każdy na osobnej gałęzi i tylko w plikach ze swojego zadania,\n• gałęzie i szkice PR będą publiczne, z Twojego konta GitHub,\n"
             "• nic nie trafi do głównej wersji bez Ciebie,\n• jedno zadanie to do 4 odpowiedzi z limitów Twoich planów.\n\nWłączyć?")
CODEX_INFO = ("Codex w pudełku Windows potrzebuje swojego zwykłego folderu .codex.\n\nDostanie z niego tylko plik logowania i numer instalacji oraz "
              "listę nazw plików. Nie przeczyta starych rozmów, ustawień ani niczego innego na dysku.\n\nWindows dopisze pudełku Codexa prawo do tych "
              "dwóch plików. Zwykły Codex będzie działał jak dotąd.\n\nPozwolić?")
SECRET_NAMES = (".env", ".pem", ".key", ".pfx", ".kdbx", "id_rsa", "id_ed25519", "auth.json", ".credentials.json", "credentials", ".npmrc")


class App(tk.Tk):
    def __init__(self, store=None, providers=None, demo=False):
        super().__init__()
        self.store = store or core.Store()
        self.demo = demo
        self.real = providers or {core.CHATGPT: Codex(), core.CLAUDE: ClaudeCode()}
        if WINDOWS and not providers:
            import container
            for a in self.real.values():
                a.box = container.Box(self.store.root, a.program)
            self.real[core.CHATGPT].box.consent = self.store.settings["codex_ok"]
        self.fake = {w: Demo(w) for w in (core.CHATGPT, core.CLAUDE)}
        self.session = core.Session(self.store, self.fake if demo else self.real)
        self.events, self.busy, self.closing, self.ready = queue.Queue(), False, False, {}
        self.chat = self.store.new_chat(demo)
        self.title("DUALCORE " + updater.current())
        self.geometry("%dx%d+20+10" % (min(1240, self.winfo_screenwidth() - 40), min(860, self.winfo_screenheight() - 90)))
        self.minsize(1060, 700)
        self.configure(bg=BG)
        self._style()
        self._build()
        self._refresh_list()
        self._show_chat()
        self.protocol("WM_DELETE_WINDOW", self._close)
        self.after(60, self._poll)
        self._look_for_update()

    # -------------------------------------------------------------- wyglad
    def _style(self):
        s = ttk.Style(self)
        s.theme_use("clam")
        s.configure(".", background=PANEL, foreground=TEXT, font=(FONT, 10), bordercolor=LINE, lightcolor=PANEL, darkcolor=PANEL)
        s.configure("TButton", background=FIELD, padding=(10, 6), relief="flat")
        s.map("TButton", background=[("disabled", PANEL), ("active", LINE)], foreground=[("disabled", "#5b606a")])
        s.configure("Go.TButton", background=RED, foreground="#ffffff", font=(FONT, 10, "bold"))
        s.map("Go.TButton", background=[("disabled", FIELD), ("active", "#c93c41")])
        s.configure("Dim.TLabel", foreground=DIM, font=(FONT, 9))
        s.configure("Head.TLabel", font=(FONT, 10, "bold"))
        for w in ("TCombobox", "TSpinbox", "TEntry"):
            s.configure(w, fieldbackground=FIELD, background=FIELD, foreground=TEXT, arrowcolor=TEXT, padding=4)
            s.map(w, fieldbackground=[("readonly", FIELD)], foreground=[("readonly", TEXT)])
        s.configure("TCheckbutton", background=PANEL)
        s.map("TCheckbutton", background=[("active", PANEL)])
        s.configure("TSeparator", background=LINE)
        s.map("Vertical.TScrollbar", background=[("disabled", PANEL), ("active", LINE)], arrowcolor=[("disabled", PANEL)])
        s.configure("Vertical.TScrollbar", background=FIELD, troughcolor=PANEL, arrowcolor=DIM)
        for k, v in (("background", FIELD), ("foreground", TEXT), ("selectBackground", RED)):
            self.option_add("*TCombobox*Listbox." + k, v)

    def _logo(self, parent):
        here = Path(__file__).resolve().parent
        try:
            self.logo = tk.PhotoImage(master=self, file=str(here / "logo.png"))
            ttk.Label(parent, image=self.logo).grid(pady=(2, 4))
            if WINDOWS:
                self.iconbitmap(default=str(here / "ikona.ico"))
        except tk.TclError:                       # brak obrazka nie moze zatrzymac programu
            ttk.Label(parent, text="DUALCORE", font=(FONT, 15, "bold")).grid(sticky="w")

    def _listbox(self, parent, **kw):
        return tk.Listbox(parent, bg=PANEL, fg=TEXT, selectbackground=LINE, selectforeground=TEXT, relief="flat", bd=0,
                          highlightthickness=0, activestyle="none", exportselection=False, font=(FONT, 10), **kw)

    def _build(self):
        self.columnconfigure(1, weight=1)
        self.rowconfigure(0, weight=1)
        # lewy panel: rozmowy
        left = ttk.Frame(self, padding=12)
        left.grid(row=0, column=0, sticky="ns")
        left.rowconfigure(2, weight=1)
        self._logo(left)
        self.new_btn = ttk.Button(left, text="Nowa rozmowa", command=self.new_chat)
        self.new_btn.grid(sticky="ew", pady=(10, 8))
        self.chat_list = self._listbox(left, width=25)
        self.chat_list.grid(row=2, sticky="ns")
        self.chat_list.bind("<<ListboxSelect>>", self._open)
        ttk.Button(left, text="Zapisz do pliku…", command=self.export).grid(sticky="ew", pady=(8, 0))

        # srodek: rozmowa
        mid = tk.Frame(self, bg=BG, padx=14, pady=12)
        mid.grid(row=0, column=1, sticky="nsew")
        mid.columnconfigure(0, weight=1)
        mid.rowconfigure(1, weight=1)
        self.banner = tk.Label(mid, bg="#4a3410", fg="#ffd58a", font=(FONT, 10, "bold"), pady=6,
                               text="TRYB DEMO – odpowiedzi nie są prawdziwe, nic nie jest wysyłane")
        self.view = tk.Text(mid, bg=BG, fg=TEXT, wrap="word", relief="flat", bd=0, highlightthickness=0, font=(FONT, 11),
                            spacing1=2, spacing3=3, padx=6, state="disabled", cursor="arrow", height=10)
        self.view.grid(row=1, column=0, sticky="nsew")
        bar = ttk.Scrollbar(mid, command=self.view.yview)
        bar.grid(row=1, column=1, sticky="ns")
        self.view.configure(yscrollcommand=bar.set)
        for w, c in COLOR.items():
            self.view.tag_configure(w, foreground=c, font=(FONT, 10, "bold"), spacing1=14)
        self.view.tag_configure("bold", font=(FONT, 11, "bold"))
        self.view.tag_configure("sys", foreground=DIM, font=(FONT, 10))
        self.status = tk.Label(mid, bg=BG, fg=DIM, anchor="w", font=(FONT, 9))
        self.status.grid(row=2, column=0, sticky="ew", pady=(6, 4))
        opts = tk.Frame(mid, bg=BG)
        opts.grid(row=3, column=0, columnspan=2, sticky="ew", pady=(0, 6))
        self.mode = tk.StringVar(value=core.MODES[0])
        box = ttk.Combobox(opts, textvariable=self.mode, values=core.MODES, state="readonly", width=15)
        box.pack(side="left")
        box.bind("<<ComboboxSelected>>", lambda e: self._mode())
        self.first = tk.StringVar(value="Zaczyna ChatGPT")
        self.first_box = ttk.Combobox(opts, textvariable=self.first, values=["Zaczyna ChatGPT", "Zaczyna Claude"], state="readonly", width=17)
        self.rounds = tk.StringVar(value="2 rundy")
        self.rounds_box = ttk.Combobox(opts, textvariable=self.rounds, values=["1 runda", "2 rundy", "3 rundy"], state="readonly", width=9)
        self.hint = tk.Label(mid, bg=BG, fg=DIM, anchor="w", font=(FONT, 9))
        self.hint.grid(row=5, column=0, columnspan=2, sticky="ew", pady=(6, 0))
        row = tk.Frame(mid, bg=BG)
        row.grid(row=4, column=0, columnspan=2, sticky="ew")
        row.columnconfigure(0, weight=1)
        self.entry = tk.Text(row, height=3, bg=FIELD, fg=TEXT, insertbackground=TEXT, relief="flat", bd=8, wrap="word",
                             highlightthickness=1, highlightbackground=LINE, highlightcolor=RED, font=(FONT, 11), undo=True)
        self.entry.grid(row=0, column=0, rowspan=2, sticky="ew", padx=(0, 8))
        self.entry.bind("<Return>", self._enter)
        self.send_btn = ttk.Button(row, text="Wyślij", style="Go.TButton", command=self.send)
        self.send_btn.grid(row=0, column=1, sticky="ew")
        self.stop_btn = ttk.Button(row, text="STOP", command=self.stop, state="disabled")
        self.stop_btn.grid(row=1, column=1, sticky="ew", pady=(6, 0))

        # prawy panel: plan, wspolny kontekst, polaczenia
        right = ttk.Frame(self, padding=12, width=310)
        right.grid(row=0, column=2, sticky="ns")
        right.grid_propagate(False)
        right.columnconfigure(0, weight=1)
        right.rowconfigure(1, weight=1)
        ttk.Label(right, text="Kto co robi", style="Head.TLabel").grid(sticky="w")
        self.task_list = self._listbox(right, height=4)
        self.task_list.grid(row=1, sticky="nsew", pady=4)
        self.task_list.bind("<<ListboxSelect>>", lambda e: self._task_info())
        self.task_info = ttk.Label(right, style="Dim.TLabel", wraplength=280, justify="left")
        self.task_info.grid(sticky="ew")
        two = self._pair(right)
        self.work_btn = ttk.Button(two, text="Zacznij pracę", command=self.work)
        self.work_btn.grid(row=0, column=0, sticky="ew", padx=(0, 4))
        ttk.Button(two, text="Zrobione / cofnij", command=self.toggle_task).grid(row=0, column=1, sticky="ew")
        self.auto = tk.BooleanVar(value=self.store.settings["auto"])
        self.auto_box = ttk.Checkbutton(right, text="Zaczynajcie sami, gdy się zgodzicie", variable=self.auto, command=self._auto)
        self.auto_box.grid(sticky="w", pady=(6, 0))
        ttk.Separator(right).grid(sticky="ew", pady=10)
        ttk.Label(right, text="Co widzą obaj", style="Head.TLabel").grid(sticky="w")
        line = ttk.Frame(right)
        line.grid(sticky="ew", pady=(4, 4))
        line.columnconfigure(0, weight=1)
        self.repo_name, self.ref = tk.StringVar(value=self.store.settings["repo"]), tk.StringVar(value=self.store.settings["ref"])
        ttk.Entry(line, textvariable=self.repo_name).grid(row=0, column=0, sticky="ew")
        ttk.Entry(line, textvariable=self.ref, width=8).grid(row=0, column=1, padx=(4, 0))
        two = self._pair(right)
        self.repo_btn = ttk.Button(two, text="Wczytaj repo", command=self.load_repo)
        self.repo_btn.grid(row=0, column=0, sticky="ew", padx=(0, 4))
        self.files_btn = ttk.Button(two, text="Pliki z repo…", command=self.pick_files)
        self.files_btn.grid(row=0, column=1, sticky="ew")
        two = self._pair(right)
        self.attach_btn = ttk.Button(two, text="Z dysku…", command=self.attach)
        self.attach_btn.grid(row=0, column=0, sticky="ew", padx=(0, 4))
        self.remove_btn = ttk.Button(two, text="Usuń z listy", command=self.remove_shared)
        self.remove_btn.grid(row=0, column=1, sticky="ew")
        self.shared = self._listbox(right, height=4)
        self.shared.grid(sticky="ew", pady=4)
        self.project = ttk.Label(right, style="Dim.TLabel", wraplength=280, justify="left")
        self.project.grid(sticky="ew")
        self.want_btn = ttk.Button(right, style="Go.TButton", command=self.share_wanted)
        self.want_btn.grid(sticky="ew", pady=(4, 0))
        ttk.Separator(right).grid(sticky="ew", pady=10)
        lim = ttk.Frame(right)
        lim.grid(sticky="ew")
        ttk.Label(lim, text="Limit odpowiedzi na dzień", style="Dim.TLabel").pack(side="left")
        self.limit = tk.StringVar(value=str(self.store.settings["daily_limit"]))
        self.limit_box = ttk.Spinbox(lim, from_=1, to=500, width=5, textvariable=self.limit, command=self._settings)
        self.limit_box.pack(side="right")
        self.limit_box.bind("<FocusOut>", lambda e: self._settings())
        self.conn = {}
        for w in (core.CHATGPT, core.CLAUDE):
            self.conn[w] = ttk.Label(right, style="Dim.TLabel", wraplength=280, justify="left")
            self.conn[w].grid(sticky="ew", pady=(4, 0))
        self.login_btn = ttk.Button(right, style="Go.TButton", command=self.login)
        self.login_btn.grid(sticky="ew", pady=(4, 0))     # ukrywany dopiero w check(), inaczej nastepny przycisk zajmie jego wiersz
        self.upd_btn = ttk.Button(right, text="Włącz aktualizacje…", command=self.enable_updates)
        self.upd_btn.grid(sticky="ew", pady=(4, 0))
        two = self._pair(right)
        self.check_btn = ttk.Button(two, text="Sprawdź", command=self.check)
        self.check_btn.grid(row=0, column=0, sticky="ew", padx=(0, 4))
        self.demo_btn = ttk.Button(two, command=self.toggle_demo)
        self.demo_btn.grid(row=0, column=1, sticky="ew")
        self._mode()

    @staticmethod
    def _pair(parent):
        f = ttk.Frame(parent)
        f.grid(sticky="ew", pady=(4, 0))
        f.columnconfigure((0, 1), weight=1, uniform="p")
        return f

    # -------------------------------------------------------------- rozmowy
    def _refresh_list(self):
        self.saved = self.store.list()
        self.chat_list.delete(0, "end")
        for c in self.saved:
            self.chat_list.insert("end", ("[DEMO] " if c.get("demo") else "") + c["title"])
        for i, c in enumerate(self.saved):
            if c["id"] == self.chat["id"]:
                self.chat_list.selection_set(i)

    def _open(self, _=None):
        sel = self.chat_list.curselection()
        if not sel:
            return
        c = self.saved[sel[0]]
        if self.busy:
            self._refresh_list()
            return
        if c["id"] != self.chat["id"]:
            self._use_demo(bool(c.get("demo")))
            self.chat = c
            self._show_chat()

    def new_chat(self):
        if not self.busy:
            self.chat = self.store.new_chat(self.demo)
            self._refresh_list()
            self._show_chat()
            self.entry.focus_set()

    def _show_chat(self):
        self.view.configure(state="normal")
        self.view.delete("1.0", "end")
        self.view.configure(state="disabled")
        for m in self.chat["messages"]:
            self._append(m)
        self._show_tasks()
        self._show_shared()
        self._demo_look()

    def _append(self, m):
        at_end = self.view.yview()[1] > 0.98
        self.view.configure(state="normal")
        self.view.insert("end", "%s  %s\n" % (core.NAMES[m["who"]], m["time"][11:16]), m["who"])
        base = "sys" if m["who"] == core.SYSTEM else "text"
        for i, part in enumerate(re.split(r"\*\*(?=\S)(.+?)(?<=\S)\*\*", core.pretty(m["text"]).rstrip())):
            self.view.insert("end", part, "bold" if i % 2 and base == "text" else base)
        self.view.insert("end", "\n")
        self.view.configure(state="disabled")
        if at_end or m["who"] == core.USER:
            self.view.see("end")

    # -------------------------------------------------------------- wysylanie
    def _mode(self):
        m = self.mode.get()
        self.first_box.pack_forget()
        self.rounds_box.pack_forget()
        if m in ("Plan i praca", "Dyskusja"):
            self.first_box.pack(side="left", padx=(6, 0))
        if m == "Dyskusja":
            self.rounds_box.pack(side="left", padx=(6, 0))
        self.hint.configure(text=HINT[m])

    def _enter(self, e):
        if e.state & 1:                       # Shift+Enter = nowa linia
            return None
        self.send()
        return "break"

    def send(self):
        text = self.entry.get("1.0", "end").strip()
        if not text:
            return
        if self.busy:                         # wtracenie sie w trakcie rozmowy
            self.entry.delete("1.0", "end")
            self.session.interject(self.chat, text, self._put)
            return
        need = {"ChatGPT": [core.CHATGPT], "Claude": [core.CLAUDE]}.get(self.mode.get(), [core.CHATGPT, core.CLAUDE])
        missing = [core.NAMES[w] for w in need if not self.demo and self.ready.get(w) != "ok"]
        if missing:
            self.status.configure(text="Najpierw podłącz: %s (stan jest po prawej, na dole)." % " i ".join(missing))
            return
        self._settings()
        self.entry.delete("1.0", "end")
        self._run(self.session.send, self.chat, text, self.mode.get(), int(self.rounds.get()[0]),
                  core.CLAUDE if self.first.get().endswith("Claude") else core.CHATGPT)

    def work(self):
        if not self.busy and any(not t["done"] and not t["url"] for t in self.chat["tasks"]):
            private = "\n\nUwaga: w tej rozmowie są Twoje pliki z dysku. Wykonawca ich nie dostanie, ale sprawdź, czy plan nic z nich nie zdradza." if self.chat["context"]["attachments"] else ""
            if messagebox.askyesno("DUALCORE", "Zacząć pracę według tego planu? Zadania i kod będą publiczne na GitHubie, z Twojego konta. "
                                   "Nic nie trafi do głównej wersji." + private + "\n\n" + core.pretty(self.chat.get("brief", ""))[:2500]):
                self.store.settings["plan_seen"] = True
                self.store.save_settings()
                self._run(self.session.work, self.chat)

    def _put(self, kind, data):
        self.events.put((kind, data))

    def _run(self, job, *args):
        stop = self.session.begin()           # tutaj, nie w watku: STOP dziala od pierwszej chwili
        self._set_busy(True)

        def body():
            try:
                job(*args, on_event=self._put, stop=stop)
            except Exception as e:            # okno nie moze zostac zablokowane w stanie "pisze"
                self.events.put(("crash", "%s: %s" % (type(e).__name__, e)))
        self.worker = threading.Thread(target=body, daemon=True)
        self.worker.start()

    def stop(self):
        self.session.stop.set()
        self.status.configure(text="Zatrzymuję…")

    def _set_busy(self, on):
        self.busy = on
        for w in (self.new_btn, self.demo_btn, self.check_btn, self.work_btn, self.auto_box, self.repo_btn, self.files_btn, self.attach_btn, self.remove_btn, self.want_btn):
            w.configure(state="disabled" if on else "normal")
        self.send_btn.configure(text="Wtrąć się" if on else "Wyślij")
        self.stop_btn.configure(state="normal" if on else "disabled")
        if not on:
            self.status.configure(text="Dzisiaj: %d z %s odpowiedzi" % (self.store.used_today(), self.store.settings["daily_limit"]))

    def _poll(self):
        while True:
            try:
                kind, data = self.events.get_nowait()
            except queue.Empty:
                break
            if kind == "message":
                self._append(data)
            elif kind == "status":
                self.status.configure(text=data)
            elif kind == "context":
                self._show_shared()
            elif kind == "tasks":
                self._show_tasks()
            elif kind == "update":
                if data:
                    self._offer_restart(data)
            elif kind == "enabled":
                self._set_busy(False)
                self.status.configure(text=data or "Aktualizacje włączone.")
                self._look_for_update()
            elif kind == "repo":
                self._repo_loaded(*data)
            elif kind == "files":
                self._files_loaded(*data)
            elif kind == "conn":
                self._connection(*data)
            elif kind == "crash":
                self._append({"who": core.SYSTEM, "text": "Nieoczekiwany błąd: " + data, "time": " " * 16})
                self._set_busy(False)
            elif kind == "done":
                self._set_busy(False)
                self._refresh_list()
                self._show_tasks()
                self._show_shared()
        if not self.closing:
            self.after(60, self._poll)

    # -------------------------------------------------------------- zadania
    def _show_tasks(self):
        keep = self.task_list.curselection()
        self.task_list.delete(0, "end")
        for i, t in enumerate(self.chat["tasks"]):
            self.task_list.insert("end", ("✓ " if t["done"] else "• ") + t["title"] + ("  – " + t["state"] if t.get("state") else ""))
            self.task_list.itemconfigure(i, foreground=DIM if t["done"] else COLOR[t["who"]])
        if keep and keep[0] < len(self.chat["tasks"]):
            self.task_list.selection_set(keep[0])
        self._task_info()

    def _task(self):
        sel = self.task_list.curselection()
        return self.chat["tasks"][sel[0]] if sel and sel[0] < len(self.chat["tasks"]) else None

    def _task_info(self):
        t = self._task()
        if t:
            self.task_info.configure(text="%s: %s\nPliki: %s%s" % (core.NAMES[t["who"]], t["title"], t["files"] or "-", "\n" + t["url"] if t.get("url") else ""))
        else:
            self.task_info.configure(text="Kliknij zadanie, żeby zobaczyć szczegóły." if self.chat["tasks"]
                                     else "Lista pojawi się, gdy ustalą plan.")

    def toggle_task(self):
        t = self._task()
        if t and not self.busy:
            i = self.task_list.curselection()[0]
            t["done"] = not t["done"]
            self.store.save(self.chat)
            self._show_tasks()
            self.task_list.selection_set(i)
            self._task_info()

    # -------------------------------------------------------------- wspolny kontekst
    def _show_shared(self):
        ctx = self.chat["context"]
        self.shared.delete(0, "end")
        self.shared_keys = [("files", n) for n in ctx["files"]] + [("attachments", n) for n in ctx["attachments"]]
        for kind, n in self.shared_keys:
            self.shared.insert("end", ("Z dysku: " if kind == "attachments" else "") + n)
        snap = ctx["snap"]
        self.project.configure(text=("Repo wczytane (commit %s). " % snap["sha"][:7] if snap else "Repo niewczytane. ")
                               + "Udostępnione: %d z %d tys. znaków." % (core.shared_size(ctx) // 1000, core.MAX_SHARED // 1000))
        self.wanted = core.wanted_files(self.chat)
        if self.wanted and not self.busy:
            self.want_btn.configure(text="Pokaż im pliki, o które proszą (%d)" % len(self.wanted))
            self.want_btn.grid()
        else:
            self.want_btn.grid_remove()

    def load_repo(self):
        if self.busy:
            return
        chat, name, ref = self.chat, self.repo_name.get(), self.ref.get()
        self._set_busy(True)
        self.stop_btn.configure(state="disabled")
        self.status.configure(text="Wczytuję repo…")

        def body():
            try:
                self.events.put(("repo", (chat, self.session.repo.snapshot(name, ref), "")))
            except Exception as e:
                self.events.put(("repo", (chat, None, str(e))))
        threading.Thread(target=body, daemon=True).start()

    def _repo_loaded(self, chat, snap, error):
        self._set_busy(False)
        if error:
            self.status.configure(text=error)
            return
        old = chat["context"]["snap"]
        if not old or old["sha"] != snap["sha"]:
            chat["context"]["files"] = {}             # pliki zawsze z tego samego commita co lista
        chat["context"]["snap"] = snap
        self.store.settings.update(repo=snap["repo"], ref=snap["ref"])
        self.store.save_settings()
        self._show_shared()
        self.status.configure(text="Repo wczytane: %d plików. Agenci widzą nazwy, treść dopiero po udostępnieniu." % len(snap["paths"]))

    def _load_files(self, paths):
        chat, snap = self.chat, self.chat["context"]["snap"]
        if core.shared_size(chat["context"]) + sum(snap["paths"][p] for p in paths) > core.MAX_SHARED:
            self.status.configure(text="Za dużo naraz. Wybierz mniej plików albo usuń coś z listy.")
            return
        self._set_busy(True)
        self.stop_btn.configure(state="disabled")
        self.status.configure(text="Pobieram pliki z GitHuba…")

        def body():
            got, error = {}, ""
            try:
                for p in paths:
                    got[p] = self.session.repo.file(snap, p)
            except Exception as e:
                error = str(e)
            self.events.put(("files", (chat, got, error)))
        threading.Thread(target=body, daemon=True).start()

    def _files_loaded(self, chat, got, error):
        self._set_busy(False)
        chat["context"]["files"].update(got)
        if chat["messages"]:
            self.store.save(chat)
        self._show_shared()
        if error:
            self.status.configure(text=error)

    def share_wanted(self):
        if self.wanted and not self.busy:
            self._load_files(self.wanted)

    def pick_files(self):
        snap = self.chat["context"]["snap"]
        if self.busy or not snap:
            self.status.configure(text="Najpierw kliknij „Wczytaj repo”.")
            return
        win = tk.Toplevel(self, bg=PANEL, padx=12, pady=12)
        win.title("Pliki z repo")
        win.geometry("620x520")
        win.transient(self)
        ttk.Label(win, text="Wpisz fragment nazwy, zaznacz pliki (Ctrl lub Shift = kilka)").pack(anchor="w")
        query = tk.StringVar()
        box = ttk.Entry(win, textvariable=query)
        box.pack(fill="x", pady=6)
        lst = tk.Listbox(win, bg=FIELD, fg=TEXT, selectbackground=RED, selectmode="extended", relief="flat", highlightthickness=0, font=(FONT, 10))
        shown = []

        def fill(*_):
            shown[:] = [p for p in sorted(snap["paths"]) if query.get().lower() in p.lower()]
            lst.delete(0, "end")
            lst.insert("end", *shown)

        def take():
            chosen = [shown[i] for i in lst.curselection()]
            win.destroy()
            if chosen:
                self._load_files(chosen)
        query.trace_add("write", fill)
        ttk.Button(win, text="Udostępnij zaznaczone obu agentom", style="Go.TButton", command=take).pack(side="bottom", fill="x", pady=(8, 0))
        lst.pack(fill="both", expand=True)
        fill()
        box.focus_set()
        win.grab_set()

    def attach(self):
        if self.busy:
            return
        names = filedialog.askopenfilenames(title="Pliki tekstowe do pokazania ChatGPT i Claude")
        got = {}
        for f in names:
            p = Path(f)
            try:
                if p.name.lower().endswith(SECRET_NAMES):
                    raise CallError("Ten plik wygląda na hasła lub klucze, więc go nie dołączam: " + p.name)
                if p.stat().st_size > MAX_FILE:
                    raise CallError("Plik jest za duży: " + p.name)
                text = decode(p.read_bytes(), p.name)
                if "PRIVATE KEY-----" in text:
                    raise CallError("W pliku jest klucz prywatny, więc go nie dołączam: " + p.name)
                got[p.name] = text
            except (CallError, OSError) as e:
                messagebox.showwarning("DUALCORE", str(e))
        if got and core.shared_size(self.chat["context"]) + sum(map(len, got.values())) > core.MAX_SHARED:
            messagebox.showwarning("DUALCORE", "Za dużo naraz. Wybierz mniejsze pliki.")
        elif got and messagebox.askyesno("DUALCORE", "Pokazać ChatGPT (OpenAI) i Claude (Anthropic) treść tych plików?\n\n" + "\n".join(got)):
            self.chat["context"]["attachments"].update(got)
            if self.chat["messages"]:
                self.store.save(self.chat)
            self._show_shared()

    def remove_shared(self):
        sel = self.shared.curselection()
        if sel and not self.busy:
            kind, name = self.shared_keys[sel[0]]
            self.chat["context"][kind].pop(name, None)
            if self.chat["messages"]:
                self.store.save(self.chat)
            self._show_shared()

    # -------------------------------------------------------------- ustawienia
    def _auto(self):
        if self.auto.get() and not messagebox.askyesno("DUALCORE", AUTO_INFO):
            self.auto.set(False)
        self._settings()

    def _settings(self):
        s = self.store.settings
        s["auto"] = bool(self.auto.get())
        s["repo"] = re.sub(r"^https://github\.com/|\.git$|/$", "", self.repo_name.get().strip())
        s["ref"] = self.ref.get().strip() or "HEAD"
        try:
            s["daily_limit"] = max(1, min(500, int(self.limit.get())))
        except ValueError:
            pass
        self.limit.set(str(s["daily_limit"]))
        self.store.save_settings()

    def _offer_restart(self, version):
        self.new_btn.master.children.get("upd") or ttk.Button(self.new_btn.master, name="upd", style="Go.TButton", text="Jest wersja %s – uruchom ponownie" % version,
                                                              command=self.restart).grid(sticky="ew", pady=(8, 0))

    def restart(self):
        if self.busy:
            self.status.configure(text="Najpierw poczekaj na koniec albo kliknij STOP.")
            return
        self.restarting = True
        self._close()

    def check(self):
        self.ready = {}
        self._login_look()
        for w in self.conn:
            if self.demo:
                self.conn[w].configure(text="○ %s: tryb demo" % core.NAMES[w])
            else:
                self.conn[w].configure(text="… %s: sprawdzam, czy Windows odcina go od Twoich plików" % core.NAMES[w])
        if not self.demo:                         # po kolei: obaj korzystaja z tego samego pudelka
            def body():
                for w in self.conn:
                    try:
                        result = self.real[w].diagnose()
                    except Exception as e:                # okno nie moze wiecznie pokazywac „sprawdzam”
                        result = ("blad", "%s: %s" % (type(e).__name__, e))
                    self.events.put(("conn", (w,) + result))
            threading.Thread(target=body, daemon=True).start()

    def _connection(self, who, state, text):
        if self.demo:
            return
        self.ready[who] = state
        if len(self.ready) == 2:                  # okno, watki i kontrola agentow dzialaja: ta wersja jest dobra
            updater.confirm()
        p = self.real[who]
        self.conn[who].configure(text={
            "ok": "● %s: gotowy, odcięty od Twoich plików" % core.NAMES[who],
            "brak": "○ %s: brak programu. Wpisz w terminalu:\n%s" % (core.NAMES[who], p.install),
            "niezalogowany": "○ %s: niezalogowany." % core.NAMES[who],
            "zgoda": "○ %s: czeka na Twoją zgodę." % core.NAMES[who],
            "izolacja": "✗ %s: zablokowany. %s" % (core.NAMES[who], text[:200]),
        }.get(state, "○ %s: %s" % (core.NAMES[who], text[:200])))
        self._login_look()

    def _login_look(self):
        self.to_login = next((w for w in self.conn if self.ready.get(w) in ("niezalogowany", "zgoda")), None)
        if self.to_login and not self.demo:
            self.login_btn.configure(text=("Pozwól: " if self.ready[self.to_login] == "zgoda" else "Zaloguj: ") + core.NAMES[self.to_login])
            self.login_btn.grid()
        else:
            self.login_btn.grid_remove()

    def login(self):
        if self.ready[self.to_login] == "zgoda":
            if messagebox.askyesno("DUALCORE", CODEX_INFO):
                self.store.settings["codex_ok"] = self.real[core.CHATGPT].box.consent = True
                self.store.save_settings()
                self.check()
            return
        try:
            cmd, env = self.real[self.to_login].login_command()
            subprocess.Popen(cmd, env=env, cwd=str(self.store.root), creationflags=subprocess.CREATE_NEW_CONSOLE if WINDOWS else 0)
            self.status.configure(text="Zaloguj się w nowym oknie, a potem kliknij „Sprawdź”.")
        except (CallError, OSError) as e:
            self.status.configure(text=str(e))

    # -------------------------------------------------------------- aktualizacje
    def _look_for_update(self):
        key = updater.public_key(self.store.root)
        if key:
            self.upd_btn.grid_remove()
            threading.Thread(target=lambda: self.events.put(("update", updater.update(key))), daemon=True).start()

    def enable_updates(self):
        if self.busy or not messagebox.askyesno("DUALCORE", "Włączyć automatyczne aktualizacje?\n\nProgram utworzy klucz i chronione miejsce w Twoim repo na GitHubie "
                                                "(potrzebne GitHub CLI i zalogowanie). Potem każdą nową wersję zatwierdzasz raz na GitHubie, a laptop zainstaluje ją sam."):
            return
        self._set_busy(True)
        self.stop_btn.configure(state="disabled")
        self.status.configure(text="Tworzę klucz aktualizacji…")

        def body():
            try:
                updater.enable(self.store.root, self.session.writer)
                self.events.put(("enabled", ""))
            except Exception as e:
                self.events.put(("enabled", str(e)))
        threading.Thread(target=body, daemon=True).start()

    def _use_demo(self, on):
        self.demo = on
        self.session.providers = self.fake if on else self.real

    def _demo_look(self):
        if self.demo:
            self.banner.grid(row=0, column=0, columnspan=2, sticky="ew", pady=(0, 8))
        else:
            self.banner.grid_forget()
        self.demo_btn.configure(text="Zamknij demo" if self.demo else "Tryb demo")
        self.check()

    def toggle_demo(self):
        self._use_demo(not self.demo)
        self.new_chat()

    def export(self):
        if not self.chat["messages"]:
            return
        f = filedialog.asksaveasfilename(defaultextension=".md", initialfile="dualcore-" + self.chat["id"] + ".md",
                                         filetypes=[("Tekst Markdown", "*.md")])
        if f:
            try:
                with open(f, "w", encoding="utf-8") as h:
                    h.write(core.to_markdown(self.chat))
            except OSError as e:
                messagebox.showerror("DUALCORE", "Nie udało się zapisać: %s" % e)

    def _close(self):
        self.closing = True
        updater.confirm()                         # normalne zamkniecie to nie awaria
        self.session.stop.set()
        w = getattr(self, "worker", None)
        if w:
            w.join(8)                         # czekamy, az proces CLI zostanie zamkniety
        self.destroy()


def main():
    if WINDOWS:                                   # wlasna ikona na pasku zadan zamiast ikony Pythona
        import ctypes
        ctypes.windll.shell32.SetCurrentProcessExplicitAppUserModelID("SonicSystems.DualCore")
    store = core.Store()
    lock = core.FileLock(store.root / "okno.lock")
    if not lock.acquire(3):
        root = tk.Tk()
        root.withdraw()
        messagebox.showinfo("DUALCORE", "DUALCORE jest już otwarty.")
        return
    app = App(store, demo="--demo" in sys.argv)
    app.mainloop()
    lock.release()
    if getattr(app, "restarting", False):
        subprocess.Popen([sys.executable, str(Path(__file__).with_name("start.py"))] + sys.argv[1:])


if __name__ == "__main__":
    main()
