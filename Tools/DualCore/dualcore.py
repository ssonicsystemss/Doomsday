"""DUALCORE - okno komunikatora (Tkinter). Uruchom: START_DUALCORE.bat albo python dualcore.py [--demo]"""
import queue
import sys
import threading

try:
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
except ImportError:
    sys.exit("Brakuje Tkinter. Na Windows zainstaluj Pythona z python.org (opcja tcl/tk zaznaczona).")

import core

BG, PANEL, FIELD, LINE = "#101114", "#17191d", "#1f2227", "#2c3037"
TEXT, DIM, RED = "#e8e9ec", "#8d939e", "#e5484d"
COLOR = {core.USER: "#e8e9ec", core.CHATGPT: "#4cc38a", core.CLAUDE: "#f0a35e", core.SYSTEM: "#8d939e"}
FONT = "Segoe UI" if core.WINDOWS else "DejaVu Sans"
HINT = {"Podział pracy": "Napisz, co chcesz zrobić we wtyczce. Agenci ustalą, kto co robi.",
        "Dyskusja": "Agenci odpowiadają sobie na zmianę.",
        "Obaj": "Każdy odpowiada osobno i nie widzi odpowiedzi drugiego.",
        "ChatGPT": "Odpowiada tylko ChatGPT / Codex.", "Claude": "Odpowiada tylko Claude."}


class App(tk.Tk):
    def __init__(self, store=None, providers=None, demo=False):
        super().__init__()
        self.store = store or core.Store()
        self.demo = demo
        self.real = providers or {core.CHATGPT: core.Codex(), core.CLAUDE: core.ClaudeCode()}
        self.fake = {w: core.Demo(w) for w in (core.CHATGPT, core.CLAUDE)}
        self.session = core.Session(self.store, self.fake if demo else self.real)
        self.events, self.busy, self.closing = queue.Queue(), False, False
        self.chat = self.store.new_chat(demo)
        self.title("DUALCORE")
        self.geometry("1180x740")
        self.minsize(960, 600)
        self.configure(bg=BG)
        self._style()
        self._build()
        self._refresh_list()
        self._show_chat()
        self.protocol("WM_DELETE_WINDOW", self._close)
        self.after(60, self._poll)
        self.after(200, self.check)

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
        for w in ("TCombobox", "TSpinbox"):
            s.configure(w, fieldbackground=FIELD, background=FIELD, foreground=TEXT, arrowcolor=TEXT, padding=4)
            s.map(w, fieldbackground=[("readonly", FIELD)], foreground=[("readonly", TEXT)])
        s.configure("TCheckbutton", background=PANEL)
        s.map("TCheckbutton", background=[("active", PANEL)])
        s.configure("TSeparator", background=LINE)
        s.map("Vertical.TScrollbar", background=[("disabled", PANEL), ("active", LINE)], arrowcolor=[("disabled", PANEL)])
        s.configure("Vertical.TScrollbar", background=FIELD, troughcolor=PANEL, arrowcolor=DIM)
        for k, v in (("background", FIELD), ("foreground", TEXT), ("selectBackground", RED)):
            self.option_add("*TCombobox*Listbox." + k, v)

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
        ttk.Label(left, text="DUALCORE", font=(FONT, 15, "bold")).grid(sticky="w")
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

        # prawy panel: zadania + polaczenia
        right = ttk.Frame(self, padding=12, width=300)
        right.grid(row=0, column=2, sticky="ns")
        right.grid_propagate(False)
        right.columnconfigure(0, weight=1)
        right.rowconfigure(1, weight=1)
        ttk.Label(right, text="Kto co robi", style="Head.TLabel").grid(sticky="w")
        self.task_list = self._listbox(right)
        self.task_list.grid(row=1, sticky="nsew", pady=6)
        self.task_list.bind("<<ListboxSelect>>", lambda e: self._task_info())
        self.task_info = ttk.Label(right, style="Dim.TLabel", wraplength=270, justify="left")
        self.task_info.grid(sticky="ew")
        ttk.Button(right, text="Kopiuj zlecenie", command=self.copy_task).grid(sticky="ew", pady=(6, 4))
        ttk.Button(right, text="Zrobione / cofnij", command=self.toggle_task).grid(sticky="ew")
        ttk.Separator(right).grid(sticky="ew", pady=12)
        ttk.Label(right, text="Projekt", style="Head.TLabel").grid(sticky="w")
        self.project = ttk.Label(right, style="Dim.TLabel", wraplength=270)
        self.project.grid(sticky="ew", pady=(2, 4))
        self.pick_btn = ttk.Button(right, text="Wybierz folder…", command=self.pick)
        self.pick_btn.grid(sticky="ew")
        self.read = tk.BooleanVar(value=self.store.settings["read_project"])
        self.read_box = ttk.Checkbutton(right, text="Agenci mogą czytać pliki", variable=self.read, command=self._settings)
        self.read_box.grid(sticky="w", pady=(6, 0))
        lim = ttk.Frame(right)
        lim.grid(sticky="ew", pady=(8, 0))
        ttk.Label(lim, text="Limit odpowiedzi na dzień", style="Dim.TLabel").pack(side="left")
        self.limit = tk.StringVar(value=str(self.store.settings["daily_limit"]))
        self.limit_box = ttk.Spinbox(lim, from_=1, to=500, width=5, textvariable=self.limit, command=self._settings)
        self.limit_box.pack(side="right")
        self.limit_box.bind("<FocusOut>", lambda e: self._settings())
        ttk.Separator(right).grid(sticky="ew", pady=12)
        ttk.Label(right, text="Połączenia", style="Head.TLabel").grid(sticky="w")
        self.conn = {}
        for w in (core.CHATGPT, core.CLAUDE):
            self.conn[w] = ttk.Label(right, style="Dim.TLabel", wraplength=270, justify="left")
            self.conn[w].grid(sticky="ew", pady=(3, 0))
        ttk.Button(right, text="Sprawdź ponownie", command=self.check).grid(sticky="ew", pady=(8, 4))
        self.demo_btn = ttk.Button(right, command=self.toggle_demo)
        self.demo_btn.grid(sticky="ew")
        ttk.Label(right, style="Dim.TLabel", wraplength=270, justify="left",
                  text="To osobne sesje Codex CLI i Claude Code. Nie widzą Twoich czatów w ChatGPT i claude.ai.").grid(sticky="ew", pady=(10, 0))
        self._mode()
        self._project_label()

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
        self._demo_look()

    def _append(self, m):
        at_end = self.view.yview()[1] > 0.98
        self.view.configure(state="normal")
        self.view.insert("end", "%s  %s\n" % (core.NAMES[m["who"]], m["time"][11:16]), m["who"])
        self.view.insert("end", core.pretty(m["text"]).rstrip() + "\n", "sys" if m["who"] == core.SYSTEM else ())
        self.view.configure(state="disabled")
        if at_end or m["who"] == core.USER:
            self.view.see("end")

    # -------------------------------------------------------------- wysylanie
    def _mode(self):
        m = self.mode.get()
        self.first_box.pack_forget()
        self.rounds_box.pack_forget()
        if m in ("Podział pracy", "Dyskusja"):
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
        if not text or self.busy:
            return
        self._settings()
        self.entry.delete("1.0", "end")
        self._set_busy(True)
        args = (self.chat, text, self.mode.get(), int(self.rounds.get()[0]),
                core.CLAUDE if self.first.get().endswith("Claude") else core.CHATGPT)

        def work():
            try:
                self.session.send(*args, on_event=lambda k, d: self.events.put((k, d)))
            except Exception as e:            # okno nie moze zostac zablokowane w stanie "pisze"
                self.events.put(("crash", "%s: %s" % (type(e).__name__, e)))
        self.worker = threading.Thread(target=work, daemon=True)
        self.worker.start()

    def stop(self):
        self.session.stop.set()
        self.status.configure(text="Zatrzymuję…")

    def _set_busy(self, on):
        self.busy = on
        for w in (self.send_btn, self.new_btn, self.demo_btn, self.pick_btn, self.read_box):
            w.configure(state="disabled" if on else "normal")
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
                self.status.configure(text=core.NAMES[data] + " pisze…")
            elif kind == "conn":
                self._connection(*data)
            elif kind == "crash":
                self._append({"who": core.SYSTEM, "text": "Nieoczekiwany błąd: " + data, "time": " " * 16})
                self._set_busy(False)
            elif kind == "done":
                self._set_busy(False)
                self._refresh_list()
                self._show_tasks()
        if not self.closing:
            self.after(60, self._poll)

    # -------------------------------------------------------------- zadania
    def _show_tasks(self):
        self.task_list.delete(0, "end")
        for i, t in enumerate(self.chat["tasks"]):
            self.task_list.insert("end", ("✓ " if t["done"] else "• ") + t["title"])
            self.task_list.itemconfigure(i, foreground=DIM if t["done"] else COLOR[t["who"]])
        self._task_info()

    def _task(self):
        sel = self.task_list.curselection()
        return self.chat["tasks"][sel[0]] if sel and sel[0] < len(self.chat["tasks"]) else None

    def _task_info(self):
        t = self._task()
        if t:
            self.task_info.configure(text="%s\n%s\nPliki: %s" % (core.NAMES[t["who"]], t["title"], t["files"] or "-"))
        else:
            self.task_info.configure(text="Kliknij zadanie, żeby zobaczyć szczegóły." if self.chat["tasks"]
                                     else "Lista pojawi się po „Podziale pracy”.")

    def copy_task(self):
        t = self._task()
        if t:
            topic = next((m["text"] for m in reversed(self.chat["messages"]) if m["who"] == core.USER), "")
            self.clipboard_clear()
            self.clipboard_append(core.task_order(t, topic))
            self.task_info.configure(text="Skopiowano. Wklej w: " + ("Claude Code" if t["who"] == core.CLAUDE else "Codex"))

    def toggle_task(self):
        t = self._task()
        if t and not self.busy:
            i = self.task_list.curselection()[0]
            t["done"] = not t["done"]
            self.store.save(self.chat)
            self._show_tasks()
            self.task_list.selection_set(i)
            self._task_info()

    # -------------------------------------------------------------- ustawienia
    def _settings(self):
        s = self.store.settings
        s["read_project"] = bool(self.read.get() and s["project"])
        self.read.set(s["read_project"])
        try:
            s["daily_limit"] = max(1, min(500, int(self.limit.get())))
        except ValueError:
            pass
        self.limit.set(str(s["daily_limit"]))
        self.store.save_settings()
        self._project_label()

    def _project_label(self):
        self.project.configure(text=self.store.settings["project"] or "Nie wybrano folderu.")

    def pick(self):
        d = filedialog.askdirectory(title="Folder projektu, np. Doomsday")
        if d:
            self.store.settings["project"] = d
            self._settings()

    def check(self):
        if self.demo:
            for w in self.conn:
                self.conn[w].configure(text="○ %s: tryb demo" % core.NAMES[w])
            return
        for w in self.conn:
            self.conn[w].configure(text="… %s: sprawdzam" % core.NAMES[w])
            threading.Thread(target=lambda w=w: self.events.put(("conn", (w,) + self.real[w].diagnose())), daemon=True).start()

    def _connection(self, who, ok, text):
        if self.demo:
            return
        p = self.real[who]
        if ok:
            line = "● %s: gotowe (%s)" % (core.NAMES[who], text)
        elif text.startswith("Nie znaleziono"):
            line = "○ %s: brak programu.\nWpisz w terminalu: %s" % (core.NAMES[who], p.install)
        elif text[:1].isdigit() or text.startswith(p.exe_name):
            line = "○ %s: niezalogowany.\nWpisz w terminalu: %s" % (core.NAMES[who], p.login)
        else:
            line = "○ %s: %s" % (core.NAMES[who], text)
        self.conn[who].configure(text=line)

    def _use_demo(self, on):
        self.demo = on
        self.session.providers = self.fake if on else self.real

    def _demo_look(self):
        if self.demo:
            self.banner.grid(row=0, column=0, columnspan=2, sticky="ew", pady=(0, 8))
        else:
            self.banner.grid_forget()
        self.demo_btn.configure(text="Wyłącz tryb demo" if self.demo else "Tryb demo")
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
        self.session.stop.set()
        w = getattr(self, "worker", None)
        if w:
            w.join(8)                         # czekamy, az proces CLI zostanie zamkniety
        self.destroy()


if __name__ == "__main__":
    App(demo="--demo" in sys.argv).mainloop()
