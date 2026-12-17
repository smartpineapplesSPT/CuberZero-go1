#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""CuberZ go1 — рабочий стол (Tk).

Система уже установлена: установщика здесь нет.
Экран входа -> рабочий стол с окнами, меню «Пуск» и набором приложений.
Состояние (пользователи, обои, файлы) хранится в /root/.cuberz/state.json
"""
import os
import sys
import json
import time
import random
import traceback

import tkinter as tk
from tkinter import messagebox

STATE_DIR = "/root/.cuberz"
STATE_FILE = os.path.join(STATE_DIR, "state.json")

COL = {"g": "#c0c0c0", "gl": "#dfdfdf", "navy": "#000080", "teal": "#008080",
       "white": "#ffffff", "black": "#000000", "red": "#c00000"}
F = "DejaVu Sans"
FONT = (F, 10)
FONTB = (F, 10, "bold")
FONTS = (F, 9)
FONTL = (F, 14, "bold")
FONTT = (F, 24, "bold")
MONO = ("DejaVu Sans Mono", 10)

DEFAULT_STATE = {
    "users": [{"name": "Администратор", "role": "admin", "pass": "", "use_pass": False}],
    "guest": True,
    "wall": "#008080",
    "installed_apps": [],
    "files": {
        "/home/user/Добро пожаловать.txt":
            "Добро пожаловать в CuberZ go1!\n\n"
            "Это виртуальная файловая система рабочего стола.\n"
            "Откройте «Блокнот», чтобы редактировать файлы.\n",
        "/home/user/hello.py": "print('Привет из CuberZ go1!')\n",
    },
}

STATE = {}


def save_state():
    try:
        os.makedirs(STATE_DIR, exist_ok=True)
        with open(STATE_FILE, "w", encoding="utf-8") as fh:
            json.dump(STATE, fh, ensure_ascii=False, indent=1)
    except Exception:
        pass


def load_state():
    global STATE
    STATE = json.loads(json.dumps(DEFAULT_STATE))
    try:
        with open(STATE_FILE, encoding="utf-8") as fh:
            data = json.load(fh)
        if isinstance(data, dict):
            for k in ("users", "guest", "wall", "installed_apps", "files"):
                if k in data:
                    STATE[k] = data[k]
    except Exception:
        pass


def mkbtn(parent, text, cmd, **kw):
    b = tk.Button(parent, text=text, command=cmd, bg=COL["g"], fg="#000", font=FONT,
                  relief="raised", bd=2, activebackground="#d8d8d8", padx=8, pady=3,
                  cursor="hand2")
    b.configure(**kw)
    return b


def _read(path, default=""):
    try:
        with open(path, encoding="utf-8", errors="replace") as fh:
            return fh.read()
    except Exception:
        return default


class CuberZ(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("CuberZ go1")
        self.geometry("1280x800")
        self.configure(bg="#000000")
        self.protocol("WM_DELETE_WINDOW", lambda: None)
        self.W, self.H = 1280, 800
        self.screen = None
        self.cur_user = None
        self.windows = []          # [{"win": Toplevel, "title": str, "icon": str, "min": bool, "btn": Button}]
        self.win_count = 0
        self.menu_win = None
        self.login_sel = 0
        self.login_pwd = tk.StringVar()
        self.taskbar = None
        self.task_buttons = None
        self.clock_lbl = None
        self.desktop_frame = None
        self._clock()

    # ------------------------------------------------------------ утилиты
    def _clock(self):
        if self.clock_lbl is not None:
            try:
                self.clock_lbl.config(text=time.strftime("%H:%M"))
            except Exception:
                pass
        self.after(5000, self._clock)

    def clear(self):
        for w in list(self.windows):
            try:
                w["win"].destroy()
            except Exception:
                pass
        self.windows = []
        if self.menu_win is not None:
            try:
                self.menu_win.destroy()
            except Exception:
                pass
            self.menu_win = None
        for ch in self.winfo_children():
            if isinstance(ch, tk.Toplevel):
                try:
                    ch.destroy()
                except Exception:
                    pass
        if self.screen is not None:
            try:
                self.screen.destroy()
            except Exception:
                pass
            self.screen = None
        self.taskbar = None
        self.task_buttons = None
        self.clock_lbl = None

    # ------------------------------------------------------------ загрузка
    def show_boot(self, then):
        self.clear()
        f = tk.Frame(self, bg="#000000")
        f.pack(fill="both", expand=True)
        self.screen = f
        tk.Label(f, text="CuberZ go1", font=FONTT, fg="#00c8c8", bg="#000000").pack(pady=(260, 6))
        tk.Label(f, text="CuberZ.corp", font=FONT, fg="#888888", bg="#000000").pack()
        bar = tk.Canvas(f, width=360, height=16, bg="#202020", highlightthickness=1,
                        highlightbackground="#444444")
        bar.pack(pady=24)
        msg = tk.Label(f, text="Загрузка…", font=FONTS, fg="#aaaaaa", bg="#000000")
        msg.pack()

        def step(p):
            try:
                bar.delete("all")
                bar.create_rectangle(0, 0, int(360 * p / 100), 16, fill="#00a8a8", width=0)
                msg.config(text="Загрузка… %d%%" % p)
                if p >= 100:
                    self.after(250, then)
                else:
                    self.after(35, lambda: step(p + 12))
            except Exception:
                pass

        step(0)

    # ------------------------------------------------------------ вход
    def show_login(self):
        self.clear()
        f = tk.Frame(self, bg="#005858")
        f.pack(fill="both", expand=True)
        self.screen = f
        box = tk.Frame(f, bg=COL["g"], bd=2, relief="raised")
        box.place(relx=0.5, rely=0.5, anchor="center", width=480)
        tb = tk.Frame(box, bg=COL["navy"])
        tb.pack(fill="x")
        tk.Label(tb, text=" CuberZ go1 — вход в систему", bg=COL["navy"], fg="#fff",
                 font=FONTB).pack(side="left", pady=2)
        inner = tk.Frame(box, bg=COL["g"])
        inner.pack(fill="both", padx=14, pady=12)

        cards = tk.Frame(inner, bg=COL["g"])
        cards.pack(fill="x")
        self.login_cards = []

        def make_card(idx, name, role, guest=False):
            c = tk.Frame(cards, bg=COL["gl"], bd=1, relief="raised", padx=10, pady=8)
            c.pack(side="left", padx=6)
            c._idx = idx
            ic = tk.Canvas(c, width=44, height=44, bg=COL["gl"], highlightthickness=0)
            ic.pack()
            ic.create_oval(8, 4, 36, 30, fill="#e0a070", outline="#000")
            ic.create_arc(0, 24, 44, 70, start=0, extent=180, fill="#008080", outline="#000")
            tk.Label(c, text=name, bg=COL["gl"], font=FONTB).pack()
            tk.Label(c, text=role, bg=COL["gl"], font=FONTS, fg="#444").pack()
            c.bind("<Button-1>", lambda e, i=idx: self._login_pick(i))
            for wd in c.winfo_children():
                wd.bind("<Button-1>", lambda e, i=idx: self._login_pick(i))
            self.login_cards.append(c)

        for i, u in enumerate(STATE.get("users", [])):
            make_card(i, u.get("name", "?"), {"admin": "Администратор", "user": "Пользователь"}
                      .get(u.get("role", "user"), "Пользователь"))
        if STATE.get("guest", True):
            make_card(99, "Гость", "Гостевой вход")

        self.login_pwdrow = tk.Frame(inner, bg=COL["g"])
        self.login_pwdrow.pack(fill="x", pady=10)
        btns = tk.Frame(inner, bg=COL["g"])
        btns.pack(fill="x")
        mkbtn(btns, "Выключить", self.power_off).pack(side="left")
        mkbtn(btns, "Войти", self._login_go).pack(side="right")
        self._login_pick(0)

    def _login_pick(self, idx):
        self.login_sel = idx
        for c in self.login_cards:
            bg = "#ffffff" if c._idx == idx else COL["gl"]
            c.config(bg=bg)
            for wd in c.winfo_children():
                if isinstance(wd, tk.Label) or isinstance(wd, tk.Canvas):
                    wd.config(bg=bg)
        for ch in self.login_pwdrow.winfo_children():
            ch.destroy()
        users = STATE.get("users", [])
        if idx == 99 or idx >= len(users):
            tk.Label(self.login_pwdrow, text="Гостевой вход: ограниченные права.",
                     bg=COL["g"], font=FONTS).pack(anchor="w")
            return
        u = users[idx]
        if u.get("use_pass"):
            tk.Label(self.login_pwdrow, text="Пароль:", bg=COL["g"], font=FONT).pack(side="left")
            e = tk.Entry(self.login_pwdrow, show="*", font=FONT, textvariable=self.login_pwd)
            e.pack(side="left", padx=6)
            e.focus_set()
            e.bind("<Return>", lambda ev: self._login_go())
        else:
            tk.Label(self.login_pwdrow, text="Пароль не требуется.", bg=COL["g"],
                     font=FONTS).pack(anchor="w")

    def _login_go(self):
        idx = self.login_sel
        users = STATE.get("users", [])
        if idx == 99 or idx >= len(users):
            self.cur_user = {"name": "Гость", "role": "guest"}
            self.show_desktop()
            return
        u = users[idx]
        if u.get("use_pass") and self.login_pwd.get() != u.get("pass", ""):
            messagebox.showerror("CuberZ", "Неверный пароль.")
            return
        self.cur_user = {"name": u.get("name", "?"), "role": u.get("role", "user")}
        self.show_desktop()

    def logoff(self):
        self.cur_user = None
        self.show_login()

    # ------------------------------------------------------------ выключение
    def power_off(self):
        self.clear()
        f = tk.Frame(self, bg="#000000")
        f.pack(fill="both", expand=True)
        self.screen = f
        tk.Label(f, text="CuberZ go1", font=(F, 42, "bold"), fg="#ffffff", bg="#000000").pack(pady=(260, 4))
        tk.Label(f, text="Завершение работы…\nТеперь компьютер можно выключить.",
                 font=(F, 13), fg="#00c8c8", bg="#000000", justify="center").pack()
        mkbtn(f, "Включить снова", lambda: self.show_boot(self.show_login)).pack(pady=20)

    # ------------------------------------------------------------ рабочий стол
    def show_desktop(self):
        self.clear()
        wall = STATE.get("wall", "#008080")
        f = tk.Frame(self, bg=wall)
        f.pack(fill="both", expand=True)
        self.screen = f
        self.desktop_frame = f

        # значки рабочего стола
        icons = [
            ("computer", "Компьютер", "computer"),
            ("files", "Файлы", "files"),
            ("terminal", "Терминал", "terminal"),
            ("browser", "Браузер", "browser"),
            ("code", "Код", "code"),
            ("notepad", "Блокнот", "notepad"),
            ("calc", "Калькулятор", "calc"),
            ("snake", "Змейка", "snake"),
            ("settings", "Настройки", "settings"),
            ("about", "О системе", "about"),
        ]
        for i, (icon, label, app) in enumerate(icons):
            self._desk_icon(f, icon, label, app, i)

        # панель задач
        self.taskbar = tk.Frame(f, bg=COL["g"], bd=2, relief="raised", height=34)
        self.taskbar.pack(side="bottom", fill="x")
        self.taskbar.pack_propagate(False)
        mkbtn(self.taskbar, "Пуск", self.toggle_menu).pack(side="left", padx=2, pady=2)
        self.task_buttons = tk.Frame(self.taskbar, bg=COL["g"])
        self.task_buttons.pack(side="left", fill="both", expand=True)
        self.clock_lbl = tk.Label(self.taskbar, text=time.strftime("%H:%M"), bg=COL["g"],
                                  font=FONTB, width=6)
        self.clock_lbl.pack(side="right", padx=6)
        tk.Label(self.taskbar, text="CuberZ go1", bg=COL["g"], font=FONTS, fg="#333").pack(side="right", padx=8)

    def _desk_icon(self, parent, icon, label, app, idx):
        c = tk.Frame(parent, bg=self.desktop_frame.cget("bg"), width=90, height=84)
        c.place(x=16 + (idx % 6) * 96, y=16 + (idx // 6) * 96)
        cv = tk.Canvas(c, width=40, height=40, bg=c.cget("bg"), highlightthickness=0)
        cv.pack()
        self._draw_icon(cv, icon)
        lbl = tk.Label(c, text=label, bg=c.cget("bg"), fg="#ffffff", font=FONTS, wraplength=88,
                       justify="center")
        lbl.pack()
        for w in (c, cv, lbl):
            w.bind("<Double-Button-1>", lambda e, a=app: self.open_app(a))

    def _draw_icon(self, cv, name):
        # простые фигуры вместо картинок
        if name == "computer":
            cv.create_rectangle(4, 8, 36, 28, fill="#c0c0c0", outline="#000")
            cv.create_rectangle(8, 11, 32, 24, fill="#000080", outline="")
            cv.create_rectangle(12, 30, 28, 33, fill="#808080", outline="#000")
        elif name == "files":
            cv.create_polygon(4, 10, 18, 10, 22, 14, 36, 14, 36, 32, 4, 32, fill="#e8c000", outline="#000")
        elif name == "terminal":
            cv.create_rectangle(3, 6, 37, 34, fill="#000000", outline="#000")
            cv.create_text(9, 14, text=">_", fill="#00ff00", font=("DejaVu Sans Mono", 9, "bold"), anchor="w")
        elif name == "browser":
            cv.create_oval(4, 4, 36, 36, fill="#3a7bd5", outline="#000")
            cv.create_arc(10, 4, 30, 36, start=90, extent=180, style="arc", outline="#fff")
            cv.create_line(4, 20, 36, 20, fill="#fff")
        elif name == "code":
            cv.create_rectangle(3, 5, 37, 35, fill="#1e1e1e", outline="#000")
            cv.create_text(8, 12, text="{ }", fill="#e8c000", font=("DejaVu Sans Mono", 9, "bold"), anchor="w")
            cv.create_line(8, 22, 30, 22, fill="#7ec8e3")
            cv.create_line(8, 28, 24, 28, fill="#7ec8e3")
        elif name == "notepad":
            cv.create_rectangle(6, 4, 34, 36, fill="#ffffff", outline="#000")
            for y in (12, 18, 24, 30):
                cv.create_line(10, y, 30, y, fill="#000080")
        elif name == "calc":
            cv.create_rectangle(6, 4, 34, 36, fill="#808080", outline="#000")
            cv.create_rectangle(9, 7, 31, 15, fill="#a8ffa8", outline="#000")
            for yy in (20, 27):
                for xx in (11, 18, 25):
                    cv.create_rectangle(xx, yy, xx + 4, yy + 4, fill="#e0e0e0", outline="")
        elif name == "snake":
            cv.create_rectangle(4, 4, 36, 36, fill="#102010", outline="#000")
            cv.create_rectangle(8, 20, 12, 24, fill="#00c000", outline="")
            cv.create_rectangle(12, 20, 16, 24, fill="#00c000", outline="")
            cv.create_rectangle(16, 20, 20, 24, fill="#00c000", outline="")
            cv.create_oval(28, 10, 33, 15, fill="#ff4040", outline="")
        elif name == "settings":
            cv.create_oval(8, 8, 32, 32, fill="#909090", outline="#000")
            cv.create_oval(15, 15, 25, 25, fill="#c0c0c0", outline="#000")
        elif name == "about":
            cv.create_oval(4, 4, 36, 36, fill="#008080", outline="#000")
            cv.create_text(20, 20, text="i", fill="#ffffff", font=(F, 16, "bold"))
        else:
            cv.create_rectangle(6, 4, 34, 36, fill="#ffffff", outline="#000")

    # ------------------------------------------------------------ меню Пуск
    def toggle_menu(self):
        if self.menu_win is not None:
            try:
                self.menu_win.destroy()
            except Exception:
                pass
            self.menu_win = None
            return
        m = tk.Frame(self.desktop_frame, bg=COL["g"], bd=2, relief="raised")
        m.place(x=4, rely=1.0, y=-36, anchor="sw", width=260)
        self.menu_win = m
        tk.Frame(m, bg=COL["navy"], height=26).pack(fill="x")
        tk.Label(m, text=" CuberZ go1", bg=COL["navy"], fg="#fff", font=FONTB, anchor="w").pack(fill="x")
        items = [
            ("Компьютер", "computer"), ("Файлы", "files"), ("Терминал", "terminal"),
            ("Браузер", "browser"), ("Код", "code"), ("Блокнот", "notepad"),
            ("Калькулятор", "calc"), ("Змейка", "snake"), ("Настройки", "settings"),
            ("О системе", "about"),
        ]
        for label, app in items:
            b = tk.Button(m, text=label, anchor="w", bg=COL["g"], relief="flat", font=FONT,
                          padx=10, cursor="hand2",
                          command=lambda a=app: (self.toggle_menu(), self.open_app(a)))
            b.pack(fill="x", padx=4, pady=1)
        tk.Frame(m, bg="#888", height=1).pack(fill="x", padx=4, pady=4)
        tk.Button(m, text="Выйти из системы", anchor="w", bg=COL["g"], relief="flat", font=FONT,
                  padx=10, cursor="hand2", command=lambda: (self.toggle_menu(), self.logoff())).pack(fill="x", padx=4)
        tk.Button(m, text="Выключение", anchor="w", bg=COL["g"], relief="flat", font=FONT,
                  padx=10, cursor="hand2", command=lambda: (self.toggle_menu(), self.power_off())).pack(fill="x", padx=4, pady=(0, 4))

    # ------------------------------------------------------------ окна
    def make_window(self, title, w=640, h=460, icon="files"):
        self.win_count += 1
        off = (self.win_count % 8) * 28
        cont = tk.Frame(self.desktop_frame, bg=COL["g"], bd=2, relief="raised")
        cont.place(x=110 + off, y=60 + off, width=w, height=h)
        tbar = tk.Frame(cont, bg=COL["navy"], height=24)
        tbar.pack(fill="x")
        tbar.pack_propagate(False)
        tlbl = tk.Label(tbar, text=" " + title, bg=COL["navy"], fg="#fff", font=FONTB, anchor="w")
        tlbl.pack(side="left", fill="y")
        rec = {"cont": cont, "title": title, "min": False, "btn": None}
        tk.Button(tbar, text="×", bg=COL["g"], fg="#000", font=(F, 8, "bold"), bd=1, padx=4, pady=0,
                  command=lambda: self.close_window(cont)).pack(side="right", padx=1, pady=1)
        tk.Button(tbar, text="_", bg=COL["g"], fg="#000", font=(F, 8, "bold"), bd=1, padx=4, pady=0,
                  command=lambda: self._minimize(rec)).pack(side="right", padx=1, pady=1)
        body = tk.Frame(cont, bg=COL["g"])
        body.pack(fill="both", expand=True)
        body._cont = cont
        cont._rec = rec
        self.windows.append(rec)
        if self.task_buttons is not None:
            b = tk.Button(self.task_buttons, text=title[:16], font=FONTS, bg=COL["g"], relief="raised",
                          bd=1, padx=6, command=lambda r=rec: self._task_click(r))
            b.pack(side="left", padx=2, pady=3)
            rec["btn"] = b

        def drag_start(e):
            rec["dx"] = e.x_root - cont.winfo_x()
            rec["dy"] = e.y_root - cont.winfo_y()
            try:
                cont.lift()
            except Exception:
                pass

        def drag(e):
            cont.place(x=max(0, e.x_root - rec["dx"]), y=max(0, e.y_root - rec["dy"]))

        for wd in (tbar, tlbl):
            wd.bind("<Button-1>", drag_start)
            wd.bind("<B1-Motion>", drag)
        return body

    def _minimize(self, rec):
        try:
            rec["cont"].place_forget()
            rec["min"] = True
        except Exception:
            pass

    def close_window(self, win):
        if hasattr(win, "_cont"):
            win = win._cont
        rec = getattr(win, "_rec", None)
        if rec is not None:
            try:
                if rec["btn"] is not None:
                    rec["btn"].destroy()
            except Exception:
                pass
            if rec in self.windows:
                self.windows.remove(rec)
        try:
            win.destroy()
        except Exception:
            pass

    def _task_click(self, rec):
        try:
            if rec["min"]:
                rec["cont"].place()
                rec["min"] = False
                rec["cont"].lift()
            else:
                self._minimize(rec)
        except Exception:
            pass

    # ------------------------------------------------------------ приложения
    def open_app(self, app):
        if app == "computer":
            self.app_computer()
        elif app == "files":
            self.app_files()
        elif app == "terminal":
            self.app_terminal()
        elif app == "notepad":
            self.app_notepad()
        elif app == "calc":
            self.app_calc()
        elif app == "settings":
            self.app_settings()
        elif app == "about":
            self.app_about()
        elif app == "snake":
            self.app_snake()
        elif app == "code":
            self.app_code()
        elif app == "browser":
            self.app_browser()

    def app_computer(self):
        w = self.make_window("Компьютер", 520, 380, "computer")
        t = tk.Text(w, font=FONT, bg="#ffffff", relief="sunken", bd=2)
        t.pack(fill="both", expand=True, padx=8, pady=8)
        mem = _read("/proc/meminfo").splitlines()[:3]
        up = _read("/proc/uptime").split()
        info = [
            "CuberZ go1",
            "Пользователь: %s (%s)" % (self.cur_user.get("name"), self.cur_user.get("role")),
            "Хост: %s" % _read("/etc/hostname").strip(),
            "Ядро: %s" % _read("/proc/sys/kernel/osrelease").strip(),
            "Процессор: %s" % _read("/proc/cpuinfo").split("model name")[-1].split(":")[1].split("\n")[0].strip()
            if "model name" in _read("/proc/cpuinfo") else "x86_64",
            "",
            "Память:",
        ] + ["  " + l for l in mem] + [
            "",
            "Время работы: %s сек" % (up[0] if up else "?"),
            "",
            "Диск: %s" % _read("/proc/mounts").split("\n")[0],
        ]
        t.insert("1.0", "\n".join(info))
        t.config(state="disabled")

    def app_files(self):
        w = self.make_window("Файлы", 620, 420, "files")
        top = tk.Frame(w, bg=COL["g"])
        top.pack(fill="x", padx=8, pady=6)
        tk.Label(top, text="Папка: /home/user", bg=COL["g"], font=FONTB).pack(side="left")
        lst = tk.Listbox(w, font=FONT)
        lst.pack(fill="both", expand=True, padx=8, pady=(0, 8))

        def rebuild():
            lst.delete(0, "end")
            for p in sorted(STATE.get("files", {})):
                if p.startswith("/home/user/"):
                    lst.insert("end", p.split("/")[-1])
        rebuild()

        def open_sel(ev=None):
            sel = lst.curselection()
            if not sel:
                return
            name = lst.get(sel[0])
            self.app_notepad("/home/user/" + name)
        lst.bind("<Double-Button-1>", open_sel)

        def new_file():
            name = "новый%d.txt" % (len(STATE.get("files", {})) + 1)
            STATE.setdefault("files", {})["/home/user/" + name] = ""
            save_state()
            rebuild()

        def delete_sel():
            sel = lst.curselection()
            if sel:
                p = "/home/user/" + lst.get(sel[0])
                STATE.get("files", {}).pop(p, None)
                save_state()
                rebuild()

        btns = tk.Frame(w, bg=COL["g"])
        btns.pack(fill="x", padx=8, pady=(0, 8))
        mkbtn(btns, "Открыть", open_sel).pack(side="left")
        mkbtn(btns, "Создать", new_file).pack(side="left", padx=6)
        mkbtn(btns, "Удалить", delete_sel).pack(side="left")

    def app_notepad(self, path=None):
        w = self.make_window("Блокнот" + (" — " + path.split("/")[-1] if path else ""), 640, 460, "notepad")
        t = tk.Text(w, font=MONO, bg="#ffffff", relief="sunken", bd=2, wrap="word", undo=True)
        t.pack(fill="both", expand=True, padx=8, pady=8)
        bar = tk.Frame(w, bg=COL["g"])
        bar.pack(fill="x", padx=8, pady=(0, 8))
        name_var = tk.StringVar(value=(path or "/home/user/новый.txt"))

        def do_save():
            p = name_var.get().strip() or "/home/user/новый.txt"
            STATE.setdefault("files", {})[p] = t.get("1.0", "end-1c")
            save_state()
            messagebox.showinfo("Блокнот", "Сохранено: " + p, parent=w)

        def do_open():
            p = name_var.get().strip()
            t.delete("1.0", "end")
            t.insert("1.0", STATE.get("files", {}).get(p, ""))

        if path:
            t.insert("1.0", STATE.get("files", {}).get(path, ""))
        tk.Label(bar, text="Файл:", bg=COL["g"], font=FONT).pack(side="left")
        tk.Entry(bar, textvariable=name_var, font=FONT, width=34).pack(side="left", padx=6)
        mkbtn(bar, "Сохранить", do_save).pack(side="left")
        mkbtn(bar, "Открыть", do_open).pack(side="left", padx=4)

    def app_terminal(self):
        w = self.make_window("Терминал", 680, 440, "terminal")
        out = tk.Text(w, font=MONO, bg="#000000", fg="#00e000", insertbackground="#00e000",
                      relief="sunken", bd=2)
        out.pack(fill="both", expand=True, padx=8, pady=(8, 0))
        out.insert("end", "CuberZ go1 — терминал. Введите help для списка команд.\n")
        entry = tk.Entry(w, font=MONO, bg="#000000", fg="#00e000", insertbackground="#00e000")
        entry.pack(fill="x", padx=8, pady=8)
        entry.focus_set()
        hist = []

        def run(ev=None):
            cmd = entry.get().strip()
            entry.delete(0, "end")
            out.insert("end", "> " + cmd + "\n")
            if not cmd:
                return
            hist.append(cmd)
            parts = cmd.split()
            c = parts[0]
            if c == "help":
                out.insert("end", "Команды: help, ls, cat <файл>, echo <текст>, whoami, uname, date, "
                                  "uptime, free, clear, calc <выражение>, reboot, poweroff\n")
            elif c == "ls":
                for p in sorted(STATE.get("files", {})):
                    out.insert("end", "  " + p + "\n")
            elif c == "cat":
                p = parts[1] if len(parts) > 1 else ""
                out.insert("end", STATE.get("files", {}).get(p, "cat: нет файла " + p) + "\n")
            elif c == "echo":
                out.insert("end", " ".join(parts[1:]) + "\n")
            elif c == "whoami":
                out.insert("end", self.cur_user.get("name", "?") + "\n")
            elif c == "uname":
                out.insert("end", "Linux cuberz %s x86_64\n" % _read("/proc/sys/kernel/osrelease").strip())
            elif c == "date":
                out.insert("end", time.strftime("%d.%m.%Y %H:%M:%S") + "\n")
            elif c == "uptime":
                out.insert("end", "uptime " + _read("/proc/uptime").split()[0] + " s\n")
            elif c == "free":
                out.insert("end", "\n".join(_read("/proc/meminfo").splitlines()[:3]) + "\n")
            elif c == "clear":
                out.delete("1.0", "end")
            elif c == "calc":
                try:
                    out.insert("end", str(eval(" ".join(parts[1:]), {"__builtins__": {}})) + "\n")
                except Exception as ex:
                    out.insert("end", "ошибка: %s\n" % ex)
            elif c == "reboot":
                os.system("reboot -f")
            elif c == "poweroff":
                os.system("poweroff -f")
            else:
                out.insert("end", "команда не найдена: %s\n" % c)
            out.see("end")

        entry.bind("<Return>", run)
        entry.bind("<Up>", lambda e: (entry.delete(0, "end"), entry.insert(0, hist[-1] if hist else "")))

    def app_calc(self):
        w = self.make_window("Калькулятор", 280, 340, "calc")
        var = tk.StringVar(value="0")
        tk.Entry(w, textvariable=var, font=(F, 16), justify="right", state="readonly").pack(fill="x", padx=8, pady=8)

        def press(s):
            cur = var.get()
            if s == "C":
                var.set("0")
            elif s == "=":
                try:
                    var.set(str(eval(cur, {"__builtins__": {}})))
                except Exception:
                    var.set("Ошибка")
            else:
                var.set((cur if cur != "0" else "") + s)

        grid = tk.Frame(w, bg=COL["g"])
        grid.pack(fill="both", expand=True, padx=8, pady=(0, 8))
        keys = ["7", "8", "9", "/", "4", "5", "6", "*", "1", "2", "3", "-", "0", ".", "=", "+", "C"]
        for i, k in enumerate(keys):
            tk.Button(grid, text=k, font=FONTB, width=5, height=2, command=lambda s=k: press(s)).grid(row=i // 4, column=i % 4, padx=2, pady=2)

    def app_settings(self):
        w = self.make_window("Настройки", 520, 400, "settings")
        tk.Label(w, text="Обои рабочего стола", font=FONTB, bg=COL["g"]).pack(anchor="w", padx=10, pady=(10, 4))
        row = tk.Frame(w, bg=COL["g"])
        row.pack(fill="x", padx=10)
        for c in ("#008080", "#2f4f6f", "#4a3b6b", "#1b5e20", "#5d4037", "#37474f"):
            def pick(col=c):
                STATE["wall"] = col
                save_state()
                self.show_desktop()
            tk.Button(row, bg=c, width=5, height=2, relief="raised", command=pick).pack(side="left", padx=4)

        tk.Label(w, text="Пользователи", font=FONTB, bg=COL["g"]).pack(anchor="w", padx=10, pady=(14, 2))
        for u in STATE.get("users", []):
            tk.Label(w, text="• %s (%s)" % (u.get("name"), u.get("role")), bg=COL["g"], font=FONT).pack(anchor="w", padx=16)

        tk.Label(w, text="Система", font=FONTB, bg=COL["g"]).pack(anchor="w", padx=10, pady=(14, 2))
        tk.Label(w, text="CuberZ go1 · CuberZ.corp · ядро " + _read("/proc/sys/kernel/osrelease").strip(),
                 bg=COL["g"], font=FONT).pack(anchor="w", padx=16)

    def app_about(self):
        w = self.make_window("О системе", 480, 320, "about")
        cv = tk.Canvas(w, width=64, height=64, bg=COL["g"], highlightthickness=0)
        cv.pack(pady=(14, 4))
        self._draw_icon(cv, "about")
        cv.create_text(32, 32, text="i", fill="#ffffff", font=(F, 24, "bold"))
        tk.Label(w, text="CuberZ go1", font=FONTL, bg=COL["g"]).pack()
        tk.Label(w, text="Версия go1 · CuberZ.corp\nЯдро: %s\nСистема уже установлена — установщика в ней нет."
                 % _read("/proc/sys/kernel/osrelease").strip(), bg=COL["g"], font=FONT, justify="center").pack(pady=8)
        mkbtn(w, "Закрыть", lambda: self.close_window(w)).pack(pady=6)

    def app_browser(self):
        w = self.make_window("CuberZ Browser", 760, 520, "browser")
        bar = tk.Frame(w, bg=COL["g"])
        bar.pack(fill="x", padx=8, pady=6)
        url = tk.StringVar(value="cuberz://start")
        ent = tk.Entry(bar, textvariable=url, font=FONT)
        ent.pack(side="left", fill="x", expand=True, padx=(0, 6))
        page = tk.Text(w, font=FONT, bg="#ffffff", relief="sunken", bd=2, wrap="word")
        page.pack(fill="both", expand=True, padx=8, pady=(0, 8))
        pages = {
            "cuberz://start": "CuberZ Browser — стартовая страница.\n\n"
                              "• cuberz://about — о системе\n"
                              "• cuberz://help — справка\n"
                              "• https://alpinelinux.org — внешний сайт (нужна сеть)\n",
            "cuberz://about": "CuberZ go1 — лёгкая система на базе Alpine Linux.\n",
            "cuberz://help": "Введите адрес в строке выше и нажмите Enter.\n",
        }

        def go(ev=None):
            u = url.get().strip()
            if u in pages:
                page.delete("1.0", "end")
                page.insert("1.0", pages[u])
            elif u.startswith("http"):
                page.delete("1.0", "end")
                page.insert("1.0", "Открытие внешних сайтов в этой сборке недоступно.\nАдрес: %s\n" % u)
            else:
                page.delete("1.0", "end")
                page.insert("1.0", "Страница не найдена: %s\n" % u)
        ent.bind("<Return>", go)
        page.insert("1.0", pages["cuberz://start"])

    def app_code(self):
        w = self.make_window("Код", 700, 480, "code")
        t = tk.Text(w, font=MONO, bg="#1e1e1e", fg="#e0e0e0", insertbackground="#ffffff",
                    relief="sunken", bd=2, undo=True)
        t.pack(fill="both", expand=True, padx=8, pady=8)
        t.insert("1.0", "print('Привет из CuberZ go1!')\n")
        bar = tk.Frame(w, bg=COL["g"])
        bar.pack(fill="x", padx=8, pady=(0, 8))
        out = tk.Label(w, text="", bg=COL["g"], font=MONO, anchor="w", justify="left")
        out.pack(fill="x", padx=8)

        def run():
            code = t.get("1.0", "end-1c")
            try:
                import io
                import contextlib
                buf = io.StringIO()
                with contextlib.redirect_stdout(buf):
                    exec(compile(code, "<cuberz>", "exec"), {"__name__": "__main__"})
                out.config(text="Вывод: " + (buf.getvalue().strip() or "(пусто)"))
            except Exception as ex:
                out.config(text="Ошибка: %s" % ex)

        mkbtn(bar, "Запустить", run).pack(side="left")
        mkbtn(bar, "Сохранить в файлы", lambda: (STATE.setdefault("files", {}).__setitem__(
            "/home/user/script.py", t.get("1.0", "end-1c")), save_state())).pack(side="left", padx=6)

    def app_snake(self):
        w = self.make_window("Змейка", 520, 560, "snake")
        cell = 20
        W, H = 24, 22
        cv = tk.Canvas(w, width=W * cell, height=H * cell, bg="#102010", highlightthickness=0)
        cv.pack(padx=8, pady=8)
        score = tk.Label(w, text="Счёт: 0", bg=COL["g"], font=FONTB)
        score.pack()
        game = {"snake": [(5, 10), (4, 10), (3, 10)], "dir": (1, 0), "food": (15, 10), "score": 0,
                "run": True, "after": None}

        def place_food():
            while True:
                f = (random.randrange(W), random.randrange(H))
                if f not in game["snake"]:
                    game["food"] = f
                    return

        def tick():
            if not game["run"]:
                return
            hx, hy = game["snake"][0]
            dx, dy = game["dir"]
            nx, ny = hx + dx, hy + dy
            if nx < 0 or ny < 0 or nx >= W or ny >= H or (nx, ny) in game["snake"][:-1]:
                game["run"] = False
                cv.create_text(W * cell // 2, H * cell // 2, text="Игра окончена!\nСчёт: %d\nEnter — заново"
                               % game["score"], fill="#ffffff", font=FONTB, justify="center")
                return
            game["snake"].insert(0, (nx, ny))
            if (nx, ny) == game["food"]:
                game["score"] += 1
                score.config(text="Счёт: %d" % game["score"])
                place_food()
            else:
                game["snake"].pop()
            cv.delete("all")
            fx, fy = game["food"]
            cv.create_rectangle(fx * cell + 3, fy * cell + 3, fx * cell + cell - 3, fy * cell + cell - 3,
                                fill="#ff4040", outline="")
            for i, (sx, sy) in enumerate(game["snake"]):
                cv.create_rectangle(sx * cell + 1, sy * cell + 1, sx * cell + cell - 1, sy * cell + cell - 1,
                                    fill="#00c000" if i else "#00ff60", outline="#003300")
            game["after"] = w.after(160, tick)

        def key(ev):
            k = ev.keysym
            if not game["run"]:
                if k == "Return":
                    game.update(snake=[(5, 10), (4, 10), (3, 10)], dir=(1, 0), score=0, run=True)
                    score.config(text="Счёт: 0")
                    cv.delete("all")
                    tick()
                return
            d = {"Up": (0, -1), "Down": (0, 1), "Left": (-1, 0), "Right": (1, 0)}.get(k)
            if d and (d[0] != -game["dir"][0] or d[1] != -game["dir"][1]):
                game["dir"] = d
        w.bind("<Key>", key)
        w.focus_set()
        tick()


def main():
    load_state()
    app = CuberZ()
    try:
        app.show_boot(app.show_login)
    except Exception:
        with open("/tmp/cuberz-error.log", "w") as fh:
            traceback.print_exc(file=fh)
        raise
    app.mainloop()


if __name__ == "__main__":
    main()
